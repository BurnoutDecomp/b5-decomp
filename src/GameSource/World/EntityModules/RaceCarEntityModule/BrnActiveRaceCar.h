#pragma once

// ============================================================================
// BrnWorld::ActiveRaceCar -- the "active" (simulated, in-range) half of a race car.
//
// A RaceCar (BrnRaceCar.h) is the always-resident global slot; when it comes into
// range it is paired with an ActiveRaceCar that owns the physics/AI state. The two
// reference each other: RaceCar::mpActiveRaceCar <-> ActiveRaceCar::mpRaceCar.
//
// ---- 2026-07-31 RENDER WAVE: this header is now the SINGLE definition ------
// BrnRaceCarEntityModule.h used to carry its own opaque `class ActiveRaceCar {
// u8 maPlaceholderBytes[0x1CD0]; }` stand-in so the module's two array accessors
// could compile -- a genuine ODR fork (two definitions of BrnWorld::ActiveRaceCar
// in one program). The module header now includes THIS one and the placeholders
// are gone.
//
// ---- SOURCES ---------------------------------------------------------------
// MEMBER NAMES/TYPES/ORDER: the DecFIGS DWARF for BrnActiveRaceCar.h, which carries
// the class 78/78 and RenderParams 32/32. Every DWARF member below is gated on X360
// attestation: the byte offsets in the comments are the ones the ARTIST asm bakes in,
// and every single one of them lands exactly where the DWARF order puts it. The
// cross-checks that pin it (all from BURNOUT_X360_ARTIST.XEX):
//   RaceCarEntityModule::GenerateDispatchLists @0x822E79F8
//     &maActiveRaceCars[i] + 8768  -> mRenderParams                (2016 == 0x7E0)
//     ...              + 8701/8698 -> mbRenderThisFrame / mbIsInCarSelectOnline
//     ...              + 12252     -> mRenderParams.mfDeformationSquared (+3484)
//     ...              + 13888     -> mRenderParams.mLOD               (+5120)
//     ...              + 13894     -> mRenderParams.mbIsEngineOff      (+5126)
//     ...              + 13899     -> mRenderParams.mbIsHidden         (+5131)
//     GetPhysicsState()+ 1098      -> mPhysicsState.mbCrashing
//   ActiveRaceCar::IsActive  @0x822A1FB8   muState (+1856), mpRaceCar (+1776)
//   ActiveRaceCar::Attach    @0x822BEEE0   mpRaceCar (+1776), muState = 1,
//                                          RaceCarState::Clear(this + 224)
//   RenderRaceCar            @0x822CF6A0   the whole RenderParams read surface
//   the replay call site @0x822E82E8 `mulli r11, r30, 0x14A0` -> sizeof(RenderParams)
//                                          == 5280 (5272 rounded to the 16-byte align)
//
// ---- THREE MIS-ATTRIBUTIONS CORRECTED (2026-07-31) -------------------------
// The previous revision homed six members on ActiveRaceCar that are not its members:
//   maWheelPhysicsTransformA[6] @+0x310  ->  mPhysicsState.maWheelTransforms[4]
//   mau8WheelOnGroundA[4]       @+0x526  ->  mPhysicsState.mabWheelExists[4]
//   mbIsCrashing                @+0x52A  ->  mPhysicsState.mbCrashing
//   maWheelPhysicsTransformB[6] @+0x1020 ->  mRenderParams.mWheelTransforms[6]
//   mau8WheelOnGroundB[4]       @+0x1560 ->  mRenderParams.mabWheelExists[6]
//   mbBraking                   @+0x1BE7 ->  mRenderParams.mbIsBraking
// (mPhysicsState is at +224, mRenderParams at +2016; subtract and every one lands.)
// The [6] on the two physics arrays was wrong too -- RaceCarState carries [4].
//
// Native field layout and 0x1CD0 array stride are pinned by AssertNativeLayout.
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameSource/BurnoutConstants.h"   // EActiveRaceCarIndex
#include "BrnCommonTypes.h"                 // Matrix44Affine, Vector2/3/4, Vector3Plus
#include "GameShared/GameClasses/Containers/CgsBitArray.h"       // CgsContainers::BitArray<96>
#include "GameShared/GameClasses/Containers/CgsRingBuffer.h"      // CgsContainers::FixedRingBuffer<T,N>
#include "GameShared/GameClasses/Module/CgsEventQueue.h"          // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Graphics/CgsModel.h"             // CgsGraphics::Model::State
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"        // native 32-byte ResourcePtr wrappers
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"      // CgsSceneManager::VolumeInstanceId
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h" // BrnPhysics::Vehicle::RaceCarState
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnDetachedPartRenderEvent.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarType.h" // ERaceCarType (IsPlayer)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // EActiveRaceCarEngineState
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h" // VehicleLocatorData (RenderParams::SetLightLocators)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h" // CgsGeometric::AxisAlignedBox (mDeformedBBox, named 2026-08-24)
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"
#include "GameShared/GameClasses/Physics/Deformation/BrnWheelPhysicalStates.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // the inline accessors' ARTIST assert lines

// The original header's __FILE__ as ARTIST bakes it into its inline accessors' asserts
// (absolute, lower-case directories: 0x82015B58).
#define BRN_ACTIVERACECAR_H_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnActiveRaceCar.h"

namespace BrnPhysics { namespace Deformation { struct DeformationState; struct StreamedDeformationSpec; } }  // UpdateDeformationState's source

namespace BrnPhysics { namespace Vehicle { struct VehicleInputInterface; } }
// RenderParams' LIGHT-LOCATOR block (the corona producer's input) speaks two deformation
// types. The tag-point taxonomy is spelled as an opaque enum WITH ITS FIXED UNDERLYING TYPE
// -- which makes it a complete type here -- and VehicleLocatorData is used by pointer only,
// so this header names both without pulling in BrnStreamedDeformationSpec.h and its cascade
// (AGENTS.md forward-declaration exception (b)). The real definitions live in
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h and
// .../SharedIO/BrnVehicleLocatorData.h, which the .cpp that bodies SetLightLocators includes.
namespace BrnPhysics { namespace Deformation { enum ETagPointType ; struct VehicleLocatorData; } }
namespace CgsWorld { struct WorldMap2D; }   // UpdatePhysicsState forwards it to RaceCar::UpdatePositioningData
// Detach / RemoveFromScene / RemoveFromCollision take it by pointer only (the .cpp includes
// the owning header). DWARF spells it OutputBuffer_PreScene::SceneInputInterface, which is a
// typedef for this type (BrnRaceCarEntityModuleIO.h:379).
namespace CgsSceneManager { namespace SceneManagerIO { struct InSceneUpdateInterface; } }
// Update_PreScene's third parameter (OutputBuffer_PreScene::RaceCarAIInterface, a typedef for
// this type -- BrnRaceCarEntityModuleIO.h:380); pointer-only and never dereferenced.
namespace BrnAI { namespace AIModuleIO { struct RaceCarAIInterface; } }

namespace BrnVehicle { struct GraphicsSpec; }
namespace CgsNumeric { class Random; }   // ActiveRaceCar::Update's lpRandom (pointer-only; CgsRandom.h)
// GetPropCollisionBox's return type (pointer-only here; vendor/renderware/collision/CollisionVolume.hpp).
namespace rw { namespace collision { struct BoxVolume; } }
namespace BrnGameState { namespace GameStateModuleIO { class GameEventQueue; } }   // DWARF home BrnGameEvents.h:314

namespace BrnReplays { struct RaceCarSerialiserFrame; }
namespace BrnWorld
{
namespace RaceCarEntityModuleIO { typedef BrnGameState::GameStateModuleIO::GameEventQueue GameEventQueue; }   // DWARF BrnRaceCarEntityModuleIO.h:520
class RaceCar;

// DWARF BrnActiveRaceCar.h:58/:60. The 96 is the width of RenderParams' body-part
// BitArray; the 12 is the glass-volume ceiling.
const u32 KU_MAX_BODY_PARTS_PER_RACE_CAR    = 96;
const u32 KU_MAX_GLASS_VOLUMES_PER_RACE_CAR = 12;
// DWARF :63, :70..:73. SetBraking binds the counter's word and the half duration names the duration: the words 10 and 1.0f are in
// every unit with this header (0x820147D8, 0x820BA71C, 0x820C40C0).
const s32 KI_MAX_BRAKE_COUNTER                 = 10;
const f32 KF_BLUESTWOS_FLASH_DURATION          = 1.0f;
const f32 KF_BLUESTWOS_FLASH_HALF_DURATION     = KF_BLUESTWOS_FLASH_DURATION * 0.5f;
const f32 KF_BLUESTWOS_ONE_OVER_FLASH_DURATION = 1.0f / KF_BLUESTWOS_FLASH_DURATION;
const f32 KF_BLUESTWOS_FLASH_TIMEOUT           = 0.1f;    // 0x820147E0
const f32 KF_EVENT_START_RESET_DEFER_TIME      = 0.15f;   // DWARF :76, 0x820147E4
// PLACEHOLDER, not original code. ARTIST keeps this constant at 0x820147E4 (and 0x820351D4, 0x8205AA4C, 0x8206F51C,
// 0x8208C5F8, 0x8208FB38, 0x820BA728, 0x820C1038, 0x820C40CC, 0x820C8FFC, 0x820CA4FC, 0x820CDB44, 0x820F7850) although nothing
// in it reads it through this header; a function of this header must have named it, and no build shows which. This one only
// keeps the word in place and is never called. DWARF declares ActiveRaceCar::RequestDeferredPlaceOnTrack (:891), the likely
// reader; no build has a compiled copy, so it has no body here.
inline f32 PlaceholderReader_KF_EVENT_START_RESET_DEFER_TIME() { return KF_EVENT_START_RESET_DEFER_TIME; }

// The deformation system's per-car verlet-point budget: the width of
// RenderParams::maVerletOffsets, which the X360 DEBUG_OverrideScratchAmount
// @0x822A21B0 walks 128 times (0x40..0x830, 16-byte stride).
const u32 KU_MAX_RACE_CAR_VERLET_POINTS     = 128;
// DWARF BrnRaceCarConstants.h:32 `const int32_t KI_MAX_RACE_CAR_VERLET_POINTS = 128` (the name the
// h:1866 assert text quotes; ResetVerletOffsets' DWARF int32_t loop compares it signed, cmpwi 0x822A4F38).
const s32 KI_MAX_RACE_CAR_VERLET_POINTS     = 128;

// DWARF BrnActiveRaceCar.h:101. The crash bookkeeping ActiveRaceCar embeds by value;
// Attach @0x822BEEE0 zeroes the whole 80 bytes with ten 64-bit stores at this+0x540.
struct CGS_ALIGN(16) RaceCarCrashData
{
    Matrix44Affine mInitialTransform;   // DWARF :103
    bool           mbFirstCrash;        // DWARF :104
};

// DWARF BrnActiveRaceCar.h:1019. The depth of ActiveRaceCar::mPrevTransforms.
const s32 KI_PREV_TRANSFORM_BUFFER_SIZE = 4;

class ActiveRaceCar
{
    // 2026-09-02 (crash wave). The module writes this class's crash latches BARE on the console:
    // ProcessRaceCarCrashEvents_PostPhysics @0x822BDA50 `stb r14(1), 0x782(car)` (mbIsWrecked),
    // CheckForResetOnTrackConditions @0x822CED44/@0x822CED64 (the same byte) and
    // ProcessTakedownEvents @0x822F6D8C. The export set has no SetWrecked() and the DWARF lists
    // none, so the stores are reproduced by name under a friend grant rather than by inventing an
    // accessor -- the same reasoning VehicleManager uses for PhysicsModule.
    friend class RaceCarEntityModule;
    friend struct RaceCarEntityModuleDebugComponent;   // reads mPrevTransforms / mvfLowestPointWorldSpace

public:
    // X360: returns meActiveRaceCarIndex (this+0x748). DWARF BrnActiveRaceCar.h:701. Header-inline:
    // ARTIST has no out-of-line copy and loads the member at every call site (e.g.
    // RaceCarEntityModule::DetachActiveRaceCar 0x822FEF3C `lwz r30, 0x748(r29)`).
    EActiveRaceCarIndex GetActiveRaceCarIndex() const { return meActiveRaceCarIndex; }

    // X360: returns mpRaceCar (this+0x6F0). DWARF BrnActiveRaceCar.h:742. Header-inline in the
    // original: ARTIST inlines it at every call site with its IsAttached() assert at h:1089
    // (IsAttached itself stays a call), and emits the out-of-line copy 0x822B8480.
    RaceCar* GetGlobalRaceCar() const;

    // X360 0x822A1F10, header-inline (asserts h:1289/:1290; DecFIGS' line table has the body at h:1521). The attached
    // test is on muState, not on the pointer: an attached car is any state but E_STATE_INACTIVE.
    bool IsAttached() const;

    // X360 0x822A1FB8, header-inline (asserts h:1316/:1317; DecFIGS h:1548).
    bool IsActive() const;

    // DWARF BrnActiveRaceCar.h:725 `bool IsInactive() const`. X360 INLINED -- the one site
    // this build reaches is RaceCarEntityModule::DetachActiveRaceCar @0x822FEF98
    // (`lbz r11, 0x740(r29) ; cmplwi r11, 0 ; beq -> skip the AI deactivate`), i.e. the
    // console tests muState against E_STATE_INACTIVE directly. Named here so that gate reads
    // BY NAME instead of poking another class's state byte.
    bool IsInactive() const { return muState == E_STATE_INACTIVE; }

    // X360 inlined -- muState == E_STATE_ATTACHED, i.e. attached but still waiting for its
    // resources. UpdateStreaming @0x822FEFE0 tests it (`*(car + 1856) == 1`) and
    // OnRaceCarResourcesLoaded @0x822FEBF8 asserts it by this name
    // ("lpActiveRaceCar->IsWaitingForLoad()").
    bool IsWaitingForLoad() const { return muState == E_STATE_ATTACHED; }

    // X360 inlined -- muState == E_STATE_WAITING, the state ActiveRaceCar::OnResourcesLoaded
    // @0x822EB168 stores and the ONLY state RaceCarEntityModule::ResetActiveRaceCar
    // @0x822F4880 will promote to E_STATE_ACTIVE (`else if (*(car + 1856) == 2)`).
    bool IsWaitingForPlacement() const { return muState == E_STATE_WAITING; }

    // ------------------------------------------------------------------------
    // X360 0x822EB168  ActiveRaceCar::OnResourcesLoaded  -- the ATTACHED -> WAITING step.
    // Called only by RaceCarEntityModule::OnRaceCarResourcesLoaded @0x822FEBF8.
    // Vector arg v1 is the initial velocity (Hex-Rays drops it -- vector register).
    // ------------------------------------------------------------------------
    void OnResourcesLoaded( const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>& lrDeformationModelResourcePtr,
                            const CgsResource::ResourcePtr<BrnVehicle::GraphicsSpec>& lrGraphicsModelResourcePtr,
                            BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                            u64 luCarAssetAttribKey,
                            Vector3 lInitialVelocity );

    // ------------------------------------------------------------------------
    // DWARF BrnActiveRaceCar.cpp:884 / :1201, X360 0x822EB500 (OnResourcesInvalidated, 116 B).
    // InvalidateHandlingModel is the physics-side half: it queues the invalidate-race-car event for
    // mHandlingBodyVolumeId; ARTIST has no out-of-line copy of it (the unity TU inlines it into
    // OnResourcesInvalidated, which then drops both resource pointers).
    // ------------------------------------------------------------------------
    void OnResourcesInvalidated( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );
    void InvalidateHandlingModel( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );

    // ------------------------------------------------------------------------
    // DWARF BrnActiveRaceCar.cpp:903 / :1215. The twins of OnResourcesInvalidated / InvalidateHandlingModel
    // for a restored replay: RaceCarEntityModule::UpdateSerialiser 0x82306120 (0x82306370..0x823063A8) takes
    // both resource pointers (two BaseResourcePtr::CreateFromHandle, this+0x1C90 / +0x1CB0) and then queues
    // the validate-race-car event; ARTIST has no out-of-line copy of either (single call site, inlined).
    // ------------------------------------------------------------------------
    void OnResourcesValidated( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                               const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>& lDeformationModelResourcePtr,
                               const CgsResource::ResourcePtr<BrnVehicle::GraphicsSpec>& lGraphicsModelResourcePtr );
    void ValidateHandlingModel( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );

    // ------------------------------------------------------------------------
    // X360 0x822D3EC8  ActiveRaceCar::AddHandlingModel -- hands the freshly-active car to
    // the physics vehicle manager. Only caller: ResetActiveRaceCar's WAITING arm.
    // Signature recovered from the ASM (0x822D3EE4..0x822D4054), not the pseudocode:
    // r4/r5/r6/r7/r8 + v1, with the velocity in a vector register that Hex-Rays drops.
    // ------------------------------------------------------------------------
    void AddHandlingModel( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                           u64                   lAttribKey,
                           const Matrix44Affine& lTransform,
                           Vector3               lLinearVelocity,
                           bool                  lbIsInCarModScreen,
                           u8                    lu8CarStrengthStat );

    // X360: returns mbToBePlacedOnTrack (byte this+0x7C4). DWARF BrnActiveRaceCar.h:824. Header-inline:
    // ARTIST has no out-of-line copy and inlines it (RaceCar::RequestResetOnTrack 0x822BEB78 lbz 0x7C4).
    bool ToBePlacedOnTrack() const { return mbToBePlacedOnTrack; }

    // ------------------------------------------------------------------------
    // X360 0x822BFB58  ActiveRaceCar::RequestPlaceOnTrack -- ask PlaceOnTrackManager to
    // drop this car onto the track at (lPosition, lDirection) with lfSpeed of forward
    // velocity. Latches the request; a second request while one is pending is IGNORED
    // (`if (!mbToBePlacedOnTrack)` guards every store).
    // Vector args v1/v2 are the position and the direction; fp1 is the speed.
    // ------------------------------------------------------------------------
    void RequestPlaceOnTrack( Vector3 lPosition, Vector3 lDirection,
                              f32 lfSpeed );

    // DWARF h:891. Declared only: no build holds a compiled copy or a caller, so the body is not known.
    void RequestDeferredPlaceOnTrack( Vector3 lPosition, Vector3 lDirection );

    // X360 inlined at PlaceOnTrackManager::PrePhysicsUpdate (BrnPlaceOnTrackManager.cpp:238,
    // right before ResetActiveRaceCar): clears the pending request.
    void ClearPlaceOnTrack() { mbToBePlacedOnTrack = false; }

    // X360 inlined at RaceCarEntityModule::OnRaceCarResourcesLoaded @0x822FEBF8 -- its two
    // trailing stores (`*(car + 1909) = 0` / `*(car + 1910) = 0`), both named here.
    void SetComingInRange(bool lbOn)    { mbComingInRange = lbOn; }
    void SetJoiningGameMode(bool lbOn)  { mbIsJoiningGameMode = lbOn; }

    const Vector3& GetPlaceOnTrackPosition()  const { return mPlaceOnTrackPosition; }
    const Vector3& GetPlaceOnTrackDirection() const { return mPlaceOnTrackDirection; }
    f32            GetPlaceOnTrackSpeed()     const { return mfPlaceOnTrackSpeed; }

    // The render gate GenerateDispatchLists applies to every active slot:
    // `if (*(car + 1949) && !*(car + 1946))` == mbRenderThisFrame && !mbIsInCarSelectOnline.
    // The X360 inlines both loads at the call site; expressed here as the predicate they
    // form so the render leg reads them BY NAME.
    bool ShouldRenderThisFrame() const
    {
        return mbRenderThisFrame && !mbIsInCarSelectOnline;
    }
    void SetRenderThisFrame(bool lbRender) { mbRenderThisFrame = lbRender; }

    // X360 inlined -- AttachActiveRaceCar @0x822F4DB0 copies the module's own
    // mbIsInGameMode into the slot (`stb r11, 0x777(r31)`) between Prepare and Attach.
    void SetInCurrentGameMode(bool lbInGameMode) { mbIsInGameMode = lbInGameMode; }   // PS3 h:1282

    // ------------------------------------------------------------------------
    // DWARF BrnActiveRaceCar.cpp:866. ARTIST inlines it into RaceCarEntityModule::ResetActiveRaceCar
    // (0x822F4D58..0x822F4D90), WAITING -> ACTIVE: the only writer of E_STATE_ACTIVE in the image.
    // ------------------------------------------------------------------------
    void Create( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                 u64 lAttribKey, const Matrix44Affine& lTransform, Vector3 lLinearVelocity,
                 bool lbIsInCarModScreen, u8 lu8CarStrengthStat );

    // ========================================================================
    // Per-frame state accessors bodied in BrnActiveRaceCar.cpp. These thin wrappers
    // forward to the paired global RaceCar (mpRaceCar) which owns the world
    // pose/identity; the active car owns the live physics/AI snapshot.
    // ========================================================================

    // X360 0x822CCEB8: assert IsAttached() + mpRaceCar != NULL, then forward to
    // RaceCar::GetTransform() on the paired global slot.
    Matrix44Affine GetTransform() const;

    // X360 0x822CCF78: forward to RaceCar::GetPosition() on the paired global slot.
    Vector3 GetPosition() const;

    // X360 0x822CD038: forward to RaceCar::GetDirection() on the paired global slot.
    Vector3 GetDirection() const;

    // X360 0x822CD0F8: forward to RaceCar::GetVelocity() on the paired global slot.
    Vector3 GetVelocity() const;

    // X360 0x822B8540: the paired global slot's type is E_RACE_CAR_TYPE_PLAYER.
    bool IsPlayer() const;

    // ---- THE CRASH-EXIT SET, landed 2026-08-25 (crash exit wave). Bodies in BrnActiveRaceCar.cpp.
    // ⚠️ COORDINATION: this header is Nathan's (last touch a545ebc9, 2026-08-24). These four
    // declarations are purely additive -- no member, no offset, no existing signature is touched.
    //
    // ⛔ TWO STALE BANNERS RETIRED BY THESE. BrnRaceCarEntityModule.cpp:915 (PARK 1) said
    // "ActiveRaceCar::IsDriveableAfterCrash / ::IsDeformationFixedAfterCrash have no declaration
    // or body anywhere in this tree", and BrnRaceCarEntityModule.cpp:866 said ResetAfterCrash
    // "the ledger says `reviewed`, the tree has no body". All three are named X360 exports with
    // full pseudocode + asm and are reconstructed now.

    // X360 0x822D48F8 (88 insns). "After this crash, can the car simply drive away?" False for any
    // non-PLAYER race-car type, for a wrecked car, for a car whose UP axis has tipped past the
    // threshold, and for a car whose front ray is occluded while in a game mode.
    bool IsDriveableAfterCrash() const;

    // X360 0x822BFED8 (52 insns). The same predicate family, inverted and without the orientation
    // test: "is the deformation considered fixed once this crash ends?"
    bool IsDeformationFixedAfterCrash() const;

    // X360 0x822BF3A0 (77 insns). Re-seat every piece of crash bookkeeping once a crash is over:
    // restore body-part visibility, re-arm the invulnerability window, and clear the wreck flags.
    void ResetAfterCrash(bool lbKeepVerletOffsets);

    // X360 0x822A4D60 (75 insns), DWARF BrnActiveRaceCar.h:701. The crash ENTRY hook, called by
    // RaceCarEntityModule::ProcessRaceCarCrashEvents_PostPhysics once per RaceCarCrashEvent the
    // physics module posted. Latches mCrashData.mbFirstCrash = lbIsPrimaryCrash and, on a primary
    // crash of a car the physics snapshot does not yet show crashing, snapshots the snapshot's
    // transform (mPhysicsState.mTransform, this+0x2D0) into mCrashData.mInitialTransform. The
    // event, the trailing bool and the float are accepted and unused by the console body (only
    // r3/r4/r6 are read); they are kept so the call is the console's. The scene-interface type is
    // spelled by its own name: OutputBuffer_PreScene::SceneInputInterface is a typedef of
    // CgsSceneManager::SceneManagerIO::InSceneUpdateInterface (BrnRaceCarEntityModuleIO.h :71),
    // and the enclosing buffer is only forward-declared where this header is seen.
    void OnCrash(bool lbIsPrimaryCrash,
                 const BrnPhysics::Vehicle::RaceCarCrashEvent& lrEvent,
                 CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                 bool lbRemoveHandlingVolumeFromScene,
                 f32 lfSimTime);

    // X360 0x822A4E90 (48 insns). Zero all KU_MAX_RACE_CAR_VERLET_POINTS render verlet offsets
    // (the per-body-part wobble the deformation renderer accumulates).
    void ResetVerletOffsets();

    // X360 0x822A2150: assert IsAttached() (h:1418, baked into every inlined copy), then
    // return mPhysicsState.mbCrashing.
    bool IsCrashing() const;

    // DWARF BrnActiveRaceCar.h:781 -- a header inline (no out-of-line X360 symbol). Inlined in
    // PowerParkingManager::Update as `lfs f0, 0x4E0(car) ; fcmpu f0, 0.0 ; bgt` (0x822F8830..0x822F883C):
    // +0x4E0 == mPhysicsState (+0xE0) + 1024 == RaceCarState::mfTimeDrifting. A NaN is not drifting.
    bool IsDrifting() const { return mPhysicsState.mfTimeDrifting > 0.0f; }
    bool IsFrontRayOccluded() const { return mPhysicsState.mbIsFrontRayOccluded; }   // DWARF dump h:814

    // ⭐ X360 0x822BFDA0 -- LANDED 2026-08-11 (player-input wave; its consumer is
    // RaceCarEntityModule::ProcessPlayerVehicleInput @0x822FFE30, which zeroes the driver
    // controls while `IsCrashing() && IsWrecked()`). "Wrecked" is NOT just the mbIsWrecked
    // latch: for a PLAYER car it is also derived, every frame, from the physics snapshot.
    // The console body, branch for branch (see the .cpp for the offset->member map).
    bool IsWrecked() const;

    // X360 0x822A2060: assert IsAttached() (h:1355, also in its inlined copies), then
    // liState == meRaceStartState.
    bool IsOnRaceStartState(s32 liState) const;

    // X360 0x822A20D8: meRaceStartState is one of the two race-start phases.
    bool IsInAnyRaceStartState() const;

    // DWARF BrnActiveRaceCar.h:796 (a header inline the X360 folds into its callers --
    // UpdateOutputBoostInfo @0x822D1BD0 reads the byte behind the same IsAttached assert
    // its sibling inlines carry). The start-line launch-boost latch.
    // PS3 h:1640: only while the car waits on the start line (ARTIST 0x822D1EF8..0x822D1F1C).
    bool IsDoingStartLineBoost() const
    {
        return IsOnRaceStartState(E_RACE_START_STATE_ON_START_LINE) && mbIsDoingStartLineBoost;
    }

    // ⭐⭐ X360 0x822A4F50 (163 insns) -- THE IGNITION. The ONLY function in the XEX that
    // ever moves meEngineState away from E_ACTIVE_RACE_CAR_ENGINE_STATE_OFF, and
    // ProcessPlayerVehicleInput @0x822FFE30 publishes a ZERO-FILLED driver record until it
    // reads RUNNING. So: this function is what makes the gas pedal do anything.
    //
    // ---- SIGNATURE FROM THE ASM (PPC float-arg trap) --------------------------------------
    // Hex-Rays prints nine args; the ABI says five. Each float arg burns its GPR slot, so
    // r4/r5/r6 are phantom shadows of f1/f2/f3 and are never read in the body. The call site
    // (ActiveRaceCar::Update @0x822F7E30..0x822F7E48) sets exactly r3, f1, f2, f3, r7, r8:
    //     fmr f1, f31   f31 <- Update's f1   -> lfTimeStep
    //     fmr f2, f29   f29 <- Update's f4   -> lfAcceleration
    //     fmr f3, f28   f28 <- Update's f5   -> lfBraking
    //     mr  r7, r24   r24 <- Update's r10  -> lbIsInOnlineGameMode
    //     lbz r8, arg_57(r1)                 -> lbInCarSelectScreen
    // and the two bools trace one hop further, to RaceCarEntityModule::UpdateActiveCars
    // @0x822FF304/0x822FF318, which loads them from ITS OWN `this`:
    //     lbzx r10, r31, 0x18345 == module + 99141  == mbIsInOnlineGameMode
    //     lbzx r8,  r31, 0x186C9 == module + 100041 == mbInCarSelectScreen
    // Both member names were already pinned in BrnRaceCarEntityModule.h (:760 / :607).
    // ⚠️ NOTHING HERE IS INVENTED: every argument is a load from a named module member.
    void UpdateEngineState(f32 lfTimeStep,
                           f32 lfAcceleration,
                           f32 lfBraking,
                           bool lbIsInOnlineGameMode,
                           bool lbInCarSelectScreen);

    // X360 0x822F78B0 (400 insns) -- PARTIAL SLICE, see the .cpp banner for the full console
    // argument list (13 GPR/stack slots + 5 floats + 2 VMX vectors) and for every dropped call.
    // Only the parameters this slice consumes are declared; each dropped one is named in the
    // banner rather than accepted and ignored (an accepted-and-ignored argument is how a
    // silent-drop stub is born).
    // lpRandom (crash parity G61-D4): the console's `Random*` stack argument (DWARF order puts it
    // after the three bools), the module's mNonDeterministicRandom -- appended here because this
    // slice's parameter list is already reordered.
    void Update(RaceCarEntityModuleIO::GameEventQueue* lpGameEvents,
                f32 lfTimeStep,
                f32 lfCurrentTime,
                f32 lfTimeStepMultiplier,
                f32 lfAcceleration,
                f32 lfBraking,
                bool lbIsInOnlineGameMode,
                bool lbInCarSelectScreen,
                bool lbInHardStopCamera,
                CgsNumeric::Random* lpRandom,
                BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleOutput,
                BrnGameState::GameStateModuleIO::EGameModeType leGameModeType,
                Vector2 lCurrentRouteNode,
                Vector2 lNextRouteNode);   // DWARF h:631's order, 0x822FF2FC..0x822FF344

    // X360 0x822B8610: for an AI car ramp a braking hysteresis counter
    // (miBrakeChangeCounter, +1 toward +KI_MAX_BRAKE_COUNTER when braking / -2 toward
    // -KI_MAX_BRAKE_COUNTER when not) and publish mRenderParams.mbIsBraking = counter > 0;
    // for non-AI cars publish lbBraking directly.
    void SetBraking(bool lbBraking);

    // X360 0x822B8738: per-wheel copy of the four road wheels' 64-byte physics transforms
    // out of the physics wheel-data snapshot into BOTH the physics state
    // (mPhysicsState.maWheelTransforms/.mabWheelExists) and the render snapshot
    // (mRenderParams.mWheelTransforms/.mabWheelExists). The console does this with
    // unrolled lvx128/stvx128; the faithful C++ is a matrix copy-assign per wheel.
    void UpdateWheelPhysicsState(const BrnPhysics::Deformation::WheelPhysicalStates& lWheelPhysicalStates);

    // ⭐⭐ X360 0x822D4418 -- THE PHYSICS->RENDER SEAM. Take one frame's published
    // BrnPhysics::Vehicle::RaceCarState and make it this car's pose. Its only caller is
    // RaceCarEntityModule::ReadUpdatedActiveRaceCarDataFromPhysics @0x822E87B8, which the
    // PC build has not landed yet, so nothing calls this today -- it is the consumer the
    // physics module's publish side plugs into (see the .cpp banner).
    //
    // ⚠️ SIGNATURE FROM THE ASM, NOT FROM HEX-RAYS. The third argument is NOT a timestep
    // (an earlier scoping pass read it as `dt`): 0x822D4750 does `mr r5, r20 ; lwz r3,
    // 0x6F0(r29) ; mr r4, r27 ; bl RaceCar::UpdatePositioningData`, and that callee's
    // second parameter is a CgsWorld::WorldMap2D* (BrnRaceCar.h:67). It is forwarded
    // untouched, which is exactly why Hex-Rays renders it as a bare `int a3`.
    void UpdatePhysicsState(const BrnPhysics::Vehicle::RaceCarState* lpState,
                            CgsWorld::WorldMap2D* lpWorldMap);

    // ⭐ X360 0x822D4A58 (107 insns; landed 2026-08-24, deform-land wave) -- the per-car
    // DEFORMATION readback. Looks up this car's live CarState record
    // (DeformationState::GetCarStateFromEntityId keyed on mPhysicsState.mEntityId, the `lwz r4,
    // 0x4A8(this)` word) and publishes:
    //   mRenderParams.mfDeformationSquared  (+0x157C) <- carState summed displacement² (+0x6A0)
    //   mvfLowestPointWorldSpace            (+0x6E0)  <- splat(pos.y - Σ|row_i.y * halfExtent_i|)
    //                                                    (the oriented-box lowest-Y, from
    //                                                    mPhysicsState.mTransform/.mHalfExtent)
    //   mDeformedBBox                       (+0x6C0)  <- carState deformed-bbox pair (+0x640, 32B)
    //   mRenderParams.maAxlePositions[0..3] (+0x1320) <- carState wheel tag points (+0x660)
    // Asserts as baked: IsAttached() (BrnActiveRaceCar.h:1096), the wheel-index tripwires
    // (:2081 / BrnDeformationState.h:75).
    void UpdateDeformationState(const BrnPhysics::Deformation::DeformationState& lDeformationState);

    // Console-INLINE (no accessor symbol; added 2026-08-24, deform-land wave): the base-deform
    // pair writer. RaceCarEntityModule::HandleResetPlayerCarAction @0x82304FE8 (arm 4) and
    // AddRaceCarToStartingGridOrFreeburnLobby @0x82300B38 both emit the two bare stores
    // (`stfs +0x7CC ; stw +0x7C8`); AddHandlingModel then forwards the pair into the physics
    // CreateRaceCar event. Exists so those writers spell the members BY NAME.
    void SetBaseDeformation(f32 lfAmount, BrnPhysics::Deformation::DeformationResetType leType)
    {
        mfBaseDeformAmount   = lfAmount;
        meBaseDeformationType = leType;
    }

    // ========================================================================
    // BrnWorld::ActiveRaceCar::RenderParams -- the per-car VISUAL snapshot the
    // renderer reads each frame to draw one race car. The physics/IO side fills it;
    // RaceCarEntityModule::RenderRaceCar / SubmitCoronasForRaceCar consume it.
    //
    // LAYOUT: the DWARF member list (32/32, in order) reproduces every X360-asm-proven
    // byte offset exactly, so this is a fully NAMED layout with no filler at all. The
    // one x64 divergence -- maDetachedParts' 8-byte buffer pointer -- is absorbed inside
    // CgsModule::EventQueue's own 16-byte-aligned base subobject (console: ptr/max/count
    // + 4 pad; x64: ptr + max/count), so sizeof and every following member are IDENTICAL
    // on both. The static_asserts that PIN this live in BrnActiveRaceCarRenderParams.cpp.
    // ========================================================================
    class RenderParams
    {
        // RaceCarSerialiserFrame::Clear 0x82657820..0x82657A0C sets these members in place, without Reset.
        friend struct BrnReplays::RaceCarSerialiserFrame;
    public:
        typedef CgsModule::EventQueue<DetachedPartRenderEvent, 20> DetachedPartRenderQueue;

        // --- body pose ------------------------------------------------------
        const Matrix44Affine& GetBodyTransform() const { return mBodyTransform; }
        void SetBodyTransform(Matrix44Affine::InParam lTransform) { mBodyTransform = lTransform; }
        Matrix44Affine& GetBodyTransformForWrite() { return mBodyTransform; }

        // --- deformation scratch (128 verlet points) ------------------------
        // DWARF :113 SetVerletOffset(uint32_t, Vector3Plus), header-inline (its range assert bakes h:1866).
        void SetVerletOffset(u32 luPartIndex, Vector3Plus lOffset);
        const Vector3Plus* GetVerletOffsets() const { return maVerletOffsets; }
        Vector3Plus*       GetVerletOffsets()       { return maVerletOffsets; }

        // --- wheel render transforms (6 wheels) -----------------------------
        // X360 0x822A3220: ((luWheel+33)<<6)+this == &mWheelTransforms[luWheel].
        const Matrix44Affine& GetWheelTransform(u32 luWheel) const;
        void SetWheelTransform(u32 luWheel, Matrix44Affine::InParam lTransform);
        // [DIAG] const read-only view of the same slot, for probes that must not imply a write.
        // X360 0x822A31B8: ((luWheel+39)<<6)+this == &mWheelScaleTransforms[luWheel].
        const Matrix44Affine& GetWheelScaleMatrix(u32 luWheel) const;
        // X360 0x822CD170: mWheelScaleTransforms[luWheel] = diag(lrScale.x, .y, .z) with a
        // ZERO wAxis (the template's sp+0x8C slot is `li r10,0 / stw` @0x822CD258, not 1.0f).
        // The console argument is a scale VECTOR in v1, not a matrix -- see the .cpp banner
        // for the asm that settles both.
        void                  SetWheelScale(u32 luWheel, Vector3 lScale);

        bool GetWheelExists(u32 luWheel) const { return mabWheelExists[luWheel]; }
        void SetWheelExists(u32 luWheel, bool lbExists) { mabWheelExists[luWheel] = lbExists; }

        // ADDITIVE (deform-land wave 2026-08-24): the per-wheel AXLE position row. The console
        // has no accessor symbol -- ActiveRaceCar::UpdateDeformationState @0x822D4A58 stores the
        // CarState wheel tag points with bare `stvx128` at this+0xB40+16*wheel (0x822D4BE4).
        // Exists so that leg writes the member BY NAME.
        void SetAxlePosition(u32 luWheel, Vector3 lPosition);
        const Vector3* GetAxlePosition(u32 luWheel) const { return &maAxlePositions[luWheel]; }   // inlined at 0x822E7ED8 / 0x822E7EE0

        // ADDITIVE (wheel-render wave): the console has no accessor symbol for the
        // angular-velocity array either -- RenderRaceCar @0x822D1110 emits a bare
        // `lfsx f0, r30, r17` with r17 = this + 0xD8C and r30 = 4*luWheel. This exists
        // so the wheel block reads it BY NAME instead of by offset.
        f32  GetWheelAngularVelocity(u32 luWheel) const { return mafWheelAngularVelocities[luWheel]; }
        const f32* GetWheelAngularVelocities() const { return mafWheelAngularVelocities; }   // DWARF, read by RenderRaceCar
        void SetWheelAngularVelocity(u32 luWheel, f32 lfValue) { mafWheelAngularVelocities[luWheel] = lfValue; }

        // --- light locators (up to 24 lamp anchors) --------------------------
        // The car's LAMP ANCHORS: per-lamp position in the car's HANDLING-BODY frame plus the
        // BrnPhysics::Deformation tag-point type that says which lamp it is. Published once
        // per frame by the deformation readback (SetLightLocators below) and consumed by
        // RaceCarEntityModule::SubmitCoronasForRaceCar @0x822D1600, the lamp-FLARE producer.
        //
        // All four names + shapes are the DWARF's (BrnActiveRaceCar.h:263/:266/:269/:272);
        // the three getters are additionally marked `const`, which the DWARF does not
        // (contrast :410 GetWheelExists(uint32_t) const, where the dump DOES emit it) -- a
        // deliberate, flagged deviation (SubmitCoronasForRaceCar takes a non-const
        // RenderParams*, so either spelling links).
        // None carries a standalone X360 address because the console INLINED every one of
        // them -- the three getters into SubmitCoronasForRaceCar (`lvx128 v0, r0, r31` off
        // this+0xBA0+16*i, `lwz r11, 0(r25)` off this+0xD20+4*i, `lwz r10, 0xD88(r27)`), and
        // the setter into ReadUpdatedActiveRaceCarDataFromPhysics's locator-output leg
        // @0x822E9044..0x822E90A8. Same "the console emits bare offsets, so these exist only
        // so a body can spell the member BY NAME" case as GetWheelAngularVelocity above.
        // NOTE the console's own signedness: the corona loop compares the count UNSIGNED
        // (`cmplwi`/`cmplw` @0x822D1830/0x822D1BAC), which is what the u32 return spells.
        u32     GetNumLightLocators() const { return static_cast<u32>(miNumLightLocators); }
        Vector3 GetLightLocatorPos(u32 luIndex) const { return maLightLocatorPos[luIndex]; }
        BrnPhysics::Deformation::ETagPointType GetLightLocatorType(u32 luIndex) const
        {
            return maLightLocatorType[luIndex];
        }
        // The locator-output copy (leg L5 of ReadUpdatedActiveRaceCarDataFromPhysics
        // @0x822E87B8), header-inline (DWARF h:263, PS3 h:2645..2647, ARTIST 0x822E9044..0x822E90A8). The count is
        // read back from the member every pass; only the locator frame's translation row is kept.
        void SetLightLocators(const BrnPhysics::Deformation::VehicleLocatorData* lpLocatorData)
        {
            miNumLightLocators = lpLocatorData->miNumLightLocators;

            for (s32 liLocator = 0; liLocator < miNumLightLocators; ++liLocator)
            {
                maLightLocatorPos[liLocator]  = lpLocatorData->maLightLocators[liLocator].Pos();
                maLightLocatorType[liLocator] = lpLocatorData->maLightLocatorTypes[liLocator];
            }
        }

        // --- part visibility (96 body parts) --------------------------------
        // X360 0x822B8B60: the inlined BitArray<96>::IsBitSet (field = part/64).
        bool IsPartVisible(u8 lu8Part) const;
        void ChangePartVisibility(u8 lu8Part, bool lbVisible);
        // DWARF h:178. Header-inline: no ARTIST or PS3 out-of-line copy exists. ARTIST inlines the
        // body `mBodyPartVisibility.SetAll()` as two `std -1` stores
        // (ActiveRaceCar::ResetAfterCrash 0x822BF4A4/A8).
        void MakeAllPartsVisible() { mBodyPartVisibility.SetAll(); }

        // --- LOD / damage state ---------------------------------------------
        CgsGraphics::Model::State GetLOD() const { return mLOD; }
        void SetLOD(CgsGraphics::Model::State leLOD) { mLOD = leLOD; }
        bool IsDamaged() const     { return mbDamaged; }
        void SetDamaged(bool lbOn) { mbDamaged = lbOn; }
        bool GetCrashing() const   { return mbCrashing; }
        void SetCrashing(bool lbOn){ mbCrashing = lbOn; }
        bool IsEngineOff() const   { return mbIsEngineOff; }
        bool IsBraking() const     { return mbIsBraking; }
        void SetBraking(bool lbOn) { mbIsBraking = lbOn; }
        // ADDITIVE (physics wave 1): the two flags ActiveRaceCar::UpdatePhysicsState
        // @0x822D4418 stores directly (this+0x1BE6 == +5126 and this+0x1BE8 == +5128; the
        // console has no accessor symbol -- it emits bare `stb`s -- so these exist only so
        // the body writes them BY NAME instead of by offset).
        void SetEngineOff(bool lbOn) { mbIsEngineOff = lbOn; }
        bool IsReversing() const     { return mbIsReversing; }
        void SetReversing(bool lbOn) { mbIsReversing = lbOn; }
        // ADDITIVE (coronas step 1): the two INDICATOR bits. SubmitCoronasForRaceCar
        // @0x822D1600 reads them as bare bytes (`lbz r20, 0x1409(r27)` == +5129 == LEFT,
        // `lbz r21, 0x140A(r27)` == +5130 == RIGHT) to gate the four indicator tag types --
        // 7/9 on LEFT, 8/10 on RIGHT, which is what pins which byte is which side.
        // Their one console writer is ActiveRaceCar::UpdateIndicators @0x822A5340 (`stb` to
        // ActiveRaceCar+0x1BE9 / +0x1BEA == +0x7E0 + 0x1409 / 0x140A), through the DWARF setters
        // SetIndicatingLeft/Right (BrnActiveRaceCar.h:200/:206; landed 2026-09-23, G60-D2).
        void SetIndicatingLeft(bool lbOn)  { mbIsIndicatingLeft = lbOn; }
        bool IsIndicatingLeft() const  { return mbIsIndicatingLeft; }
        void SetIndicatingRight(bool lbOn) { mbIsIndicatingRight = lbOn; }
        bool IsIndicatingRight() const { return mbIsIndicatingRight; }
        // ADDITIVE (coronas step 1): the blues-and-twos STROBE PHASE.
        // RequestBluesAndTwosStateSwitch below advances and wraps it in [0,1);
        // SubmitCoronasForRaceCar reads it back (`lfs f13, 0x140C(r27)`) immediately after
        // that call to shape the two police-strobe triangle waves.
        f32  GetLightOpacityFlipFlop() const { return mfLightOpacityFlipFlop; }
        bool IsRaceCarHidden() const { return mbIsHidden; }
        void SetRaceCarHidden(bool lbOn) { mbIsHidden = lbOn; }
        u8   GetRenderDamageFlag() const { return mu8RenderDamageFlags; }
        void ResetRenderDamageFlag() { mu8RenderDamageFlags = 0; }                  // DWARF h:212
        void SetRenderDamageFlag(u8 lu8Flags) { mu8RenderDamageFlags = lu8Flags; }
        f32  GetDeformationSquared() const { return mfDeformationSquared; }
        void SetDeformationSquared(f32 lfValue) { mfDeformationSquared = lfValue; }

        const Vector4& GetPaintColour() const       { return mPaintColour; }
        const Vector4& GetPearlescentColour() const { return mPearlescentColour; }
        void SetPaintColour(Vector4 lColour)       { mPaintColour = lColour; }         // DWARF: by value
        void SetPearlescentColour(Vector4 lColour) { mPearlescentColour = lColour; }

        const DetachedPartRenderQueue& GetDetachedPartQueue() const { return maDetachedParts; }
        DetachedPartRenderQueue&       GetDetachedPartQueue()       { return maDetachedParts; }

        // --- cracked-glass shader params (8 panes) --------------------------
        // X360 0x822A1E30 / 0x822A1D30.
        // DWARF h:281..293 spell the index `int` (the asserts compare it signed: cmpwi 0 / cmpwi 8).
        f32             GetCrackedGlassFractureAmountN(s32 n) const;
        void            SetCrackedGlassFractureAmountN(s32 n, f32 lfValue);
        // X360 0x822A1EA0 / 0x822A1DB0.
        f32             GetCrackedGlassEqualisationFactorN(s32 n) const;
        void            SetCrackedGlassEqualisationFactorN(s32 n, f32 lfValue);
        // X360 0x822B8410 / 0x822B83A0. Storage is a packed 2-float pair (8-byte
        // stride, asm-proven); the getter returns the FPU pair by value.
        rw::math::fpu::Vector2Template<float> GetCrackedGlassScaleFactorsN(s32 n) const;
        // Header-inline (assert line 372, PS3 h:432 / h:433): ReadUpdatedActiveRaceCarDataFromPhysics expands it once
        // (0x822E8BF0..0x822E8C2C) and calls the copy 0x822B83A0 once.
        void SetCrackedGlassScaleFactorsN(s32 n, const rw::math::fpu::Vector2Template<float>& lrScale);
        // PS3 h:460 / h:462, inlined at 0x822F4C28..0x822F4C3C and 0x823054D0..0x823054E8.
        void ResetCrackedGlassFractureAmounts()
        {
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                mafCrackedGlassFractureAmount[liIndex] = 0.0f;
            }
        }

        // --- blues-and-twos (police strobe) state machine -------------------
        // 0x822A1C90, header-inline (DWARF h:339; PS3 expands h:342..h:386 into SubmitCoronasForRaceCar). Both timers advance; the
        // switch is armed again KF_BLUESTWOS_FLASH_TIMEOUT after the last one, and a request with the switch armed disarms it,
        // flips the lights and restarts both timers.
        bool RequestBluesAndTwosStateSwitch(f32 lfDeltaTime, bool lbForce)
        {
            mfLightSwitchTimeOut += lfDeltaTime;
            if (mfLightSwitchTimeOut > KF_BLUESTWOS_FLASH_TIMEOUT)
            {
                mfLightSwitchTimeOut = 0.0f;
                mbBluesAndTwosCanSwitchState = true;
            }

            mfLightOpacityFlipFlop += lfDeltaTime;
            if (mfLightOpacityFlipFlop > KF_BLUESTWOS_FLASH_DURATION)
            {
                mfLightOpacityFlipFlop -= KF_BLUESTWOS_FLASH_DURATION;
            }

            if (lbForce && mbBluesAndTwosCanSwitchState)
            {
                mbBluesAndTwosActive = !mbBluesAndTwosActive;
                mbBluesAndTwosCanSwitchState = false;
                mfLightSwitchTimeOut = 0.0f;
                mfLightOpacityFlipFlop = 0.0f;
                return mbBluesAndTwosActive;
            }
            return mbBluesAndTwosActive;
        }

        // --- lifecycle ------------------------------------------------------
        // X360 0x822E6818: reset to the just-spawned visual state.
        void            Reset();

        // Member-wise copy of every field; the detached-part queue keeps its own buffer and
        // takes a copy of the source's live events (see the .cpp).
        RenderParams&   operator=(const RenderParams& lrOther);

        // X360 0x822A21B0: DEBUG override -- broadcast lfScratchAmount into the W lane
        // of all 128 verlet offsets (whole-register round-trip per element, see the .cpp).
        void            DEBUG_OverrideScratchAmount(f32 lfScratchAmount);

    private:
        // The cracked-glass scale pairs are 8-byte FPU pairs (asm: `8*(n+651)`), not the 16-byte
        // rw::math::vpu::Vector2: DWARF types them SmoothStep::Vector2, the same
        // rw::math::fpu::Vector2Template<float> the accessors take and return.

        // ---- the DWARF layout, in order (X360 byte offsets in the comments) --
        Matrix44Affine mBodyTransform;                   // +0x000 (0)
        Vector3Plus    maVerletOffsets[KU_MAX_RACE_CAR_VERLET_POINTS]; // +0x040 (64)
        Matrix44Affine mWheelTransforms[6];              // +0x840 (2112)
        Matrix44Affine mWheelScaleTransforms[6];         // +0x9C0 (2496)
        Vector3        maAxlePositions[4];               // +0xB40 (2880)
        Vector4        mPaintColour;                     // +0xB80 (2944)  Reset() = (1,1,1,1)
        Vector4        mPearlescentColour;               // +0xB90 (2960)  Reset() = (1,1,1,1)
        Vector3        maLightLocatorPos[24];            // +0xBA0 (2976)
        BrnPhysics::Deformation::ETagPointType
                       maLightLocatorType[24];           // +0xD20 (3360)  DWARF :33 spells the
                                                        //   member ETagPointType[24]; it is
                                                        //   s32-backed, so the pinned offsets
                                                        //   below are unchanged.
        bool           mabWheelExists[6];                // +0xD80 (3456)  Reset() zeroes
        s32            miNumLightLocators;               // +0xD88 (3464)
        f32            mafWheelAngularVelocities[4];     // +0xD8C (3468)
        f32            mfDeformationSquared;             // +0xD9C (3484)
        CgsContainers::BitArray<KU_MAX_BODY_PARTS_PER_RACE_CAR> mBodyPartVisibility; // +0xDA0 (3488) 2 x u64
        DetachedPartRenderQueue maDetachedParts;         // +0xDB0 (3504)  20 x 80B, ends +0x1400
        CgsGraphics::Model::State mLOD;                  // +0x1400 (5120)
        bool           mbDamaged;                        // +0x1404 (5124)
        bool           mbCrashing;                       // +0x1405 (5125)
        bool           mbIsEngineOff;                    // +0x1406 (5126)
        bool           mbIsBraking;                      // +0x1407 (5127)
        bool           mbIsReversing;                    // +0x1408 (5128)
        bool           mbIsIndicatingLeft;               // +0x1409 (5129)
        bool           mbIsIndicatingRight;              // +0x140A (5130)
        bool           mbIsHidden;                       // +0x140B (5131)  gates ALL of RenderRaceCar
        f32            mfLightOpacityFlipFlop;           // +0x140C (5132)
        f32            mfLightSwitchTimeOut;             // +0x1410 (5136)
        bool           mbBluesAndTwosCanSwitchState;     // +0x1414 (5140)
        bool           mbBluesAndTwosActive;             // +0x1415 (5141)
        u8             mu8RenderDamageFlags;             // +0x1416 (5142)  AddToBin excludeMeshBits
        u8             mu8Pad1417_;                      // +0x1417 (5143)  align to f32
        f32            mafCrackedGlassFractureAmount[8]; // +0x1418 (5144)
        f32            mafCrackedGlassEqualisationFactor[8]; // +0x1438 (5176)
        rw::math::fpu::Vector2Template<float> mavCrackedGlassScaleFactors[8];   // +0x1458 (5208) .. +0x1498 (5272); DWARF h:508 SmoothStep::Vector2[8]
    };                                                   // sizeof == 5280 (16-aligned)

public:
    // muState. Only two ordinals are X360-attested by name-free evidence: Attach sets 1
    // and IsActive() tests == 3, with the assert "muState < E_STATE_COUNT" fixing the
    // count at 4. The two middle ordinals are the resource-wait phases between Attach and
    // fully-live; they are named by role, not by an attested enumerator.
    enum EState : u8
    {
        E_STATE_INACTIVE        = 0,
        E_STATE_ATTACHED        = 1,   // Attach() stores this
        E_STATE_WAITING         = 2,
        E_STATE_ACTIVE          = 3,   // IsActive() tests this
        E_STATE_COUNT           = 4,
    };

    // DWARF BrnActiveRaceCar.h:79. (The previous revision named these by ordinal because
    // it had not read the DWARF enum; ordinals 0 and 1 are exactly the two the X360
    // IsInAnyRaceStartState reports true for, which is what attests them.)
    enum ERaceStartState : s32
    {
        E_RACE_START_STATE_ON_START_LINE = 0,
        E_RACE_START_STATE_ROLLING_START = 1,
        E_RACE_START_STATE_RACING        = 2,
    };

    // DWARF BrnActiveRaceCar.h:1063 types meOnlineState with this enum
    // (BrnActiveRaceCar.h:304 in the DWARF dump). Attach @0x822BEEE0 stores 1.
    enum EOnlineState : s32
    {
        E_ONLINE_STATE_CONNECTING   = 0,
        E_ONLINE_STATE_NORMAL       = 1,
        E_ONLINE_STATE_LOST_CONTACT = 2,
        E_ONLINE_STATE_DISCONNECTED = 3,
        E_ONLINE_STATE_COUNT        = 4,
    };

    // DWARF BrnActiveRaceCar.h:1020.
    static const f32 KF_PREV_TRANSFORM_MIN_DISTANCE;

    // DecFIGS BrnActiveRaceCar.h:612. ARTIST inlines the setter at 0x822A48D8.
    void SetRaceStartState(ERaceStartState leRaceStartState);

    // ========================================================================
    // Lifecycle (pose wave 2026-07-31). All three are console functions.
    // ========================================================================

    // X360 0x822EA9C0: `meActiveRaceCarIndex = leIndex` FIRST (asm stores 0x748 before the
    // two range asserts fire), then the same scalar/flag reset Prepare does.
    void Construct(EActiveRaceCarIndex leActiveRaceCarIndex);

    // X360 0x822EAC28: back to the detached, un-posed state -- identity centre-of-mass
    // transform, no RaceCar, muState = E_STATE_INACTIVE, RenderParams::Reset(). Returns
    // true (`li r3, 1`); the module's Prepare stage 3 sweeps all eight slots with it.
    bool Prepare();

    // X360 0x822BEEE0: bind a global RaceCar to this slot. Seeds mPhysicsState.mTransform
    // from the RaceCar's world transform, makes every body part visible and arms
    // mbRenderThisFrame. lbCarSelectDontStreamAudio is the module's
    // mbCarSelectDontStreamAudio, forwarded by AttachActiveRaceCar (asm r5).
    void Attach(RaceCar* lpRaceCar, bool lbCarSelectDontStreamAudio);

    // ========================================================================
    // THE DETACH CHAIN (ghost-car wave 2026-08-17) -- the exact inverse of Attach.
    // Reached only from RaceCarEntityModule::DetachActiveRaceCar @0x822FEDF8, which is
    // reached only from RemoveRaceCar @0x82304440 / UpdateInAndOutOfRangeCars @0x822FF8F8.
    // Every signature below is the DecFIGS DWARF's own, and matches the ARTIST asm's
    // register use:
    //     BrnActiveRaceCar.h:670   void Detach(VehicleInputInterface*, SceneInputInterface*)
    //     BrnActiveRaceCar.h:1013  void RemoveHandlingModel(VehicleInputInterface*)
    //     BrnActiveRaceCar.h:1031  void RemoveFromScene(SceneInputInterface*, VehicleInputInterface*)
    //     BrnActiveRaceCar.h:1044  void RemoveFromCollision(SceneInputInterface*, VehicleInputInterface*)
    // ⚠️ NOTE THE SWAPPED PAIR: Detach takes (vehicle, scene); the two it calls take
    // (scene, vehicle). That is the console's own order (asm 0x822EB604..0x822EB61C), not a
    // transcription slip.
    // ========================================================================

    // X360 0x822EB578. Unbind this slot from its global RaceCar: tear down the physics body
    // and the scene registration if the slot is ACTIVE, clear the pairing, and return
    // muState to E_STATE_INACTIVE (which is what stops GenerateDispatchLists drawing it).
    void Detach( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                 CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface );

    // X360 0x822D4070. The inverse of AddHandlingModel: post the vehicle manager's
    // RemoveRaceCarEvent for this car's mHandlingBodyVolumeId.
    void RemoveHandlingModel( BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );

    // X360 0x822D4100. Drop the car's volume instance, its volume, (conditionally) its
    // collision registration and its scene entity; clears mbAddedToScene.
    void RemoveFromScene( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                          BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );

    // X360 0x822BF668. Take the body out of the scene collision set and arm the
    // "collision state changed" flag; a NETWORK car also posts {id, removed} onto its own
    // mAddRemoveNetworkCarForCollisionQueue.
    void RemoveFromCollision( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                              BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );

    // ========================================================================
    // THE ADD CHAIN (wave Q5 2026-08-18) -- the exact inverse of the Detach chain above,
    // and the reason a race car can be hit by anything in the scene at all.
    //
    // Reached as: RaceCarEntityModule::ProcessCreateVehicleEvents @0x822FF620
    //               -> OnHandlingModelAdded -> AddToScene -> AddToCollision
    // and, every frame after that, as: RaceCarEntityModule::PostPhysicsUpdate @0x82307538
    //               -> SendRaceCarSceneUpdates @0x822F6B08 -> SendSceneUpdatesPostPhysics
    //               -> UpdateCullingGroup (+ the late AddToCollision arm).
    //
    // Every signature is the DecFIGS DWARF's own (references/DecFIGS/dwarfdump/GameSource/
    // World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h), and matches the ARTIST
    // asm's register use:
    //     :667  void OnHandlingModelAdded(SceneInputInterface*, VehicleInputInterface*, float32_t)
    //     :718  void SendSceneUpdatesPostPhysics(SceneInputInterface*, VehicleInputInterface*, float32_t)
    //     :1022 void UpdateCullingGroup(SceneInputInterface*)
    //     :1028 void AddToScene(SceneInputInterface*, VehicleInputInterface*, float32_t)
    //     :1035 void AddToCollision(SceneInputInterface*, VehicleInputInterface*)
    //     :1052 InEventAddForCollision::CullingGroup DetermineCullingGroup()
    // (`SceneInputInterface` is the OutputBuffer_PreScene typedef for
    //  CgsSceneManager::SceneManagerIO::InSceneUpdateInterface -- BrnRaceCarEntityModuleIO.h:379,
    //  the same spelling the Detach chain above already uses.)
    //
    // ⚠️ THE `float32_t` ON THREE OF THEM IS NOT READ BY ANY OF THE THREE BODIES. It arrives
    // in f1 (PPC floats take their own register file, so it costs no GPR slot) and is passed
    // straight down the chain; AddToScene's own f31 spill is the callee-save of a scratch
    // register, not this argument. Kept because the DWARF declares it and because
    // SendRaceCarSceneUpdates @0x822F6B08 loads it from module+0x18398 (`lfsx f31,r28,r30`)
    // and hands it over. Do NOT drop it to "clean up" the signature.
    // ========================================================================

    // X360 0x822F7EF8 (41 insns). Two tripwires and a tail-call into AddToScene. This is the
    // console's ONLY caller of AddToScene.
    void OnHandlingModelAdded( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                               BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                               f32 lfTimeStep );

    // X360 0x822EB768 (332 insns). Give the car a scene ENTITY (bounding sphere), a dynamic
    // collision VOLUME (a box built from the deformation spec's mHandlingBodyDimensions), a
    // VOLUME INSTANCE at the car's world transform, and then a collision registration; sets
    // mbAddedToScene. PARTIAL -- see the .cpp banner for the two flagged legs.
    void AddToScene( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                     BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                     f32 lfTimeStep );

    // X360 0x822D41F0 (138 insns). Put the car's volume instance into the scene collision set
    // under its current culling group and arm the "collision state changed" flag; a NETWORK
    // car also posts {id, added} onto its own mAddRemoveNetworkCarForCollisionQueue.
    void AddToCollision( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                         BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface );

    // X360 0x822BFA30 (DWARF BrnActiveRaceCar.cpp:1757..). A NETWORK car's owner entered or left
    // the online junkyard: latch mbIsInCarSelectOnline (+0x79A) and, on a change, arm
    // mbCarSelectOnlineStateChanged (+0x79B) for Update_PreScene's NORMAL arm to add or remove the
    // car for collision. An unattached slot just clears the latch. Its one caller is
    // RaceCarEntityModule::PreSceneUpdate's per-slot pass (0x8230E170). Crash parity G60-D6.
    void UpdateCarSelectStateOnline( bool lbInCarSelect );

    // X360 0x822EB6B0 (46 insns). The per-frame post-physics scene leg: refresh the culling
    // group, then re-add for collision if this car was un-crashed this frame.
    void SendSceneUpdatesPostPhysics( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                                      BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                                      f32 lfTimeStep );

    // X360 0x822BF5B8 (44 insns). Recompute the culling group; on a change, latch it, arm
    // mbChangeCullingGroup, and (only if already added for collision) publish it to the scene.
    void UpdateCullingGroup( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface );

    // X360 0x822BF4D8 (56 insns). The culling group this car belongs in: 6 for the player,
    // 5 for an AI-driven car, 1 otherwise.
    //
    // RETURN TYPE: the DWARF prints this declaration twice with two spellings of the SAME
    // u32 typedef -- `InEventAddForCollision::CullingGroup` (:1052, :4178) and
    // `SetRaceCarCullingGroupEvent::CullingGroup` (:2093). The second is used here because
    // BrnVehicleEvents.h is already in this header's include closure (it is where
    // InEventAddForCollision's own typedef points), so naming it costs no new include.
    BrnPhysics::Vehicle::SetRaceCarCullingGroupEvent::CullingGroup DetermineCullingGroup();

    // X360 0x822EAE08 (215 insns). DWARF BrnActiveRaceCar.h:542 `void Update_PreScene(
    // OutputBuffer_PreScene::SceneInputInterface*, OutputBuffer_PreScene::VehicleInputInterface*,
    // OutputBuffer_PreScene::RaceCarAIInterface*)`. Its only caller is
    // RaceCarEntityModule::UpdateRaceCars_PreScene @0x822F5578, once per slot per PreScene. The
    // meOnlineState machine (connect / lost contact / disconnect / car-select collision toggles),
    // then the shared tail every arm reaches: publish a pending collision / culling-group change
    // to the physics module and CLEAR mbCrashedIntoWater (0x822EB15C). The third argument is
    // passed by the caller and never read (the asm touches only r4/r5).
    void Update_PreScene( CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                          BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInterface,
                          BrnAI::AIModuleIO::RaceCarAIInterface* lpRaceCarAIInterface );

    // The attested declaration slot: the original class declares this between
    // DetermineCullingGroup / SetCullingGroup / UpdateLostContact / UpdateTimeSinceCreation
    // above and ResetInAirRotations / UpdateInAirRotations below. Of those neighbours only
    // UpdateInAirRotations has landed (declared right after this one, in its own slot);
    // the rest are still absent. Signature `void (f32)`, parameter named lfTimeStepMultiplier.
    //
    // ⭐ THE WHEEL-BLUR PRODUCER. Publishes, for each of the four road wheels,
    // |mPhysicsState.maWheels[i].mfRadiansPerSecond| * lfTimeStepMultiplier into
    // mRenderParams.mafWheelAngularVelocities[i]. That array is the ONLY input to the
    // renderer's per-wheel technique choice (RenderRaceCar compares it against the 30 rad/s
    // wheel-blur threshold), so with this function absent every race-car wheel read 0 rad/s
    // and could never pick the blurred variant.
    void CalculateWheelAngularVelocities(f32 lfTimeStepMultiplier);

    // The in-air rotation accumulator: the car-space angle the body has swept since it left
    // the ground, and the "is it still spinning?" latch that gates it. Update calls it every
    // frame, immediately after CalculateWheelAngularVelocities, with the SAME argument (the
    // module's time-step multiplier, not its raw time step).
    //
    // Airborne (mPhysicsState.mfTimeInAir > 0) arms mbCurrentlyRotating and resets the
    // stability timer. Back on the ground the timer only advances while every wheel the car
    // still has is both attached and gripping; one wheel off the road zeroes it again. A full
    // second of that unbroken and the latch drops and mCurrentInAirRotations is cleared.
    // While the latch is up, the world angular velocity is rotated into car space and
    // integrated into mCurrentInAirRotations.
    //
    // Parameter name from the declaration reference (BrnActiveRaceCar.h), which spells it
    // lfTimeStep even though Update hands it the multiplier.
    void UpdateInAirRotations(f32 lfTimeStep);
    void ResetInAirRotations();                       // DWARF .cpp:2192

    // X360 0x822A5340 (DWARF BrnActiveRaceCar.cpp:67, local lbIndicatorActive). The indicator
    // blink: while either latch (+0x1C8C / +0x1C8D) is up, mfIndicatorTime accumulates lfTimeStep
    // and wraps to 0 past 0.5 s; the lamp is lit for the first 0.25 s of each period and the two
    // render bits mRenderParams.mbIsIndicatingLeft/Right follow their latch AND that phase.
    // Update calls it every frame (0x822F7E7C) with its lfTimeStep. (Crash parity G60-D2/G61-D5.)
    void UpdateIndicators(f32 lfTimeStep);

    // X360 0x822B8828: the render body transform,
    // `Mult(mCentreOfMassTransform, mPhysicsState.mTransform)`. The console's only caller
    // is UpdatePhysicsState @0x822D4418, which stores the result into
    // mRenderParams.mBodyTransform.
    void CalcBodyTransform(Matrix44Affine* lpOutTransform) const;

    // DWARF h:850, header-inline, by value: UpdateOutputInterfaces builds the copy on its stack (0x822F6218..0x822F6254).
    CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> GetDeformationModelResourcePtr() const
    {
        return mDeformationModelResourcePtr;
    }

    RenderParams* GetRenderParams()             { return &mRenderParams; }
    const RenderParams* GetRenderParams() const { return &mRenderParams; }
    // DWARF BrnActiveRaceCar.h:906, ARTIST 0x82304C90 writes the damaged flag.
    void RenderDamaged() { mRenderParams.SetDamaged(true); }

    // DWARF BrnActiveRaceCar.h:871 / :874 -- the car's authored default colour pair that
    // OnResourcesLoaded reads off its burnoutcargraphicsasset (+0x1C80 / +0x1C84). Inlined at
    // RaceCarEntityModule::SetupCarColour @0x822F5170 (`lwz 0x1C80(r26)` / `lwz 0x1C84(r26)`),
    // their only reader (crash parity CHAIN-RECOLOUR, 2026-09-24).
    s32 GetDefaultColourIndex()  { return miDefaultColourIndex; }
    s32 GetDefaultPaletteIndex() { return miDefaultColourPalette; }

    // X360: RaceCarState* GetPhysicsState() -- &mPhysicsState, behind an IsAttached() assert
    // at h:1096 (the out-of-line copy 0x822B84E0 and every inlined one). DWARF h:745 declares
    // only the const overload; the mutable one serves this tree's writers.
    BrnPhysics::Vehicle::RaceCarState* GetPhysicsState();
    const BrnPhysics::Vehicle::RaceCarState* GetPhysicsState() const;

    // ========================================================================
    // ADDITIVE named readers for the per-frame OUTPUT publish (2026-08-01).
    //
    // RaceCarEntityModule::UpdateOutputInterfaces @0x822F5CF8 reads every one of these
    // members DIRECTLY off the slot (`lbz r11, 0x788(r31)` and friends -- the console
    // inlines the loads at the call site, so there is no console accessor to name after).
    // Exposed here so the publish reads them BY NAME instead of re-deriving offsets, in
    // the same spirit as ShouldRenderThisFrame() above. The offsets in the comments are
    // the ARTIST loads that prove each one; they are provenance, never casts.
    // ========================================================================
    RaceCarEntityModuleIO::EActiveRaceCarEngineState GetEngineState() const { return meEngineState; }   // +0x768
    EOnlineState GetOnlineState() const              { return meOnlineState; }                 // +0x744
    bool IsInShowtime() const                        { return mbIsInShowtime; }                // +0x788
    // ⭐ ADDITIVE 2026-08-29, same rule as the rest of this block: RaceCarEntityModule::
    // HandleGameActions @0x8230BE08 STORES this member directly off the slot with
    // `stb r11, 0x788(r3)` @0x8230D724 (r3 == GetActiveRaceCar(action->meActiveRaceCarIndex),
    // r11 == the action's +0x0C byte), with no console accessor symbol to name it after -- the
    // compiler inlined the setter exactly as it inlined the IsInShowtime loads above. Exposed so
    // that arm writes it BY NAME. ⛔ THIS IS THE ONLY PATH THAT EVER SETS IT TRUE: a scan of the
    // assembly of every exported ARTIST function finds two other stores to +0x788, both in this
    // class (Prepare @0x822EAC28 and ResetAfterCrash @0x822BF3A0), and both write ZERO.
    void SetInShowtime(bool lbInShowtime)            { mbIsInShowtime = lbInShowtime; }        // +0x788
    // X360 0x822A52B0. The indicator latch RaceCarEntityModule drives: the two flag bytes at
    // +0x1C8C (mbRightIndicatorActive) / +0x1C8D (mbLeftIndicatorActive) and the timer at
    // +0x1C88. Body in BrnActiveRaceCar.cpp. DWARF BrnActiveRaceCar.cpp:47 names the parameters
    // (lbLeftIndicatorOn, lbRightIndicatorOn): arg 1 RAISES +0x1C8D (left) and CLEARS +0x1C8C,
    // arg 2 is the mirror (0x822A52D4..0x822A52E0 / 0x822A530C..0x822A5318; corrected
    // 2026-09-23, crash parity G60-D1 -- the old names and arm 1 followed a Hex-Rays mis-render).
    void SetIndicatorState(bool lbLeftIndicatorOn, bool lbRightIndicatorOn);
    // DWARF BrnActiveRaceCar.h:994 `void EnableEngineSwitchOff(bool)`; the console inlines it as a
    // bare `stb` to +0x770 (HandleGameActions cases 122/123 @0x8230D8D4 / 0x8230D8E8).
    void EnableEngineSwitchOff(bool lbEnable)        { mbEnableEngineSwitchOff = lbEnable; }   // +0x770
    bool IsNotSendingNetworkUpdates() const          { return mbNotSendingNetworkUpdates; }    // +0x798
    bool IsDisconnectedFromNetwork() const           { return mbIsDisconnectedFromNetwork; }   // +0x799
    // DWARF BrnActiveRaceCar.h:691 `void SetDisconnectedFromNetwork()`, no out-of-line symbol:
    // HandleGameActions case 11 inlines it as `stb r23(1), 0x21F9` on maActiveRaceCars[idx]
    // (0x8230CD3C; 0x21F9 - 0x1A60 == +0x799).
    void SetDisconnectedFromNetwork()                { mbIsDisconnectedFromNetwork = true; }

    // DWARF :790 / :793 / :922, header-inline: RaceCarEntityModule::PreSceneUpdate (ARTIST 0x8230DBEC..0x8230DC7C).
    bool AIToBeActivated() const                     { return mbAIToBeActivated && IsAttached(); }
    void ClearAIToBeActivated()                      { mbAIToBeActivated = false; }
    void SetReceivedNetworkDriverControls()          { mbReceivedNetworkDriverControls = true; }
    // PS3 h:2663 / :2664, header-inline (0x823010C0..0x823010C4).
    void SetAsOnlineConnecting()
    {
        meOnlineState                   = E_ONLINE_STATE_CONNECTING;
        mbReceivedNetworkDriverControls = false;
    }
    // The declared SetNotSendingNetworkUpdates(bool); UpdateDisconnectedPlayers inlines it as a
    // bare byte store (1 / 0 into +0x798).
    void SetNotSendingNetworkUpdates(bool lbNotSending) { mbNotSendingNetworkUpdates = lbNotSending; } // +0x798

    // The declared `void SendAddedRemovedNetworkCarForCollisionEvents(VehicleInputInterface*)`. Drains
    // mAddRemoveNetworkCarForCollisionQueue into the vehicle input interface's
    // network-cars-added/removed queue and empties it. Called from Update.
    void SendAddedRemovedNetworkCarForCollisionEvents(BrnPhysics::Vehicle::VehicleInputInterface* lpVehicleInput);
    Vector3 GetCurrentInAirRotations() const         { return mCurrentInAirRotations; }        // +0x750
    // PS3 h:1352; ARTIST's assert line is 1118 (WriteUpdatedAIData 0x822D21DC).
    u16 GetCurrentAISection() const;   // +0x73E
    bool HasCrashedIntoWater() const                 { return mbCrashedIntoWater; }            // +0x783
    // PS3 h:2700 / h:2749 / h:2775, inlined in CheckForResetOnTrackConditions (0x822CED20..0x822CED64).
    void SetWrecked()                                { mbIsWrecked = true; }                   // +0x782
    void SetCrashedIntoWater()                       { mbCrashedIntoWater = true; }            // +0x783
    f32  GetTimeInWater()                            { return mfTimeInWater; }                 // +0x784
    void SetTimeInWater(f32 lfTimeInWater)           { mfTimeInWater = lfTimeInWater; }        // +0x784
    bool CanDriveAwayFromCrash() const               { return mbCanDriveAwayFromCrash; }       // +0x779
    void SetCanDriveAwayFromCrash(bool lbCanDriveAway) { mbCanDriveAwayFromCrash = lbCanDriveAway; }   // DWARF h:919
    bool IsInvulnerable() const                      { return mfInvulnerablityTime > 0.0f; }   // DWARF h:778
    void UpdateTimeSinceCreation(f32 lfTimeStep);                                              // DWARF .cpp:229

    // ADDITIVE 2026-08-11 (player-input wave), same rule as the block above: three members
    // RaceCarEntityModule::ProcessPlayerVehicleInput @0x822FFE30 reads/writes DIRECTLY off the
    // slot, with no console accessor symbol to name them after --
    //   `lbz r11, 0x789(r27)` / `stb r26, 0x789(r27)`   -> mbTakenDown  (read AND cleared)
    //   `lbz r11, 0x788(r27)`                            -> mbIsInShowtime (IsInShowtime above)
    //   `lfs f0,  0x724(r27)`                            -> mfInvulnerablityTime
    // Exposed so the producer reads them BY NAME instead of re-deriving offsets.
    // ADDITIVE 2026-08-26 (resetpump wave), same rule as the block above: four members
    // RaceCarEntityModule::WriteUpdatedAIData @0x822D1FC8 reads DIRECTLY off the slot, each
    // behind its own inlined IsAttached() assert, with no console accessor symbol --
    //   `lbz r27, 0x773(r30)`  -> mbIsTouchingPlayer          (BrnActiveRaceCar.h:1355)
    //   `lbz r26, 0x772(r30)`  -> mbIsTouchingAnotherRaceCar
    //   `lwz r11, 0x77C(r30)` + cntlzw/extrwi 1,26 == (x == 0) -> meRaceStartState ==
    //                             E_RACE_START_STATE_ON_START_LINE  (BrnActiveRaceCar.h:1118)
    // (ProcessResetOnTrackResultQueue's own `lvx128 v127, r31, r26` with r26 == 0x7A0 reads
    //  mPlaceOnTrackPosition, which ALREADY has a named reader at :194.)
    bool IsTouchingPlayer() const                    { return mbIsTouchingPlayer; }            // +0x773
    // DecFIGS BrnActiveRaceCar.h:787. ARTIST inlines the time test at 0x822BD5FC and 0x822BFE60.
    bool IsInAir() const                             { return mPhysicsState.mfTimeInAir > 0.0f; }
    bool IsTouchingAnotherRaceCar() const            { return mbIsTouchingAnotherRaceCar; }    // +0x772
    // DWARF BrnActiveRaceCar.h:826, the third of the same accessor family. Read by
    // CrashPlayManager::UpdateTrafficStomp @0x822F90F0 (`lbz r11, 0x774(r29)`) to pick the
    // grounded vs airborne traffic-stomp air-ram power.
    bool IsTouchingWorld() const                     { return mbIsTouchingWorld; }             // +0x774
    // ADDITIVE 2026-08-29 (showtime end wave). The WRITE half, for the same reason the reader
    // above exists: RaceCarEntityModule::UpdateCrashingPlayerContacts @0x822E879C stores 1 into
    // this byte directly off the slot (`stb r22, 0x774(r24)`, r22 == 1) whenever a post-physics
    // race-car contact's B-side owner is 0 (the world). No console accessor symbol -- the module
    // pokes the member -- so this exists so the producer names it instead of re-deriving +0x774.
    // ⚠️ Write-ONLY-true here on purpose: the contact pass never clears it. The clear belongs to
    // ActiveRaceCar::Update @0x822F7A0C (`mbCrashing ? false : (mfTimeInAir <= 0.0f)`), which is
    // drop #2 in that function's banner and is still not reproduced.
    void SetTouchingWorld(bool lbTouchingWorld)      { mbIsTouchingWorld = lbTouchingWorld; }  // +0x774
    // ADDITIVE 2026-09-14 (boost-wave2), the WRITE half of the two readers above, for the same
    // reason SetTouchingWorld exists: RaceCarEntityModule::UpdateRaceCarContacts @0x822F5CAC /
    // @0x822F5CD4 stores 1 into these bytes directly off the slot (`stb r27, 0x772(r3)` and
    // `stb r27, 0x773(r3)`, r27 == 1) for the A-side car of every race-car-owner contact. No
    // console accessor symbol -- the module pokes the members -- so these exist so the producer
    // names them instead of re-deriving +0x772 / +0x773.
    // ⚠️ Write-ONLY-true here on purpose, exactly like mbIsTouchingWorld: the contact pass never
    // clears them. The clear belongs to ActiveRaceCar::Update @0x822F7A0C.
    void SetTouchingAnotherRaceCar(bool lbTouching)  { mbIsTouchingAnotherRaceCar = lbTouching; } // +0x772
    void SetTouchingPlayer(bool lbTouching)          { mbIsTouchingPlayer = lbTouching; }         // +0x773
    bool IsOnStartLine() const
    { return meRaceStartState == E_RACE_START_STATE_ON_START_LINE; }                           // +0x77C

    bool IsTakenDown() const                         { return mbTakenDown; }                   // +0x789
    void SetTakenDown(bool lbTakenDown)              { mbTakenDown = lbTakenDown; }            // +0x789
    void SetWonLastEvent(bool lbWonLastEvent)        { mbWonLastEvent = lbWonLastEvent; }      // +0x78C, PS3 h:2878
    f32  GetInvulnerabilityTime() const              { return mfInvulnerablityTime; }          // +0x724
    // DWARF BrnActiveRaceCar.h:871 `void SetInvulnerabilityTime(float32_t)`. The X360 inlines it
    // at its one caller, RaceCarEntityModule::HandleGameActions case 111
    // (`lfs f0, 0(record) ; stfs f0, 0x724(car)` @0x8230D23C..0x8230D240).
    void SetInvulnerabilityTime(f32 lfInvulnerabilityTime)
    { mfInvulnerablityTime = lfInvulnerabilityTime; }                                          // +0x724

    // ADDITIVE 2026-08-18 (wave Q5, car-registration finisher). DWARF-attested, and the DWARF
    // spells it BY VALUE, not by const-reference:
    //     references/DecFIGS/dwarfdump/.../BrnActiveRaceCar.h  (source line :716)
    //         VolumeInstanceId GetHandlingBodyVolumeId() const;
    // X360 inlines it at every consumer -- RaceCarEntityModule::GenerateSceneUpdateEvents
    // @0x822D2500 reads the member with a bare `ld r30, 0xD0(r28)` (0x822D2578) and
    // ActiveRaceCar::AddToScene @0x822EB768 with `ld r11, 0xD0(r30)` -- so there is no
    // out-of-line symbol to name it after; the member's seat (+0x0D0) is the attestation.
    // Exposed so the module's per-frame publishes read the handle BY NAME instead of
    // re-deriving it from (owner, slot): the composition rule lives in Attach/AddToScene and
    // a duplicated copy of it would drift silently the first time those change.
    CgsSceneManager::VolumeInstanceId GetHandlingBodyVolumeId() const;

    // DWARF h:967; ARTIST reads the box in place in GenerateDispatchLists (0x822E7ECC).
    const CgsGeometric::AxisAlignedBox& GetDeformationBBox() const { return mDeformedBBox; }

    // ================================================================================
    // ⭐⭐⭐ THE RESET-ON-TRACK RING (aicar_reset wave 2026-08-26). THE THREE FUNCTIONS
    // THAT MAKE "WHERE DO I PUT A CRASHED CAR BACK" ANSWERABLE ON THIS BUILD.
    //
    // ⚠️⚠️ AND THEY RETIRE A FOUR-BANNER CLAIM THAT WAS HALF WRONG -- in the expensive
    // direction. Every crash brief in this tree carries some form of
    //     "GetResetCoords reads mPrevTransforms, which this tree Constructs, Clear()s and
    //      NEVER WRITES -- it would place the car at the origin. Do not take this shortcut."
    // The first clause is (was) true. THE SECOND IS NOT, and the asm says so outright:
    //     0x822BF318  lwz  r11, 0x5A0(r31)          <- mPrevTransforms.miLength
    //     0x822BF320  bgt  cr6, loc_822BF33C        <- length > 0 : read the ring
    //     0x822BF37C  li   r11, 0x300 ; li r10, 0x2F0
    //     0x822BF384  lvx128 v0, r31, r11           <- length == 0 : mPhysicsState.mTransform
    // An EMPTY ring falls back to the car's LIVE transform ({wAxis, zAxis} of
    // mPhysicsState.mTransform), not to the origin. The "origin" reading came from
    // BrnPlaceOnTrackManager's own arm, where the car is FRESHLY ATTACHED and its
    // mPhysicsState is itself unseeded -- true there, and it does not generalise.
    // ================================================================================

    // X360 0x822BF2D0. Where should this car be put back? Reads the OLDEST live entry of
    // mPrevTransforms (mpData[miReadPos], i.e. operator[](0)) and hands out its
    // {wAxis -> position, zAxis -> direction}; with an empty ring it hands out the same two
    // rows of mPhysicsState.mTransform instead. Asserts IsAttached() (BrnActiveRaceCar.cpp:1022).
    void GetResetCoords(Vector3* lpPosition, Vector3* lpDirection) const;

    // X360 0x822BF8D0. THE ONLY WRITER of mPrevTransforms in the whole image (it is the sole
    // caller of FixedRingBuffer<Matrix44Affine,4>::Push @0x822AD1A0). Per-frame, from
    // RaceCarEntityModule::UpdateActiveRaceCarTransforms: when the car is sitting flat on
    // drivable road, not crashing, not airborne and inside the AI section system, record its
    // transform -- but only once every 15 m so the four-deep ring spans real distance.
    void UpdateResetTransform();

    // X360 0x822A51F0. Store the AI section index the collision tagging just read out from
    // under the car (0x7FFF == "no section": remember the previous one and leave the system).
    // Asserts IsActive() (BrnActiveRaceCar.cpp:1911).
    void SetAISection(u32 luSection);   // DWARF h:688 `SetAISection(uint32_t)`

    // mbInsideAISectionSystem @+0x771 -- SetAISection's own latch, exposed for diagnostics.
    bool IsInsideAISectionSystem() const              { return mbInsideAISectionSystem; }     // +0x771
    // mPrevTransforms live depth, exposed for diagnostics (the ring itself stays private).
    s32  GetResetTransformCount() const               { return mPrevTransforms.GetLength(); } // +0x5A0

private:
    // X360 0x822D3DB0 (70 insns), DWARF BrnActiveRaceCar.h:1138 (private) / .cpp:614 (crash parity
    // CC-3 = G60-D3). The car's prop-collision box rebuilt from the DEFORMED bbox, placement-built
    // in lpVolumeBuffer (128 bytes -- ReplaceDynamicVolume block-copies that many). Its only caller
    // is RaceCarEntityModule::UpdatePropBoundingBoxes_PreScene (a friend), on a frame the body
    // deformed. See the .cpp banner.
    rw::collision::BoxVolume* GetPropCollisionBox(void* lpVolumeBuffer);

    // ========================================================================
    // Layout (completed by the pose wave 2026-07-31).
    //
    // ORDER + NAMES + TYPES: the DecFIGS DWARF's 78-member list, in declaration order
    // (its `// BrnActiveRaceCar.h:NNNN` comments run monotonically 1026..1128, so the
    // dump IS declaration order). Every member below whose console offset is recorded
    // was independently proven by an ARTIST store/load; the ones without a recorded
    // offset simply fill the gaps that the proven ones bracket. The proof set:
    //   Prepare @0x822EAC28  : 0x90 0x598/59C/5A0 0x6B0 0x6F0 0x728 0x72C 0x73C 0x73E
    //                          0x740 0x750 0x760 0x764 0x768 0x76C 0x770 0x775 0x776
    //                          0x777 0x77A 0x77C 0x781 0x782 0x783 0x784 0x788 0x789
    //                          0x78B 0x78C 0x7A0 0x7B0 0x7C0 0x7C4 0x7E0 0x1C80 0x1C84
    //   Attach  @0x822BEEE0  : 0xD0 0xE0 0x2D0 0x430 0x540 0x724 0x744 0x794 0x798..0x79D
    //                          0x1580/0x1588 0x1BE4
    //   Construct @0x822EA9C0: 0x748
    //   UpdatePhysicsState @0x822D4418 / CalcBodyTransform @0x822B8828 : 0x90, 0x2D0
    //   AttachActiveRaceCar @0x822F4DB0 : 0x777
    //   AddRaceCarToStartingGridOrFreeburnLobby @0x82300B38 : 0x7C8, 0x7CC
    //   OnResourcesLoaded @0x822EB168 : 0x1C90, 0x1CB0
    // 0x1CB0 + sizeof(ResourcePtr) == 0x1CD0 closes the class at the attested stride.
    //
    // ⚠️ ONE DWARF/X360 DIVERGENCE (version drift, NOT a transcription error). The PS3
    // DWARF declares mDeformationModelResourcePtr / mGraphicsModelResourcePtr as members
    // #3 and #4, right after mCentreOfMassTransform. On X360 they are the LAST two
    // members: OnResourcesLoaded creates them at this+0x1C90 / this+0x1CB0, and the DWARF
    // slot at +0x0D0 is occupied by the two VolumeInstanceIds instead (Attach's 8-byte
    // write at this+0xD0 followed by VolumeInstanceId::SetEntityIDEntityIndex). The X360
    // order is what this header follows, because it is what the asm proves.
    //
    // The native declarations below retain the ARTIST offsets. Resource wrappers
    // use their real fields, not anonymous spans or standalone handle mirrors.
    // ========================================================================

    // The declared AddRemoveNetworkCarForCollisionQueue / mAddRemoveNetworkCarForCollisionQueue.
    // Construct builds it (EventQueue<VehicleAddedForCollisionEvent,8>::Construct on `this`),
    // AddToCollision / RemoveFromCollision post into it for a NETWORK car (their tripwire reads
    // of +0x8 / +0x4 are miLength / miMaxLength), and
    // SendAddedRemovedNetworkCarForCollisionEvents drains it every Update. Host size is the
    // console's 144 as well (16-byte queue head + 8 x 16-byte events).
    typedef CgsModule::EventQueue<BrnPhysics::Vehicle::VehicleAddedForCollisionEvent, 8>
        AddRemoveNetworkCarForCollisionQueue;
    AddRemoveNetworkCarForCollisionQueue mAddRemoveNetworkCarForCollisionQueue;   // +0x000 .. +0x090

    // X360 +0x90 (144). Prepare and Attach both store the IDENTITY here;
    // OnResourcesLoaded overwrites it from the vehicle's physics def (`BrnPhysics::Def(
    // mDeformationModelResourcePtr) + 1552`), i.e. it is the authored body-to-chassis
    // offset. CalcBodyTransform multiplies it by mPhysicsState.mTransform.
    Matrix44Affine mCentreOfMassTransform;               // +0x090 (144)  .. +0x0D0 (208)

    // DWARF mHandlingBodyVolumeId / mBaseDeformationID -- CgsSceneManager::VolumeInstanceId
    // (8 bytes each; Attach writes the pair at +0xD0 as one 64-bit store, sets the entity
    // TYPE byte to 1 and then calls VolumeInstanceId::SetEntityIDEntityIndex).
    // NAMED 2026-08-01 (drivable wave): AddHandlingModel @0x822D3EC8 reads the FIRST of the
    // pair with a single 64-bit load (`ld r4, 0xD0(r31)`) and hands it to
    // VehicleInputInterface::CreateRaceCar as lVolumeInstanceId, so it needs a name -- and a
    // TYPE, which CgsVolumeInstanceId.h already homes (8 bytes, same as the console).
    CgsSceneManager::VolumeInstanceId mHandlingBodyVolumeId;  // +0x0D0 (208)
    CgsSceneManager::VolumeInstanceId mBaseDeformationID;     // +0x0D8 (216) .. +0x0E0 (224)

    // X360 +224 (0xE0): RaceCarState::Clear(this + 224) in Attach @0x822BEEE0.
    BrnPhysics::Vehicle::RaceCarState mPhysicsState;     // +0x0E0 (224)  1120 bytes

    // X360 +0x540 (1344). Attach zeroes all 80 bytes with ten 64-bit stores.
    RaceCarCrashData mCrashData;                         // +0x540 (1344) .. +0x590 (1424)

    // X360 +0x590 (1424). Prepare and Attach both Clear() it -- the three dwords the asm
    // zeroes at +0x598/+0x59C/+0x5A0 are RingBuffer::miReadPos / miWritePos / miLength,
    // which is exactly Clear() on a base whose mpData/miMaxLength sit at +0x590/+0x594.
    CgsContainers::FixedRingBuffer<Matrix44Affine, KI_PREV_TRANSFORM_BUFFER_SIZE>
        mPrevTransforms;                                 // +0x590 (1424) .. +0x6B0 (1712)

    // X360 +0x6B0 (1712). Prepare zeroes it.
    Vector3 mLastRecordedPosition;                       // +0x6B0 (1712) .. +0x6C0 (1728)

    // ⭐ NAMED 2026-08-24 (deform-land wave; was `u8 maPad06C0[48]` carrying exactly these two
    // DWARF names). Both written by UpdateDeformationState @0x822D4A58: the 32-byte copy from
    // carState+0x640 lands at +0x6C0, the lowest-point splat at +0x6E0.
    CgsGeometric::AxisAlignedBox mDeformedBBox;          // +0x6C0 (1728) .. +0x6E0 (1760)
    VecFloat mvfLowestPointWorldSpace;                   // +0x6E0 (1760) .. +0x6F0 (1776)

    // X360 +0x6F0 (1776). The paired global slot ("mpRaceCar == NULL" assert in Attach).
    RaceCar* mpRaceCar;                                  // +0x6F0 (1776)

    // Console alignment gap before the next 16-byte-aligned Vector3 (console +0x6F4..0x700).
    u8 maPad06F4[12];

    Vector3 mDeferredResetPosition;                      // +0x700 (1792)
    Vector3 mDeferredResetDirection;                     // +0x710 (1808)
    f32     mfDeferredResetTimer;                        // +0x720 (1824)
    f32     mfInvulnerablityTime;                        // +0x724 (1828)  Attach: -1.0f
    f32     mfTimeSinceCreation;                         // +0x728 (1832)
    f32     mfTimeDriveableInCrash;                      // +0x72C (1836)
    bool    mbDriveAwayCheckRequired;                    // +0x730 (1840)
    f32     mfTimeToStartLineBoostChange;                // +0x734 (1844)

    // X360 +0x738 (1848). AI braking hysteresis counter (DWARF miBrakeChangeCounter).
    s32 miBrakeChangeCounter;                            // +0x738 (1848)

    // Both seeded to 0x7FFF ("no section") by Construct, Prepare and Attach.
    u16 muPrevAISection;                                 // +0x73C (1852)
    u16 muCurrAISection;                                 // +0x73E (1854)

    // X360 +0x740 (1856). ActiveRaceCar::IsActive/Attach.
    u8 muState;                                          // +0x740 (1856)

    EOnlineState        meOnlineState;                   // +0x744 (1860)  Attach: NORMAL

    // X360 +0x748 (1864). DWARF meActiveRaceCarIndex. Construct stores it first thing.
    EActiveRaceCarIndex meActiveRaceCarIndex;            // +0x748 (1864)

    Vector3 mCurrentInAirRotations;                      // +0x750 (1872)
    f32     mfTimeSinceLastStable;                       // +0x760 (1888)
    bool    mbCurrentlyRotating;                         // +0x764 (1892)

    // The DWARF types this BrnWorld::RaceCarEntityModuleIO::EActiveRaceCarEngineState.
    RaceCarEntityModuleIO::EActiveRaceCarEngineState meEngineState;   // +0x768 (1896)
    f32     mfEngineStateTime;                           // +0x76C (1900)

    bool mbEnableEngineSwitchOff;                        // +0x770 (1904)  Prepare: true
    bool mbInsideAISectionSystem;                        // +0x771 (1905)
    bool mbIsTouchingAnotherRaceCar;                     // +0x772 (1906)
    bool mbIsTouchingPlayer;                             // +0x773 (1907)
    bool mbIsTouchingWorld;                              // +0x774 (1908)
    bool mbComingInRange;                                // +0x775 (1909)
    bool mbIsJoiningGameMode;                            // +0x776 (1910)
    bool mbIsInGameMode;                                 // +0x777 (1911)  AttachActiveRaceCar
    bool mbIsWaitingForDeferredReset;                    // +0x778 (1912)
    bool mbCanDriveAwayFromCrash;                        // +0x779 (1913)
    bool mbUncrashedThisFrame;                           // +0x77A (1914)

    // X360 +0x77C (1916). DWARF meRaceStartState.
    ERaceStartState meRaceStartState;                    // +0x77C (1916)

    bool mbIsDoingStartLineBoost;                        // +0x780 (1920)
    bool mbAIToBeActivated;                              // +0x781 (1921)
    bool mbIsWrecked;                                    // +0x782 (1922)
    bool mbCrashedIntoWater;                             // +0x783 (1923)
    f32  mfTimeInWater;                                  // +0x784 (1924)
    bool mbIsInShowtime;                                 // +0x788 (1928)
    bool mbTakenDown;                                    // +0x789 (1929)
    bool mbAddedToScene;                                 // +0x78A (1930)
    bool mbAddedForCollision;                            // +0x78B (1931)
    bool mbWonLastEvent;                                 // +0x78C (1932)
    bool mbChangeCollisionState;                         // +0x78D (1933)
    bool mbCollisionStateToChangeTo;                     // +0x78E (1934)
    bool mbChangeCullingGroup;                           // +0x78F (1935)

    // DWARF CgsSceneManager::InEventAddForCollision::CullingGroup (a 4-byte enum; the
    // type's own home is not reconstructed, so the storage is spelled s32 here).
    s32  mCullingGrouptoChangeTo;                        // +0x790 (1936)
    s32  miFlashFrequency;                               // +0x794 (1940)

    bool mbNotSendingNetworkUpdates;                     // +0x798 (1944)
    bool mbIsDisconnectedFromNetwork;                    // +0x799 (1945)

    // X360 +0x79A (1946) / +0x79D (1949). GenerateDispatchLists renders a slot only when
    // (mbRenderThisFrame && !mbIsInCarSelectOnline).
    bool mbIsInCarSelectOnline;                          // +0x79A (1946)
    bool mbCarSelectOnlineStateChanged;                  // +0x79B (1947)
    bool mbReceivedNetworkDriverControls;                // +0x79C (1948)
    bool mbRenderThisFrame;                              // +0x79D (1949)  Attach: true

    Vector3 mPlaceOnTrackPosition;                       // +0x7A0 (1952)  Prepare: (-1,-1,-1)
    Vector3 mPlaceOnTrackDirection;                      // +0x7B0 (1968)  Prepare: (-1,-1,-1)
    f32     mfPlaceOnTrackSpeed;                         // +0x7C0 (1984)

    // X360 +0x7C4 (1988). DWARF mbToBePlacedOnTrack.
    bool mbToBePlacedOnTrack;                            // +0x7C4 (1988)

    // DWARF BrnPhysics::Deformation::DeformationResetType. ⛔ THE OLD COMMENT HERE SAID
    // "own home not reconstructed" AND IT WAS STALE: BrnDeformationEvents.h:17 has carried
    // the enum for several waves, and this header already pulls it in transitively via
    // BrnVehicleEvents.h. Typed 2026-08-01 (drivable wave) because AddHandlingModel hands
    // this member straight to VehicleInputInterface::CreateRaceCar, which takes the enum.
    // AddRaceCarToStartingGridOrFreeburnLobby writes the pair at +0x7C8/+0x7CC.
    BrnPhysics::Deformation::DeformationResetType meBaseDeformationType;   // +0x7C8 (1992)
    f32 mfBaseDeformAmount;                              // +0x7CC (1996)
    s32 mCurrentCullingGroup;                            // +0x7D0 (2000)

    // X360 +0x7E0 (2016).
    RenderParams mRenderParams;                          // +0x7E0 (2016) 5280 bytes

    s32  miDefaultColourIndex;                           // +0x1C80 (7296) Prepare: -1
    s32  miDefaultColourPalette;                         // +0x1C84 (7300) Prepare: -1
    f32  mfIndicatorTime;                                // +0x1C88 (7304)
    bool mbRightIndicatorActive;                         // +0x1C8C (7308)
    bool mbLeftIndicatorActive;                          // +0x1C8D (7309)

    // ARTIST OnResourcesLoaded/Detach call BaseResourcePtr::CreateFromHandle
    // on +0x1C90 and +0x1CB0. DWARF names the two genuine ResourcePtr members
    // (their position differs on PS3). Native BaseResourcePtr is 32 bytes with
    // its handle at +0x14, giving the loads +0x1CA4/+0x1CC4 in AddHandlingModel.
    CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> mDeformationModelResourcePtr;
    CgsResource::ResourcePtr<BrnVehicle::GraphicsSpec> mGraphicsModelResourcePtr;

    static void AssertNativeLayout()
    {
        CGS_STATIC_ASSERT((sizeof(RenderParams) == 0x14A0), "ARTIST replay render snapshot stride");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, mPhysicsState) == 0xE0), "ARTIST physics state");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, mpRaceCar) == 0x6F0), "ARTIST owner pointer");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, mRenderParams) == 0x7E0), "ARTIST render params");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, miDefaultColourIndex) == 0x1C80), "ARTIST default colour");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, mfIndicatorTime) == 0x1C88), "ARTIST indicator timer");
        CGS_STATIC_ASSERT((sizeof(CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>) == 0x20), "native ResourcePtr stride");
        CGS_STATIC_ASSERT((sizeof(CgsResource::ResourcePtr<BrnVehicle::GraphicsSpec>) == 0x20), "native ResourcePtr stride");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, mDeformationModelResourcePtr) == 0x1C90), "ARTIST deformation resource wrapper");
        CGS_STATIC_ASSERT((offsetof(ActiveRaceCar, mGraphicsModelResourcePtr) == 0x1CB0), "ARTIST graphics resource wrapper");
        CGS_STATIC_ASSERT((sizeof(ActiveRaceCar) == 0x1CD0), "ARTIST active slot stride");
        CGS_STATIC_ASSERT((__alignof(ActiveRaceCar) == 16), "native active slot alignment");
    }

              // == RenderParams::mWheelTransforms[6]
    // Damage events carry world poses even while a panel is still attached. Track by
    // model part index: the compact event queue can reorder or lose entries each tick.
};

}

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCar.h"   // RaceCar::IsAIDriven (SetBraking)
#define CGS_ARTIST_BRNACTIVERACECAR_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnActiveRaceCar.h"

namespace BrnWorld
{

// ----------------------------------------------------------------------------
// SetBraking @ 0x822B8610. Asserts (in asm order): mpGlobalRaceCar != NULL, IsAttached(),
// then -- inlined from RaceCar::GetType() -- muType < E_RACE_CAR_TYPE_COUNT. For an AI car
// the braking input drives a hysteresis counter (ramps up +1 to a +10 ceiling while
// braking, decays -2 to a -KI_MAX_BRAKE_COUNTER floor while not) and the render snapshot's
// mbIsBraking latches on once the counter is positive; every other car type publishes the
// raw braking flag. (The flag's home is mRenderParams.mbIsBraking -- X360 this+0x1BE7 ==
// mRenderParams @+2016 + mbIsBraking @+5127 -- not an ActiveRaceCar member.)
// ----------------------------------------------------------------------------
inline void ActiveRaceCar::SetBraking(bool lbBraking)
{
    // ARTIST 0x822B8638 reads the member directly (line 1526); GetGlobalRaceCar() then carries the
    // IsAttached() assert (BrnActiveRaceCar.h:1089, 0x822B8668) and IsAIDriven() the muType one
    // (BrnRaceCar.h:603, 0x822B8694).
    CGS_ASSERT_AT(mpRaceCar != 0, "mpRaceCar != NULL", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnActiveRaceCar.h", 1526);

    RaceCar* lpGlobalRaceCar = GetGlobalRaceCar();

    if (lpGlobalRaceCar->IsAIDriven())
    {
        if (lbBraking)
        {
            miBrakeChangeCounter = miBrakeChangeCounter + 1;
            miBrakeChangeCounter = rw::math::vpu::Min(miBrakeChangeCounter, KI_MAX_BRAKE_COUNTER);
        }
        else
        {
            miBrakeChangeCounter = miBrakeChangeCounter - 2;
            miBrakeChangeCounter = rw::math::vpu::Max(miBrakeChangeCounter, -KI_MAX_BRAKE_COUNTER);
        }

        mRenderParams.SetBraking(miBrakeChangeCounter > 0);
    }
    else
    {
        mRenderParams.SetBraking(lbBraking);
    }
}

// X360 0x822A1D30: store at 4*(n+1286)+this.
inline void ActiveRaceCar::RenderParams::SetCrackedGlassFractureAmountN(s32 n, f32 lfValue)
{
    CGS_ASSERT_AT(n >= 0 && n < 8, "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )", BRN_ACTIVERACECAR_H_ASSERT_FILE, 358);
    mafCrackedGlassFractureAmount[n] = lfValue;
}

// X360 0x822A1DB0: store at 4*(n+1294)+this.
inline void ActiveRaceCar::RenderParams::SetCrackedGlassEqualisationFactorN(s32 n, f32 lfValue)
{
    CGS_ASSERT_AT(n >= 0 && n < 8, "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )", BRN_ACTIVERACECAR_H_ASSERT_FILE, 365);
    mafCrackedGlassEqualisationFactor[n] = lfValue;
}

    // Header-inline (assert line 372, PS3 h:432 / h:433): ReadUpdatedActiveRaceCarDataFromPhysics expands it once
    // (0x822E8BF0..0x822E8C2C) and calls the copy 0x822B83A0 once.
    inline void ActiveRaceCar::RenderParams::SetCrackedGlassScaleFactorsN(s32 n, const rw::math::fpu::Vector2Template<float>& lrScale)
    {
        CGS_ASSERT_AT((0 <= n) && (8 > n), "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )", BRN_ACTIVERACECAR_H_ASSERT_FILE, 372);
        mavCrackedGlassScaleFactors[n] = lrScale;
    }

// X360 0x822A1E30: 4*(n+1286)+this == byte 5144 + 4n == &mafCrackedGlassFractureAmount[n].
inline f32 ActiveRaceCar::RenderParams::GetCrackedGlassFractureAmountN(s32 n) const
{
    CGS_ASSERT_AT(n >= 0 && n < 8, "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )", BRN_ACTIVERACECAR_H_ASSERT_FILE, 379);
    return mafCrackedGlassFractureAmount[n];
}

// X360 0x822A1EA0: 4*(n+1294)+this == byte 5176 + 4n == &mafCrackedGlassEqualisationFactor[n].
inline f32 ActiveRaceCar::RenderParams::GetCrackedGlassEqualisationFactorN(s32 n) const
{
    CGS_ASSERT_AT(n >= 0 && n < 8, "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )", BRN_ACTIVERACECAR_H_ASSERT_FILE, 386);
    return mafCrackedGlassEqualisationFactor[n];
}

// ARTIST 0x822B8410 returns the FPU pair through hidden result pointer r3.
inline rw::math::fpu::Vector2Template<float>
ActiveRaceCar::RenderParams::GetCrackedGlassScaleFactorsN(s32 n) const
{
    if (n < 0 || n >= 8)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_BRNACTIVERACECAR_H_FILE, 393));
        CgsDev::Assert::EndAssert();
    }
    return mavCrackedGlassScaleFactors[n];
}

// ----------------------------------------------------------------------------
// GetTransform @ 0x822CCEB8. Forwards to the paired global slot's world transform.
// The third IsAttached() assert is the one inlined from GetGlobalRaceCar() itself.
// ----------------------------------------------------------------------------
inline Matrix44Affine ActiveRaceCar::GetTransform() const
{
    CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1032);
    CGS_ASSERT_AT(mpRaceCar != 0, "mpRaceCar != NULL", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1033);

    return GetGlobalRaceCar()->GetTransform();
}

// ----------------------------------------------------------------------------
// GetPosition @ 0x822CCF78. The three asserts and their order are visible in
// the Breaker body; the final accessor is the inlined RaceCar::GetPosition.
// ----------------------------------------------------------------------------
inline Vector3 ActiveRaceCar::GetPosition() const
{
    CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1054);
    CGS_ASSERT_AT(mpRaceCar != 0, "mpRaceCar != NULL", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1055);

    return GetGlobalRaceCar()->GetPosition();
}

// ChangePartVisibility (DWARF BrnActiveRaceCar.h:170) -- the inlined BitArray Set/UnSetBit.
inline void ActiveRaceCar::RenderParams::ChangePartVisibility(u8 lu8Part, bool lbVisible)
{
    CGS_ASSERT(lu8Part < KU_MAX_BODY_PARTS_PER_RACE_CAR, "( 0 <= n ) && ( 96 > n )");
    if (lbVisible)
    {
        mBodyPartVisibility.SetBit(lu8Part);
    }
    else
    {
        mBodyPartVisibility.UnSetBit(lu8Part);
    }
}

// ----------------------------------------------------------------------------
// GetDirection @ 0x822CD038. Forwards to the paired global slot's facing direction.
// ----------------------------------------------------------------------------
inline Vector3 ActiveRaceCar::GetDirection() const
{
    CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1062);
    CGS_ASSERT_AT(mpRaceCar != 0, "mpRaceCar != NULL", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1063);

    return GetGlobalRaceCar()->GetDirection();
}

// ----------------------------------------------------------------------------
// GetVelocity @ 0x822CD0F8. Forwards to the paired global slot's velocity. The X360
// asm has a single IsAttached() assert here (the GetGlobalRaceCar() inline contributes
// the only one -- the mpRaceCar-NULL assert is absent in this lighter forwarder).
// ----------------------------------------------------------------------------
inline Vector3 ActiveRaceCar::GetVelocity() const
{
    return GetGlobalRaceCar()->GetVelocity();
}

    // X360: returns mpRaceCar (this+0x6F0). DWARF BrnActiveRaceCar.h:742. Header-inline in the
    // original: ARTIST inlines it at every call site with its IsAttached() assert at h:1089
    // (IsAttached itself stays a call), and emits the out-of-line copy 0x822B8480.
    inline RaceCar* ActiveRaceCar::GetGlobalRaceCar() const
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1089);
        return mpRaceCar;
    }

    // X360: RaceCarState* GetPhysicsState() -- &mPhysicsState, behind an IsAttached() assert
    // at h:1096 (the out-of-line copy 0x822B84E0 and every inlined one). DWARF h:745 declares
    // only the const overload; the mutable one serves this tree's writers.
    inline BrnPhysics::Vehicle::RaceCarState* ActiveRaceCar::GetPhysicsState()
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1096);
        return &mPhysicsState;
    }

    inline const BrnPhysics::Vehicle::RaceCarState* ActiveRaceCar::GetPhysicsState() const
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1096);
        return &mPhysicsState;
    }

    // ADDITIVE 2026-08-18 (wave Q5, car-registration finisher). DWARF-attested, and the DWARF
    // spells it BY VALUE, not by const-reference:
    //     references/DecFIGS/dwarfdump/.../BrnActiveRaceCar.h  (source line :716)
    //         VolumeInstanceId GetHandlingBodyVolumeId() const;
    // X360 inlines it at every consumer -- RaceCarEntityModule::GenerateSceneUpdateEvents
    // @0x822D2500 reads the member with a bare `ld r30, 0xD0(r28)` (0x822D2578) and
    // ActiveRaceCar::AddToScene @0x822EB768 with `ld r11, 0xD0(r30)` -- so there is no
    // out-of-line symbol to name it after; the member's seat (+0x0D0) is the attestation.
    // Exposed so the module's per-frame publishes read the handle BY NAME instead of
    // re-deriving it from (owner, slot): the composition rule lives in Attach/AddToScene and
    // a duplicated copy of it would drift silently the first time those change.
    inline CgsSceneManager::VolumeInstanceId ActiveRaceCar::GetHandlingBodyVolumeId() const
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1111);     // 0x822D2580..0x822D25A8, PS3 h:1345
        return mHandlingBodyVolumeId;                                                         // +0x0D0
    }

    // PS3 h:1352; ARTIST's assert line is 1118 (WriteUpdatedAIData 0x822D21DC).
    inline u16 ActiveRaceCar::GetCurrentAISection() const                                                           // +0x73E
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1118);
        return muCurrAISection;
    }

    // X360 0x822A1F10, header-inline (asserts h:1289/:1290; DecFIGS' line table has the body at h:1521). The attached
    // test is on muState, not on the pointer: an attached car is any state but E_STATE_INACTIVE.
    inline bool ActiveRaceCar::IsAttached() const
    {
        CGS_ASSERT_AT(muState < E_STATE_COUNT,
            "muState < E_STATE_COUNT", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1289 /* ARTIST 0x822A1F44 */);
        CGS_ASSERT_AT(muState == E_STATE_INACTIVE || mpRaceCar != 0,
            "Active ActiveRaceCar without a RaceCar", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1290 /* ARTIST 0x822A1F78 */);

        return muState != E_STATE_INACTIVE;
    }

    // X360 0x822A1FB8, header-inline (asserts h:1316/:1317; DecFIGS h:1548).
    inline bool ActiveRaceCar::IsActive() const
    {
        CGS_ASSERT_AT(muState < E_STATE_COUNT,
            "muState < E_STATE_COUNT", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1316 /* ARTIST 0x822A1FEC */);
        CGS_ASSERT_AT(muState == E_STATE_INACTIVE || mpRaceCar != 0,
            "Active ActiveRaceCar without a RaceCar",
                BRN_ACTIVERACECAR_H_ASSERT_FILE, 1317 /* ARTIST 0x822A2020 */);

        return muState == E_STATE_ACTIVE;
    }

// ----------------------------------------------------------------------------
// IsPlayer @ 0x822B8540. The car is player-driven iff the paired global slot's type
// is E_RACE_CAR_TYPE_PLAYER. Asserts (in asm order): mpGlobalRaceCar != NULL, then
// IsAttached(), then -- inlined from RaceCar::GetType() -- muType < E_RACE_CAR_TYPE_COUNT.
// ----------------------------------------------------------------------------
inline bool ActiveRaceCar::IsPlayer() const
{
    CGS_ASSERT_AT(mpRaceCar != 0, "mpRaceCar != NULL", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1332);

    return GetGlobalRaceCar()->IsPlayerDriven();
}

// X360 0x822A21B0 (wave-2 VMX pass): broadcast lfScratchAmount into the W lane of all
// 128 scratch vectors at +0x40..+0x83F. The console body is a fully compiler-unrolled
// 128-iteration loop (0x1000 bytes, straight-line, no branches, no CR use); each element
// is the classic VectorIntrinsicUnion round-trip (cf. Vector4::SetComponent /
// vector4_type_inline.h):
//     addi    r11, r3, OFF          OFF = 0x40, 0x50, ..., 0x830
//     lvx128  v0, r0, r11           load the whole member vector
//     stvx128 v0, r0, r10           spill it to the 16-byte stack union (sp+0..15)
//     stfs    f1, 0xC(r1)           overwrite byte 12 == big-endian float lane 3 == W
//     lvx128  v0, r0, r10           reload the patched register
//     stvx128 v0, r0, r11           store ALL 16 bytes back to the member
// (The Hex-Rays pseudocode silently dropped every stfs, making the function look like a
// no-op self-copy; the asm is authoritative.) r3 (this) is never modified and blr returns
// it untouched -- no semantic return value. Faithfully re-rolled; iteration order
// (ascending offsets) and the whole-vector store per element are preserved.
inline void ActiveRaceCar::RenderParams::DEBUG_OverrideScratchAmount(f32 lfScratchAmount)
{
    for (s32 liIndex = 0; liIndex < 128; ++liIndex)
    {
        maVerletOffsets[liIndex].SetPlus(lfScratchAmount);
    }
}

    // X360 0x822A2060: assert IsAttached() (h:1355, also in its inlined copies), then
    // liState == meRaceStartState.
    inline bool ActiveRaceCar::IsOnRaceStartState(s32 liState) const
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1355);
        return meRaceStartState == liState;   // subf r11, state, liState @0x822A20B0
    }

// ----------------------------------------------------------------------------
// IsInAnyRaceStartState @ 0x822A20D8. Assert IsAttached(), then report whether the race
// is in either of its two start phases (ordinals 0 or 1).
// ----------------------------------------------------------------------------
inline bool ActiveRaceCar::IsInAnyRaceStartState() const
{
    CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1364);

    return meRaceStartState == E_RACE_START_STATE_ON_START_LINE
        || meRaceStartState == E_RACE_START_STATE_ROLLING_START;
}

    // X360 0x822A2150: assert IsAttached() (h:1418, baked into every inlined copy), then
    // return mPhysicsState.mbCrashing.
    inline bool ActiveRaceCar::IsCrashing() const
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1418);
        return mPhysicsState.mbCrashing;
    }

    // DecFIGS BrnActiveRaceCar.h:612. ARTIST inlines the setter at 0x822A48D8.
    inline void ActiveRaceCar::SetRaceStartState(ERaceStartState leRaceStartState)
    {
        CGS_ASSERT_AT(IsAttached(), "IsAttached()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1508);
        mfTimeToStartLineBoostChange = -1.0f; // ARTIST 0x820037C8
        meRaceStartState             = leRaceStartState;
        mbIsDoingStartLineBoost      = false;
    }

    // --- deformation scratch (128 verlet points) ------------------------
    // DWARF :113 SetVerletOffset(uint32_t, Vector3Plus), header-inline (its range assert bakes h:1866).
    inline void ActiveRaceCar::RenderParams::SetVerletOffset(u32 luPartIndex, Vector3Plus lOffset)
    {
        CGS_ASSERT_AT(luPartIndex < (u32)KI_MAX_RACE_CAR_VERLET_POINTS,
            "luPartIndex < (uint32_t)KI_MAX_RACE_CAR_VERLET_POINTS", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1866);
        maVerletOffsets[luPartIndex] = lOffset;
    }

// X360 0x822CD170.
//
// ⛔ SIGNATURE CORRECTED (wheel-render wave 2026-08-03). This used to be declared as
// `SetWheelScale(u32, const Matrix44Affine&)` with the note "the scale matrix arrived split
// across the int arg registers on console". It did not: the asm's ONLY value argument is a
// single VECTOR register, `stvx128 v1, r0, r11` at 0x822CD194 spilling v1 and nothing else,
// and the caller (ActiveRaceCar::OnResourcesLoaded @0x822EB2FC) loads it with ONE
// `lvx128 v1, r30, r29` off the deformation spec -- WheelSpec::mScale, a Vector3. The
// Hex-Rays prototype's fifteen int arguments are the usual noise.
//
// The body then BUILDS the matrix from a 4x4 template on the stack (sp+0x50..0x8F), splats the
// argument's x/y/z (`vspltw v13/v12/v11, v1, 0/1/2`) and vperms each one into its own
// diagonal slot -- so the console stores a SCALE matrix built from a scale VECTOR, and the old
// declaration would have made every caller hand it 64 bytes of something else.
//
// ⛔ CORRECTED 2026-09-23 (crash-parity FX-RCEM3, G62-D1): the template carries 1.0f
// (flt_82001C98) in only THREE slots -- `stfs f13` to sp+0x50 / +0x64 / +0x78 at
// 0x822CD1F0 / 0x822CD1F8 / 0x822CD1FC, i.e. xAxis.x / yAxis.y / zAxis.z. The fourth diagonal
// slot, sp+0x8C (wAxis.w), is an INTEGER zero: `addi r4, r1, 0x8C` @0x822CD1F4,
// `li r10, 0` @0x822CD218, `stw r10, 0(r4)` @0x822CD258 (the other three w lanes, +0x5C / +0x6C /
// +0x7C, take the same r10 through r7/r6/r5). Every other slot is flt_82001CC0 (0.0f). The
// template rows are stored whole to mWheelScaleTransforms[luWheel] (0x822CD268..0x822CD28C), and
// the three vperms (.bss control table 0x8327F140, entries +0x00/+0x40/+0x80) replace only
// lane x of row 0, lane y of row 1 and lane z of row 2; row 3 is never permuted. So the
// console result is diag(scale.x, scale.y, scale.z) with a ZERO wAxis -- the same zero-wAxis
// identity Matrix44Affine::SetIdentity writes -- not diag(..., 1) as this banner used to say.
// lrScale.mV.w is never read. (No reader of the wAxis lane exists on either build: RenderRaceCar's
// vpu::Mult reads x/y/z only. The fix is layout parity, not a visible change.)
inline void ActiveRaceCar::RenderParams::SetWheelScale(u32 luWheel, Vector3 lScale)
{
    CGS_ASSERT_AT(luWheel < 6, "luWheelIndex < BrnPhysics::Deformation::KU_DEFORMATION_MODEL_DATA_MAX_WHEELS", CGS_ARTIST_BRNACTIVERACECAR_H_FILE, 1900);

    mWheelScaleTransforms[luWheel].SetIdentity();
    mWheelScaleTransforms[luWheel].GetElem(0, 0) = rw::math::vpu::VecFloat(lScale.X());
    mWheelScaleTransforms[luWheel].GetElem(1, 1) = rw::math::vpu::VecFloat(lScale.Y());
    mWheelScaleTransforms[luWheel].GetElem(2, 2) = rw::math::vpu::VecFloat(lScale.Z());
}

// X360 0x822E6818: reset to the just-spawned visual state. Called by
// ActiveRaceCar::Construct and ActiveRaceCar::Prepare.
inline void ActiveRaceCar::RenderParams::Reset()
{
    for (u32 luWheelIndex = 0; luWheelIndex < 6; ++luWheelIndex)
    {
        mWheelScaleTransforms[luWheelIndex].SetIdentity();
        mWheelTransforms[luWheelIndex].SetIdentity();
        mabWheelExists[luWheelIndex] = false;
    }

    // The two colour vectors seed to white (the paint / pearlescent shader tints).
    mPaintColour.Set(1.0f, 1.0f, 1.0f, 1.0f);
    mPearlescentColour.Set(1.0f, 1.0f, 1.0f, 1.0f);

    mBodyTransform.SetIdentity();

    // Body-part visibility -> ALL PARTS VISIBLE (both 64-bit fields to -1).
    //
    // ⛔⛔ CORRECTED 2026-09-07 (detachable-parts wave). This used to store the literal
    // 0xB80FFFFFFFF into both fields, on the strength of the Hex-Rays line
    //     *(_R30 + 3488) = 0xB80FFFFFFFFLL;
    // and a comment calling it "the authored default part mask". **There is no such mask.**
    // The asm is two stores of a single register that was loaded with -1:
    //     0x822E699C  li      r6, 0xB80          <- a BYTE OFFSET, not a mask half
    //     0x822E69F8  li      r7, -1
    //     0x822E6A24  stvx128 v0, r30, r6        <- r6 used HERE: RenderParams+0xB80 == mPaintColour
    //     0x822E6A54  std     r7, 0xDA0(r30)     <- mBodyPartVisibility field 0 = -1
    //     0x822E6A58  std     r7, 0xDA8(r30)     <- mBodyPartVisibility field 1 = -1
    // r7 is not touched between 0x822E69F8 and the two stores. Hex-Rays FUSED the unrelated
    // `li r6, 0xB80` into the 64-bit store's value, producing 0xB80_FFFFFFFF -- the high half
    // is the paint-colour offset register, the low half is -1's low word. The decompiler
    // literal was copied into the reconstruction; the asm is authoritative.
    //
    // WHAT THE BAD SEED DID: 0xB80FFFFFFFF leaves bit 32 (and 33..38, 42, 44..63) CLEAR, so
    // body part index 32 was invisible for as long as the seed survived. MEASURED over the
    // 430 shipped VEHICLES/VEH_*_GR.BIN GraphicsSpecs: muPartsCount maxes at 33 and exactly
    // five cars reach it -- PUSCPI3 / PUSCPI4 / PUSCPI5 / PUSCPIC / PUSCPIG -- so those five
    // lost their 33rd part until ActiveRaceCar::Attach (@0x822BF244, `li r6,-1` + two `std`)
    // or ResetAfterCrash (@0x822BF4A4, same shape) re-seeded all-ones. The other 425 cars
    // index only 0..31 and could not tell the two seeds apart.
    mBodyPartVisibility.SetAll();

    // Blues-and-twos strobe: the light flip-flop zeroed, switching armed, strobe off.
    mfLightOpacityFlipFlop       = 0.0f;
    mbCrashing           = false;
    mbIsHidden           = false;
    mbBluesAndTwosCanSwitchState = true;
    mbBluesAndTwosActive         = false;

    // Detached-part render queue: empty, pointing at its embedded storage.
    maDetachedParts.Construct();

    mu8RenderDamageFlags = 0;
    mLOD                 = static_cast<CgsGraphics::Model::State>(4);

    // Clear all 8 cracked-glass fracture amounts (console unrolls 8x; re-rolled).
    for (u32 luPane = 0; luPane < 8; ++luPane)
    {
        mafCrackedGlassFractureAmount[luPane] = 0.0f;
    }
}

// X360 0x822A31B8: &maWheelScaleMatrices[luWheel] via ((luWheel+39)<<6)+this.
inline const Matrix44Affine& ActiveRaceCar::RenderParams::GetWheelScaleMatrix(u32 luWheel) const
{
    CGS_ASSERT_AT(luWheel < 6,
        "luWheelIndex < BrnPhysics::Deformation::KU_DEFORMATION_MODEL_DATA_MAX_WHEELS", CGS_ARTIST_BRNACTIVERACECAR_H_FILE, 1917 /* ARTIST 0x822A31E4 */);

    return mWheelScaleTransforms[luWheel];
}

// X360 0x822B8B60: load the 64-bit word for this part group, shift the part's bit
// down to bit 0, mask. Word index = luPart>>6, bit index = luPart&63.
inline bool ActiveRaceCar::RenderParams::IsPartVisible(u8 luPartIndex) const
{
    // ARTIST 0x822B8B60: this header's own assert (line 1988 == li r5,0x7C4, message at 0x82019474) runs
    // ahead of the BitArray's inlined bound check (CgsBitArray.h, the streamed "( 0 <= n ) && ( 96 > n )").
    CGS_ASSERT_AT(luPartIndex < (u32)mBodyPartVisibility.GetCapacity(),
                  "luPartIndex < (uint32_t)mBodyPartVisibility.GetCapacity()", CGS_ARTIST_BRNACTIVERACECAR_H_FILE, 1988);
    return mBodyPartVisibility.IsBitSet(luPartIndex);
}

    inline void ActiveRaceCar::RenderParams::SetWheelTransform(u32 luWheel, Matrix44Affine::InParam lTransform)
    {
        CGS_ASSERT_AT(luWheel < 6, "luWheelIndex < BrnPhysics::Deformation::KU_DEFORMATION_MODEL_DATA_MAX_WHEELS",
                      BRN_ACTIVERACECAR_H_ASSERT_FILE, 2037 /* ARTIST 0x822B87C0 */);
        mWheelTransforms[luWheel] = lTransform;
    }

// X360 0x822A3220: &maWheelTransforms[luWheel] via ((luWheel+33)<<6)+this.
inline const Matrix44Affine& ActiveRaceCar::RenderParams::GetWheelTransform(u32 luWheel) const
{
    CGS_ASSERT_AT(luWheel < 6,
        "luWheelIndex < BrnPhysics::Deformation::KU_DEFORMATION_MODEL_DATA_MAX_WHEELS", CGS_ARTIST_BRNACTIVERACECAR_H_FILE, 2050 /* ARTIST 0x822A324C */);

    return mWheelTransforms[luWheel];
}

    // ADDITIVE (deform-land wave 2026-08-24): the per-wheel AXLE position row. The console
    // has no accessor symbol -- ActiveRaceCar::UpdateDeformationState @0x822D4A58 stores the
    // CarState wheel tag points with bare `stvx128` at this+0xB40+16*wheel (0x822D4BE4).
    // Exists so that leg writes the member BY NAME.
    inline void ActiveRaceCar::RenderParams::SetAxlePosition(u32 luWheel, Vector3 lPosition)
    {
        CGS_ASSERT_AT(luWheel < 4, "luWheelIndex < (int32_t)BrnPhysics::Vehicle::eNumDrivenWheels",
                      BRN_ACTIVERACECAR_H_ASSERT_FILE, 2081 /* ARTIST 0x822D4BC8 */);
        maAxlePositions[luWheel] = lPosition;
    }
}


namespace BrnWorld {
inline void ActiveRaceCar::CalcBodyTransform(Matrix44Affine* lpOutTransform) const
{
    CGS_ASSERT_AT(IsActive(), "IsActive()", BRN_ACTIVERACECAR_H_ASSERT_FILE, 1585);
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(mPhysicsState.mTransform),
                         "Invalid racecar physics transform for racecar " << meActiveRaceCarIndex << ": "
                             << mPhysicsState.mTransform,
                         BRN_ACTIVERACECAR_H_ASSERT_FILE, 1587);

    Matrix44Affine lBodyTransform = mPhysicsState.mTransform;
    *lpOutTransform = rw::math::vpu::Mult(mCentreOfMassTransform, lBodyTransform);
}
}
