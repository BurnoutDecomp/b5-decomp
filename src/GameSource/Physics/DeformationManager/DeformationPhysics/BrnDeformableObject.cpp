#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Numeric/CgsRandom.h"       // CgsNumeric::Random
#include "rw/math/vpu/vector3_operation.h"                  // rw::math::vpu::{Dot, Cross, Subtract, ...}
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"   // VehiclePhysics (GetTransform/GetLinearVelocity/mHalfExtent)
#include "rw/math/vpu/matrix44affine_operation.h"   // InverseOfMatrixWithOrthonormal3x3 (GetInverseTransform)
#include "GameSource/GameState/BrnGameStateSharedIO.h" // E_MODE_ROAD_RAGE
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h" // RandomVecFloat result
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // CgsDev::PerfMonCpu::StartMonitor / StopMonitor (UpdateContacts)
#include "SDKs/EATech/include/rw/math/vpu/detail/constants_operation_inline.h"   // rw::math::vpu::GetVecFloat_Zero (vspltisw 0)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                       // gpDebugPrint / gxMessageFilterFlags (walls leg 4 gates)
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                               // PhysicsModuleIO::OutputBuffer (obj Update params, walls leg 4)
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"     // PhysicsModuleIO::PotentialContactInterface (walls leg 4)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"   // InSceneUpdateInterface::SetEntityRadius (walls leg 4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"  // CgsGeometric::AxisAlignedBox
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"  // CgsGeometric::Sphere (walls leg 9: the sensor radius the limit rows pad by)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"  // VehicleAttribs::mCollisionAttribs (the P4 car-car impulse scale, 2026-08-24)
#include <cmath>                                                              // std::sqrt (the P4 tangential magnitude)
#include "GameSource/World/BrnEntityTypes.h"                                  // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE (the ApplySensorImpulse owner test)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedWheelManager.h"   // DetachedWheelManager::DetachWheel (UpdateWheels' detach arm)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"             // BrnPhysics::Vehicle::Wheel (UpdateWheels seats / twists / detaches it)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"   // CgsDev::Debug3DImmediateRender::DrawBox / DrawLine (RenderSensors)
#include "rw/rwcore_structs.h"                                                    // rw::RGBA (RenderSensors colours)
#include <float.h>
#include <cstdlib>
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedPartManager.h"     // DetachedPartManager (GetPartFromIndex)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"  // GlassPaneSpec / WheelSpec / GetGlassPaneSpec
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"          // EGlassState, GlassSmashOrCrackEvent, DeformationOutputInterface
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"                    // CarState
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"              // SimpleVehiclePhysics::GetGraphicsVehicleTransform / GetWheelsWorldTransfrom
#include "GameShared/GameClasses/Physics/Deformation/BrnWheelPhysicalStates.h"                     // WheelPhysicalStates
#include <cstring>   // std::memset (the FLAGGED zero-seed of the un-homed wheel-state scratch)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"        // IKBodyPart::CheckForDetachment / GetTagPoint / GetNumberOf* / SetActiveJointIndex / GetActiveJointSpec
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.h"   // PhysicalBodyPart::GetIKPartIndex / SetJoinedToVehicle / AddToSim
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnTagPoint.h"           // TagPoint::GetJointIndex
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationEvents.h"                 // DetachedPartNotificationEvent
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"                               // CgsGeometric::Box (the part primitive)
#include "GameShared/GameClasses/Geometric/Primitives/CgsCylinder.h"                          // CgsGeometric::Cylinder (the wheel primitive)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"              // TriangleCacheInterface::GetCache / GetNumCachedTriangleBatches
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"         // TriangleList + CheckAlignment / ValidateTriangles
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsPrimitivePairListBuilder.h" // PrimitivePairListBuilder + Prepare / AddPrimitive
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"  // CollisionGenerator + the two collide entry points
#include "GameSource/Physics/BrnContactGenerationList.h"                                      // ContactGenList::AddEntry
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.h"        // PhysicalWheel accessors + GetCylinder
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h"                   // CgsGeometric::SweptSphere
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"                      // CgsSceneManager::VolumeInstanceId
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"
#include <xtl.h>
#include <xboxmath.h>
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KVF_MPH_TO_MPS (KVF_MIN_SPEED_TO_LOCK_WHEEL)
#define CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp"
#define CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
#define CGS_ARTIST_FILE_WHEEL_H "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"
#define CGS_ARTIST_CGSRANDOM_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsRandom.h"

// ---- notes of the original BrnDeformableObject.cpp head ----
// BrnPhysics::Deformation::DeformableObject::ApplyCarCarImpulse  @0x82624C08
//
// The two-body CAR-ON-CAR shunt impulse ORCHESTRATOR. The hard physics (the impulse solver) lives
// in ExternalPhysicsBody::CalculateCollisionImpulseWithBody; this function wires it up: it computes
// the closing velocity at the contact, early-outs if the cars are separating, asks the solver for
// the impulse, applies the showtime/bounce-boost SHAPING (the part that makes Burnout's takedowns
// feel punchy), and then applies the equal-and-opposite impulse to BOTH cars via ApplySensorImpulse
// (this car with the contact as-is, the other car with the reversed contact + negated impulse).
//
// The X360 build is VMX128 inline assembly. Per project convention (cf. ExternalPhysicsBody.cpp,
// BrnTagPoint.cpp) the body below is the DE-SIMD'd scalar/Vector3 equivalent written against the
// reconstructed members BY NAME -- no __asm, no raw offset pokes. The control flow + the named
// locals are recovered from the DecFIGS body hint (BrnDeformableObject.cpp:1518, which names every
// local: lPointVel/lPoint2Vel/lRelativeMotion/lvfClosingSpeed/lImpulse/lvfInvInertiaA/lvfInvInertiaB/
// lvfRestitution/lvfImpulseMagnitude/lParams/lReverseContact + the bounce-block locals
// lpRaceCarPhysics/lfNormalStressMagnitude/lfMinBouncePower/lfMassFactorScale/lScale/lLinearVelocity)
// and the X360 pseudocode/asm. Bounce constants are pinned to their ARTIST static initializers.

// ---- notes carried over from BrnDeformableObject_Accessors.cpp (folded into this file) ----
// FOLDED FROM BrnDeformableObject_Accessors.cpp
// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject_Accessors.cpp
//
// BrnPhysics::Deformation::DeformableObject -- the five tiny vehicle-body
// accessors the contact fix-up family resolves BY NAME. All five are declared
// in the frozen BrnDeformableObject.h (DWARF :361/:365/:370/:387/:394) with no
// body anywhere in the tree; every reconstruction that needed the values so
// far read the console pointer chain (`*(model + 6476)` == the attached
// VehiclePhysics) inline. SLICE TU (home BrnDeformableObject.cpp, still
// unmounted); fold back when the home TU mounts.
//
// Byte grounding (X360): rig+6476 == mVehicleBody.GetVehiclePhysics() (the
// frozen header's own member note); the attached body's transform is at
// vehPhys+0x10 (VehiclePhysics.h pins mTransform there), the linear velocity
// at vehPhys+0x50 (base mLinearVelocity), the half extents at vehPhys+0x6A0
// (SimpleVehiclePhysics::mHalfExtent) -- exactly the rows the FixUp* asm
// reads (`lvx [r11+0x10..0x40]`, `lvx [r11+0x50]`, `lvx [r11+0x6A0]`).
// ============================================================================

// ---- notes carried over from BrnDeformableObject_Update.cpp (folded into this file) ----
// The present counter, so an [st-mag] line names the dumped frame it belongs to (the dump writes
// bb_<present>.bmp). Same extern the [deform-bbox] witness takes (BrnDeformableObject_BBox.cpp:19).
// =================================================================================================
// BrnPhysics::Deformation::DeformableObject -- the per-frame UPDATE core (group "update").
//
// This TU bodies seven per-frame update methods of DeformableObject, reconstructed faithfully from
// the X360 ARTIST.XEX pseudocode/asm (group dossier scratchpad/wave4/dos_object.txt). Each is listed
// with its X360 address and a modelled-vs-asm note:
//
//   UpdateSensorDisplacements   @0x825DF898  advance every sensor's point-displacement vector by the
//                                            body transform, scaled by the supplied time-step lane.
//   UpdateSkinningOffsets       @0x825DFA90  drive the IK driven points from the Verlet scratch
//                                            (maVerletOffsets_Scratch) into each IK part's skin,
//                                            box-clamping the SILL panel types (24/25).
//   UpdateLocators              @0x8260A018  refresh the generic / light / camera locator transforms
//                                            from the graphics-vehicle transform via UpdateLocator.
//   ClearStoredContacts         @0x825BA350  reset every sensor's post-physics scratch + contact count.
//   ApplySensorImpulse          @0x826078B0  the heavy per-sensor apply -- build the per-direction
//                                            ImpulseParams, route it through the sensor body, then
//                                            bank the resolved world impulse on the vehicle body and
//                                            update the contact spy.
//   RenderSensors               @0x825E08C0  debug-draw every sensor sphere + its inter-sensor links.
//   UpdateOutputContactSpies    @0x826251E8  push each sensor's contact spy into the output buffer.
//
// Member-offset map recovered from the X360 asm (BrnDeformableObject.cpp), pinned BY NAME onto the
// frozen header members (cf. the sibling BrnDeformableObject_Contacts.cpp map):
//   this+6368  -> mpDeformationSpec      (spec+1618 == mu8NumDeformationSensors; == GetNumSensors()-4)
//   this+6476  -> mVehicleBody's attached VehiclePhysics  (mVehicleBody.GetVehiclePhysics())
//   this+6480  -> maDeformationSensors[] (stride 432 == sizeof(DeformationSensor))
//   this+4320  -> maVerletOffsets_Scratch[128]  (Vector3Plus; dword index 4*i)
//   this+19216 -> miNumDrivenPoints
//   this+25380 -> maIKParts[50]          (stride 16; mpSpec field at +8 == this+25388)
//   this+26180 -> maPartStates[50]
//   this+26232 -> miNumIKBodyParts
//   this+26384 -> mHandlingBodyID (8B)   / this+26392 -> mGlobalEntityId (the header's duplicate
//                 mu32GameModeState models the same +26392 seat -- see its :572 flag; the walls
//                 wave keeps the two equal in Prepare until the reconciliation lands)
//
// ============================ MODELLED-vs-ASM (read before editing) ==============================
// The X360 build is dense VMX128 inline assembly. Per the established house idiom (cf. the committed
// BrnDeformableObject.cpp::ApplyCarCarImpulse, BrnDeformableObject_Contacts.cpp and
// BrnDeformationSensor.cpp) the bodies below are the de-SIMD'd scalar / Vector3 equivalents written
// against the members BY NAME -- no __asm, no raw-offset pokes. The reconstruction is FAITHFUL to the
// OBSERVABLE behaviour: same control flow, same branch structure, same early-outs, same loop bounds +
// strides, same named-member stores, same call order; the per-lane SIMD arithmetic is modelled as
// explicit scalar lane math.
//
// FLAGGED-0 PLACEHOLDERS (rodata NOT in the per-function exports -- NEVER fabricated): the per-sensor
// direction basis and the apply's friction/limit/scale rows have no recoverable XEX symbol; they are
// carried as correctly-shaped honest zeros (the indexing shape / loop structure is exact, the numeric
// output stays inert until the rodata lands). (The sensor-render colour ramp is no longer one of
// them: its four constants read straight out of the image -- see RenderSensors.)
//
// (RETIRED 2026-09-23, crash parity G17-D2: the old "FLAGGED-DEFERRED" note that
// CgsDev::Debug3DImmediateRender was only forward-declared was stale -- the class is homed in
// GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h with bodied
// DrawBox/DrawLine, and RenderSensors now emits the console's draws.)
//
// ASSERTS are non-gating tripwires (BeginAssert/FireAssert/EndAssert == one CGS_ASSERT): in the asm
// execution continues past a failed assert, so the C++ falls through identically.
// =================================================================================================

// ---- notes carried over from BrnDeformableObject_Lifecycle.cpp (folded into this file) ----
// ⭐ 2026-08-14 (deformation-mount wave): ResetJointVelocities reaches the pooled parts through
// the manager's header-inline GetPartFromIndex, so the real manager header is needed (it was only
// forward-declared before; no cycle -- the pool/part headers reference DeformableObject by
// forward-decl only).
// ⭐ 2026-09-02 (deform close-out wave): ResetDeformation's OWN `bl RemoveVehicleWheels`
// @0x82639EA4 was documented-but-not-emitted behind a "would risk an include cycle" note. There is
// no cycle -- BrnDeformableObject_GlassState.cpp and _Update.cpp already include this same header
// (OutputWheelData's detached arm, UpdateWheels' detach arm), so the cycle claim was stale.
// =====================================================================================================
// BrnPhysics::Deformation::DeformableObject -- LIFECYCLE / SETUP group.
// Reconstructed store-for-store from the X360 ARTIST.XEX Hex-Rays pseudocode + the DecFIGS DWARF
// source-level reconstruction (references/DecFIGS/dwarfdump/.../BrnDeformableObject.cpp), which names
// the locals + the member-method call chain. Per project convention (cf. ApplyCarCarImpulse in the
// committed BrnDeformableObject.cpp, and BrnAbsorptionTable.cpp / BrnDeformationSensor.cpp) the VMX128
// inline-asm bodies are written as the de-SIMD'd scalar/by-member equivalent -- no __asm, no raw-offset
// pokes -- with the EXACT control flow, early-outs, bounds asserts and constants preserved.
//
// Functions bodied here (X360 addresses):
//   DeformableObject (ctor)                            @ 0x82603EF0
//   Prepare                                            @ 0x82642180
//   PrepareIKPart                                      @ 0x826074B0
//   PrepareLocators                                    @ 0x825BA010
//   Release                                            @ 0x8263A698
//   ClearVariables                                     @ (DWARF :3250; inlined-call site in ctor path)
//   ResetDeformation                                   @ 0x82639D60
//   UpdateAbsorptionSet                                @ 0x825DF9A0
//   ConstructUpdatePerformanceMonitors                 @ 0x825B99A0
//   ConstructPostPhysicsPerformanceMonitors            @ 0x825B9C88
//   ConstructUpdateIKAndLocatorsPerformanceMonitors    @ 0x825B9B00
//
// FLAGGED / MODELLED-VS-ASM notes (honest, never fabricated):
//   * The per-stage perf-monitor TIMING-CONSTANT pool (the 10.0 "budget ms" / 15 group-id / 0 / 1
//     args to CgsDev::PerfMonCpu::AddMonitor) ARE visible in the asm and reproduced verbatim. The
//     module-level si* perf-monitor handle ids the asm stores into .bss (dword_82F2A348..0x36C) are
//     reconstructed as file-static s32 handles below (the names match the asm assert strings exactly:
//     siSortContactsPerfMon, siSolveContactsPerfMon, ...). They are NOT DeformableObject members.
//   * Prepare / ResetDeformation are large SIMD+raw-offset functions whose asm walks the streamed
//     spec (mpDeformationSpec) tag/driven/IK/locator tables and the attached vehicle physics through
//     accessors that are NOT all exposed on the FROZEN headers (e.g. StreamedDeformationSpec's private
//     locator lists; VehiclePhysics::GetMaxNonBoostSpeedMPH / GetSpeedMPHOnLastCrash). Where the asm
//     needs an accessor the frozen header does not declare, the call is left as a clearly-FLAGGED
//     declare-only call or a structurally-faithful by-member loop; the control flow, the bounds
//     asserts (verbatim messages) and the member writes that ARE expressible by name are exact.
//   * Wheel body-part-type selectors (0x30..0x33 / 0x82 / 0x83) in PrepareIKPart have no named
//     EBodyParts enumerator in the (placeholder) EBodyParts enum, so the switch keys are the asm hex
//     literals, FLAGGED.
//   * unk_82FB9B80 (ResetDeformation initial-damage->bbox scale) and unk_82FB9AB0 (UpdateAbsorptionSet
//     extreme-crash speed margin) are unrecovered .rodata -> FLAGGED-0 placeholders (NEVER fabricated).
//   * byte_82F2A345 is the global "deformation parts enabled" debug flag the asm tests; carried as a
//     file-static extern-style flag (FLAG: real home not in-tree).
// =====================================================================================================

// ---- notes carried over from BrnDeformableObject_GlassState.cpp (folded into this file) ----
// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject_GlassState.cpp
//
// BrnPhysics::Deformation::DeformableObject -- the GLASS + STATE-OUTPUT group. Reconstructed
// store-for-store from BURNOUT_X360_ARTIST.XEX. This file owns the windscreen/window smash
// driver and the deformation-state serialisers:
//
//   UpdateGlass             @ 0x82626658  -- per-frame glass spine: for each streamed pane, run
//                                            the smash-state test and, if it changed, emit the
//                                            crack/smash output event.
//   UpdateGlassSmashedState @ 0x825B9DB8  -- (private) advance ONE pane's EGlassState by comparing
//                                            the summed displacement of its four control points to
//                                            two rodata thresholds (crack band, smash band).
//   SendGlassUpdateEvents   @ 0x82608950  -- (private) build a GlassSmashOrCrackEvent for ONE pane
//                                            (corners transformed to world, normal, linear velocity,
//                                            transform, crack amount) and AddEventSafe it onto BOTH
//                                            the render-side and entity-module-side glass queues.
//   OutputState             @ 0x825C1EA8  -- serialise the per-sensor deformation displacement +
//                                            wheel handling state into a CarState record.
//   OutputWheelData         @ 0x82608E28  -- serialise the four wheels' world transforms + physical
//                                            state into a DeformationOutputInterfaceForEntityModules
//                                            entry (PARTIAL -- see FLAG below).
//   GetWheelTagPoints       @ 0x825DFC20  -- write the four wheels' world-space tag-point positions
//                                            into the caller's Vector3[4] (skips wheels with no tag).
//
// MODELLED-vs-asm conventions (same as the committed sibling slices
// BrnStreamedDeformationSpec.cpp / BrnAbsorptionTable.cpp / BrnDeformationSensor.cpp /
// BrnPhysicalBodyPart.cpp):
//
//  * VMX128 vector math is modelled lane-by-lane in scalar f32 / via the rwmath vpu vocabulary.
//    A `vmsum3fp128 v,v` is the xyz dot of a vector with itself (squared magnitude); a
//    `vsubfp`/`vaddfp` is per-lane sub/add; a `vmaddfp` cascade over four matrix rows is the
//    affine TransformPoint; a `vspltw v,v,N` broadcast reads lane N.
//
//  * Asserts are NON-GATING tripwires: a failed CGS_ASSERT runs Begin/Fire/End and execution
//    CONTINUES past it, exactly as the X360 BeginAssert/FireAssert/EndAssert triple (no early-out).
//    The assert strings are the asm's FireAssert literals (source paths/line numbers stripped per
//    project rule). The OutputState / GetWheelTagPoints "Invalid wheel ... please tell Graham D"
//    asserts build a formatted message in the asm; that is a pure tripwire whose body has no
//    observable side effect, so it is modelled as the simple bounds CGS_ASSERT it gates.
//
//  * ⭐ THE GLASS BAND IS FULLY RECOVERED -- no flagged zeros remain in this file's glass path.
//    The two thresholds UpdateGlassSmashedState compares against (&unk_82FB9BC0 = SMASH,
//    &unk_82FB9AD0 = CRACK) are .bss dyn-init slots, so they read 0 out of the image BY
//    DEFINITION; the values come from their store thunks at 0x82C5DA38 / 0x82C5DA80, each of
//    which is literally `lvx128 the constant; vmulfp128 v0,v0,v0; stvx128 the threshold` -- the
//    thresholds are the SELF-SQUARES of the two SendGlassUpdateEvents remap constants
//    (0.05^2 = 0.0025 and 0.001^2 = 1e-06, both read from .rdata at 0x820047C8 / 0x82013F90).
//    The pane is scaled by a vcfsx(2)^2 == 4.0 factor before the compare (vspltisw v0,2; vcfsx;
//    vmulfp128 v127,v0,v0 -> 4.0) -- that 4.0 IS visible in the asm and is reproduced. Since the
//    state machine SUMS four corners' squared displacement, that 4.0 makes the compare a MEAN:
//    the pane cracks at 1 mm of average control-point displacement and smashes at 5 cm.
//
//  * Console member byte offsets the asm indexes (this+6368 mpDeformationSpec, this+6476 the
//    attached vehicle physics, this+15120 maTagPoints[stride 32], this+19232 maDrivenPoints
//    [stride 48], this+26415 the per-frame "glass smash effect suppressed" latch) map onto the
//    frozen-header members BY NAME below. The per-frame +26415 latch has NO separately-named DWARF
//    member (like the bounce latches at +26413/+26414); the frozen header's only glass-effect
//    suppression bool is mbDontPlayGlassPaneEffects, so the latch is modelled onto it (FLAGGED at
//    each use). OutputState / OutputWheelData write into the CarState / entity-module output records
//    whose interiors are NOT fully homed -- those writes use the asm-authoritative byte offsets via
//    raw pointer arithmetic exactly as BrnStreamedDeformationSpec.cpp does for its un-homed sibling
//    spec types; the homed pieces (the vehicle transforms, GetGlassPaneSpec/GetWheelSpec, the event
//    queue AddEventSafe, WheelPhysicalStates::operator=) are called BY NAME.
// ============================================================================

// ---- notes carried over from BrnDeformableObject_Detach.cpp (folded into this file) ----
// ARTIST asserts on the unity path of BrnDeformableObject.cpp (CheckForDetachment cpp:2244, 0x8263AD10).



// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject_Detach.cpp
//
// BrnPhysics::Deformation::DeformableObject -- the DETACHMENT group. Reconstructed
// store-for-store from BURNOUT_X360_ARTIST.XEX. This file owns the part-detachment
// decision + promotion path of the deformation model:
//
//   GetNonDetachedJointedPart   @ 0x825B9D58  find the Nth still-attached jointed IK part
//   CheckForDetachment          @ 0x8263ABC0  per-frame: which IK parts come off this frame
//   CheckForForcedDetachment    @ 0x8263AD78  randomly force one attached part to detach
//   UpdateSpinningDetachment    @ 0x8263A748  hinge a part that is spinning too fast
//   DetachPart                  @ 0x826307D0  promote an IK part to a PhysicalBodyPart + notify
//
// CALL GRAPH (within this group + into homed siblings):
//   Update                  -> CheckForForcedDetachment, UpdateSpinningDetachment
//   UpdateIKAndLocators     -> CheckForDetachment
//   CheckForDetachment      -> IKBodyPart::CheckForDetachment, DetachedPartManager::TestJointForBreaking,
//                              DetachPart
//   CheckForForcedDetachment-> GetNonDetachedJointedPart, IKBodyPart::GetTagPoint, DetachPart
//   UpdateSpinningDetachment-> GetNonDetachedJointedPart, IKBodyPart::GetTagPoint, DetachPart
//   DetachPart              -> DetachedPartManager::MakePart, PhysicalBodyPart::{GetIKPartIndex,
//                              SetJoinedToVehicle,AddToSim}, IKBodyPart::{GetTagPoint,SetActiveJointIndex,
//                              GetActiveJointSpec}, the detached-part notification emit
//
// ============================ MODELLED-vs-ASM (read before editing) ============================
// Same conventions as the committed sibling slices (BrnDeformableObject.cpp / BrnPhysicalBodyPart.cpp
// / BrnDeformationSensor.cpp): VMX128 vector math is modelled lane-by-lane in scalar f32; control
// flow / branches / early-outs / call order / named-member stores / asserts are reproduced EXACTLY.
// Asserts are NON-GATING tripwires (BeginAssert/FireAssert/EndAssert == one CGS_ASSERT; execution
// continues past a failed assert, so the C++ falls through identically). Assert message strings are
// the asm FireAssert strings with the original file/line stripped per project rule.
//
// ---- console byte-offset -> frozen-header member map (this group's asm) -----------------------
// The asm indexes the object by 32-bit console byte offset. Several accesses appear scaled by the
// pointer element type Hex-Rays inferred (a _DWORD* index scales by 4, an __int16* index by 2). The
// unambiguous members below are reached BY NAME; the host recomputes the addresses, so semantic
// parity is exact even though the absolute host offsets differ:
//   +25380 (16*part)  maIKParts[part]              (IKBodyPart, stride 16)
//   +25388            maIKParts[part].mpSpec        -> spec fields: +452 GetNumberOfJoints,
//                                                      +456 (joint-link gate), +472 GetNumberOfTagPoints,
//                                                      +476 GetPartType
//   +26180 (part)     maPartStates[part]            (u8 EPartState)
//   +26232            miNumIKBodyParts              (s32 live IK-part count; loop bound)
//   +26236 (count)    mau8PhysicalBodyPartPoolIndex (u8[]; appended at mi16NumPhysicalParts)
//   +26286            mi16NumPhysicalParts          (s16; <20 cap; post-incremented on detach)
//   +26288            mi16NumHingedParts            (s16; ++ when hinged, -- when a hinged part comes off)
//   +26290            mu16DeformableObjectIndex     (u16; passed to MakePart)
//   +26384            mHandlingBodyID               (RigidBodyId; entity-id source for the notify/print)
//   +26388            mGlobalEntityId               (EntityId; passed to MakePart)
//   +6476 (deref)     mVehicleBody attached body    -> +1808 "is simulating" flag, +96 angular velocity
//   +3904             mAngularVelocitySum           (VecFloat; the per-frame spin accumulator)
//   +3920..3923       mu8WheelTagPointIndices[4]    (u8; reset to 0xFF when the matching panel detaches)
//
// ⭐⭐⭐ RE-HOMED 2026-08-27 (detach wave) -- ALL FOUR OF THIS FILE'S "LAYOUT-DERIVED" MEMBER
// IDENTIFICATIONS WERE WRONG, AND TWO OF THEM WERE KILL SWITCHES.
//
// The bool block was re-derived from the DecFIGS DWARF member ORDER (BrnDeformableObject.h:219-264)
// and anchored on four asm-proven offsets; the arithmetic closes EXACTLY, and it only closes if
// EGlassState is 4 bytes wide (it is: `enum EGlassState : s32`). That exactness is the proof:
//   +26396 mfNoDamageTimer  f32   [asm: Update `*(+26396) -= step`]
//   +26400 miNumAttachedExhausts  s16   [asm: the `lhz r11,0x6720(r31)` >1 test below]
//   +26402 mbActive · +26404 mCullGroup (4-aligned)
//   +26408 mbHasDeformedThisFrame · +26409 mbIKUpdateRequired  [asm: Update `*(+26409) |= *(+26408)`,
//          and Update RETURNS *(+26409)]
//   +26410 mbDoSweptSphereTests · +26411/12 bonnet · +26413 mbForceWheelsToDetach
//   +26414 mbShowtimeShunting · +26415 mbDontPlayGlassPaneEffects · +26416 mbResetDeformationNextUpdate
//   +26417 mi8NumPartsToForceHinging  s8 · +26420 maGlassPaneStates[10] (40 B, ends 26459)
//   +26460 meAbsorptionSet  u32
//
// | offset | this file USED to say  | TRUTH                    | what the error did                  |
// |--------|------------------------|--------------------------|-------------------------------------|
// | +26409 | mbForceWheelsToDetach  | mbIKUpdateRequired       | ⛔ KILL SWITCH. NOTHING in the tree  |
// |        |                        |                          | ever writes mbForceWheelsToDetach,   |
// |        |                        |                          | so arm A of CheckForDetachment was   |
// |        |                        |                          | permanently closed. mbIKUpdateRequired|
// |        |                        |                          | is set on every deforming frame -- and|
// |        |                        |                          | UpdateIKAndLocators ASSERTS it        |
// |        |                        |                          | immediately before calling here.      |
// | +26400 | mi8NumPartsToForceHinging | miNumAttachedExhausts | the "don't shed the last one" guard  |
// |        |                        |                          | read the wrong counter -- and aliased |
// |        |                        |                          | the +26417 budget onto the same byte. |
// | +26417 | KI_MAX_PHYSICAL_PARTS (20)| mi8NumPartsToForceHinging | ⛔ POLARITY INVERTED. `20 - hinged  |
// |        |                        |                          | > 0` is ~always TRUE, so once the     |
// |        |                        |                          | MakeDetachedPart forward went live    |
// |        |                        |                          | CheckForForcedDetachment would have   |
// |        |                        |                          | force-hinged a random panel EVERY     |
// |        |                        |                          | frame. The real budget is ~always 0.  |
// | +26460 | "all parts detached", derived | meAbsorptionSet != 4 | the outer gate means "not          |
// |        | from mi16NumPhysicalParts vs  | (E_ABSORPTIONSET_    | INVINCIBLE", not "not fully shed".  |
// |        | miNumIKBodyParts              |  INVINCIBLE)         | asm: `lwz r11,26460; cmpwi 4; beq`. |
//
// ⭐⭐ WHY THIS STAYED INVISIBLE: three different TUs of ONE class gave three different
// identifications of byte +26409 (here, _Lifecycle.cpp:791, and the correct one in _Update.cpp).
// No link and no gate can see that -- every spelling compiles, links and produces a plausible
// "nothing detached". [[shadowing-redeclarations]]-adjacent, but strictly worse.
//
// The remaining genuinely layout-derived (not byte-proven) identification in this file is
// IKBodyPartSpec +456, reached through GetMeshId() -- see DetachPart's own FLAG.
//
// FLAGGED-0 PLACEHOLDERS (rodata NOT in the per-function exports -- NEVER fabricated):
// ⭐ RECOVERED 2026-08-27: KF_ANGULAR_VELOCITY_DECAY (0.99), KF_ANGULAR_VELOCITY_FOR_DETACHMENT
// (8.0) and KB_ALLOW_RANDOM_PART_DETACHMENT (true) -- see the constant block below for the
// initialiser addresses and how the two float roles were pinned by USE ORDER rather than guessed.
// STILL FLAGGED here:
//   * the vexptefp/vlogefp Chebyshev polynomial coefficient rows (&unk_82014A?0) the asm uses to
//     refine 2^x / log2(x) for the decay -- carried as a documented exp()/log() model. That is a
//     precision difference on a converging series, not a behaviour difference.
// The decay/threshold SHAPE (decay the accumulator, compare its magnitude to the threshold, and on
// over-threshold pick + hinge a random still-attached part) is exact, and now so are its numbers.
//
// ⭐⭐⭐ 2026-08-27 (detach wave) -- THE TWO PROVISIONAL FREE HOOKS ARE GONE.
// The banner that used to stand here said "the detached-part manager + notification queue are NOT
// homed in-tree", and the two hooks below it returned nullptr / false unconditionally. BOTH real
// bodies were already bodied AND mounted the whole time:
//   * DetachedPartManager::MakePartPhysical @0x82626E30 -- BrnDetachedPartManager.cpp:133
//   * DetachedPartManager::TestJointForBreaking @0x8260E3C0 -- bodied 2026-08-27 in the same TU,
//     27 instructions, a pure forwarder into PhysicalBodyPart::TestJointForBreaking @0x8260C0F8
//     (also long since bodied + mounted). The old gate's banner claimed "@0x825E??? (PS3 0x761F2C,
//     401)" -- wrong address, wrong size. [[unnamed-sub-bodies-and-env-faults]].
// Both are now called BY NAME through lpPartMgr. The hooks' only reason to exist was an ODR type
// fork on the OutputBuffer seat (see the note at the top of BrnPhysicalBodyPart.h); with the PS3
// mangles applied the whole chain carries BrnPhysics::PhysicsModuleIO::OutputBuffer* and the
// forwards type-check directly.
// ⭐ EmitDetachedPartNotification IS NO LONGER A HOOK (2026-08-27, detach-2 wave) -- the hook and
// its declaration are DELETED, not bodied. Its signature was itself a fabrication: a `const void*
// lpEventBlob` standing in for a NAMED 32-byte record with three named fields
// (Deformation::DetachedPartNotificationEvent). Both console sites build that record inline and
// AddEventSafe it onto the deformation output interface's +0x3A0 queue -- the offset
// BrnDeformationOutputInterface.h:77 already committed -- and the two call sites now do the same.
// See the banner at this file's own emission site for the field-by-field asm cites.
// ⚠️ WHAT IT DOES *NOT* BUY, said plainly: NOTHING IN THIS TREE READS THAT QUEUE. Only
// Construct / Clear / Append touch it. The notification is a GAMEPLAY/AUDIO signal (its PS3 consumers
// are BrnSound::Logic::Collision::InputCollision / CollisionStateManager::ImportContactSpies), so
// this is the hook crash audio will hang off once BrnSound's side lands -- it is not audio. The
// VISIBLE detached part is driven by DetachedPartRenderEvent out of DetachedPartManager::
// OutputEvents, which is live and unaffected.

// ---- notes carried over from BrnDeformableObject_Contacts.cpp (folded into this file) ----
// ---- the world-contact-generation closure (2026-08-27, detach-3 wave) --------------------------
// Every one of these was listed by the retired banner as an "opaque forward-declared type" or an
// "unresolved external". All are real, committed headers today.


// =====================================================================================================
// BrnPhysics::Deformation::DeformableObject -- CONTACT-GENERATION group.
//
// Four functions that feed the penetration / collision pipeline:
//
//   * GetVehicleWorldRestitution        @0x825E0C78  -- combined restitution for a vehicle-vs-world
//                                                       contact (consulted by ApplyCarWorldImpulse).
//   * AddContactsToPenetrationSolver    @0x82609F98  -- push every deformation sensor's stored contacts
//                                                       into the shared penetration solver.
//   * DoBodyPartWorldContactGeneration  @0x82609278  -- build world contacts for the detached / hinged
//                                                       body parts (primitive-vs-triangle collision).
//   * DoDetachedWheelWorldContactGeneration @0x82609878 -- the same, for detached wheels.
//
// Member-offset map recovered from the X360 ARTIST.XEX asm (BrnDeformableObject.cpp), pinned BY NAME
// onto the frozen header members:
//   this+6368  -> mpDeformationSpec      (spec+1618 == mu8NumDeformationSensors; GetNumSensors()-4)
//   this+6476  -> mVehicleBody's attached VehiclePhysics  (mVehicleBody.GetVehiclePhysics())
//   this+6480  -> maDeformationSensors[] (stride 432 == sizeof(DeformationSensor))
//   this+26180 -> maPartStates[50]       (per-part EPartState)
//   this+26236 -> mau8PhysicalBodyPartPoolIndex[50]
//   this+26286 -> mi16NumPhysicalParts   (GetNumPhysicalParts())
//   this+26288 -> mi16NumHingedParts     (GetNumHingedParts())
//   this+26384 -> mGlobalEntityId        (GetGlobalEntityId())
//
// ⭐⭐⭐ 2026-08-27 (detach-3 wave): THE TWO Do*WorldContactGeneration BODIES ARE REAL. The banner that
// stood here -- "almost every callee is an opaque forward-declared type with NO accessors, so the inner
// contact-emission cannot be reconstructed BY NAME without fabricating callee signatures" -- was TRUE
// when it was written (2026-07, wave 4) and had gone STALE in the helpful direction. Re-measured this
// wave, every single named blocker it lists now has a real, committed home:
//   PrimitivePairListBuilder + Prepare/AddPrimitive(Box*)/AddPrimitive(Cylinder*)  wave Q6, 2026-08-19
//     (sub_82814570 and sub_82814678 are those two AddPrimitive overloads, not unknowns)
//   BaseCollisionGenerator::CollidePrimitiveListAgainstTriangleList                wave Q6, 2026-08-19
//   BaseCollisionGenerator::AddPrimitiveListWithTriangleListToStream               wave Q6, 2026-08-19
//   TriangleList + CheckAlignment/ValidateTriangles                                CgsTriangleList.h
//   TriangleCacheInterface::GetCache / ::GetNumCachedTriangleBatches               CgsSceneManagerIO_TriangleCache.h
//   ContactGenList::AddEntry                                                       BrnContactGenerationList.h
//   DetachedWheelManager::GetWheel(EntityId, s32)                                  == the asm's sub_825E8308
//   PhysicalBodyPart::GetBoundingBox / PhysicalWheel::GetCylinder                  the two primitive sources
// ⚠️⚠️ WHAT WAS ACTUALLY BLOCKING was not opacity, it was TWO PHANTOM TYPES in the DECLARATION:
// `CgsPhysics::CollisionGenerator` and `InTriangleCacheInterface` had no definition anywhere and no
// possible definition, so these methods' mangled names could never be produced by any caller. Both are
// retyped to their real homes in BrnDeformableObject.h this wave; see the evidence block there.
// ⇒ THE LESSON, recorded because it cost this chain a month: a "cannot be reconstructed" note names a
// set of blockers, and that set expires silently. Ask WHEN it last ran before believing it.
//
// The bodies below are transcribed call-for-call from the X360 asm
// (.ida-exports/BURNOUT_X360_ARTIST.XEX/0x82609278.json, 384 insns, and 0x82609878.json, 156), with the
// register/argument mapping read out of the raw `assembly`, not the allocation-failed pseudocode.
// GetVehicleWorldRestitution and AddContactsToPenetrationSolver were already real.
// =====================================================================================================

// File-scope tuning rows of the original BrnDeformableObject.cpp (DWARF :44..:73, namespace ::). ARTIST's CRT table
// registers each one, in this order, in slots 0x82CD1898..0x82CD18E0 (slot / initialiser <- source float -> .bss row);
// the value is the float the initialiser loads, every row is `VecFloat(float)` (40 bytes: lfs, lvlx, vspltw, stvx128). DWARF marks none
// of them extern, so the non-const ones are static.
static VecFloat KVF_SHOWTIME_RESTITUTION(1.10000002f);                       // :44 0x82CD1898 0x82C5D3B8 <- flt_82004A1C -> unk_82FB8260  (GetVehicleWorldRestitution)
static VecFloat KVF_Y_COMPONENT_BIG_BOUNCE_MIN(0.5f);                        // :45 0x82CD189C 0x82C5D3E0 <- flt_82001DA0 -> unk_82FB7FF0  (GetVehicleWorldRestitution)
static VecFloat KF_SHOWTIME_BOUNCE_BOOST_SCALE(2.0f);                        // :46 0x82CD18A0 0x82C5D408 <- flt_82001D9C -> unk_82FB81E0  (ApplyCarWorldImpulse)
static VecFloat KF_SHOWTIME_HIT_BY_PLAYER_CAR_IMPULSE_SCALE(30.0f);          // :47 0x82CD18A4 0x82C5D430 <- flt_82004F5C -> unk_82FB82F0  (ApplyCarCarImpulse)
static VecFloat KF_SHOWTIME_MIN_WORLD_BOUNCE_POWER(8.0f);                    // :48 0x82CD18A8 0x82C5D458 <- flt_82004C88 -> unk_82FB9E80  (ApplyCarWorldImpulse)
static VecFloat KF_SHOWTIME_MIN_VEHICLE_BOUNCE_POWER(1.5f);                  // :49 0x82CD18AC 0x82C5D480 <- flt_820945DC -> unk_82FB9E40  (ApplyCarCarImpulse)
static VecFloat KF_SHOWTIME_MIN_VEHICLE_BOOST_POWER(2.79999995f);            // :50 0x82CD18B0 0x82C5D4A8 <- flt_8200C6B8 -> unk_82FB8210  (ApplyCarCarImpulse)
static VecFloat KF_SHOWTIME_HIT_CAR_DEFORM_SCALE(0.100000001f);              // :51 0x82CD18B4 0x82C5D4D0 <- flt_82004014 -> unk_82FB8080  (ApplySensorImpulse)
static VecFloat KF_SHOWTIME_TRAFFIC_DEFORM_SCALE(15.0f);                     // :52 0x82CD18B8 0x82C5D4F8 <- flt_820047C4 -> unk_82FB8010  (ApplySensorImpulse)
static VecFloat KF_SHOWTIME_PLAYER_CAR_HIT_IMPULSE_SCALE(0.100000001f);      // :53 0x82CD18BC 0x82C5D520 <- flt_82004014 -> unk_82FB9B90  (ApplyCarCarImpulse)
static VecFloat KF_SHOWTIME_MIN_VEHICLE_MASS_SCALE(0.75f);                   // :54 0x82CD18C0 0x82C5D548 <- flt_82004018 -> unk_82FB7F70  (ApplyCarCarImpulse)
static VecFloat KF_SHOWTIME_MAX_VEHICLE_MASS_SCALE(1.5f);                    // :55 0x82CD18C4 0x82C5D570 <- flt_820945DC -> unk_82FB8040  (ApplyCarCarImpulse)
static VecFloat KF_SHOWTIME_BIG_IMPACT_MAGNITUDE(2000000.0f);                // :56 0x82CD18C8 0x82C5D598 <- flt_8209D734 -> unk_82FB81F0  (ApplyCarCarImpulse)
static VecFloat KVF_AFTERTOUCH_FRICTION_COEFF(0.0f);                         // :59 0x82CD18CC 0x82C5D5C0 <- flt_82001CC0 -> unk_82FB9D40  (ApplySensorImpulse)
static VecFloat KVF_CRASH_FRICTION_COEFF(0.899999976f);                      // :60 0x82CD18D0 0x82C5D5E8 <- flt_82005450 -> unk_82FB7F50  (ApplySensorImpulse)
static VecFloat KVF_WORLD_CRASH_NORMAL_FRICTION_COEFF(5.0f);                 // :61 0x82CD18D4 0x82C5D610 <- flt_8200426C -> unk_82FB8060  (ApplySensorImpulse)
static VecFloat KVF_CAR_CRASH_NORMAL_FRICTION_COEFF(20.0f);                  // :62 0x82CD18D8 0x82C5D638 <- flt_8208F9D4 -> unk_82FB8300  (ApplySensorImpulse)
const VecFloat KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE(100.0f);         // :65 0x82CD18DC 0x82C5D660 <- flt_820049E0 -> unk_82FB8070  (OutputWheelData, UpdateAndOutputJointStates, Update)
const VecFloat KVF_SCRATCH_COEFF(0.000150000007f);                    // :73 0x82CD18E0 0x82C5D688 <- flt_8209D738 -> unk_82FB8330  (ApplySensorImpulse)

namespace BrnPhysics
{
namespace Deformation
{

    // :87 / :88 -- the two angular-velocity tunables UpdateSpinningDetachment reads and the deformation debug component edits.
    // ARTIST slots 0x82CD18E4 / 0x82CD18E8 (initialisers 0x82C5D6B0 / 0x82C5D6D8 splat a rodata float into the 16-byte rows
    // 0x82FB9AA0 / 0x82FB9BA0: VecFloat(const float&): stfs, lvlx, vspltw), and the debug callback stores them through
    // VecFloat::operator=(float) (0x825B9790).
    VecFloat KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT(8.0f);   // :87 0x82CD18E4 0x82C5D6B0 <- flt_82004C88
    VecFloat KF_ANGULAR_VELOCITY_DECAY(0.99000001f);               // :88 0x82CD18E8 0x82C5D6D8 <- flt_820224B0

    namespace vpu = rw::math::vpu;

    // ARTIST bounce constants: the showtime rows are the file-scope VecFloat globals at the top of this file.
    static const f32 KF_BOUNCE_MASS_FACTOR = 0.00066666666f; // flt_8209AF58 = 1/1500
    static const u8 KU_TRAFFIC_ENTITY_OWNER = 2; // mGlobalEntityId owner byte

    // ApplyCarWorldImpulse's showtime rows (ARTIST image, 2026-09-05, not the PS3 initializer; findinit.py names the writer thunk,
    // ppcdis.py reads the float it copies): unk_82FB81E0 <- 0x82C5D408 <- flt_82001D9C == 2.0 is KF_SHOWTIME_BOUNCE_BOOST_SCALE,
    // unk_82FB9E80 <- 0x82C5D458 <- flt_82004C88 == 8.0 is KF_SHOWTIME_MIN_WORLD_BOUNCE_POWER (both file-scope, DWARF :46 / :48).

    // Namespace tuning objects edited by DeformationDebugComponent.  Values are the shipped
    // ARTIST data at 0x82F2A33C/0x82F2A340/0x82F2A346.
    f32  kfNormalImpulseScale = 0.0500000007f;
    f32  kfFrictionImpulseScale = 0.0199999996f;
    bool kbAllowDriveTimeDeformation = true;
    extern bool kbAllowDeformationDebug;

    namespace
    {
        // The 0.01-style normal/limit tolerance the apply's magnitude gate compares against (the asm's
        // vcmpgtfp against the splatted zero / the FLAGGED limit rows). Carried at the recovered shape.
        const f32 KF_APPLY_EPSILON = 0.0099999998f;

        // ApplySensorImpulse walks the six signed body axes (E_NEXT_SENSOR_DIRECTION 0..5) building a
        // per-direction unit vector (the switch at 0x82607BAC). KI_NUM_APPLY_DIRECTIONS == 6.
        const s32 KI_NUM_APPLY_DIRECTIONS = 6;

        // FLAGGED-0 PLACEHOLDERS for the friction / limit / scale rows the resolved world impulse is
        // shaped by after GetImpulsesFromLocalImpulse (&unk_82FB95C0 / &unk_82FB8330 / &unk_82FB9D30).
        // Honest zeros (NEVER fabricated); the per-lane clamp/scale SHAPE is exact, the values inert.
        // ⭐ RECOVERED 2026-08-03 (static-init splats). The friction scale is tiny (1.5e-4) and the
        // clamp is 1000, which is why the pair reads as "scale hard down, then bound".

        // ⭐ RECOVERED 2026-08-24 (deform-land wave, P4) -- the ApplySensorImpulse block-5 scale
        // rows, each from its static-init writer (headless idat decode):
        // (unk_82FB9D40 -- the not-showtime bank row -- initialises to splat(0.0) @82C5D5C0;
        //  spelled as a zero literal at the select site.)

        // ⭐ RECOVERED 2026-09-03 (drive-spine 1:1 audit) -- the ApplySensorImpulse block-(2b)
        // SHOWTIME MAGNITUDE rows. Both read 0x00000000 in the image (the silent-zero family);
        // their CRT writers were found by sweeping .text for the `lis/@l` pair that materialises
        // each address, then disassembling the thunk:
        //     0x82C5D4D8  lfs f0, flt_82004014 (0.1)  ; vspltw ; stvx128 -> unk_82FB8080
        //     0x82C5D4F8  lfs f0, flt_820047C4 (15.0) ; vspltw ; stvx128 -> unk_82FB8010
        // The strength-fade clamp bounds, plain .rdata scalars held in f30/f31 across the whole
        // function (0x82607AD0 / 0x82607AE0):
        const f32 KF_SHOWTIME_STRENGTH_FADE_MIN = 0.5f;  // flt_82001DA0 (f30)
        const f32 KF_SHOWTIME_STRENGTH_FADE_MAX = 1.5f;  // flt_820945DC (f31)

        // ⭐⭐ RECOVERED 2026-08-15 (walls leg 8) -- the DRIVE-TIME DEFORMATION budget row,
        // &unk_82FB9520. Dynamic-init (zero in the image); initialiser @0x82C5D818..0x82C5D83C loads
        // flt_82004744 == 0.2, splats it (vspltw v0,v0,0) and stores the row. ApplySensorImpulse block
        // (3) writes it into BOTH mvfAllowedCompressionFactor (+0x90) and mvfMaximumAllowedAbsorption
        // (+0xA0) for an ordinary, non-crash contact. See the long note at the select below: carrying
        // this as a zero was what made an ordinary world contact bank no momentum at all.

        // The `kbAllowDriveTimeDeformation` byte the select tests (`lbz r10, 0x82F2A346` @0x826079E4).
        // ⭐ The shipped X360 image has it SET (byte == 0x01), so the live console path is the row
        // above; the zero arm is the console's own deformation-disabled build option.
        //
        // ⭐⭐⭐ RELEASED 2026-08-16 (walls leg 9) -- the divergence is RETIRED and the flag now carries
        // the console's own shipped value. Leg 8 held it false for ONE stated reason: with the chain
        // forward gated, absorbing would delete momentum instead of transferring it. Leg 9 found and
        // fixed what the gate was really standing on (five dropped `ImpulseParams` stores, chiefly
        // `mpImpulsePasser` -- see BrnDeformableObject.cpp and BrnDeformationSensor.cpp), so the two
        // flags were flipped TOGETHER exactly as leg 8 prescribed. This is no longer a divergence:
        // the shipped X360 image's byte at 0x82F2A346 is 0x01 and so is this.
        // The two part-type ids whose driven points are skinned through the BOX-CLAMPED path
        // (UpdateSkinningOffsetsWithinBox) -- the asm's `v23 == 24 || v23 == 25` GetPartType test.
        // ⭐⭐ NAMED CORRECTLY 2026-09-05 (detach wave): 24/25 are the LEFT AND RIGHT SILLS (rocker
        // panels), NOT the "bonnet / boot" every comment in this file used to call them. Read off
        // PUSMC01's own shipped StreamedDeformationSpec (tools/re/deform_rowmap.py --parts): type 24
        // spans x[+0.780,+0.802] y[-0.551] z[-0.916,+0.746] and type 25 the mirror at
        // x[-0.840,-0.808] -- a narrow strip at the car's LOWEST y, at the extreme left/right edge,
        // running fore-aft between the wheel arches. The bonnet and boot are types 3 and 4
        // (x[-0.60,+0.60] y[+0.10,+0.21] z[+0.62,+2.19], and z[-2.29,-1.73]). The identity matters
        // twice over: these two are also the ONLY detachable parts on the car with ZERO joints and a
        // finite detach threshold, which makes them the only parts that can leave as a FREE BODY
        // through DeformableObject::CheckForDetachment's arm A -- everything else the console hinges
        // first (see BrnDeformableObject_Detach.cpp).
        // FLAG: the EBodyParts enum only homes
        // E_BODY_PART_INVALID, so these are the raw part-type constants the asm compares against.
        const s32 KI_BODY_PART_BOX_CLAMPED_A = 24;
        const s32 KI_BODY_PART_BOX_CLAMPED_B = 25;

        // The takedown/showtime game-mode selector the apply's crash latch + budget gate test (the asm's
        // `HIBYTE(this+26384) == 2`, via GetHandlingBodyIdHighByte()). Same constant the bounce path uses.
        const u8 KU_GAMEMODE_BOUNCE_ELIGIBLE = 2;

        // FLAGGED-0 PLACEHOLDER for the UpdateSkinningOffsets clamp-box inflation row (&unk_82FB9550 in
        // the asm: the per-lane margin subtracted from the body suspension-extent min and added to the
        // max to build the SILL WithinBox clamp). No recoverable XEX symbol -- honest zeros
        // (NEVER fabricated); the box-construction SHAPE (min = ext - row, max = ext + row) is exact,
        // the inflation stays inert until the rodata lands.
        // ⭐ RECOVERED 2026-08-03. Note this one is NOT a splat: the initialiser @82C5D97C builds
        // {flt_82004014 (0.1), 0, 0, 0}, i.e. only the X lane carries the margin. A splat would have
        // inflated all three axes; the console inflates one.
        // Lazy runtime vectors at 0x82FBA240, 0x82FBA230 and flag word 0x82FBA250.
        Vector3 sTangentialScale;
        Vector3 sTangentialReciprocalScale;
        u32 sTangentialScaleFlags;
    }

    // -------------------------------------------------------------------------------------------------
    // Module-scope perf-monitor handle ids (asm .bss dword_82F2A348..0x36C). These are the integer
    // handles CgsDev::PerfMonCpu::AddMonitor returns; the per-stage Update/Render code reads them back.
    // Names taken verbatim from the asm FireAssert expression strings. NOT DeformableObject members.
    // -------------------------------------------------------------------------------------------------
    // ⚠️⚠️ DEFINED IN BrnDeformationConstructShims.cpp, NOT HERE (2026-08-03, task #116). They used
    // to be `static s32 ... = -1;` in this file, alongside the three ConstructXPerformanceMonitors
    // bodies that seed them. Those three registrations had to be split out so that
    // DeformationManager::Construct -- and therefore PhysicsModule::Construct, which was a live
    // empty stub -- could link without mounting this TU's whole Update/Render closure. Leaving these
    // `static` would have given the shim its own private copy: the shim would register into that
    // copy while the thirty-three read sites BELOW kept reading -1 forever. That is the silent-drop
    // stub failure class exactly. EXTERNAL linkage, one definition, either TU can be mounted.
    extern s32 siSortContactsPerfMon;         // dword_82F2A348
    extern s32 siSolveContactsPerfMon;        // dword_82F2A34C
    extern s32 siUpdateWheelsAndGlassPerfMon; // dword_82F2A350
    extern s32 siUpdateSweptSpherePerfMon;    // dword_82F2A354
    extern s32 siUpdateWorldSpheres;          // dword_82F2A358
    extern s32 siCheckDetaching;              // dword_82F2A35C
    extern s32 siUpdateSkinningOffsets;       // dword_82F2A360
    extern s32 siUpdateIK;                    // dword_82F2A364
    extern s32 siUpdateSuspensionIK;          // dword_82F2A368
    extern s32 siUpdateLocators;              // dword_82F2A36C

    // The "deformation parts enabled" debug flag the asm tests (byte_82F2A345). FLAG: real home is a
    // debug-menu global not in-tree; carried as an honest file-static (default: parts enabled == true,
    // i.e. the non-degenerate path the asm takes when the flag is set).
    static const bool gbDeformationPartsEnabled = true;   // FLAG: byte_82F2A345

    // Wheel-tag body-part selectors used by PrepareIKPart's switch on the part's GetPartType(). These
    // are the asm switch keys; the placeholder EBodyParts enum has no named enumerators, so the keys
    // are the literal part-type codes. FLAG: rename to the EBodyParts enumerators when they are
    // recovered (front-left wheel arch / front-right / rear-left / rear-right / front-pair / rear-pair).
    enum { E_BODY_PART_WHEEL_FL = 0x30, E_BODY_PART_WHEEL_FR = 0x31,
           E_BODY_PART_WHEEL_RL = 0x32, E_BODY_PART_WHEEL_RR = 0x33,
           E_BODY_PART_WHEEL_REAR_PAIR = 0x82, E_BODY_PART_WHEEL_FRONT_PAIR = 0x83 };
    namespace
    {
        // -------------------------------------------------------------------------------------
        // RECOVERED rodata (history kept because the zeros here were NOT inert -- see the ⚠️ below):
        // the two per-pane displacement thresholds the smash-state
        // machine compares the summed squared control-point displacement against. The asm loads a
        // full vec4 from each, multiplies it by the visible 4.0 scale (lane 0 is the live compare),
        // and runs a vcmpgtfp. Shape (a 16-byte vec4 threshold) is authoritative; the numeric bytes
        // are NOT in the exports and are carried as honest zeros -- NEVER fabricated. NOTE: with a zero
        // threshold the strict-greater (vcmpgtfp) compare OVER-triggers -- ANY positive displacement
        // crosses the band -- so this is NOT inert; it is a placeholder-rodata side effect that resolves
        // only when the real threshold bytes are recovered.
        //   &unk_82FB9BC0 -> the SMASH band (intact/cracked -> smashed transition)
        //   &unk_82FB9AD0 -> the CRACK  band (intact -> cracked transition)
        // ⭐ RECOVERED 2026-08-03, and the pair corroborates its own reading: both initialisers are
        // SELF-SQUARES. unk_82FB9BC0 @82C5DA38 splats unk_82FB9650 * itself (0.05^2 = 0.0025) and
        // unk_82FB9AD0 @82C5DA80 splats unk_82FB9DF0 * itself (0.001^2 = 1e-06). That two independent
        // thresholds are both squares of the two SendGlassUpdateEvents remap constants confirms the
        // compare is against a SQUARED displacement, exactly as the block comment claims.
        // ⚠️ The zeros were the opposite of inert: a strict-greater compare against 0 fired on ANY
        // positive displacement, so glass went straight to cracked/smashed on the first contact.
        // DWARF BrnDeformableObject.cpp:2906..:2909, in this order: the four file-scope glass-pane displacement bands. Each *_SQ is the self-square of
        // its base (dyn-init thunks 0x82C5DA38 / 0x82C5DA80: lvx the base, vmulfp128 v0,v0,v0, stvx).
#define CGS_ARTIST_BRNDEFORMATIONOUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"
#define CGS_ARTIST_BRNPHYSICALBODYPART_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnPhysicalBodyPart.h"
        // ⭐ THE REMAP IS TRANSCRIBED (2026-09-06). It was carried as an honest zero for two waves
        // because the CODE, not the numbers, was missing. Decoded operand by operand out of
        // SendGlassUpdateEvents' `if (state == CRACKED)` arm (the vrsqrtefp/vrefp block), reading
        // classic vmaddfp/vnmsubfp/vsel in RAW FIELD ORDER D,A,B,C:
        //     vrsqrtefp v13,v12                ; r0   = rsqrt_est(maxDispSq)
        //     vcmpeqfp  v4, v8, v12            ; mask = (maxDispSq == 0)          <- the zero guard
        //     vcfsx     v5, v10, 1  / v0,v10,0 ; 0.5  /  1.0   (from vspltisw v10,1)
        //     vmulfp128 v2, v13, v13           ; r0^2
        //     vnmsubfp  v7, v12, v0, v2        ; 1 - maxDispSq*r0^2       (D = B - A*C)
        //     vmulfp128 v5, v13, v5            ; 0.5*r0
        //     vmaddfp   v13, v5, v13, v7       ; r1 = r0 + 0.5*r0*(1 - x*r0^2)    (D = A*C + B)
        //     vmulfp128 v13, v12, v13          ; x*r1 == sqrt(maxDispSq)
        //     vsel      v7, v13, v8, v4        ; (x == 0) ? 0 : sqrt(x)   (D = C ? B : A)
        //     vsubfp    v11, v0, v9            ; SPAN     = 0.05 - 0.001
        //     vrefp/vnmsubfp/vmaddfp x2        ; 1/SPAN, two Newton refines
        //     vsubfp    v12, v7, v9            ; sqrt(maxDispSq) - 0.001
        //     vmulfp128 v13, v13, v12          ; t = (sqrt(maxDispSq) - 0.001) / SPAN
        //     vmaxfp/vminfp v8 / v0            ; clamp01(t)
        //     vsubfp/vmulfp128/vsubfp          ; 1 - (1 - clamp01(t))^2
        // so the whole thing is a LINEAR RAMP in displacement DISTANCE across the band, eased out.
        //
        // ⭐⭐ IT CORROBORATES ITSELF, and that is why it can be landed without inventing anything:
        // the two remap endpoints are EXACTLY the two state-machine band edges. UpdateGlassSmashedState
        // compares against unk_82FB9AD0 == unk_82FB9DF0^2 == 0.001^2 (crack) and unk_82FB9BC0 ==
        // unk_82FB9650^2 == 0.05^2 (smash) -- the dyn-init thunks at 0x82C5DA38 / 0x82C5DA80 are
        // literally `lvx128 the constant; vmulfp128 v0,v0,v0; stvx128 the threshold`. A pane is
        // CRACKED exactly while its displacement sits between 1 mm and 5 cm, and the crack amount
        // ramps 0 -> 1 across exactly that interval. Two independently recovered pairs of numbers
        // meeting at the same two edges is not a coincidence a fabricated formula could produce.
        // (Aggregate differs by design: the state machine sums the four corners' squared displacement
        // and scales the threshold by 4 -- i.e. compares the MEAN; the remap takes the MAX corner.)

        // -------------------------------------------------------------------------------------
        // Console byte offsets the X360 image indexes through raw pointer arithmetic. They hold on
        // the 32-bit console; on the x64 host the absolute offsets do NOT all reproduce, but the
        // STRIDES + relative offsets the serialisers walk are faithful. Used only where the target
        // struct interior is not (yet) homed -- the homed members are reached BY NAME.
        // -------------------------------------------------------------------------------------
        // DeformableObject member offsets (console).
        // ⛔⛔ X360 VALUES -- REFERENCE ONLY, NEVER IN HOST POINTER ARITHMETIC (2026-09-06, glass
        // wave). maTagPoints and maDrivenPoints are homed BY-VALUE members, and EVERY OTHER reader
        // in the tree already spells them `maTagPoints[i]` / `maDrivenPoints[i]`. This file was the
        // last holdout: SIX reads used `this + 15120 + 32*i` / `this + 19232 + 48*i` -- the tag and
        // driven pair inside each of UpdateGlassSmashedState and SendGlassUpdateEvents, plus one
        // wheel-tag read in each of OutputState and GetWheelTagPoints -- and BOTH the
        // seat and the stride are wrong on x64. ⭐ MEASURED, run glassfix_A, printed by the
        // [glassspec] probe below out of the live object:
        //       host tagSeat 16832 stride 48   drivenSeat 22992 stride 64
        //     (console          15120       32              19232       48)
        // The seats are out by 1,712 and 3,760 bytes -- mLocatorData, mImpulsePasser, mVehicleBody
        // and maDeformationSensors[20] all sit between `this` and maTagPoints and all contain
        // pointers -- and the strides are out by 50% and 33% (TagPoint is {Vector3, 3 ptrs, f32}:
        // 32 bytes on a 32-bit console, 48 here; IKDrivenPoint 48 -> 64). For the highest live tag
        // index the old expression missed by 3.3 KB, i.e. it read a DIFFERENT MEMBER; the glass
        // pair then took *(element+16) as a TagPointSpec* and DEREFERENCED it. Kept below purely as
        // the figures for reading the asm, exactly like KU_SENSOR_ARRAY_OFFSET /
        // KU_VEHICLE_PHYSICS_PTR.
        static const u32 KU_TAG_POINT_ARRAY_OFFSET   = 15120;  // reference only -- &maTagPoints[0]  (console stride 32)
        static const u32 KU_TAG_POINT_STRIDE         = 32;     // reference only -- console sizeof(TagPoint)
        static const u32 KU_DRIVEN_POINT_ARRAY_OFFSET = 19232; // reference only -- &maDrivenPoints[0] (console stride 48)
        static const u32 KU_DRIVEN_POINT_STRIDE      = 48;     // reference only -- console sizeof(IKDrivenPoint)
        static const u32 KU_TAG_POINT_SPEC_PTR       = 16;     // reference only -- TagPoint::mpSpec
        static const u32 KU_TAG_SPEC_REST_POS_OFFSET = 32;     // reference only -- TagPointSpec::mInitialPositionAndDetachThreshold
        static const u32 KU_DRIVEN_REST_POS_OFFSET   = 32;     // reference only -- IKDrivenPoint::mpSpec (-> mInitialPos @ +0)

        // CarState write offsets OutputState fills (console; CarState interior not fully homed).
        static const u32 KU_CARSTATE_SENSOR_ARRAY    = 32;     // &maSensors[0] write base (80-byte stride)
        static const u32 KU_CARSTATE_SENSOR_STRIDE   = 80;     // per-sensor record stride
        // ⭐ The three wheel-block figures below are REFERENCE ONLY since 2026-09-23 (crash parity
        // G17-D1): OutputState writes CarState::mDeformedBBoxMin/Max (+0x640, TWO rows) and
        // maWheelTagPoints[i] (+0x660) by name. Kept as the figures for reading the asm.
        static const u32 KU_CARSTATE_WHEEL_BASE      = 1600;   // reference only -- mDeformedBBoxMin (+0x640)
        static const u32 KU_CARSTATE_WHEEL_STRIDE    = 16;     // reference only -- one 16-byte row
        // ⭐ These two are now REFERENCE ONLY (2026-09-06, widening-sweep wave): both members are
        // homed and named in BrnDeformationState.h, so OutputState reaches them as
        // mfSummedDisplacementSquared / mu8NumSensors. Kept as the figures for reading the asm
        // (`stfs f0, 0x6A0(r4)` @0x825C1F7C and `stb r11, 0x6A4(r4)` @0x825C1EDC -- note the
        // console stores a BYTE at 0x6A4, which is what retired the old 4-byte write there).
        static const u32 KU_CARSTATE_SCRATCH_SUM     = 1696;   // reference only -- mfSummedDisplacementSquared
        static const u32 KU_CARSTATE_SENSOR_COUNT    = 1700;   // reference only -- mu8NumSensors (a BYTE)
        static const u32 KU_CARSTATE_WHEEL_TAG_BASE  = 1632;   // reference only -- maWheelTagPoints[0] (+0x660)

        // DeformationSensor stride / fields OutputState walks (console).
        // ⛔ X360 VALUES -- DO NOT USE EITHER IN HOST POINTER ARITHMETIC. `this+6484` is
        // &maDeformationSensors[0].mpSpec and 432 is the CONSOLE sizeof(DeformationSensor); on x64
        // every pointer in the sensor widens, so neither lands on a sensor. OutputState walks
        // maDeformationSensors[] BY NAME. Kept only as the figures for reading the asm
        // (`v8 = result + 1621`, `v8[102]`, `v8[103]`).
        static const u32 KU_SENSOR_ARRAY_OFFSET      = 6484;   // reference only -- see above
        static const u32 KU_SENSOR_STRIDE            = 432;    // reference only -- see above

        // The attached vehicle physics pointer + its transform sub-blocks (console).
        static const u32 KU_VEHICLE_PHYSICS_PTR      = 6476;   // mVehicleBody.GetVehiclePhysics() (dword 1619)
        static const u32 KU_VEHICLE_HANDLING_ROWS    = 1744;   // reference only -- mDeformableAABB (+0x6D0; OutputState copies its 2 rows by name)
        static const u32 KU_VEHICLE_TRANSFORM_OFFSET = 16;     // the graphics/handling transform (4 rows from +16)
        static const u32 KU_VEHICLE_WHEEL_STRIDE     = 224;    // reference only -- sizeof(Wheel) (maWheels stride 0xE0)
        static const u32 KU_VEHICLE_WHEEL_BLOCK_OFFSET = 432;  // reference only -- maWheels[0].mPosition (+0x130+0x80; OutputState's tag Y-lane source, read by name)

        // GlassSmashOrCrackEvent queue offset for the entity-module output interface (its interior is
        // opaque, so its glass queue is reached at the asm offset; the render-side queue is reached BY
        // NAME via DeformationOutputInterface::mGlassSmashOrCrackQueue). The render-side console offset
        // is +6896 and the per-frame "glass smash effect suppressed" latch is +26415 -- both modelled
        // by name (the queue member / mbDontPlayGlassPaneEffects) rather than by raw offset.
        static const u32 KU_OUTPUT_EM_GLASS_QUEUE    = 15920;  // entity-module interface glass queue

        // OutputWheelData entity-module write offsets (console).
        static const u32 KU_EM_NUM_ENTRIES           = 0;      // muNumEntries (the *a3 word)
        static const u32 KU_EM_VOLUME_ID_BASE        = 8;      // &maBaseIDs[0] (dword index 2; stride 8)
        static const u32 KU_EM_VOLUME_ID_STRIDE      = 8;      // a3[2*n+2] -> 8 bytes per id
        static const u32 KU_EM_WHEEL_STATE_BASE      = 240;    // &maWheelStates[0] (dword index 60; stride 400)
        static const u32 KU_EM_WHEEL_STATE_STRIDE    = 400;    // a3[100*n+60] -> 400 bytes per state
        static const u32 KU_EM_MAX_ENTRIES           = 28;     // KU_MAX_DEFORMATION_MODELS

        // ⭐ RECOVERED 2026-08-24 (deform-land wave): unk_82FB8070 = splat(flt_820049E0 = 100.0),
        // static-init writer @0x82C5D660 (headless idat xref decode). Consumed by OutputWheelData's
        // sphere-size tripwire, UpdateAndOutputJointStates' detached-part radius clamp
        // (@0x82609CE8/0x82609D28) and DeformableObject_Update's SetEntityRadius tripwire
        // (@0x82649290).
    }

    bool kbAllowRandomPartDetachment = true;          // ARTIST 0x82F2A344

    // MakeDetachedPart / TestJointForBreaking free hooks REMOVED 2026-08-27 -- both real bodies are
    // mounted and are now called by name on lpPartMgr (see the file header).
    // EmitDetachedPartNotification's free hook is GONE (2026-08-27) -- see the file header.

    namespace
    {
        // ---- detach-part-state constants -----------------------------------------------------
        const u8 KU_PART_STATE_ATTACHED_IK = 2;   // E_PART_STATE_ATTACHED_IK
        const u8 KU_PART_STATE_HINGED      = 3;   // E_PART_STATE_HINGED
        const u8 KU_PART_STATE_DETATCHED   = 4;   // E_PART_STATE_DETATCHED (DWARF spelling)

        // The IK-part cap the asm guards every detach against (mi16NumPhysicalParts < 20 / the
        // "detached parts full" warning) AND the forced-detach budget (+26417, see file header).
        const s16 KI_MAX_PHYSICAL_PARTS = 20;

        // The two part-type ids the hinge logic guards a counter on (the asm's `type == 84 ||
        // type == 85`). ⭐ 2026-08-27: that counter is +26400 == miNumAttachedExhausts, and
        // _Lifecycle's seeding loop counts exactly these two types into it -- so 84/85 are the
        // EXHAUST part types, not "structural / bonnet-ish". The names are kept (they are load-
        // bearing at four call sites) but the semantics are: don't shed the last exhaust.
        const s32 KI_BODY_PART_STRUCTURAL_A = 84;   // 0x54  exhaust A
        const s32 KI_BODY_PART_STRUCTURAL_B = 85;   // 0x55  exhaust B

        // 0xFF wheel-tag-point sentinel the DetachPart wheel-panel switch writes (== -1 as u8) is the
        // frozen-header member DeformableObject::KU_INVALID_WHEEL_TAG_POINT_INDEX (DWARF :610); used
        // unqualified below.

        // Wheel-panel body-part type ids the DetachPart tail switch dispatches on (asm cases
        // 0x30..0x33 / 0x82 / 0x83). FLAG: asm literals.
        const s32 KI_BODY_PART_WHEEL_0  = 0x30;
        const s32 KI_BODY_PART_WHEEL_1  = 0x31;
        const s32 KI_BODY_PART_WHEEL_2  = 0x32;
        const s32 KI_BODY_PART_WHEEL_3  = 0x33;
        const s32 KI_BODY_PART_WHEEL_23 = 0x82;   // invalidates lanes 2 + 3
        const s32 KI_BODY_PART_WHEEL_01 = 0x83;   // invalidates lanes 0 + 1

        // FLAGGED-0 PLACEHOLDERS for the spinning-detachment rodata (NEVER fabricated). Honest zeros.
        // ⭐⭐ ALL THREE RECOVERED 2026-08-27 (detach wave), by the same initialiser-scan method that
        // recovered the joint multipliers -- and the master switch was not rodata at all, it is a
        // plain .data byte that reads straight out of the image:
        //   kbAllowRandomPartDetachment  @0x82F2A344  byte = 1        -> TRUE
        //   0x82C5D6D8  flt_820224B0 = 0.99  -> stvx 0x82FB9BA0       -> the DECAY
        //   0x82C5D6B0  flt_82004C88 = 8.0   -> stvx 0x82FB9AA0       -> the THRESHOLD
        // ROLES ARE PINNED BY USE ORDER, not guessed: 0x82FB9BA0 is materialised at 0x8263A7E0,
        // immediately after `lfs 60.0` from flt_82092BC4 -- i.e. pow(0.99, timeStep*60), a
        // per-frame decay normalised to 60 fps, which is also why the four vexptefp/vlogefp
        // Chebyshev rows at 0x82014AC0..0x82014AF0 are loaded right there. 0x82FB9AA0 is
        // materialised at 0x8263A900, at the vcmpgtfp against the spin magnitude.
        //
        // ⭐ AND THE OLD ZEROS WERE NOT INERT -- THEY WERE THE WRONG WAY ROUND. The threshold is
        // compared `spinSpeedSquared > threshold`, so a FLAGGED-0 threshold left this gate WIDE
        // OPEN for any non-zero spin whatsoever, with the master switch guessed (correctly) as
        // true. Landing 8.0 makes the gate STRICTLY TIGHTER than what shipped in this tree, and
        // landing the 0.99 decay shrinks the accumulator that feeds it instead of holding it flat.
        // Both changes reduce the chance of a spurious hinge; neither can create one.
        // [[placeholder-identity-element]] once more: 0 is the identity of `+`, not of `>`.
        const f32  KF_ANGULAR_DECAY_REFERENCE_RATE    = 60.0f;         // RECOVERED flt_82092BC4

        // SIMD magnitude-squared of a VecFloat's xyz lanes (vmsum3fp128 / the spin-speed^2 compared).
        inline f32 MagnitudeSquared3(const VecFloat& lvf)
        {
            return __vmsum3fp(lvf.mV, lvf.mV).v[0];
        }

        // =========================================================================================
        // [detach-probe] -- NOT X360. Host-side witness for the 2026-08-27 detach wave, opt-in via
        // the SAME latch the deformation witness uses (BRN_DEFORM_TRACE; 0/unset == fully inert).
        //
        // ⭐ IT IS BUILT TO FALSIFY THE SUCCESS, not to announce it. Three lines, and the useful
        // one is the line that prints when NOTHING detaches:
        //   [detach-gate]  the three OUTER gate values + how many parts sat in each state + how
        //                  many passed arm A's own predicate. If parts never come off, this says
        //                  WHICH gate closed -- and a probe-gated 0 is distinguishable from a
        //                  gate that never ran, because the line prints either way.
        //   [detach-make]  printed at the MakePartPhysical call site, for BOTH outcomes. A null
        //                  return (pool full / no free slot) is a different failure from "the
        //                  call site was never reached", and only printing successes would hide it.
        //   [detach-part]  printed only on a real promotion, carrying the counter the win
        //                  condition is stated in (mi16NumPhysicalParts, before -> after).
        // DELETE-WHEN the detach question is closed and banked.
        // =========================================================================================

    }

    // The global "spy world-contact mode" selector byte the two Do*WorldContactGeneration methods
    // branch on (asm: DoBodyPart `*(v77 - 23737)`, DoDetachedWheel `byte_82F2A347`): when set, the
    // generator records the contacts through AddPrimitiveListWithTriangleListT (the spy path);
    // when clear, through CollidePrimitiveListAgainstTriangles.
    // ⭐ RECOVERED 2026-08-24 (deform-land wave, P9; physics11 audit cluster C item 6): the
    // STATIC IMAGE VALUE of byte_82F2A347 is 0x01 -- the spy world-contact path IS the console
    // boot default, not a debug opt-in. The old FLAGGED-0 ran the other arm on every contact.
    static const u8 KU_USE_SPY_WORLD_CONTACT_PATH = 1;   // byte_82F2A347 image value == 0x01

    // ---------------------------------------------------------------------------------------------
    // The world-contact-generation literals, ALL of them baked into the two console bodies at
    // 0x82609278 / 0x82609878. Each is cited with the instruction that carries it so a later wave can
    // re-check one without re-reading both functions.
    // ---------------------------------------------------------------------------------------------
    // The scene-entity OWNER tags the contact-gen entries are keyed on (`li r4, 6` @0x8260932C with
    // the `li r4, 7` fall-through @0x82609344, selected by owner == 1).
    static const u32 KU_ENTITY_OWNER_RACECAR                  = 1u;
    static const u32 KU_ENTITY_OWNER_RACECAR_DEFORMABLE_PART  = 6u;
    static const u32 KU_ENTITY_OWNER_TRAFFIC_DEFORMABLE_PART  = 7u;

    // THE CONTACT PADDING BAND -- byte-verified image floats, see the DoBodyPart banner.
    static const f32 KF_HINGED_PART_CONTACT_PADDING_BRNDEFORMABLEOBJECTCONTACTS    = 0.05f;  // flt_820047C8 (`fmr f1, f30` @0x82609504)
    static const f32 KF_FAT_BOX_HALF_EXTENT_THRESHOLD  = 0.15f;  // flt_82094574 -> unk_82FBA270 splat
    static const f32 KF_MAX_PART_CONTACT_PADDING       = 0.5f;   // flt_82001DA0 -> unk_82FBA260 splat

    // The two pool-bound tripwires (`cmplwi 0x32` @0x82609478/0x82609650, `cmplwi 0x70` in the wheel
    // twin). 50 == PhysicalBodyPartPool's slot count, 112 == the wheel pool's.
    static const u8 KU8_MAX_PART_POOL_INDEX  = 0x32u;
    static const u8 KU8_MAX_WHEEL_POOL_INDEX = 0x70u;

    // The generator call literals. 25 for a single detached part/wheel list, 200 for the car's whole
    // hinged list (`li r6, 0x19` / `li r6, 0xC8`); tag A 0 and tag B 1 on the per-part arms.
    static const u16 KU16_PART_MAX_RESULTS   = 25u;
    static const u16 KU16_HINGED_MAX_RESULTS = 200u;
    static const u32 KU_PART_QUEUE_TAG_A     = 0u;
    static const u16 KU16_PART_TAG_B         = 1u;

    // The wheel loop is a fixed four iterations (stride 224, bound 896) and only a wheel whose
    // Wheel::mu8State (+0xD7 of the 224-byte record, i.e. the asm's vehiclePhysics+519+224*i) reads
    // 2 participates.
    static const s32 KI_NUM_DETACHABLE_WHEELS  = 4;
    static const u8  KU8_WHEEL_STATE_DETACHED  = 2u;
	namespace
	{
		// KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT -- the four wheel sensor slots that follow the
		// streamed deformation sensors (the asm's `+ 4` / `< 4` bounds, DWARF asserts).
		static const s32 KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT = 4;

		// The continuous-collision minimum speed (asm-visible literal `v11[0] = 6.0`).
		static const f32 KF_MIN_SWEPT_SPHERE_SPEED = 6.0f;

		// ⭐⭐ RECOVERED 2026-08-03, and this one identifies ITSELF. unk_83017FE0 is a static-init splat
		// (@0x82C6D160) of flt_82F31928, and flt_82F31928 is 0.447039992 -- the MPH->m/s constant this
		// image uses in ~300 places. So the "speed-scale vector" is a UNIT CONVERSION: the asm splats
		// lane 0 of (mfSpeedMPH * 0.44704), i.e. the speed in m/s, and compares it against
		// KF_MIN_SWEPT_SPHERE_SPEED = 6.0 just above -- 6 m/s, not 6 MPH. The two constants only make
		// sense together, and they agree.
		static const Vector4 KVF_SWEPT_SPHERE_SPEED_SCALE(0.447039992f, 0.447039992f, 0.447039992f, 0.447039992f);

		// unk_82FB9B30 <- flt_82002138 = 0.01, static-init splat @0x82C5DAA0.

		// ⭐ RECOVERED 2026-08-03. unk_82FB95E0's initialiser @0x82C5B798 is NOT a splat -- it builds a
		// genuinely PER-AXIS row from three different .rdata scalars: flt_82004014 (0.1),
		// flt_82004740 (0.3) and flt_820047C8 (0.05), with lane w left at 0. Writing the usual splat here
		// would have shrunk all three axes by the same amount, which is exactly what this constant does
		// not do -- the DWARF name KVF_CAR_BBOX_SHRINK describes a car-shaped box, and the numbers are
		// car-shaped too (deepest shrink along the middle axis).
		static const Vector4 KVF_CAR_BBOX_SHRINK(0.100000001f, 0.300000012f, 0.0500000007f, 0.0f);

        inline u32 SpecNumSensors(const StreamedDeformationSpec* lpSpec)
        {
            return static_cast<u32>(lpSpec->GetNumDeformationSensors());
        }

	}

    // =================================================================================================
    // DeformableObject (constructor) @ 0x82603EF0
    //   The X360 ctor wires the 20 embedded DeformationSensors' vtables/collision-generator sub-arrays
    //   and seeds each sensor's owner back-pointer slot to -1. The asm runs `vector constructor
    //   iterator` over each sensor's 3x64-byte BaseCollisionGenerator sub-array (the sensor's contact
    //   generators) and stores the per-element vtable (off_82095228) + the -1 sentinel (sensor[+71]).
    //   The first store (off_82095220) is THIS DeformableObject's own vtable.
    //
    //   MODELLED-VS-ASM: vtable wiring + placement-iteration is implicit in the C++ object model (the
    //   embedded maDeformationSensors[20] are constructed by value), so the faithful C++ equivalent is
    //   to default/zero the sensor array's owner-index sentinels. The asm's 20-iteration loop (v3 = 19,
    //   `do ... while (v3 >= 0)`) is reproduced by name over maDeformationSensors.
    // =================================================================================================
    DeformableObject::DeformableObject()
    {
        // The 20 embedded maDeformationSensors are constructed BY VALUE: the host C++ object model runs
        // each DeformationSensor's default ctor (which zero-inits via its own ClearVariables and
        // vector-constructs its embedded contact generators), reproducing the asm's per-sensor
        // `vector constructor iterator` + vtable wiring implicitly. The asm's extra per-sensor `-1`
        // sentinel poke at sensor+0x11C (the owner/contact-gen index) lands on a DeformationSensor
        // member with no public setter on the frozen sensor header, so it is left to the sensor's own
        // ctor default. FLAG: promote to an explicit per-sensor owner-index reset when the sensor slice
        // exposes it. No further work is required here -- the array is fully value-constructed.
    }

    // =================================================================================================
    // SetLastLinearVelocity / SetEntitySphereSize (DWARF :696 / :703) -- ⭐ BODIED 2026-08-14 (walls
    // wave). Both are lane writes on the SAME packed member, proven by the PS3 ClearVariables
    // @0x6BEEC4 tail: two vperm{0,1,2,7} merges on this+26320 == mLastLinearVelocityPlusEntityRadius
    // -- the first replaces xyz and KEEPS w (SetLastLinearVelocity), the second replaces w and KEEPS
    // xyz (SetEntitySphereSize; the header's own gloss "w = entity radius" says the same).
    // =================================================================================================
    void DeformableObject::SetLastLinearVelocity(Vector3 lVelocity)
    {
        mLastLinearVelocityPlusEntityRadius.SetVector3(lVelocity);
    }

    void DeformableObject::SetEntitySphereSize(VecFloat lvfSize)
    {
        // Only the w lane (the entity radius) -- the second vperm's {0,1,2,7} with the roles swapped.
        mLastLinearVelocityPlusEntityRadius.mV = __vrlimi(mLastLinearVelocityPlusEntityRadius.mV, lvfSize.mV, 1, 0);
    }

    // =================================================================================================
    // Construct @ DWARF :172 -- PS3 out of line @0x6BEFC4; X360 inlined into DeformationManager::Prepare
    // @0x82630230, per pool model (r3 = mpaModels + 0x6780*i), 0x826303B4..0x826303CC:
    //     std r31(0), 0x6710(r3)   mHandlingBodyID            = 0
    //     stb r31,    0x6722(r3)   mbActive                   = false
    //     stb r31,    0x6728(r3)   mbHasDeformedThisFrame     = false
    //     stb r31,    0x6729(r3)   mbIKUpdateRequired         = false
    //     stb r31,    0x6770(r3)   miNumBrokenWheels          = 0
    //     stb r31,    0x6730(r3)   mbResetDeformationNextUpdate = false
    //     bl  ClearVariables
    // PS3 is the same six stores (mbResetDeformationNextUpdate first) and a tail call to
    // ClearVariables. ClearVariables writes none of the six, and the placement-new ctor leaves them as
    // whatever the rw allocator's memory held -- so until this landed (crash parity G23-D4,
    // 2026-09-23) the manager's "the pokes are folded into ClearVariables" comment described stores
    // nobody made. Replaces the 2026-08-14 DeformableObject_ClearVariables trampoline, whose only
    // caller was that loop.
    // =================================================================================================
    void DeformableObject::Construct()
    {
        mHandlingBodyID              = 0ull;
        mbActive                     = false;
        mbHasDeformedThisFrame       = false;
        mbIKUpdateRequired           = false;
        miNumBrokenWheels            = 0;
        mbResetDeformationNextUpdate = false;
        ClearVariables();
    }

    // =================================================================================================
    // Prepare @ 0x82642180
    //   Bind this DeformableObject to a streamed model + scene ids from the AddDeformationModelEvent,
    //   then full-reset the deformation to the event's initial-damage amount. The asm:
    //     mHandlingBodyID            = lEvent.mHandlingBodyID        (event[+1], 8 bytes)
    //     mu32GameModeState slot     = lEvent[+4]                    (the packed mode/state word)
    //     mpDeformationSpec          = *lEvent.mModelHandle          (**event -> resolved spec)
    //     mu16DeformableObjectIndex  = lu16Index                     (a3)
    //     mbActive                   = 1                             (+26402)
    //     mbDoSweptSphereTests       = lEvent.mbDoSweptSphereTests   (event[+156])
    //     (the +26460/+26417/+26415 latches cleared; the +6372 25-dword header zeroed)
    //   then ResetDeformation(input, scene, partMgr, wheelMgr, lEvent.mfInitialDamageAmount,
    //                         lEvent.meBaseDeformationType, /*lbForceFullIKSolve*/ false, random).
    //   Returns true (asm: `return 1`). The frozen signature returns bool, so `return true` is emitted.
    //
    //   MODELLED-VS-ASM: several of the bound fields are packed/reconstructed members whose offsets the
    //   asm pokes raw (+26384 handling-body, +26392 game-mode word, +26410 swept-sphere flag). The ones
    //   with a named member are written by name; the rest are FLAGGED reconstructed-member writes.
    // =================================================================================================
    bool DeformableObject::Prepare(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput, u16 lu16Index,
                                   const AddDeformationModelEvent& lrEvent,
                                   CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpScene,
                                   DetachedPartManager* lpPartMgr, DetachedWheelManager* lpWheelMgr,
                                   CgsNumeric::Random& lrRandom)
    {
        // Bind the scene/handling ids from the event, RE-READ off the raw asm 2026-08-14 (walls
        // wave -- the two notes this block used to carry were both wrong against the bytes):
        //   0x826421A0  ld  r8,  8(evt)     0x826421B0  std r8,  0x6710(this)  -> mHandlingBodyID (8B)
        //   0x826421B8  lwz r27, 0x10(evt)  0x826421BC  stw r27, 0x6718(this)  -> mGlobalEntityId (4B)
        // The +0x10 word is the event's mGlobalEntityId (BrnDeformationEvents.h layout note:
        // mGlobalEntityId +0x10), NOT a "game-mode word", and the old "the asm does NOT touch
        // +26388/+26392 in Prepare" claim was a pre-widening misread -- at the widened seats the
        // pair lands at +26384/+26392 and Prepare writes BOTH.
        mHandlingBodyID = lrEvent.mHandlingBodyID;
        mGlobalEntityId = lrEvent.mGlobalEntityId;
        // ⚠️ The header still carries the RECONSTRUCTED duplicate mu32GameModeState for the SAME
        // console seat (+26392; its own :572 flag says "ALMOST CERTAINLY mGlobalEntityId"). Until
        // that reconciliation lands, keep the two host members equal so _Update/_Detach's readers
        // of either name see the console's one value.
        mu32GameModeState = static_cast<u32>(lrEvent.mGlobalEntityId);

        // Resolve + cache the streamed spec from the model handle. ⭐ UN-PINNED 2026-08-14 (walls
        // wave): the old `mpDeformationSpec = nullptr` FLAG ("the resolve is not expressible from
        // the frozen event layout") predates the handle widening -- the event's mModelHandle IS the
        // real CgsResource::ResourceHandle now, and the console resolve is ONE dereference of its
        // leading pointer:
        //   0x826421C0  lwz r27, 0(evt)     -- the handle's mpResourceMemory
        //   0x826421C4  lwz r27, 0(r27)     -- *(mpResourceMemory) == the fixed-up spec pointer
        //   0x826421D4  stw r27, 0x18E0(this)
        // -- the exact `*reinterpret_cast<T* const*>(mpResourceMemory)` shape every CgsResourcePtr_*
        // TU in the tree uses, and the same resolve ProcessValidateDeformationModelEvents
        // @0x825DB14C..164 performs on the same seat.
        mpDeformationSpec =
            *reinterpret_cast<const StreamedDeformationSpec* const*>(lrEvent.mModelHandle.mpResourceMemory);

        // ⭐ THE ATTACHED-VEHICLE BIND (walls wave; previously DROPPED entirely -- with it missing,
        // every GetVehiclePhysics() consumer of a registered model would have dereferenced a NULL
        // or stale body: StartVehicleContactGeneration's IsFrozen() read on frame one, the sensor
        // impulse routing, the wall-impulse path):
        //   0x826421F0  lwz r9, 0x90(evt)   -- AddDeformationModelEvent::mpVehiclePhysics
        //   0x826421F4  stw r9, 0x194C(this)-- mVehicleBody's console +0x4 vehicle pointer
        //                                      (6472 base + 4 == 6476 == 0x194C)
        mVehicleBody.mpAttachedVehicle = lrEvent.mpVehiclePhysics;

        // Pool index + the active/swept-sphere flags (asm: sth r5 -> +26290 index; stb 1 -> +26402
        // active; lbz evt+0x9C -> stb +26410 swept flag; stw 0 -> +26460 / stb 0 -> +26417/+26415
        // latches; sth 0 -> +26286/+26288 the two live-part counts).
        mu16DeformableObjectIndex = lu16Index;
        mbActive                  = true;
        mbDoSweptSphereTests      = lrEvent.mbDoSweptSphereTests;
        mi16NumPhysicalParts      = 0;   // 0x826421C8 sth 0, +0x66AE
        mi16NumHingedParts        = 0;   // 0x826421CC sth 0, +0x66B0
        // ⭐ LANDED 2026-08-27: the two byte latches the banner above already named but no line
        // emitted. +26417 == mi8NumPartsToForceHinging (the forced-hinge budget CheckForForced-
        // Detachment gates on -- it MUST start at 0), +26415 == mbDontPlayGlassPaneEffects.
        // +26460 == meAbsorptionSet, cleared to NORMAL by the `stw 0`.
        mi8NumPartsToForceHinging  = 0;   // stb 0, +26417
        mbDontPlayGlassPaneEffects = false;   // stb 0, +26415
        meAbsorptionSet            = E_ABSORPTIONSET_NORMAL;   // stw 0, +26460

        // 0x826421F8..0x82642204: 25 x `stw 0` at +0x18E4 == mImpulsePasser's collidable-body map
        // (PS3 0x76A844 calls ImpulsePasser::Prepare). A pooled slot re-prepared for another car must
        // not keep the previous car's map slots (crash parity G20-D7, 2026-09-23).
        mImpulsePasser.Prepare();

        // Full deformation reset to the event's initial-damage amount + base type (asm tail-call). The
        // f32 initial-damage amount is broadcast into the VecFloat the reset takes (asm: vspltw of the
        // single damage scalar).
        const VecFloat lvfInitialDamage(lrEvent.mfInitialDamageAmount);
        ResetDeformation(lpInput, lpScene, lpPartMgr, lpWheelMgr,
                         lvfInitialDamage, lrEvent.meBaseDeformationType,
                         /*lbForceFullIKSolve*/ false, lrRandom);
        return true;   // asm: `return 1`
    }

    // :358..:360 -- the three compression/scratch ratio vectors GetInitialCompressionScalesAndLimits selects between
    // (ARTIST slots 0x82CD18EC / 0x82CD18F0 / 0x82CD18F4, homes 0x82FB9DB0 / 0x82FB9540 / 0x82FB9760). Initialisers read
    // from the static-init region, scalar seeds from .rodata via x360rd.py:
    //   CAR_SELECT @0x82C5D700: (flt_8208F9C8, flt_82004C68, flt_8208F9C8, flt_82004018) = (0.8, 0.7, 0.8, 0.75)
    //   EVENT      @0x82C5D740: (flt_82001C98, x, x, flt_8208F9C8)                      = (1.0, 1.0, 1.0, 0.8)
    //   DEFAULT    @0x82C5D778: (flt_82001CC0 x4)                                        = (0.0, 0.0, 0.0, 0.0)
    // xyz = the per-axis compression scale ratio, w = the scratch ratio.
    const rw::math::vpu::Vector3Plus KV3P_CAR_SELECT_COMPRESSION_SCRATCH_RATIO(0.8f, 0.7f, 0.8f, 0.75f);   // :358
    const rw::math::vpu::Vector3Plus KV3P_EVENT_COMPRESSION_SCRATCH_RATIO(1.0f, 1.0f, 1.0f, 0.8f);         // :359
    const rw::math::vpu::Vector3Plus KV3P_DEFAULT_COMPRESSION_SCRATCH_RATIO(0.0f, 0.0f, 0.0f, 0.0f);       // :360

    // =================================================================================================
    // GetInitialCompressionScalesAndLimits @ 0x825DF6F8 -- ⭐ BODIED 2026-08-14 (deformation-mount
    // wave). ⚠️ The X360 address is an .ida-exports HOLE (no JSON): recovered by decoding the `bl`
    // at ResetDeformation+0x238 (0x82639F98) out of the image (x360rd), then disassembling
    // 0x825DF6F8..0x825DF810 with ppcdis.py -- absent-from-JSON is not absent-from-image. The PS3
    // twin @0x6C90C0 names everything: (leDeformationType, VecFloat lvfInitialDamage,
    // Vector3Plus& lv3pCompressionScale_Scratch, Vector3& lvPosLimits, Vector3& lvNegLimits) --
    // ARTIST 0x825DF710 compares the reset type as unsigned with 1:
    // zero uses the event ratio, one uses car select, other values use the default ratio.
    // The limit lanes at attribs +0x40 are X, negative Y, positive Z and negative Z.
    void DeformableObject::GetInitialCompressionScalesAndLimits(DeformationResetType leDeformationType,
                                                                const VecFloat lvfInitialDamage,
                                                                Vector3Plus& lv3pCompressionScale_Scratch,
                                                                Vector3& lvPosLimits, Vector3& lvNegLimits)
    {
        Vector3Plus lRatio;
        switch (static_cast<u32>(leDeformationType))
        {
            case 0: // E_DEFORMATION_RESET_TYPE_EVENT in DecFIGS.
                lRatio = KV3P_EVENT_COMPRESSION_SCRATCH_RATIO;
                break;
            case 1:
                lRatio = KV3P_CAR_SELECT_COMPRESSION_SCRATCH_RATIO;
                break;
            default:
                lRatio = KV3P_DEFAULT_COMPRESSION_SCRATCH_RATIO;
                break;
        }
        lv3pCompressionScale_Scratch.SetVector3(lRatio.GetVector3() * lvfInitialDamage);
        lv3pCompressionScale_Scratch.SetPlus(lRatio.GetPlus() * lvfInitialDamage);

        CGS_ASSERT_AT(mVehicleBody.GetVehiclePhysics() != NULL, "mVehicleBody.GetVehiclePhysics() != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 402);
        const Vehicle::VehicleAttribs::VehicleBaseAttribs* lpBaseAttribs =
            &mVehicleBody.GetVehiclePhysics()->GetAttribs()->mBaseAttribs;
        const VecFloat lvfDriveTimeDeformLimitX = lpBaseAttribs->mDrivetimeDeformLimits.GetX();
        const VecFloat lvfDriveTimeDeformLimitNegY = lpBaseAttribs->mDrivetimeDeformLimits.GetY();
        const VecFloat lvfDriveTimeDeformLimitPosZ = lpBaseAttribs->mDrivetimeDeformLimits.GetZ();
        const VecFloat lvfDriveTimeDeformLimitNegZ = lpBaseAttribs->mDrivetimeDeformLimits.GetW();
        lvPosLimits.Set(lvfDriveTimeDeformLimitX, rw::math::vpu::GetVecFloat_Zero(), lvfDriveTimeDeformLimitPosZ);
        lvNegLimits.Set(-lvfDriveTimeDeformLimitX, -lvfDriveTimeDeformLimitNegY, -lvfDriveTimeDeformLimitNegZ);
    }

    // :433 / :434 -- ARTIST slots 0x82CD18F8 / 0x82CD18FC. unk_82FB9770 <- 0x82C5D7A8 loads flt_82004744 == 0.2 (VecFloat(float));
    // unk_82FB9B80 <- 0x82C5D7D0 is its reciprocal, 1/0.2 = 5: vspltisw 1 / lvx128 unk_82FB9770 / vrefp / vcfsx(vOne) /
    // two vnmsubfp+vmaddfp Newton steps / vmulfp128 -- VecFloat's `a / b` with a == GetVecFloat_One() (68 bytes).
    // ResetDeformation multiplies the damage amount by the reciprocal to get the number of parts to detach.
    const VecFloat KVF_DAMAGE_AMOUNT_TO_NUM_DETACHED_PARTS(0.2f);                                                                  // :433
    const VecFloat KVF_DAMAGE_AMOUNT_TO_NUM_DETACHED_PARTS_RECIP = rw::math::vpu::GetVecFloat_One() / KVF_DAMAGE_AMOUNT_TO_NUM_DETACHED_PARTS;       // :434

    // =================================================================================================
    // ResetDeformation @ 0x82639D60
    //   Reset this car's deformation to a target initial-damage amount + base type. This is the heavy
    //   setup spine: decide whether we are entering a DAMAGE state (initial-damage > 0 OR reset type ==
    //   E_DEFORMATION_RESET_NONE-relative), optionally rebuild all IK parts, re-construct the tag/driven
    //   point pools from the spec, re-run the IK solve (and a 50-iteration full settle when forced),
    //   re-seat the four wheels (asserting each wheel position is valid), re-prepare locators, and seed
    //   the per-frame bbox/cooldown state. The asm is ~600 lines of SIMD + raw offsets.
    //
    //   FAITHFULNESS: the asm's spec-table walks (tag/driven/IK part Construct loops, the wheel re-seat
    //   loop, the glass/IK-part state seeding) index members the FROZEN header exposes by name
    //   (maTagPoints / maDrivenPoints / maIKParts / maPartStates / miNum*), but they are driven by
    //   StreamedDeformationSpec accessors (GetTagPointSpec / GetDrivenPointSpec / GetDrivenPartSpec /
    //   GetBoundingBox / count fields) that are NOT all exposed on the frozen spec. The control flow,
    //   the verbatim bounds asserts, the helper call ORDER (CalculateDriveTimeLimits -> Remove/ResetJoint
    //   -> RemoveVehicleWheels -> GetBoundingBox -> GetInitialCompressionScalesAndLimits -> ResetSensors
    //   -> rebuild pools -> UpdateIK [+50x settle] -> UpdateSkinningOffsets -> re-seat wheels ->
    //   PrepareLocators -> seed cooldown -> UpdateDeformedBBox) is preserved; the spec-driven element
    //   COUNTS are pinned to 0 where the accessor is unexposed and FLAGGED, so the rebuild loops are
    //   well-formed but empty until the spec accessors are exposed. No numbers are fabricated.
    // =================================================================================================
    void DeformableObject::ResetDeformation(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpScene,
                                            DetachedPartManager* lpPartMgr, DetachedWheelManager* lpWheelMgr,
                                            VecFloat lvfTime, DeformationResetType leResetType, bool lbFlag,
                                            CgsNumeric::Random& lrRandom)
    {
        // Damage-state classification (asm: vcmpgtfp |initialDamage| > eps; the result lane is fed to
        // cntlzw; v43 = (cntlzw & 0x20)==0  -> the compare was TRUE -> damage PRESENT; v44 = the
        // complement -> damage ZERO. The compare scalar is the small rodata threshold at stru_8208F620;
        // The original clears the sign bit, compares against FLT_EPSILON, and tests lane X.
        //   v43 (lbDamagePresent)   = |initialDamage| > eps                  (damage PRESENT)
        //   v44 (lbResetParts)      = !damagePresent, then forced TRUE if resetType==1
        //   v45 == v155             = v44                                    (kept as one bool)
        const __vector4 vOnes = __vspltisw(-1);
        const __vector4 vAbsTime = __vandc(lvfTime.mV, __vslw(vOnes, vOnes));
        const VecFloat vEpsilon(1.1920928955078125e-7f);
        const bool lbDamagePresent = rw::math::vpu::MaskScalar(__vcmpgtfp(__vspltw(vAbsTime, 0), vEpsilon.mV)).GetBool();
        bool       lbResetParts    = !lbDamagePresent;   // asm v44 = (cntlzw & 0x20) != 0
        if (static_cast<s32>(leResetType) == 1)          // asm: if (a6 == 1) v44 = 1
            lbResetParts = true;
        const bool lbDamageZeroOrType1 = lbResetParts;   // asm v45 = v155 = v44

        // Drive-time deformed-bbox clamp limits recomputed up front (asm: CalculateDriveTimeLimits).
        CalculateDriveTimeLimits();

        // The reset-parts gate is v44 (damage ZERO or resetType==1): such a reset rebuilds the IK parts;
        // otherwise the existing parts are kept and only joint velocities reset (asm: if (v44)
        // RemovePhysicalPartsAndJoints else { assert(lbResetParts || miNumIKBodyParts != 0);
        // ResetJointVelocities }).
        if (lbResetParts)
        {
            RemovePhysicalPartsAndJoints(lpInput, lpScene, lpPartMgr);
        }
        else
        {
            CGS_ASSERT_AT(lbResetParts || (miNumIKBodyParts != 0), "lbResetParts || (miNumIKBodyParts != 0)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 463);
            ResetJointVelocities(lpPartMgr);
        }

        // ⭐⭐⭐ 2026-09-02 (deform close-out wave) -- THE CALL IS EMITTED NOW. It stood here as a
        // bare `(void)lpWheelMgr;` behind the note "documented but not emitted (the manager header
        // would risk an include cycle)". THAT IS THE `A RESPAWNED CAR STILL HAS THE MISSING WHEEL`
        // BUG: a shed wheel lives in DetachedWheelManager's slot table, and OutputWheelData's
        // detached arm keeps publishing that slot as `exists=1 attached=0` for the car's wheel
        // index for the rest of the session, because nothing ever removed it. Reset gave the car
        // its wheel back in the deformation model and left the detached RECORD standing.
        //
        // The console does it here, before it touches anything else about the car:
        //   0x82639E94  mr r5, r28        ; lpScene   (r5 == this function's own a3)
        //   0x82639E98  ld r6, 0x6710(r31); mHandlingBodyID (the whole 8-byte handle)
        //   0x82639E9C  mr r4, r29        ; lpInput   (a2)
        //   0x82639EA0  mr r3, r25        ; lpWheelMgr (a5)
        //   0x82639EA4  bl DetachedWheelManager::RemoveVehicleWheels
        // -- which is EXACTLY the frozen three-argument signature, so the second half of the old
        // FLAG ("the de-inlined call site is RemoveVehicleWheels(lpWheelMgr, lpInput,
        // mHandlingBodyID, mGlobalEntityId)", quoted in BrnDetachedWheelManager.cpp) is also wrong:
        // there is no fourth argument, r7 is never set at this call site.
        lpWheelMgr->RemoveVehicleWheels(lpInput, lpScene, mHandlingBodyID);   // asm 0x82639EA4

        // ⭐ UN-PINNED 2026-08-14 (deformation-mount wave). The old FLAG pinned the scratch values
        // and modelled the damage point as a bare +/-0.3 -- the asm (0x82639EA8..0x82639F94) says
        // it is BBOX-DERIVED: GetBoundingBox over the spec's sensor spheres into a scratch AABB,
        // then the damage point is a TOP CORNER of that box inset by 0.30000001 (flt_82004740,
        // image-read), x-side chosen by a Random parity draw (the inlined LCG on the Random seed;
        // bit set -> the +x corner, clear -> the -x corner with x negated):
        //   bit==1: (max.x - 0.3,  max.y - 0.0,  max.z - 0.3)         (flt_82001CC0 == 0.0 on y)
        //   bit==0: (-max.x + 0.3, max.y - 0.0,  max.z - 0.3)         (flt_82020A80 == -0.3)
        // GetBoundingBox is bodied + mounted (spec TU), so nothing is pinned any more.
        CgsGeometric::AxisAlignedBox lSensorBBox;
        mpDeformationSpec->GetBoundingBox(lSensorBBox);

        Vector3Plus lv3pCompressionScale_Scratch(__vspltisw(0));
        Vector3 lvPosLimits(__vspltisw(0));
        Vector3 lvNegLimits(__vspltisw(0));

        const bool lbDamageSignPositive = ((lrRandom.RandomUInt() & 1u) != 0u);
        __vector4 vDamage = lSensorBBox.mMax.mV;
        const f32 lfInset = 0.30000001f;
        if (!lbDamageSignPositive)
        {
            const __vector4 vSign = __vslw(__vspltisw(-1), __vspltisw(-1));
            vDamage = __vrlimi(vDamage, __vxor(__vspltw(vDamage, 0), vSign), 8, 0);
        }
        const Vector3 lInset(lbDamageSignPositive ? lfInset : -lfInset, 0.0f, lfInset);
        const Vector3 lDamagePoint(__vsubfp(vDamage, lInset.mV));

        GetInitialCompressionScalesAndLimits(leResetType, lvfTime,
                                             lv3pCompressionScale_Scratch, lvPosLimits, lvNegLimits);

        // Re-seed every sensor's compression/displacement from the damage scale/limits/point (asm:
        // ResetSensors(this, scale, posLimits, negLimits, damagePoint)).
        ResetSensors(lv3pCompressionScale_Scratch, lvPosLimits, lvNegLimits, lDamagePoint);

        // --- rebuild the tag-point pool from the spec ------------------------------------------------
        // ⭐ UN-PINNED 2026-08-14 (walls wave): the "spec accessors not exposed" FLAG that zeroed
        // this loop was STALE -- BrnStreamedDeformationSpec.h has modelled the tables (counts +
        // Ptr32 bases, static_assert-pinned, shipped-spec-verified) since the spec TU landed; the
        // two per-index reads it lacked (GetTagPointSpec / GetDrivenPointSpec) are added there this
        // wave as exact siblings of GetDrivenPartSpec. ⚠️ The old commented-out call also had the
        // WRONG second argument (&maDrivenPoints[0]) -- TagPoint::Construct's own declaration takes
        // the SENSOR array base (BrnTagPoint.h:43), which is what is passed now.
        const s32 liNumTagPoints = mpDeformationSpec->GetNumberOfTagPoints();
        miNumTagPoints = liNumTagPoints;
        for (s32 liTag = 0; liTag < liNumTagPoints; ++liTag)
        {
            CGS_ASSERT_AT(liTag < liNumTagPoints, "liIndex < miNumberOfTagPoints", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 362);
            CGS_ASSERT_AT(liTag >= 0, "liIndex >= 0", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 363);
            maTagPoints[liTag].Construct(mpDeformationSpec->GetTagPointSpec(liTag),
                                         &maDeformationSensors[0]);
        }

        // --- rebuild the driven-point pool from the spec (mirror of the tag-point loop; the
        //     endpoint base is the TAG-POINT array per IKDrivenPoint::Construct's declaration) -------
        const s32 liNumDrivenPoints = mpDeformationSpec->GetNumberOfDrivenPoints();
        miNumDrivenPoints = liNumDrivenPoints;
        for (s32 liDriven = 0; liDriven < liNumDrivenPoints; ++liDriven)
        {
            CGS_ASSERT_AT(liDriven < liNumDrivenPoints, "liIndex < miNumberOfDrivenPoints", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 370);
            CGS_ASSERT_AT(liDriven >= 0, "liIndex >= 0", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 371);
            maDrivenPoints[liDriven].Construct(mpDeformationSpec->GetDrivenPointSpec(liDriven),
                                               &maTagPoints[0]);
        }

        // 0x8263A120..0x8263A134: stvx128 0 -> +0x10E0, then _blkmov(+0x10F0, +0x10E0, 0x7F0) -- a
        // forward fill that zeroes all 128 skinning-offset scratch rows on EVERY reset (crash parity
        // G20-D8, 2026-09-23).
        const Vector3Plus lZeroScratch(__vspltisw(0));
        for (s32 liRow = 0; liRow < 128; ++liRow)
            maVerletOffsets_Scratch[liRow] = lZeroScratch;

        // --- rebuild the IK parts (damage-state only) (asm: if (lbResetParts) { miNumIKBodyParts =
        //     spec->numIKParts; per-part bounds-assert; IKBodyPart::Construct + PrepareIKPart; seed
        //     mau8PhysicalBodyPartPoolIndex[i] = -1; then fill the tail [count..50) with state 0 /
        //     pool-index -1 }) ----------------------------------------------------------------------
        if (lbResetParts)
        {
            // ⭐ UN-PINNED 2026-08-14 (walls wave) -- same stale-FLAG retirement as the two loops
            // above; the count + per-part spec come from the spec's own checked accessors.
            const s32 liNumIKParts = mpDeformationSpec->GetNumberOfIKParts();
            miNumIKBodyParts = liNumIKParts;
            // Clear the four wheel tag-point indices (asm: +3920..3923 = -1).
            mu8WheelTagPointIndices[0] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
            mu8WheelTagPointIndices[1] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
            mu8WheelTagPointIndices[2] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
            mu8WheelTagPointIndices[3] = KU_INVALID_WHEEL_TAG_POINT_INDEX;

            for (s32 liPart = 0; liPart < liNumIKParts; ++liPart)
            {
                CGS_ASSERT_AT(liPart < liNumIKParts, "liIndex < miNumberOfIKParts", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 378);
                CGS_ASSERT_AT(liPart >= 0, "liIndex >= 0", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 379);
                maIKParts[liPart].Construct(mpDeformationSpec->GetDrivenPartSpec(liPart),
                                            &maDrivenPoints[0], &maTagPoints[0]);
                PrepareIKPart(liPart);
                mau8PhysicalBodyPartPoolIndex[liPart] = KU_INVALID_WHEEL_TAG_POINT_INDEX;  // asm: -1
            }
            // Fill the unused tail [count..50): state 0 (UNUSED) + pool index -1 (asm tail loop).
            for (s32 liTail = miNumIKBodyParts; liTail < 50; ++liTail)
            {
                maPartStates[liTail]                  = static_cast<u8>(E_PART_STATE_UNUSED);
                mau8PhysicalBodyPartPoolIndex[liTail] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
            }
        }

        // Count the hinged/attached physical parts among the toughened part types (asm: scan parts,
        // part-type == 84 or 85 with state ATTACHED_IK(2)/HINGED(3) -> the +26400 accumulator).
        s16 li16NumAttachedExhausts = 0;
        for (s32 liPart = 0; liPart < miNumIKBodyParts; ++liPart)
        {
            const s32 liType = static_cast<s32>(maIKParts[liPart].GetPartType());
            if (liType == 84 || liType == 85)
            {
                const u8 luState = maPartStates[liPart];
                if (luState == static_cast<u8>(E_PART_STATE_ATTACHED_IK) ||
                    luState == static_cast<u8>(E_PART_STATE_HINGED))
                    ++li16NumAttachedExhausts;
            }
        }
        // ⭐ RE-HOMED 2026-08-27: +26400 is miNumAttachedExhausts (s16), NOT mi16NumHingedParts
        // (which lives at +26288). This loop counts part types 84/85 -- and CheckForDetachment's
        // `lhz r11,0x6720(r31); cmpwi 1; ble` guard reads the SAME offset to refuse shedding the
        // last one, while DetachPart decrements it when one comes off. All three agree: 84/85 are
        // the exhaust part types and +26400 is how many are still attached. Writing this into
        // mi16NumHingedParts instead clobbered the hinged-part count on every reset.
        miNumAttachedExhausts = li16NumAttachedExhausts;   // asm: +26400

        // Pull the IK once (asm: UpdateIK(this, 1.0); the 1.0 amount is a broadcast VecFloat from
        // vcsxwfp128 of int 1); a forced full-settle does 50 more passes when damage is PRESENT (v43)
        // AND lbFlag (asm: if (v43 && a7) { 50x UpdateIK }).
        const VecFloat lvfOne(__vcfsx(__vspltisw(1), 0));
        UpdateIK(lvfOne);
        if (lbDamagePresent && lbFlag)
        {
            for (s32 liSettle = 0; liSettle < 50; ++liSettle)
                UpdateIK(lvfOne);
        }
        UpdateSkinningOffsets();

        // Clear the 10 glass-pane states (asm: the +26420 10-dword clear).
        for (s32 liGlass = 0; liGlass < 10; ++liGlass)
            maGlassPaneStates[liGlass] = E_GLASS_STATE_INTACT;

        // Re-seat the four wheels: for each wheel read its spec tag point, assert the world position is
        // valid (asm: the "Invalid wheel position: ... please tell Graham D." StrStream assert), then
        // ⭐⭐⭐ THE WHEEL RE-SEAT LOOP -- BODIED 2026-09-02 (deform close-out wave).
        // What stood here was an EMPTY loop: a bounds assert and three COMMENTED-OUT lines, behind
        // "FLAG: the wheel-spec/tag-point walk + the Wheel accessor live on VehiclePhysics (not
        // exposed here)". Both halves of that excuse are now stale -- SimpleVehiclePhysics::GetWheel
        // (mutable) landed for UpdateWheels @0x826254C0 on 2026-09-02, and Wheel::Attach() /
        // SetTwistAmount() have been on Wheel.h all along.
        //
        // ⛔ THIS IS THE OTHER HALF OF `A RESPAWNED CAR STILL HAS THE MISSING WHEEL`. The console's
        // `stb r28, 0xD7(r27)` is the ONLY write that puts a wheel back into E_WHEEL_ATTACHED once
        // UpdateWheels' detach arm has written 2 there. With the loop empty, a wheel that detached
        // stayed state==2 forever: UpdateWheels skips it (`if (lpWheel->IsDetached()) continue`),
        // so it is never re-seated either, and every consumer that reads the state byte -- the
        // OutputWheelData publish, mbAnyWheelsDetatched, the driveability grant -- keeps seeing a
        // three-wheeled car after the respawn.
        //
        // X360 0x8263A37C..0x8263A528, store for store (r16 == liWheel, r25 == 0xE0*liWheel,
        // r17 == 0x30*liWheel, r27 == &wheel, r30 == mpDeformationSpec, r15 == 0x3B10, r28 == 0):
        //   lwz  r11, 0x194C(r31)              ; mVehicleBody's VehiclePhysics
        //   addi r27, r11+r25, 0x130           ; &maWheels[liWheel]  (0x130 + 224*i)
        //   cmpwi r16, 4 ; blt ; <assert>      ; "liWheel < eNumWheels", BrnDeformableObject.cpp:257
        //   lwz  r30, 0x18E0(r31)              ; mpDeformationSpec
        //   lwz  r11, 0x70(r30 + 0x30*i)       ; wheelSpec[i].liTagPointIndex (spec+0x50 + 48*i + 0x20)
        //   lvx128 v127, (this + 32*idx), 0x3B10 ; maTagPoints[idx].mPosition
        //   lvx128 v0,  wheel+0x80             ; the wheel's own mPosition
        //   <three vcmpeqfp. lanes + assert>   ; "Invalid wheel position: (%f, %f, %f), please tell
        //                                      ;  Graham D.", ...GameSource\Physics/Vehicle... :412
        //   vrlimi128 v1(tag), v0(wheel), 4, 0 ; lane mask 4 == y  -> tag xz with the WHEEL's y
        //   bl   Wheel::SetPosition
        //   stb  r28, 0xD7(r27)                ; mu8State = 0  == Attach()
        //   lvx128 v0, wheel+0x90 ; vrlimi128 v0, v126(zero), 1, 0 ; stvx128
        //                                      ; the w lane of mStreamedPositionPlusTwistAmount = 0
        //                                      ; == SetTwistAmount(0.0f)
        //   addi r25, 0xE0 ; cmpwi r25, 0x380 ; blt              ; 4 wheels, stride 224
        //
        // ⚠️ NOTE, faithfully preserved: unlike UpdateWheels, this loop does NOT skip a wheel whose
        // liTagPointIndex is -1 -- there is no branch between the `lwz 0x70` and the `lvx128` in the
        // asm. On the console that would index maTagPoints[-1]. Every shipped wheel spec carries a
        // real tag index, so it never fires; it is transcribed as-is rather than "fixed", because an
        // invented guard here is exactly the class of defect this project treats as a failure.
        BrnPhysics::Vehicle::VehiclePhysics* lpResetVehiclePhysics = mVehicleBody.GetVehiclePhysics();
        for (s32 liWheel = 0; liWheel < static_cast<s32>(BrnPhysics::Vehicle::eNumDrivenWheels); ++liWheel)
        {
            CGS_ASSERT_AT(liWheel < static_cast<s32>(BrnPhysics::Vehicle::eNumDrivenWheels),
                       "liWheel < eNumWheels", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 257);                                          // :257

            BrnPhysics::Vehicle::Wheel* lpWheel =
                lpResetVehiclePhysics->SimpleVehiclePhysics::GetWheel(
                    static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel));

            const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(liWheel);
            const TagPoint* lpTagPoint   = &maTagPoints[lpWheelSpec->liTagPointIndex];

            CGS_ASSERT_AT(rw::math::vpu::IsValid(lpWheel->GetPosition()),
                       "Invalid wheel position: <wheel position>, please tell Graham D.", CGS_ARTIST_FILE_WHEEL_H, 412);   // :412

            // The tag point's xz with the wheel's own y -- the same vrlimi128 mask-4 splice
            // UpdateWheels @0x82625C7C makes when it seats a wheel every crashing frame.
            Vector3 lWheelPos = lpTagPoint->GetPosition();
            lWheelPos.mV = __vrlimi(lWheelPos.mV, lpWheel->GetPosition().mV, 4, 0);
            lpWheel->SetPosition(lWheelPos);

            lpWheel->Attach();              // stb 0, 0xD7 -- back to E_WHEEL_ATTACHED
            lpWheel->SetTwistAmount(0.0f);  // wheel+0x90 w lane = 0
        }

        // Clear the 10 glass-pane states again (asm repeats the +26420 clear after the wheel loop).
        for (s32 liGlass = 0; liGlass < 10; ++liGlass)
            maGlassPaneStates[liGlass] = E_GLASS_STATE_INTACT;

        // Deformation parts disabled -> force every part-state to NON_DETACHABLE(1) (asm: if
        // (!byte_82F2A345) { 50x maPartStates = 1 }).
        if (!gbDeformationPartsEnabled)
        {
            for (s32 liPart = 0; liPart < 50; ++liPart)
                maPartStates[liPart] = static_cast<u8>(E_PART_STATE_NON_DETACHABLE);
        }

        // Rebuild the locator table + seed the per-frame bbox/cooldown state (asm tail).
        PrepareLocators();

        // ⭐⭐ 2026-08-15 (walls leg 7) -- THE MISSING TAIL OF THE IMPULSE-PASSING CHAIN.
        // Immediately after the PrepareLocators call (asm `bl ...PrepareLocators` @0x8263A578) the
        // console binds the vehicle's own rigid body into impulse-passer slot 0:
        //     0x8263A584  addi r8, r31, 0x1948      ; r8 = this + 0x1948
        //     0x8263A598  stw  r8, 0x18E4(r31)      ; mapCollidableBodies[0] = r8
        // 0x18E4 is mImpulsePasser's map base (== the inlined SetCollidableBodyMap's
        // `stwx ptr, 4*(liIndex + 0x639)(owner)` with liIndex == 0), and this+0x1948 is the
        // mVehicleBody subobject -- cross-witnessed by this+0x194C being the attached VehiclePhysics
        // that VehicleRigidBody dereferences as `*(this + 4)` (@0x8260DFBC / @0x8260E078).
        //
        // ⛔ WHY IT MATTERS: this is the ONLY route by which an ordinary (non-crash) world contact
        // reaches the momentum bank. DeformationSensor::ApplyLocalImpulse absorbs part of the impulse
        // and forwards the REMAINDER through ImpulsePasser::PassOnImpulse; the chain terminates here,
        // at slot 0, in VehicleRigidBody::RecievePassedOnImpulse @0x8260DFA0, which (not crashing +
        // params->mbWorldContact) calls VehiclePhysics::ApplyWallContactImpulse @0x825FEA18 ->
        // ExternalPhysicsBody::AddWorldSpace{,Angular}Impulse. Without this bind the chain ends in a
        // null slot and the wall takes no momentum.
        // ⚠️ Still INERT today: the chain HEAD (DeformationSensor::ApplyLocalImpulse) is a log-once
        // gate, so PassOnImpulse is never called. Landed now because it is exact, and because the
        // sensor slice must not land on top of an unbound slot 0.
        mImpulsePasser.SetCollidableBodyMap(0, &mVehicleBody);

        // The X360 stores a forced-hinge budget at +0x6731 when damage is present and the
        // reset-parts branch is selected. v125 still holds the incoming initial-damage vector
        // (vmr128 @0x82639D90); @0x8263A5C4 multiplies it by unk_82FB9B80 (5.0),
        // fctidz truncates lane x toward zero, and @0x8263A5DC/E0 adds one and stores a byte.
        // CheckForForcedDetachment compares this budget with mi16NumHingedParts.
        if (lbDamagePresent && lbDamageZeroOrType1)
        {
            mi8NumPartsToForceHinging = static_cast<s8>(
                static_cast<s32>(__vmulfp(lvfTime.mV, KVF_DAMAGE_AMOUNT_TO_NUM_DETACHED_PARTS_RECIP.mV).x) + 1);
        }
        else
        {
            mi8NumPartsToForceHinging = 0;   // asm: else +26417 = 0
        }

        // The bonnet latch flags only stay set if the existing flag was set AND v155 is false (asm:
        // if (!+26411 || (tmp=1, v155)) tmp=0; +26411=tmp -- i.e. kept only when !v155, where
        // v155 == lbDamageZeroOrType1).
        if (mbBonnetHasOpened && !lbDamageZeroOrType1)
            mbBonnetHasOpened = true;
        else
            mbBonnetHasOpened = false;
        if (mbBonnetLatchedDown && !lbDamageZeroOrType1)
            mbBonnetLatchedDown = true;
        else
            mbBonnetLatchedDown = false;

        // Seed the rest of the per-frame state (asm: +26409/+26415 = v43; +26413/+26414 = 0;
        // +26460 = 0; the +26464 vector cleared; +26480 = 0).
        // ⭐ RE-HOMED 2026-08-27: +26409 is mbIKUpdateRequired -- the THIRD different identification
        // this class's own TUs gave that one byte (this file said mbResetDeformationNextUpdate,
        // _Detach.cpp said mbForceWheelsToDetach, _Update.cpp had it right all along). Arming
        // mbIKUpdateRequired here is what makes a car that reset WITH damage present run its IK/
        // detachment pass on the very next frame -- which is exactly what the asm's `+26409 = v43`
        // (v43 == damage present) says. And +26415 DOES have a named member: mbDontPlayGlassPaneEffects
        // (the old "+26415 has no named member" note was the same off-by-one block).
        mbIKUpdateRequired          = lbDamagePresent;   // asm: +26409 = v43 (damage present)
        mbDontPlayGlassPaneEffects  = lbDamagePresent;   // asm: +26415 = v43

        // ⭐⭐ TWO BYTES RE-SEATED 2026-09-02 (deform close-out wave). These two stores used to go to
        // mbHasBouncedThisFrame / mbBounceRandomParity -- the two INVENTED trailing members declared
        // AFTER miNumBrokenWheels for the cross-car bounce slice, i.e. at host offsets that are not
        // +26413/+26414 at all. The DWARF member order in this class, checked against every anchor
        // this function's own asm provides, puts real members on those two console bytes:
        //     0x671C mfNoDamageTimer          `stfs f0, 0x671C`      @0x8263A664
        //     0x6720 miNumAttachedExhausts    `sth  r17, 0x6720`     @0x8263A250
        //     0x6722 mbActive                 (rig+26402, this header :543)
        //     0x6724 mCullGroup               `stw  r11(1), 0x6724`  @0x8263A5A0
        //     0x6728 mbHasDeformedThisFrame   (model+26408, @0x82649BD4)
        //     0x6729 mbIKUpdateRequired       `stb  r10, 0x6729`     @0x8263A630
        //     0x672B mbBonnetHasOpened        `stb  r11, 0x672B`     @0x8263A60C
        //     0x672C mbBonnetLatchedDown      `stb  r11, 0x672C`     @0x8263A628
        //     0x672D mbForceWheelsToDetach    `stb  r28, 0x672D`     @0x8263A63C   <-- HERE
        //     0x672E mbShowtimeShunting       `stb  r28, 0x672E`     @0x8263A640   <-- HERE
        //     0x672F mbDontPlayGlassPaneEffects `stb r10, 0x672F`    @0x8263A634
        //     0x6731 mi8NumPartsToForceHinging `stb ..., 0x6731`     @0x8263A5E0/E8
        //     0x6734 maGlassPaneStates[10]    10x `stw`              @0x8263A53C
        //     0x675C meAbsorptionSet          `stw`                  @0x8263A648/668
        //     0x6760 mWheelTwistLimits        `stvx128 v126`         @0x8263A64C
        //     0x6770 miNumBrokenWheels        `stb  r28, 0x6770`     @0x8263A650
        // Zero slack anywhere in that chain, and 0x672D is the SAME byte UpdateWheels reads as
        // mbForceWheelsToDetach (`lbz 0x672D`, BrnDeformableObject_Update.cpp:1601). So the console's
        // reset disarms the force-detach latch, and ours did not -- a latch left armed makes the
        // NEXT crash shed all four wheels immediately.
        mbForceWheelsToDetach       = false;    // asm: +26413 = 0
        mbShowtimeShunting          = false;    // asm: +26414 = 0
        // ⚠️ FORK, not a second console store. mbBounceRandomParity / mbHasBouncedThisFrame are a
        // HOST-ONLY duplicate of these same two console bytes (see the header's own FLAG block: they
        // were minted for the ApplyCarCarImpulse slice when +26413/+26414 "had no named member").
        // One console byte, two PC names -- so clearing only the real member would leave the bounce
        // readers on a stale copy. Both halves are cleared until the fork is retired.
        // DELETE-WHEN the bounce slice is re-read against mbShowtimeShunting. (The +26413 half of the
        // fork, mbBounceRandomParity, was retired 2026-09-23: ApplyCarCarImpulse writes the real
        // mbForceWheelsToDetach now, crash parity G19-D1.)
        mbHasBouncedThisFrame       = 0u;

        meAbsorptionSet              = E_ABSORPTIONSET_NORMAL;   // asm: +26460 = 0 (the absorption set slot)

        // ⭐ THREE MORE STORES THE TREE NEVER MADE (2026-09-02). All three are on the wheel path.
        //   0x8263A64C  li r11, 0x6760 ; stvx128 v126, r31, r11   -- v126 is the zero vector
        //   0x8263A650  stb r28, 0x6770(r31)                      -- r28 == 0
        // mWheelTwistLimits is the per-wheel random twist band UpdateWheels' ATTACHED arm writes on
        // every twist, and miNumBrokenWheels is the counter it increments there; neither was ever
        // reset, so miNumBrokenWheels climbed monotonically for the life of the session and each
        // reset car inherited the previous wreck's twist limits.
        mWheelTwistLimits.mV = __vspltisw(0);   // asm: +0x6760 = 0
        miNumBrokenWheels  = 0;                                   // asm: +0x6770 = 0
        //   0x8263A594  stb r28, 0x712(r9)   with r9 == *(this+0x194C) == the attached VehiclePhysics
        // -- the vehicle's own "has started deforming" latch, which DeformableObject::
        // ApplySensorImpulse @0x82607F28 sets for every owner and nothing here cleared.
        mVehicleBody.GetVehiclePhysics()->ClearStartedDeforming();   // asm: vehicle+0x712 = 0
        //   0x8263A5A0  stw r11(1), 0x6724(r31)
        // FLAG: the member at +0x6724 is DWARF-named mCullGroup and nothing in the tree reads it
        // yet, so this store is inert today; it is landed because it is unambiguous in the asm and
        // the seat is pinned with zero slack on both sides (mbActive @0x6722, +26408 @0x6728).
        mCullGroup = 1u;                                          // asm: +0x6724 = 1

        // A type-1 (full-crash) reset arms the absorption cooldown timer band (asm: if (a28==1) {
        // +26396 = 1.5; +26460 = 4 }). +26460 == meAbsorptionSet here maps onto E_ABSORPTIONSET_INVINCIBLE(4).
        if (static_cast<s32>(leResetType) == 1)
        {
            mfNoDamageTimer = 1.5f;                          // asm: +26396 = 1.5
            meAbsorptionSet = E_ABSORPTIONSET_INVINCIBLE;    // asm: +26460 = 4
        }

        // Final: rebuild the deformed bounding box (asm tail-call UpdateDeformedBBox).
        UpdateDeformedBBox();
    }

    // =================================================================================================
    // ResetJointVelocities @ 0x825DF810 (34 instr) -- ⭐ BODIED 2026-08-14 (deformation-mount wave).
    // For each LIVE physical part (mau8PhysicalBodyPartPoolIndex[0..mi16NumPhysicalParts)): fetch
    // the pooled part (Pool::GetPart via the manager -- the console passes the manager pointer
    // straight as the pool `this`, mPartPool being the manager's one member at +0; the host path
    // is the header-inline GetPartFromIndex forward), derive the part's own IK-part index from
    // the packed handle (`ld part+0x1D0; srdi 32; & 0x3FF` == the entity word's low 10 bits), and
    // if this object's maPartStates[index] == E_PART_STATE_HINGED(3), zero the part's JOINT
    // VELOCITY -- the w lane of mLocalGraphicsPositionPlusJointVelocity, xyz KEPT (`vrlimi128
    // v13, v0, 1, 0`; PS3 @0x6F8E64 vperm<0,1,2,7> vs zeros agrees). ⚠️ The walls-wave census
    // phrased this as "zero the xyz keeping w" -- BOTH console listings say the opposite; the w
    // lane IS the packed joint velocity, so the semantic is simply SetJointVelocity(0).
    // The asm re-reads mi16NumPhysicalParts each iteration; kept.
    // =================================================================================================
    void DeformableObject::ResetJointVelocities(DetachedPartManager* lpPartMgr)
    {
        for (s16 li16Part = 0; li16Part < mi16NumPhysicalParts; ++li16Part)
        {
            PhysicalBodyPart* lpPart =
                lpPartMgr->GetPartFromIndex(mau8PhysicalBodyPartPoolIndex[li16Part]);

            // The part's IK-part index out of the packed handle (entity word low 10 bits). Read
            // through the public packed-id accessor (the console `ld`s the same 8 bytes inline).
            const CgsSceneManager::VolumeInstanceId lContactVolume = lpPart->GetContactVolumeInstanceId();
            const CgsSceneManager::EntityId lEntityId(static_cast<u32>(
                lContactVolume.muId >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX));
            const u16 luPartIndex = lEntityId.GetPartIndex();

            if (maPartStates[luPartIndex] == static_cast<u8>(E_PART_STATE_HINGED))
            {
                const VecFloat lvfZeroVelocity(__vspltisw(0));
                lpPart->SetJointVelocity(lvfZeroVelocity);
            }
        }
    }

    // =================================================================================================
    // PrepareIKPart @ 0x826074B0
    //   For one IK body part (index liIndex): mark its part-state (ATTACHED_IK if the part is
    //   detachable, else NON_DETACHABLE; forced NON_DETACHABLE when the deformation-parts debug flag is
    //   off), then -- for the WHEEL part types only -- find the part's left/right-most tag points and
    //   record them into this car's wheel tag-point index map (start-index + found index). Every
    //   find-most-tag-point result is asserted != -1 (non-gating tripwire, verbatim messages).
    // =================================================================================================
    void DeformableObject::PrepareIKPart(s32 liIndex)
    {
        IKBodyPart& lrPart = maIKParts[liIndex];

        // Part state: detachable -> ATTACHED_IK(2), else NON_DETACHABLE(1) (asm: *v6 = v5 ? 2 : 1).
        if (lrPart.DetachablePart())
            maPartStates[liIndex] = static_cast<u8>(E_PART_STATE_ATTACHED_IK);
        else
            maPartStates[liIndex] = static_cast<u8>(E_PART_STATE_NON_DETACHABLE);

        // Deformation-parts disabled -> force NON_DETACHABLE (asm: if (!byte_82F2A345) *v6 = 1).
        if (!gbDeformationPartsEnabled)
            maPartStates[liIndex] = static_cast<u8>(E_PART_STATE_NON_DETACHABLE);

        // The part's first-tag-point index in this car's tag-point pool (asm: v8 = result[117] ==
        // IKBodyPartSpec +468 == miStartIndexOfTagPoints, where `result` is the part's driven-part
        // spec from StreamedDeformationSpec::GetDrivenPartSpec(liIndex)). The found left/right index
        // is RELATIVE to the part's own tag window and is added to this base to give the absolute
        // wheel tag-point index.
        // ⭐ UN-PINNED 2026-09-02 (rest-rows wave): the old FLAG pinned this to 0 -- "accessor not
        // exposed" -- but IKBodyPart::Construct has consumed GetStartIndexOfTagPoints() since the
        // deformation mount. Measured on the Cavalry: wheel map {1,1,1,2} (every wheel bound to the
        // first two tag points of the whole car, both at the FRONT axle) where the spec says
        // {82,84,95,96}; the rear wheels' arches never received the suspension term at all.
        const s32 liStartIndexOfTagPoints =
            mpDeformationSpec->GetDrivenPartSpec(liIndex)->GetStartIndexOfTagPoints();

        // Only the wheel part types map a tag point into the wheel tag-point index array. The switch
        // keys are the asm part-type codes (see the FLAGGED enum above). The writes land in this car's
        // wheel tag-point index map (asm: *(this+3920..3923)).
        switch (static_cast<s32>(lrPart.GetPartType()))
        {
            case E_BODY_PART_WHEEL_FL:   // 0x30 -- left-most tag point -> slot 0
            {
                const s32 liLeftMostIndex = lrPart.FindLeftMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 722);
                mu8WheelTagPointIndices[0] = static_cast<u8>(liLeftMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_FR:   // 0x31 -- right-most tag point -> slot 1
            {
                const s32 liRightMostIndex = lrPart.FindRightMostTagPoint();
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 723);
                mu8WheelTagPointIndices[1] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_RL:   // 0x32 -- left-most tag point -> slot 2
            {
                const s32 liLeftMostIndex = lrPart.FindLeftMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 738);
                mu8WheelTagPointIndices[2] = static_cast<u8>(liLeftMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_RR:   // 0x33 -- right-most tag point -> slot 3
            {
                const s32 liRightMostIndex = lrPart.FindRightMostTagPoint();
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 739);
                mu8WheelTagPointIndices[3] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_REAR_PAIR:   // 0x82 -- both -> slots 2 (L) and 3 (R)
            {
                const s32 liLeftMostIndex  = lrPart.FindLeftMostTagPoint();
                const s32 liRightMostIndex = lrPart.FindRightMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex  != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 768);
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 750);
                mu8WheelTagPointIndices[2] = static_cast<u8>(liLeftMostIndex  + liStartIndexOfTagPoints);
                mu8WheelTagPointIndices[3] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_FRONT_PAIR:  // 0x83 -- both -> slots 0 (L) and 1 (R)
            {
                const s32 liLeftMostIndex  = lrPart.FindLeftMostTagPoint();
                const s32 liRightMostIndex = lrPart.FindRightMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex  != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 777);
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 759);
                mu8WheelTagPointIndices[0] = static_cast<u8>(liLeftMostIndex  + liStartIndexOfTagPoints);
                mu8WheelTagPointIndices[1] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            default:
                break;
        }
    }

    // =================================================================================================
    // Release @ 0x8263A698
    //   Tear this car out of the simulation: assert it was active, remove its physical parts/joints and
    //   detached wheels, then invalidate the handling-body / entity ids, drop the spec pointer and clear
    //   the active/index state. The asm:
    //     CGS_ASSERT(mbActive, "mbActive")
    //     RemovePhysicalPartsAndJoints(input, scene, partMgr)
    //     DetachedWheelManager::RemoveVehicleWheels(wheelMgr, input, mHandlingBodyID, mGlobalEntityId)
    //     mHandlingBodyID.SetInvalid(); mGlobalEntityId.SetInvalid(); mpDeformationSpec = 0;
    //     (+26286/+26288 cleared; +26290 index = -1; +26402 active = 0)
    //   DWARF tail names CgsPhysics::RigidBodyId::SetInvalid + CgsSceneManager::EntityId::SetInvalid.
    // =================================================================================================
    void DeformableObject::Release(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                   CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpScene,
                                   DetachedPartManager* lpPartMgr, DetachedWheelManager* lpWheelMgr)
    {
        CGS_ASSERT_AT(mbActive, "mbActive",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp",
            809);

        // Drop physical parts/joints, then this car's detached wheels (0x8263A6F8..0x8263A708: r3
        // wheelMgr, r4 input, r5 scene, r6 = ld 0x6710 == mHandlingBodyID). Crash parity G20-D5,
        // 2026-09-23: the tree discarded lpWheelMgr under a stale "only forward-declared" banner, so a
        // removed model's shed wheels stayed live in the 20-slot DetachedWheelManager forever.
        RemovePhysicalPartsAndJoints(lpInput, lpScene, lpPartMgr);
        lpWheelMgr->RemoveVehicleWheels(lpInput, lpScene, mHandlingBodyID);

        mHandlingBodyID.SetInvalid();
        mGlobalEntityId = 0xFFFFFFFFu;
        mpDeformationSpec = 0;
        mi16NumPhysicalParts = 0;
        mi16NumHingedParts = 0;
        mu16DeformableObjectIndex = 0xFFFFu;
        mbActive = false;
    }

    // =================================================================================================
    // ResetSensors @ 0x82623D60 (X360, 718 instr) -- ⭐ BODIED 2026-08-14 (deformation-mount wave).
    // THE spec -> sensor/sphere seeding: without it a registered car is a hollow shell (no spheres
    // -> no contact tests). The PS3 twin (@0x7446FC, DecFIGS) names the signature verbatim:
    //   ResetSensors(const Vector3Plus lDamageScale, const Vector3 lPosLimits,
    //                const Vector3 lNegLimits, const Vector3 lDamagePoint)
    // (the frozen-header arg names lA..lD are kept; the roles are the PS3 names, in order).
    //
    // THREE PHASES, each verified on BOTH console listings:
    //
    //  (1) per-sensor seeding (X360 0x82623E44..0x82623F1C): for each of the spec's
    //      mu8NumDeformationSensors sensors: DeformationSensor::Prepare(&maDeformationSensors[i],
    //      spec sensor i (inlined checked accessor, :201 assert), &maLocalSensorSpheres[i],
    //      &maWorldSensorSpheres[i], carTransform-by-value, then the four vector args forwarded
    //      VERBATIM (vmr v1..v4 restores the original registers). Then the inlined
    //      ImpulsePasser::SetCollidableBodyMap(spec->mu8SceneIndex (`lbz 0x32(spec)`), &sensor)
    //      with its own BrnImpulsePasser.cpp:135 bounds assert, and the sensor's volume-instance
    //      id = (mHandlingBodyID's HIGH dword == the entity word; `clrrdi r10,r10,32`) | sceneIndex
    //      (`std sensor+0x190` == the promoted mVolInstId; PS3 spells it mVolInstId.muId).
    //
    //  (2) per-wheel mapping (0x82623FF4..0x8262468C, 4 wheels): read the wheel's LOCAL position
    //      (vehicle wheel array; the Wheel.h:412 "Invalid wheel position ... please tell Graham D."
    //      NaN sweep, fire-and-continue), transform to world by the car transform (vmaddfp
    //      cascade), find the CLOSEST live sensor by |worldSphereCentre - wheelWorld| (read through
    //      each sensor's mpWorldSpaceSphere pointer, `lwz sensor+0x1A0`; vmsum3fp128 +
    //      vrsqrtefp/Newton + vsel zero-guard == guarded sqrt), assert one was found
    //      (BrnDeformableObject.cpp:911 -- the console composes a multi-line diagnostic into the
    //      assert buffer; the CONDITION is the tripwire, reproduced with the leading message), and
    //      write mau8WheelToSensorMap[wheel]. Then append the wheel's own collision sphere at
    //      maWorldSensorSpheres[numSensors + wheel]:
    //        centre = wheelWorld + KV_UP * (mScale.x * 0.5) * 0.5   -- KV_UP == unk_82181510,
    //                 image-read (0, 1, 0, 0); the two 0.5s are vcsxwfp(1,1) splats, kept literal
    //        radius = mScale.x * 0.5
    //      where mScale.x is the spec's WheelSpec lane (`spec + 96 + 48*wheel` lane 0, via the
    //      inlined GetWheelSpec with its :257 "liWheel < eNumWheels" assert).
    //
    //  (3) swept-sphere seeding (0x82624690..0x82624880), gated on mbDoSweptSphereTests
    //      (`lbz this+0x672A`): for each of the numSensors+4 world spheres, the point velocity
    //      v = linVel + cross(angVel, centre - carPos) (the vpermwi-0x63 cross pair -- PS3 names
    //      gCrossProductPermuteConstant), then maSweptSpheres[i] = { world sphere verbatim,
    //      (normalize(v), |v| * KF_CONSOLE_TIMESTEP) } via the inlined SweptSphere::Set pair of
    //      16-byte stores. KF_CONSOLE_TIMESTEP == flt_82095EE0, image-read 0.016666668 (the
    //      console's baked 1/60 SIM step -- a source constant, NOT the render-rate coupling).
    //      The (dir.x, dir.y, dir.z, len) packing is the vperm pair over unk_82CDA3C0/82CDA400
    //      (image-read byte selectors) + vsldoi-8 merge == exactly that component assembly.
    //      The rsqrt path leaves the direction unguarded at zero; only length is vsel-guarded.
    //
    // ASSERTS are non-gating tripwires (fire-and-continue), exactly as the asm falls through.
    // Constants image-verified this wave via x360rd.py: unk_82181510 = (0,1,0,0);
    // flt_8208F5EC = FLT_MAX (3.4028235e38); flt_82095EE0 = 0.016666668.
    // =================================================================================================
    void DeformableObject::ResetSensors(Vector3Plus lA, Vector3 lB, Vector3 lC, Vector3 lD)
    {
        // :848 -- the spec must be resolved before sensors can be seeded (fire-and-continue).
        CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 848);

        BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();

        // The car transform: the asm copies the vehicle's four transform rows (+0x10..+0x40) to
        // the stack ONCE and passes the copy by value to every sensor Prepare.
        const Matrix44Affine lWorldTransform = lpVehicle->GetTransform();

        // Sensor count captured once (asm r8/v157); the per-index accessor still asserts per pull.
        const s32 liNumSensors = static_cast<s32>(mpDeformationSpec->mu8NumDeformationSensors);

        // ---- phase 1: per-sensor Prepare + impulse-passer map + volume-instance id --------------
        for (s32 liSensor = 0; liSensor < liNumSensors; ++liSensor)
        {
            // Inlined StreamedDeformationSpec::GetDeformationSensorSpec (its own :201 assert).
            const SensorSpec* lpSensorSpec = mpDeformationSpec->GetDeformationSensorSpec(liSensor);

            // The sensor's collidable-body slot (sensor spec +0x32 == mu8SceneIndex, `lbz 0x32`).
            const u8 lu8SceneIndex = lpSensorSpec->GetSceneIndex();

            DeformationSensor& lrSensor = maDeformationSensors[liSensor];
            lrSensor.Prepare(lpSensorSpec, &maLocalSensorSpheres[liSensor],
                             &maWorldSensorSpheres[liSensor], lWorldTransform,
                             lA, lB, lC, lD);   // the four args forwarded verbatim (vmr v1..v4)

            // Inlined ImpulsePasser::SetCollidableBodyMap (its own :135 bounds assert).
            mImpulsePasser.SetCollidableBodyMap(static_cast<s32>(lu8SceneIndex), &lrSensor);

            // The sensor's volume-instance id: the handling-body ENTITY word (high dword of the
            // 8-byte id) keyed with this sensor's collidable-body index (`clrrdi` + `or` + `std`).
            lrSensor.mVolInstId.muId =
                (static_cast<u64>(mHandlingBodyID) & 0xFFFFFFFF00000000ull)
                | static_cast<u64>(lu8SceneIndex);


        }

        // ---- phase 2: closest sensor per wheel + the four appended wheel spheres ----------------
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            const Vehicle::Wheel& lrWheel =
                lpVehicle->GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel));

            CGS_ASSERT(vpu::IsValid(lrWheel.mPosition), "Invalid wheel position: , please tell Graham D.");
            const __vector4 vWheel = lrWheel.mPosition.mV;
            const Matrix44Affine& lWheelTransform = lpVehicle->GetTransform();
            __vector4 vWorld = __vmaddfp(lWheelTransform.xAxis.mV, __vspltw(vWheel, 0), lWheelTransform.wAxis.mV);
            vWorld = __vmaddfp(lWheelTransform.yAxis.mV, __vspltw(vWheel, 1), vWorld);
            vWorld = __vmaddfp(lWheelTransform.zAxis.mV, __vspltw(vWheel, 2), vWorld);
            const Vector3 lvWheelWorld(vWorld);

            // Nearest live sensor by WORLD sphere centre distance -- read through each sensor's
            // own mpWorldSpaceSphere pointer exactly as the asm does (`lwz sensor+0x1A0`).
            f32 lfMinDistance = FLT_MAX;   // flt_8208F5EC == FLT_MAX seed
            u8  lu8MinIndex   = 0xFFu;           // li r15, 0xFF sentinel
            for (s32 liSensor = 0; liSensor < liNumSensors; ++liSensor)
            {
                const CgsGeometric::Sphere* lpWorldSphere = maDeformationSensors[liSensor].GetWorldSpaceSphere();
                const Vector3Plus& lrCentre = lpWorldSphere->mData;
                const Vector3 lvDelta(__vsubfp(lrCentre.mV, lvWheelWorld.mV));
                // vmsum3fp128 + vrsqrtefp/2xNewton + vsel zero-guard == the guarded Magnitude.
                const f32 lfDistance = vpu::Magnitude(lvDelta);
                if (lfDistance < lfMinDistance)
                {
                    lfMinDistance = lfDistance;
                    lu8MinIndex   = static_cast<u8>(liSensor);
                }
            }

            // :911 -- the console composes "Failed to find closest sensor to wheel\n" + a full
            // diagnostic dump (wheel local pos / index / car transform / NumSensors /
            // lu8MinDistanceSensorIndex) into the assert buffer. The CONDITION is the tripwire;
            // fire-and-continue.
            CGS_ASSERT_AT(static_cast<s32>(lu8MinIndex) < liNumSensors,
                       "Failed to find closest sensor to wheel\n", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 911);   // BrnDeformableObject.cpp:911

            mau8WheelToSensorMap[liWheel] = lu8MinIndex;   // stbx this+0x66E0+wheel

            // Inlined GetWheelSpec (its own :257 "liWheel < eNumWheels" assert) -> mScale lane 0
            // (`spec + 96 + 48*wheel`, the WheelSpec's mScale.x).

            // The appended wheel sphere: centre raised along KV_UP (unk_82181510 == (0,1,0,0),
            // image-read) by (scale*0.5)*0.5; radius = scale*0.5 (the two vrlimi w-lane writes,
            // second wins).
            Vector3Plus& lrWheelSphere = maWorldSensorSpheres[liNumSensors + liWheel].mData;
            const __vector4 vHalf = __vcfsx(__vspltisw(1), 1);
            const __vector4 vScale = __vspltw(mpDeformationSpec->GetWheelSpec(liWheel)->mScale.mV, 0);
            const __vector4 vRadius = __vmulfp(vScale, vHalf);
            const Vector3 vUp(0.0f, 1.0f, 0.0f);
            const __vector4 vRaised = __vmaddfp(__vmulfp(vUp.mV, vRadius), vHalf, lvWheelWorld.mV);
            lrWheelSphere.mV = __vrlimi(vRaised, vRadius, 1, 0);
        }

        // ---- phase 3: swept-sphere seeding (gated on mbDoSweptSphereTests, `lbz +0x672A`) -------
        if (mbDoSweptSphereTests)
        {
            // flt_82095EE0, image-read: the console's baked 1/60 sim step (a source constant).
            const f32 KF_CONSOLE_TIMESTEP = 0.016666668f;

            const Vector3& lvCarPos     = lpVehicle->GetPosition();          // rows base +0x40
            const Vector3& lvLinearVel  = lpVehicle->GetLinearVelocity();    // +0x50
            const Vector3& lvAngularVel = lpVehicle->GetAngularVelocity();   // +0x60

            // Sensor spheres (loop A) then the four wheel spheres (loop B) -- identical math, one
            // contiguous index range over maWorldSensorSpheres / maSweptSpheres.
            for (s32 liSphere = 0; liSphere < liNumSensors + 4; ++liSphere)
            {
                const Vector3Plus& lrSphere = maWorldSensorSpheres[liSphere].mData;

                // r = centre - carPos; v = linVel + cross(angVel, r) (the vpermwi-0x63 cross pair;
                // PS3 names gCrossProductPermuteConstant).
                const __vector4 vR = __vsubfp(lrSphere.mV, lvCarPos.mV);
                const __vector4 vAngular = lvAngularVel.mV;
                const __vector4 vProduct = __vmulfp(vAngular, __vpermwi(vR, 0x63));
                const __vector4 vCross = __vpermwi(__vnmsubfp(__vpermwi(vAngular, 0x63), vR, vProduct), 0x63);
                const __vector4 vPointVel = __vaddfp(vCross, lvLinearVel.mV);
                const __vector4 vSquared = __vmsum3fp(vPointVel, vPointVel);
                const __vector4 vOne = __vcfsx(__vspltisw(1), 0);
                const __vector4 vHalf = __vcfsx(__vspltisw(1), 1);
                __vector4 vReciprocal = __vrsqrtefp(vSquared);
                for (u32 step = 0; step < 2; ++step)
                {
                    const __vector4 vSquare = __vmulfp(vReciprocal, vReciprocal);
                    const __vector4 vHalfEstimate = __vmulfp(vReciprocal, vHalf);
                    vReciprocal = __vmaddfp(vHalfEstimate, __vnmsubfp(vSquared, vSquare, vOne), vReciprocal);
                }
                const __vector4 vSpeed = __vsel(__vmulfp(vSquared, vReciprocal), __vspltisw(0), __vcmpeqfp(vSquared, __vspltisw(0)));
                const __vector4 vDirection = __vmulfp(vPointVel, vReciprocal);
                const Vector3 vStep(KF_CONSOLE_TIMESTEP, 0.0f, 0.0f);
                const __vector4 vDistance = __vmulfp(vSpeed, __vspltw(vStep.mV, 0));
                const Vector3Plus lSphere = lrSphere;
                const Vector3Plus lSweep(__vrlimi(vDirection, vDistance, 1, 0));
                maSweptSpheres[liSphere].Set(lSphere, lSweep);
            }
        }


    }

    // =============================================================================================
    // ResetScratching -- DWARF BrnDeformableObject.cpp:1000 (locals `u8 lu8NumSensors`, `u8 i`);
    // PS3 out of line @0x6B9D7C, X360 inlined into DeformationManager::ProcessEvents @0x82644E38 at
    // 0x82644ED0..0x82644F04 (the paint-shop respray, game action 98 -> mbResetPlayerScratches):
    //     lwz r11, 0x18E0(model)  ; lbz r9, 0x652(r11)   the SPEC's own sensor count (no +4 wheels)
    //     beq skip ; lfs f0, flt_82001CC0 (x360rd 00000000 == 0.0f)
    //     loop: mulli 0x1B0 ; add model ; stfs f0, 0x1AF4(r10)   == maDeformationSensors[i] +0x1A4,
    //           i.e. mfScratchAmount (0x1950 + 0x1A4) ; clrlwi 24 ; cmplw ; blt
    // PS3 is the same (lwz 0x18E0 / lbz 0x652 / addi 0x1950 / stfs 0x1A4, stride 0x1B0). Crash parity
    // G24-D1 (2026-09-23): declared, never bodied; the manager's ProcessEvents skipped it behind a
    // FLAG claiming UpdateSkinningOffsets resets the scratch -- it does not (0x825DFA90 never stores to
    // sensor+0x1A4), and UpdateIK READS sensor+0x1A4 (0x826088DC/0x826088E8) to re-blend each tag
    // point's scratch, so the player's scratches survived a respray.
    // =============================================================================================
    void DeformableObject::ResetScratching()
    {
        const u8 lu8NumSensors = mpDeformationSpec->mu8NumDeformationSensors;
        for (u8 i = 0; i < lu8NumSensors; ++i)
        {
            maDeformationSensors[i].SetScratchAmount(0.0f);
        }
    }

    // =============================================================================================
    // UpdateSensorDisplacements @0x825DF898
    //
    // ⭐⭐ Advance every deformation sensor's point-displacement vector by ONE FRAME OF ITS OWN
    // MOTION. For each bare deformation sensor (GetNumSensors() - 4 ==
    // mpDeformationSpec->mu8NumDeformationSensors, the asm's `lbz r9, 0x652(spec)`):
    //   * p = bodyRotation * mpLocalSpaceSphere->centre    -- the sensor's world-space offset,
    //   * pointVelocity = mLinearVelocity + mAngularVelocity x p   (the standard rigid-body point
    //     velocity; the asm builds the cross with the vpermwi128 0x63 yzx double-permute),
    //   * displacement.xyz = pointVelocity * timeStep      (v127 == the VecFloat arg),
    //   * vrlimi128 keeps the original w lane (the biggest-impulse magnitude).
    // The mbActive tripwire (line 1027) is non-gating. The dense VMX is modelled per-lane.
    //
    // ⭐⭐⭐ WHY THIS FUNCTION IS LOAD-BEARING (2026-08-16, walls leg 10). The vector it writes is
    // the DENOMINATOR of DeformationSensor::ValidateAndAddContact's impact-time latch -- the single
    // gate that decides whether a contact ever becomes a deformation impulse. Two independent
    // defects met here: this body dropped both velocity terms, AND the manager-level
    // DeformationManager::UpdateSensorDisplacements that drives it was an inert conductor gate, so
    // no sensor displacement was ever written at all. Measured live before the fix, at 30.4 m/s
    // into a wall: `[latch] WALLFACE ... disp 0.000000 0.000000 0.000000`.
    // =============================================================================================
    void DeformableObject::UpdateSensorDisplacements(VecFloat lvfTimeStep)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1027);   // line 1027 (non-gating tripwire)

        const s32 liNumSensors = GetNumSensors() - 4;   // *(mpDeformationSpec + 1618)
        if ( liNumSensors <= 0 )
        {
            return;
        }

        for (s32 li = 0; li < liNumSensors; ++li)
        {
            DeformationSensor& lrSensor = maDeformationSensors[li];
            const Vehicle::VehiclePhysics* lpBody = mVehicleBody.GetVehiclePhysics();
            const Matrix44Affine& lBodyTransform = lpBody->GetTransform();
            const __vector4 vSource = lrSensor.GetLocalSpaceSphere()->mData.mV;
            __vector4 vPosition = __vmulfp(lBodyTransform.yAxis.mV, __vspltw(vSource, 1));
            vPosition = __vmaddfp(lBodyTransform.xAxis.mV, __vspltw(vSource, 0), vPosition);
            vPosition = __vmaddfp(lBodyTransform.zAxis.mV, __vspltw(vSource, 2), vPosition);
            const __vector4 vAngular = lpBody->GetAngularVelocity().mV;
            const __vector4 vProduct = __vmulfp(vAngular, __vpermwi(vPosition, 0x63));
            const __vector4 vCross = __vpermwi(__vnmsubfp(__vpermwi(vAngular, 0x63), vPosition, vProduct), 0x63);
            const __vector4 vPointVelocity = __vaddfp(lpBody->GetLinearVelocity().mV, vCross);
            const __vector4 vDisplacement = __vmulfp(vPointVelocity, lvfTimeStep.mV);
            lrSensor.mPointDisplacement_BiggestImpulseThisFrame.mV =
                __vrlimi(vDisplacement, lrSensor.mPointDisplacement_BiggestImpulseThisFrame.mV, 1, 0);
        }
    }

    bool DeformableObject::ApplyCarWorldImpulse(const StoredImpulseContact& lContact,
                                                VecFloat lvfTimeStep, VecFloat lvfIteration,
                                                s32 liSensorIndex)
    {
        BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();

        // Relative motion of the body point at the contact.
        const Vector3 lvR = vpu::Subtract(lContact.mPointOnA, lpVehicle->GetPosition());
        const Vector3 lRelativeMotion =
            vpu::Add(lpVehicle->GetLinearVelocity(), vpu::Cross(lpVehicle->GetAngularVelocity(), lvR));

        // Separating contact: no impulse.
        if ( vpu::Dot(lRelativeMotion, lContact.mNormal) >= 0.0f )
        {
            return false;
        }

        const VecFloat lvfRestitution = GetVehicleWorldRestitution(lContact);

        Vector3 lImpulse(__vspltisw(0));
        VecFloat lvfInvInertia(0.0f);
        VecFloat lvfImpulseMagnitude = GetVehicleBody().CalculateCollisionImpulseWithInanimateObject(
            lContact.mPointOnA, lRelativeMotion, lContact.mNormal, lvfRestitution, &lImpulse, &lvfInvInertia);

        if ( lpVehicle->IsPlayerVehicleInShowtime() )   // 0x82624990, the vtable +0x10 virtual
        {
            // 0x826249C4..0x82624A40 -- the LANDING gate, decoded operand for operand. The console
            // builds sign(n.y) with a vcmpgtfp/vcmpgefp/vsel pair, multiplies it by n.y twice and
            // compares the product against n.x*n.x + n.z*n.z:
            //     |n.y| * n.y  >=  n.x^2 + n.z^2
            // which is true only for an UPWARD-dominant normal (a landing), n.y == 0 aside. The
            // form is transcribed rather than re-derived as `n.y > 0 && ...`, because those two
            // spellings differ on a degenerate all-zero normal.
            const Vector3& lrN = lContact.mNormal;
            const f32 lfSignY  = (lrN.mV.y > 0.0f) ? 1.0f : ((lrN.mV.y < 0.0f) ? -1.0f : 0.0f);
            if ( (lfSignY * lrN.mV.y) * lrN.mV.y >= (lrN.mV.x * lrN.mV.x + lrN.mV.z * lrN.mV.z) )
            {
                BrnPhysics::Vehicle::RaceCarPhysics* lpRaceCar = AsRaceCarPhysics();
                if ( lpRaceCar != 0 )
                {
                    // ⚠️ OPERAND CORRECTED 2026-09-05 against ARTIST: `lvx128 v1, r0, r29`
                    // @0x82624A50 loads the contact base (r29 == &lContact, i.e. +0x00 ==
                    // mPointOnA), NOT r30 (== contact+0x20 == mNormal), which is live in the same
                    // register window. The old body passed the normal. SetJustBounced stores that
                    // vector into the lbBounceBoosting record at 0x82FB8490 (`stvx128 v127, r11,
                    // 0x10` @0x825B8D9C), so it is a bounce POSITION.
                    const CgsSceneManager::EntityId lNoEntity = 0u;
                    lpRaceCar->SetJustBounced(lContact.mPointOnA, false, false, lNoEntity);
                    if ( lpRaceCar->ShouldBounceBoostNextImpact() )
                    {
                        // ⚠️⚠️ SHAPE CORRECTED 2026-09-05 against ARTIST -- the numbers were right
                        // and the arithmetic they were used in was not. The old body did
                        // `mag = max(mag * 2.0, 8.0)` on the SCALAR magnitude. The console
                        // (0x82624A78..0x82624AE4) scales the IMPULSE VECTOR and floors only its
                        // Y lane, against 8.0 times the body's MASS:
                        //     0x82624A98  vmulfp128 v0, v12, v0     ; impulse *= 2.0 (unk_82FB81E0)
                        //     0x82624AB0  lvx128 v12, r10, r9       ; r9 == 0xE0 -> B+0xE0, which is
                        //                                           ; ExternalPhysicsBody+0xD0 == mfMass
                        //     0x82624AB4  vmulfp128 v13, v13, v12   ; 8.0 (unk_82FB9E80) * mass
                        //     0x82624ACC/D0  fsubs + fsel           ; max(impulse.y, 8.0*mass)
                        //     0x82624AD4  stfs f0, 0xB4(r1)         ; only lane 1 is written back
                        // i.e. a showtime landing is guaranteed 8 m/s worth of UPWARD momentum. A
                        // bare 8.0 was not merely a different number, it was a different unit
                        // (~8 N.s instead of ~11,200 N.s on a 1400 kg car).
                        lImpulse = vpu::Mult(lImpulse, KF_SHOWTIME_BOUNCE_BOOST_SCALE);
                        const f32 lfMinBounce =
                            KF_SHOWTIME_MIN_WORLD_BOUNCE_POWER.mV.x * GetVehicleBody().GetMass().mV.x;
                        if ( lImpulse.mV.y < lfMinBounce )
                        {
                            lImpulse.mV.y = lfMinBounce;   // the fsel
                        }
                    }
                }
            }
            // ⭐ NOTE THE ASYMMETRY, and it is the console's: the showtime arm does NOT apply the
            // (iteration+1)*0.5 shaping. 0x826249A8..0x826249C0 (the `bne`-not-taken arm) is the
            // only place the factor exists; the showtime arm branches straight to 0x82624AE8.
        }
        else
        {
            // 0x826249A8..0x826249BC, image-read immediates: impulse *= (iteration + 1.0) * 0.5.
            //     vcsxwfp128 v127, v124, 0  == float(1) / 2^0 == 1.0
            //     vcsxwfp128 v13,  v124, 1  == float(1) / 2^1 == 0.5
            //     vaddfp128  v12, v122(iteration), v127 ; vmulfp128 v13, v12, v13
            //     vmulfp128  v10, v0(impulse), v13
            // UpdateContacts feeds iteration == 0 unconditionally (9225f00e: `vspltisw128 v126,0`
            // hoisted out of the apply loop), so this is exactly x0.5 on every world contact.
            const f32 lfShape = (lvfIteration.mV.x + 1.0f) * 0.5f;
            lImpulse = vpu::Mult(lImpulse, lfShape);
        }

        // The WORLD-contact params block. ⭐ RE-READ OFF ARTIST 2026-09-05: the console's params
        // base is r1+0xE0 (`addi r5, r1, 0xE0` @0x82624B30) and ApplySensorImpulse memcpys 0xC0
        // bytes from it (`li r5, 0xC0` @0x826078F8), which pins sizeof(ImpulseParams) == 192 and
        // makes every store below checkable by displacement. ARTIST writes EXACTLY SEVEN fields:
        //     0x82624B10  stvx128 -> r1+0x100  (+0x20)  mImpulsePosition   = lContact.mPointOnA
        //     0x82624B4C  stw   0 -> r1+0x130  (+0x50)  mePositionSpace    = WORLD_SPACE
        //     0x82624B44  stvx128 -> r1+0x140  (+0x60)  mvfInverseInertia
        //     0x82624B6C  stvx128 -> r1+0x150  (+0x70)  mvfTimeStep        (v123 == the v1 arg)
        //     0x82624B84  stvx128 -> r1+0x160  (+0x80)  mvfVelocityAlongNormal
        //     0x82624B64  stw     -> r1+0x190  (+0xB0)  mpImpulsePasser    = this+0x18E4
        //     0x82624B80  stb   1 -> r1+0x198  (+0xB8)  mbWorldContact     = true
        //
        // ⛔ AND THREE STORES THIS BODY USED TO MAKE THAT THE CONSOLE DOES NOT -- removed, with the
        // reason, because "the caller sets it" was a load-bearing claim elsewhere in the tree:
        //   * mvfImpulseMagnitude (+0x00) and mWorldImpulseDirection (+0x10). ARTIST leaves both as
        //     stack garbage here; ApplySensorImpulse overwrites them from its OWN arguments the
        //     moment it starts (`vmr128 v120,v4` / `vmr128 v116,v3` in its prologue, then the two
        //     assignments at the head of its params seed), and further uses its local copy of both
        //     slots as scratch (`stw r30, var_290` @0x82607C8C is +0x00 holding a sensor pointer).
        //     Keeping the caller store was therefore harmless but WRONG -- and specifically it
        //     wrote the UNSHAPED solved magnitude into a field the shaped one owns, which is the
        //     exact shape a 2x momentum bug would have taken if anything downstream had read it.
        //   * meAbsorptionSet (+0xB4). ApplySensorImpulse reads it from `this+0x675C` itself
        //     (`lwz r10, 0x675C(r17)` @0x8260793C). The note in BrnDeformableObject_Update.cpp
        //     saying "the world path set it in the caller, so this is the console's own single
        //     point of truth for both paths" is REFUTED by the asm: neither caller sets it, and
        //     ApplySensorImpulse is the single point of truth for both.
        ImpulseParams lParams;
        lParams.mvfInverseInertia      = lvfInvInertia;                        // 0x82624B44 -> +0x60
        lParams.mvfTimeStep            = lvfTimeStep;                          // 0x82624B6C -> +0x70
        lParams.mePositionSpace        = rw::physics::WORLD_SPACE;             // 0x82624B4C -> +0x50
        lParams.mImpulsePosition       = lContact.mPointOnA;                   // 0x82624B10 -> +0x20
        lParams.mbWorldContact         = true;                                 // 0x82624B80 -> +0xB8
        // +0x80 mvfVelocityAlongNormal @0x82624B84. The value is `vmsum3fp128 v11, v125, v11`
        // @0x82624AF8 (dot3(relMotion, mNormal)) passed through `vandc v12, v11, v12` @0x82624B3C
        // where v12 == vslw(vspltisw -1) == 0x80000000, i.e. the SIGN BIT IS CLEARED. So the field
        // is |closing speed|. The function has already returned false for a separating contact, so
        // the dot is negative here and the abs is what makes ApplySensorImpulse's line-319 `>= 0`
        // assert hold. (The PS3 twin spells the same thing with vsldoi/vaddfp.)
        {
            const f32 lfClosing    = vpu::Dot(lRelativeMotion, lContact.mNormal);
            const f32 lfAbsClosing = (lfClosing < 0.0f) ? -lfClosing : lfClosing;
            {
                const VecFloat lAggregateValue(lfAbsClosing);
                lParams.mvfVelocityAlongNormal = lAggregateValue;
            }
        }
        // +0xB0 mpImpulsePasser -- `addi r10, r31, 0x18E4` @0x82624B48 then `stw r10, 0x190(r1)`
        // @0x82624B64 (the PS3 twin spells the identical pair at 0x746F6C/0x746F98).
        // ⭐⭐ THE CHAIN'S HANDLE: this is the ONLY route by which an ordinary world contact reaches
        // the momentum bank (sensor absorbs -> PassOnImpulse -> slot 0 == &mVehicleBody ->
        // VehicleRigidBody::RecievePassedOnImpulse -> VehiclePhysics::ApplyWallContactImpulse ->
        // ExternalPhysicsBody::AddWorldSpaceImpulse).
        lParams.mpImpulsePasser        = &mImpulsePasser;                      // 0x82624B48/B64

        // ⭐⭐⭐ THE NORMALIZE, now read off ARTIST rather than the PS3 twin. 0x82624AF4 takes
        // `vmsum3fp128 v0, v10, v10` == |shaped impulse|^2, 0x82624B40/0x82624B88 open TWO
        // independent `vrsqrtefp` pipelines over it, each refined twice (the vnmsubfp128/vmaddfp
        // pairs at 0x82624B98..0x82624BE4), and the two results publish the pair the callee wants:
        //     0x82624BD0  vmulfp128 v3, v10, v12   ; impulse * rsqrt  == THE UNIT DIRECTION (arg v3)
        //     0x82624BE8  vmulfp128 v0, v0,  v13   ; |imp|^2  * rsqrt == THE LENGTH          (arg v4)
        //     0x82624BEC  vsel v4, v0, v9, v5      ; v5 == vcmpeqfp128(0, |imp|^2) -> zero guard
        // vpu::NormalizeReturnMagnitude is the house model of exactly that double publish, zero
        // guard included. ⭐ Note the LENGTH is taken from the SHAPED impulse, so the x0.5 above
        // reaches the sensor through this magnitude and not only through the direction.
        Vector3   lImpulseUnit;
        const f32 lfImpulseLength = vpu::NormalizeReturnMagnitude(lImpulse, lImpulseUnit);
        const VecFloat lvfShapedMagnitude(lfImpulseLength);




        // 0x82624BF0. The GPR argument list is pinned by the asm and by the sibling: r7 and r8 are
        // `li r7, 1` @0x82624B2C and `li r8, 0` @0x82624B0C here, while ApplyCarCarImpulse's
        // reversed half sets the pair the other way round (`li r7, 0` @0x82625160 / `li r8, 1`
        // @0x82625150) -- which is exactly the (lbAddToSpy=false, lbUseNormalScaledFriction=true)
        // this TU already committed for that call, so the mapping is corroborated, not assumed.
        // ⚠️ CORRECTED 2026-09-05: lbUseNormalScaledFriction is FALSE on the world path; this body
        // passed true. It cannot change behaviour on ARTIST either -- r8 is never read anywhere in
        // ApplySensorImpulse @0x826078B0 (the register does not appear once in its 699-instruction
        // listing), so the parameter is DEAD in this build of the console too. Corrected because it
        // is now proved, and flagged here so nobody re-derives the flag as a momentum suspect.
        // The sensor argument is `(liSensorIndex + 15) * 0x1B0 + this` (`addi r11, r26, 0xF` /
        // `mulli r11, r11, 0x1B0` / `add r6, r11, r31` @0x82624B00..0x82624B28) == the
        // GetDeformationSensor(liSensorIndex) this call already used: maDeformationSensors is at
        // this + 15*432 and the record stride is 432.
        ApplySensorImpulse(lvfTimeStep, lContact, lParams, lRelativeMotion, lImpulseUnit,
                           lvfShapedMagnitude, GetDeformationSensor(liSensorIndex),
                           /*lbAddToSpy*/ true, /*lbUseNormalScaledFriction*/ false);
        return true;
    }

    // ---------------------------------------------------------------------------------------------
    // ApplyCarCarImpulse
    // ---------------------------------------------------------------------------------------------
    bool DeformableObject::ApplyCarCarImpulse(const StoredImpulseContact& lContact, VecFloat lvfTimeStep,
                                              VecFloat lvfIteration, s32 liSensorIndex,
                                              const CgsNumeric::Random& lRandom)
    {
        // The contact must reference the other car + the sensor on it that owns the contact.
        CGS_ASSERT_AT(lContact.mpOtherSensor  != 0, "lContact.mpOtherSensor", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1149);
        CGS_ASSERT_AT(lContact.mpOtherVehicle != 0, "lContact.mpOtherVehicle", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1150);

        ExternalPhysicsBody&       lThisBody  = GetVehicleBody();
        DeformableObject&          lOtherCar  = *lContact.mpOtherVehicle;
        ExternalPhysicsBody&       lOtherBody = lOtherCar.GetVehicleBody();

        // The contact wakes THIS body (asm 0x82624CAC `stb r29(0), 0x70(vehiclePhysics)` == mbFrozen).
        // ⚠️ ONLY this one: the console never clears the OTHER car's frozen byte here, and the
        // banner that used to read "wakes both bodies" was wrong about the console, not about the
        // code. The other car is woken by its own UpdateFreezing once this impulse gives it speed.
        lThisBody.SetFrozen(false);

        // THE CONTACT COOL-DOWN RESET THIS BODY OWNS.
        // asm 0x82624CB4..0x82624CC8:
        //     lwz  r11, 0x194C(this)            ; the attached VehiclePhysics
        //     addi r11, r11, 0x1060             ; mvTimeStandingStill_CoolDown_...
        //     lvx128 v0 ; vrlimi128 v0, v126(0), 4, 0 ; stvx128 v0
        // mask 4 == insert lane 1 == the .y CoolDown lane. Same lane ReadPotentialContact zeroes
        // for both cars on acceptance; the console zeroes it AGAIN here, for the car being solved.
        {
            BrnPhysics::Vehicle::VehiclePhysics* const lpThisVehicle = mVehicleBody.GetVehiclePhysics();
            if (lpThisVehicle != 0)
            {
                lpThisVehicle->mvTimeStandingStill_CoolDown_TimeWithoutTraction_TimeWithTraction.mV.y = 0.0f;
            }
        }

        // -------- closing velocity at the contact --------
        // Velocity of each body at its contact point (linear + omega x r), in world space.
        const Vector3 lPointVel  = lThisBody.GetLocalVelocity(lContact.mPointOnA, rw::physics::WORLD_SPACE);
        const Vector3 lPoint2Vel = lOtherBody.GetLocalVelocity(lContact.mPointOnB, rw::physics::WORLD_SPACE);

        // THE NEGATED NORMAL. The closing-speed test is computed against -mNormal; against
        // +mNormal no car-on-car contact -- race car vs traffic or race car vs race car -- ever
        // transfers momentum.
        //   X360 0x82624CD8  lvx128  v10, r0, r23         ; r23 == &lContact.mNormal (contact+0x20)
        //        0x82624CD4  vslw128 v0, v127, v127       ; v0 == 0x80000000 splat (the sign bit)
        //        0x82624CEC  vxor    v9, v10, v0          ; v9  == -mNormal
        //        0x82624D4C  vsubfp128 v125, v0, v13      ; v125 == pointVelA - pointVelB
        //        0x82624D50  vmsum3fp128 v122, v125, v9   ; closing == dot3(relMotion, -mNormal)
        //        0x82624D54  vcmpgefp128. v0, v126(0), v122 ; `0 >= closing` -> return 0
        // The contact normal points from B to A, so a car CLOSING on the other has
        // dot(relMotion, +normal) < 0 and dot(relMotion, -normal) > 0. With the un-negated normal
        // the `<= 0` gate rejected exactly the contacts it is meant to accept.
        // ⚠️ The same -mNormal is handed to CalculateCollisionImpulseWithBody below
        // (asm 0x82624D8C `vxor v4, v10, v0` -> the v4 argument slot).
        const Vector3 lRelativeMotion = vpu::Subtract(lPointVel, lPoint2Vel);
        const Vector3 lNegatedNormal  = vpu::Negate(lContact.mNormal);          // 0x82624CEC / 0x82624D8C
        const f32     lfClosingSpeed  = vpu::Dot(lRelativeMotion, lNegatedNormal);

        // Separating (or at rest): nothing to do (asm: the `0 >= closingSpeed` early `_restvmx_122(0)`).
        if (lfClosingSpeed <= 0.0f)
            return false;

        // -------- solve the two-body collision impulse --------
        // THE RESTITUTION ARGUMENT IS A HARD ZERO, not
        // GetVehicleWorldRestitution. `vmr128 v5, v126` @0x82624D98 with v126 == vspltisw128 0
        // (@0x82624C94), and the function's xrefs_from carries NO call to
        // GetVehicleWorldRestitution at all (only CalculateCollisionImpulseWithBody,
        // SetJustBounced, IsBounceBoosting and ApplySensorImpulse). The GetVehicleWorldRestitution
        // call that stood here was imported from the WORLD sibling, where the PS3 body really does
        // consult it. A car-on-car shunt in Burnout is perfectly inelastic; cars do not bounce off
        // each other.
        const VecFloat lvfRestitution(0.0f);   // v5 == v126 == 0

        Vector3  lImpulse;        // j * n  (the impulse vector the solver writes)
        VecFloat lvfInvInertiaA;  // this car's inverse effective-mass term
        VecFloat lvfInvInertiaB;  // the other car's inverse effective-mass term
        const VecFloat lvfImpulseMagnitude = lThisBody.CalculateCollisionImpulseWithBody(
            lOtherBody, lContact.mPointOnA, lContact.mPointOnB, lRelativeMotion, lNegatedNormal,
            lvfRestitution, &lImpulse, &lvfInvInertiaA, &lvfInvInertiaB);


        // -------- Showtime / bounce-boost shaping (0x82624DB4..0x82625040) --------
        Vehicle::RaceCarPhysics* lpRaceCarPhysics = AsRaceCarPhysics();
        const bool lbThisInShowtime = lpRaceCarPhysics->IsPlayerVehicleInShowtime();
        if (lbThisInShowtime)
        {
            if ((static_cast<u32>(lOtherCar.GetGlobalEntityId()) >> 24) == KU_TRAFFIC_ENTITY_OWNER)
            {
                const bool lbOverMinStress = vpu::MagnitudeSquared(lImpulse) >= KF_SHOWTIME_BIG_IMPACT_MAGNITUDE.mV.x;
                // v1 = contact+0, r6 = OTHER object's global entity ID (0x82624E68/EA4).
                lpRaceCarPhysics->SetJustBounced(lContact.mPointOnA, true, lbOverMinStress,
                                                lOtherCar.GetGlobalEntityId());

                // Floor only the Y impulse using THIS car's mass and the bounce power.
                // 0x82624EC4 loads VehiclePhysics+0xE0 (mass), not accumulated impulse.
                const f32 lfMinBouncePower = lThisBody.GetMass().mV.x *
                    (lpRaceCarPhysics->IsBounceBoosting() ? KF_SHOWTIME_MIN_VEHICLE_BOOST_POWER.mV.x
                                                         : KF_SHOWTIME_MIN_VEHICLE_BOUNCE_POWER.mV.x);
                lImpulse.mV.y = (lImpulse.mV.y > lfMinBouncePower) ? lImpulse.mV.y : lfMinBouncePower;

                // 0x82624FB4..FCC: traffic mass / 1500 clamped to [.75,1.5] affects Y.
                // vperm mask 82CDA350 selects {lateral, massScale, lateral, lateral}.
                const f32 lfMassFactor = lOtherBody.GetMass().mV.x * KF_BOUNCE_MASS_FACTOR;
                const f32 lfMassScale = (lfMassFactor < KF_SHOWTIME_MIN_VEHICLE_MASS_SCALE.mV.x) ? KF_SHOWTIME_MIN_VEHICLE_MASS_SCALE.mV.x
                    : (lfMassFactor > KF_SHOWTIME_MAX_VEHICLE_MASS_SCALE.mV.x) ? KF_SHOWTIME_MAX_VEHICLE_MASS_SCALE.mV.x : lfMassFactor;
                const rw::math::vpu::VectorIntrinsic lBounceScale = {
                    KF_SHOWTIME_PLAYER_CAR_HIT_IMPULSE_SCALE.mV.x, lfMassScale, KF_SHOWTIME_PLAYER_CAR_HIT_IMPULSE_SCALE.mV.x, KF_SHOWTIME_PLAYER_CAR_HIT_IMPULSE_SCALE.mV.x };
                const Vector3 lvBounceScale(lBounceScale);
                lImpulse = vpu::Mult(lImpulse, lvBounceScale);

                // 0x82624FD8..0x82625004 keeps all velocity lanes, flooring only Y to zero.
                Vector3 lLinearVelocity = lThisBody.GetLinearVelocity();
                lLinearVelocity.mV.y = lLinearVelocity.mV.y >= 0.0f ? lLinearVelocity.mV.y : 0.0f;
                lThisBody.SetLinearVelocity(lLinearVelocity);

                // 0x82625008..0x82625040: one LCG step, (old seed hi % 3 == 0), then
                // `lwz r8,0x30(contact) ; stb r11,0x672D(r8)` -- the TRAFFIC car's
                // mbForceWheelsToDetach, written 0 or 1 every time (an assignment, not an OR).
                // Its next crashing UpdateWheels twists all four wheels and sheds them on the pass
                // after. (Crash parity G19-D1, 2026-09-23: this stored into an invented trailing
                // byte nothing read, so a Showtime bounce never stripped a traffic car's wheels.)
                const u32 luDraw = const_cast<CgsNumeric::Random&>(lRandom).RandomUInt();
                lOtherCar.mbForceWheelsToDetach = ((luDraw % 3u) == 0u);
            }
        }
        else
        {
            const f32 lfBareShapeFactor = (lvfIteration.mV.x + 1.0f) * 0.5f;
            lImpulse = vpu::Mult(lImpulse, lfBareShapeFactor);
            if ((static_cast<u32>(GetGlobalEntityId()) >> 24) == KU_TRAFFIC_ENTITY_OWNER)
            {
                const Vehicle::RaceCarPhysics* lpOtherRaceCar = lOtherCar.AsRaceCarPhysics();
                if (lpOtherRaceCar->IsPlayerVehicleInShowtime() || lOtherCar.HasBouncedThisFrame())
                {
                    SetHasBouncedThisFrame(true);
                    lImpulse = vpu::Mult(lImpulse, KF_SHOWTIME_HIT_BY_PLAYER_CAR_IMPULSE_SCALE);
                }
            }
        }

        // -------- apply the equal-and-opposite impulse to both cars --------
        // Build the impulse parameter block.
        //
        // THE DROPPED STORES. `ImpulseParams` is a 0xC0 == 192-byte
        // POD and `ImpulseParams lParams;` leaves every field this function does not assign as
        // UNINITIALISED STACK. Five fields the console writes here were never written in-tree, and
        // one of them (mpImpulsePasser) was the leg-8 access violation: the sensor's chain forward
        // does `if (params->mpImpulsePasser) params->mpImpulsePasser->PassOnImpulse(...)`, which on
        // stack garbage passes the test and then reads `mapCollidableBodies[i]` off a garbage `this`.
        // ⚠️⚠️ A NON-NULL GARBAGE POINTER DEFEATS A NULL TEST -- the carried rule, one level up.
        // Every store below is asm-attested at the address in its comment (X360 @0x82624C08).
        ImpulseParams lParams;
        lParams.mvfImpulseMagnitude    = lvfImpulseMagnitude;
        lParams.mWorldImpulseDirection = lContact.mNormal;
        lParams.mvfInverseInertia      = lvfInvInertiaA;
        lParams.mvfTimeStep            = lvfTimeStep;                          // 0x82625120 -> +0x70
        lParams.mePositionSpace        = rw::physics::WORLD_SPACE;             // 0x82625060 -> +0x50 (r29 == 0)
        lParams.mImpulsePosition       = lContact.mPointOnA;                   // 0x82625078 -> +0x20 (lvx r31 == &lContact)
        lParams.mbWorldContact         = false;                                // 0x82625124 -> +0xB8 (stb r29 == 0)
        // +0x80 mvfVelocityAlongNormal <- v122 == vmsum3fp128(relativeMotion, normal) @0x82624D50,
        // i.e. the CLOSING SPEED, stored at 0x8262510C. Positive by construction on this path (the
        // function has already early-returned when it is <= 0), which is exactly why the head's
        // `ASSERT(mvfVelocityAlongNormal >= 0)` (line 319) never fires on console.
        {
            const VecFloat lAggregateValue(lfClosingSpeed);
            lParams.mvfVelocityAlongNormal = lAggregateValue;
        }
        // +0xB0 mpImpulsePasser <- `addi r11, r30, 0x18E4 ; stw r11, var_D0(r1)` @0x82625118/28.
        // 0x18E4 is this object's mImpulsePasser map base (the same base ResetSensors' inlined
        // SetCollidableBodyMap stores through). THIS is the chain's handle -- without it the sensor
        // forwards into garbage.
        lParams.mpImpulsePasser        = &mImpulsePasser;                      // 0x82625118/0x82625128
        // (+0xB4 meAbsorptionSet is written by ApplySensorImpulse itself, `lwz r10,0x675C(this)`
        //  @0x8260793C -> `stw r10, var_1DC` @0x82607940; see that TU.)

        // THE NORMALIZE THE TREE HAD DROPPED. ApplySensorImpulse's
        // arg 5 is named `lImpulseDir` and arg 6 `lvfImpulseMagnitude`, and the console means both
        // names literally: it runs ONE rsqrt pipeline over the shaped impulse and hands the callee
        // the UNIT direction and the LENGTH separately. X360 @0x82625044..0x826250EC:
        //     lvx128 v9, var_200            ; the shaped impulse
        //     vmsum3fp128 v0, v9, v9        ; |imp|^2
        //     vrsqrtefp + two Newton refines
        //     vmulfp128 v0, v0, v11         ; |imp|^2 * rsqrt   == the LENGTH
        //     vmulfp128 v3, v9, v13         ; imp     * rsqrt   == the UNIT DIRECTION
        //     vsel128 v126, v0, v7, v126    ; zero-length guard on the length
        //     0x826250FC stvx128 v3 -> var_200   (the local impulse is REPLACED by the unit form)
        //     0x82625108 vmr128  v4, v126        ; arg 4 (v4) == the LENGTH
        //                          v3            ; arg 3 (v3) == the UNIT DIRECTION
        // (PS3 does the identical thing at 0x746FF8..0x74703C for the world twin; its ABI puts the
        //  vector args in v2..v5, which is what makes `vmr v2, v27` == the timeStep argument.)
        // ⛔ WHY IT MATTERS: `ApplySensorImpulse` forms the per-direction impulse as
        // `lImpulseDir * lvfImpulseMagnitude` (`vmulfp128 v126, v116, v120` @0x82607AB4). Feeding it
        // a magnitude-BEARING direction squares the impulse -- measured live before this landed:
        // the +Y floor contact handed the vehicle body 2.15e5 instead of ~7e2. A dimensionally
        // impossible number, which is exactly how it was caught.
        Vector3   lImpulseUnit;
        const f32 lfImpulseLength = vpu::NormalizeReturnMagnitude(lImpulse, lImpulseUnit);
        const VecFloat lvfShapedMagnitude(lfImpulseLength);


        // This car: apply the impulse as-is at the contact (sensor liSensorIndex), adding to the spy.
        DeformationSensor* lpSensor = GetDeformationSensor(liSensorIndex);
        ApplySensorImpulse(lvfTimeStep, lContact, lParams, lRelativeMotion, lImpulseUnit,
                           lvfShapedMagnitude, lpSensor, /*lbAddToSpy*/ true,
                           /*lbUseNormalScaledFriction*/ true);

        // The other car: apply the reversed contact (A<->B, normal negated) with the negated impulse
        // and its own inverse-inertia term -- the equal-and-opposite half of the shunt.
        StoredImpulseContact lReverseContact;
        lContact.GetInverse(lReverseContact);
        // ⭐⭐⭐ THE OWNERSHIP HALF OF THE INVERSE -- ASM-ATTESTED, AND IT WAS MISSING (2026-09-03).
        // GetInverse is an inline member of StoredImpulseContact whose only argument is the output
        // record (DWARF BrnDeformationSensor.h:68), so it structurally CANNOT name the attacker:
        // the contact record holds one vehicle pointer, "the other one". The console therefore
        // writes the attacker's identity HERE, at the call site, from the enclosing frame:
        //
        //     0x82624C24  mr   r30, r3                     ; r30 = this  (the attacking car)
        //     0x82625100  addi r11, r22, 0xF               ; r22 = liSensorIndex
        //     0x82625104  mulli r11, r11, 0x1B0            ; 432-byte DeformationSensor stride
        //     0x82625114  add  r28, r11, r30               ; r28 = &this->maDeformationSensors[idx]
        //     0x8262511C  mr   r6, r28                     ; ...which is ALSO arg 4 of call #1
        //     ---- the reversed record is built at var_1D0 (sp+0xE0) ----
        //     0x82625188  stw  r30, var_1A0(r1)  ; sp+0x110 == reverse +0x30 == mpOtherVehicle
        //     0x8262518C  stw  r28, var_19C(r1)  ; sp+0x114 == reverse +0x34 == mpOtherSensor
        //
        // ⛔ SO THE CARRY-OVER WAS THE DEFECT, AND IT WAS OBSERVABLE. With the fields copied
        // through, the victim's record named the VICTIM as its own attacker -- measured across
        // five runs and 12,891 traffic contact rows: gid 587 -> oGid 587 (462 rows), 239 -> 239,
        // 404 -> 404, 452 -> 452, and ZERO rows anywhere with owner 2 / oOwner 1. Both halves of
        // each collision are logged on the same present with mirrored sensor directions, so they
        // were provably one impact seen twice.
        // ⇒ Consequence: ApplySensorImpulse's showtime VICTIM arm -- @0x82607D78..0x82607DD0, i.e.
        //   `lwz r11,0x30(contact)` (mpOtherVehicle) -> `lwz r3,0x194C(r11)` -> vtbl+0x10
        //   IsPlayerVehicleInShowtime, `|| lbz r11,0x672E(r11)` HasBouncedThisFrame, then the x15
        //   `vmulfp128` -- read BOTH of those off the victim itself. Self-referential on both
        //   terms, so the arm could never fire on a car-car hit. This is the fix that arms it.
        // ⚠️ Note what the asm does NOT settle: whether GetInverse ITSELF copies or swaps these two
        // fields is invisible, because it is inlined and these two stores kill whatever it wrote.
        // The body in BrnDeformationSensor.cpp is left copying them -- dead either way -- and the
        // observable console behaviour is exactly the two lines below.
        lReverseContact.mpOtherVehicle = this;        // 0x82625188 (stw r30 == this)
        lReverseContact.mpOtherSensor  = lpSensor;    // 0x8262518C (stw r28 == the sensor arg of call #1)
        lParams.mImpulsePosition       = lReverseContact.mPointOnA; // 0x82625190: original point B
        lParams.mvfInverseInertia      = lvfInvInertiaB;
        lParams.mWorldImpulseDirection = lReverseContact.mNormal;
        // ⭐ The passer is RE-POINTED at the OTHER car for the reversed half -- the console repeats
        // the store verbatim with the other object's base: `addi r11, r3, 0x18E4 ; stw r11, var_D0`
        // @0x826251B0/B8. Each half of the shunt walks its OWN car's chain map.
        lParams.mpImpulsePasser        = &lOtherCar.mImpulsePasser;            // 0x826251B0/0x826251B8
        // The reversed half negates the (already unit) direction and keeps the same length -- the
        // console negates the stored unit vector in place (`vslw128 v0 ; vxor v3, v12, v0` at
        // 0x826251B4..0x826251C0, the sign-bit flip of the var_200 it just wrote the unit form to).
        lOtherCar.ApplySensorImpulse(lvfTimeStep, lReverseContact, lParams, vpu::Negate(lRelativeMotion),
                                     vpu::Negate(lImpulseUnit), lvfShapedMagnitude, lContact.mpOtherSensor,
                                     /*lbAddToSpy*/ false, /*lbUseNormalScaledFriction*/ true);

        return true;
    }

    // :1307..:1310 -- ApplySensorImpulse's scratch / friction rows, ARTIST slots 0x82CD1900..0x82CD190C (VecFloat(float)):
    //   unk_82FB9520 <- 0x82C5D818 <- flt_82004744 (0.2): the drive-time DEFORMATION budget row. ApplySensorImpulse block (3)
    //     writes it into BOTH mvfAllowedCompressionFactor (+0x90) and mvfMaximumAllowedAbsorption (+0xA0) for an ordinary,
    //     non-crash contact (carrying it as a zero once made an ordinary world contact bank no momentum at all).
    //   unk_82FB9720 <- 0x82C5D840 <- flt_82002540 (9.999999747e-05): the squared-tangential gate of the friction pass.
    //   unk_82FB95C0 <- 0x82C5D868 <- flt_82009E10 (1000): the clamp of the accumulated scratch impulse.
    //   unk_82FB9D30 <- 0x82C5D890 <- flt_8200426C (5): the crash multiplier of the scratch accumulation.
    const VecFloat KVF_DRIVING_COMPRESSION_FACTOR(0.2f);                                  // :1307
    const VecFloat KVF_ZERO_FRICTION_TOLLERANCE(9.999999747e-05f);                        // :1308
    const VecFloat KVF_MAX_SCRATCH_IMPULSE(1000.0f);                                      // :1309
    const VecFloat KVF_MAX_SCRATCH_MULTIPLIER_IF_CRASHING(5.0f);                          // :1310

    // =============================================================================================
    // ApplySensorImpulse @0x826078B0 -- the heavy per-sensor apply.
    //
    // Build the per-direction ImpulseParams block, route it through the sensor body, then bank the
    // resolved world impulse on the vehicle body and (optionally) update the contact spy. Observable
    // flow (this == _R17, the attached vehicle physics == mVehicleBody.GetVehiclePhysics()):
    //
    //  1) Seed the ImpulseParams block (v215) from the relative-motion / impulse-dir / magnitude args
    //     and the contact id. The impulse-magnitude lane is max-folded with the relative-motion w lane.
    //  2) If the vehicle is in showtime (vehiclePhysics->IsPlayerVehicleInShowtime(), vtable +0x10 --
    //     image-settled 2026-08-09; the old role-inferred name IsIgnoringPassedOnImpulses is retired),
    //     pre-apply a showtime contact impulse (ApplyShowtimeContactImpulse) using the impulse-dir
    //     scaled by the relative motion.
    //  3) Pick the allowed-compression budget: if the handling-body-id high byte == 2
    //     (GetHandlingBodyIdHighByte(), HIBYTE(*(this+26384))) OR crashed OR showtime, use the unit
    //     budget; otherwise the FLAGGED drive-time deformation row (zeroed when drive-time deformation
    //     is disabled).
    //  4) For each of the six signed body axes: build the direction vector (the switch), project the
    //     impulse onto it; if the projection is positive, fill the per-direction ImpulseParams, validate
    //     the magnitude (the "Invalid sensor impulse magnitude" tripwire, line 1430), latch the
    //     deformation/crash flags (this +26408 / vehicle +1810 / vehicle +1809 on game-mode 2) and
    //     dispatch the impulse into the sensor body via lpSensor->ApplyLocalImpulse(&v215) (the
    //     `(**a37)(a37, v215)` CollidableBody vtable slot-0 virtual).
    //  5) After the loop, resolve the accumulated local impulse into world space
    //     (GetImpulsesFromLocalImpulse), shape it by the FLAGGED friction / showtime rows, and bank it on
    //     the vehicle body (AddWorldSpaceImpulse + AddWorldSpaceAngularImpulse). Accumulate the per-sensor
    //     scratch (sensor +420, the fsel ladder floored at 0.75).
    //  6) If lbAddToSpy, accumulate the impulse + (impulseDir x relMotion) into the spy vectors (sensor
    //     +288 / +304).
    //
    // The dense VMX projection / normalise / clamp math is modelled per-lane (the FLAGGED rows make the
    // friction shaping inert but honest); the branch structure, call order, the six-direction loop, the
    // asserts and the named flag latches are exact.
    // =============================================================================================
    void DeformableObject::ApplySensorImpulse(VecFloat lvfTimeStep, const StoredImpulseContact& lContact,
                                              const ImpulseParams& lImpulseParams, Vector3 lRelativeMotion,
                                              Vector3 lImpulseDir, VecFloat lvfImpulseMagnitude,
                                              DeformationSensor* lpSensor, bool lbAddToSpy,
                                              bool lbUseNormalScaledFriction)
    {
        BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();

        // (1) seed the working ImpulseParams from the caller's block + the per-apply args. The asm
        // copies the incoming params WHOLE and then overwrites individual fields:
        //     0x826078F0  addi r3, r1, var_290    ; Dst == &lParams
        //     0x826078F8  li   r5, 0xC0           ; Size == sizeof(ImpulseParams) == 192
        //     0x82607900  mr   r4, r31            ; Src == the caller's block (arg r5)
        //     0x8260790C  bl   memcpy
        // so `var_290` IS the local params base, and every `var_XXX` cited below is (0x290 - XXX)
        // bytes into the block. Worked on a local copy so the caller's block is untouched.
        ImpulseParams lParams = lImpulseParams;
        lParams.mWorldImpulseDirection = lImpulseDir;
        lParams.mvfImpulseMagnitude    = lvfImpulseMagnitude;   // stvx128 v120 -> params+0x10 (RAW)

        // ⭐⭐ CORRECTED 2026-08-24 (deform-land wave, P4): the vmaxfp at 0x82607944..54 is NOT a
        // fold into the params magnitude against relMotion.w (the old body's invention) -- it is
        // the SENSOR's biggest-impulse latch:
        //     0x82607944  lvx128 v0, sensor+0x10 ; vspltw v0,3      ; the latch (.w lane)
        //     0x8260794C  vmaxfp128 v0, v120(magnitude), v0
        //     0x82607950  vrlimi128 v13, v0, 1, 0 ; stvx128 -> sensor+0x10
        // i.e. mPointDisplacement_BiggestImpulseThisFrame.w = max(.w, magnitude). This is the
        // exact value CheckSensorForcesForJointDetachment @0x825C17F8 splats to decide panel/door
        // detach -- with the old local-copy fold no hit could ever detach a part.
        const __vector4 vLatch = lpSensor->mPointDisplacement_BiggestImpulseThisFrame.mV;
        lpSensor->mPointDisplacement_BiggestImpulseThisFrame.mV =
            __vrlimi(vLatch, __vmaxfp(lvfImpulseMagnitude.mV, __vspltw(vLatch, 3)), 1, 0);

        // ⭐ 2026-08-16 (walls leg 9) -- THE +0xB4 STORE, AND THE FLAG THAT HID IT IS RETIRED.
        //     0x8260793C  lwz r10, 0x675C(r17)          ; r17 == this, 0x675C == 26460
        //     0x82607940  stw r10, var_1DC(r1)          ; var_290 - var_1DC == 0xB4
        // This TU used to call that "the v215[45] contact-id store ... an un-named member at
        // this+26460", and left it unmodelled. It is NOT un-named: BrnDeformableObject_Lifecycle.cpp's
        // ResetDeformation already names +26460 `meAbsorptionSet` (it writes E_ABSORPTIONSET_NORMAL
        // there, and E_ABSORPTIONSET_INVINCIBLE on a type-1 reset), and +0xB4 in ImpulseParams is
        // `meAbsorptionSet` on the DWARF sequence. Same offset, same name, both already in-tree.
        // ⛔ WHY IT MATTERS: neither Apply* caller sets this field, so without the store here the
        // absorption SET index is uninitialised stack -- an out-of-bounds read of a 5-row table by
        // GetAbsorption / GetSpeedForMaxAbsorbtion / GetProportionToSpeed and of the 5-row
        // KsaAbsorptionScale in the sensor's RecievePassedOnImpulse.
        // ⚠️ CORRECTED 2026-09-05 (momentum wave): this note used to end "(The world path set it in
        // the caller, so this is also the console's own single point of truth for both paths.)" --
        // the parenthesis was WRONG in its premise and right in its conclusion. ApplyCarWorldImpulse
        // @0x82624898 was an export hole when that was written; read out of the image now, it makes
        // exactly SEVEN params stores (+0x20/+0x50/+0x60/+0x70/+0x80/+0xB0/+0xB8) and +0xB4 is not
        // one of them. So the world path does NOT set it in the caller either, and THIS store is
        // the single point of truth for both paths -- which is what the console does.
        lParams.meAbsorptionSet = meAbsorptionSet;

        // (2) showtime pre-apply: when the vehicle's vtable+0x10 predicate is set (image-settled as
        // IsPlayerVehicleInShowtime), pre-apply a showtime contact impulse (the impulse DIRECTION
        // scaled by the impulse MAGNITUDE). Call order + gate preserved; the scaled vectors are
        // modelled per-lane.
        //
        // ⚠️ OPERAND CORRECTED 2026-08-15 (walls leg 7; surfaced by leg 6, re-verified here against
        // the asm rather than taken on trust). The vector handed to ApplyShowtimeContactImpulse is
        //     0x8260798C  vmulfp128 v1, v116, v120
        // and the prologue's four argument copies pin both registers:
        //     0x826078E4 vmr128 v117,v1 -> arg1 lvfTimeStep       0x826078EC vmr128 v119,v2 -> arg2 lRelativeMotion
        //     0x826078F4 vmr128 v116,v3 -> arg3 lImpulseDir       0x826078D4 vmr128 v120,v4 -> arg4 lvfImpulseMagnitude
        // so v116*v120 is lImpulseDir * lvfImpulseMagnitude -- a direction times a magnitude, i.e. an
        // impulse. The old body computed vpu::Mult(lImpulseDir, lRelativeMotion) (v116 * v119), which
        // is the wrong operand and dimensionally not an impulse at all; its banner said so in words
        // too. Dead on the junkyard path (showtime never fires there) but wrong wherever it does.
        //
        // ⚠️ CALL CORRECTED 2026-08-14 (walls wave -- this TU's FIRST COMPILE; the old 3-arg call
        // predates the 2026-08-02 C09 signature correction and never built). The X360 site
        // 0x82607978..0x8260799C is the INLINED VehicleRigidBody::ApplyShowtimeContactImpulse
        // (PS3 keeps it out-of-line @0x6E1160: (ImpulseParams*, Vector3, bool)) expanding to the
        // 5-arg VehiclePhysics handler, argument for argument:
        //     v1 = vmulfp128 v116,v120          -> lImpulseDir * lRelativeMotion (unchanged)
        //     r4 = li 0                          -> leImpulseSpace  = WORLD_SPACE
        //     v2 = lvx var_270 == lParams+0x20   -> lParams.mImpulsePosition (NOT lContact.mPointOnA)
        //     r5 = lwz var_240 == lParams+0x50   -> lParams.mePositionSpace (var_270-var_240 == 0x30
        //                                           == the two fields' spacing in ImpulseParams)
        //     r6 = lbz 0xB8(params)              -> mbWorldContact (+0xB8 == its console seat; the
        //                                           PS3 wrapper's arg is even NAMED lbIsWorldImpulse)
        const bool lbIgnoringPassedOn = lpVehicle->IsPlayerVehicleInShowtime();
        if ( lbIgnoringPassedOn )
        {
            // 0x8260798C  vmulfp128 v1, v116, v120  ==  lImpulseDir * lvfImpulseMagnitude
            const Vector3 lShowtimeImpulse = Vector3(__vmulfp(lImpulseDir.mV, lvfImpulseMagnitude.mV));
            lpVehicle->ApplyShowtimeContactImpulse(lShowtimeImpulse,
                                                   rw::physics::WORLD_SPACE,
                                                   lParams.mImpulsePosition,
                                                   lParams.mePositionSpace,
                                                   lParams.mbWorldContact);
        }

        // The vehicle's crashed byte (asm: `*(vehicle + 1808)`), read separately from the vtable+0x10
        // predicate above -- it selects both the budget branch and the suspension-limit displacement
        // source. IsCrashing() is the homed +1808 accessor.
        const bool lbCrashed = lpVehicle->IsCrashing();

        // (3) allowed-compression budget. The game-mode selector reads HIBYTE(*(this+26384)) == the
        // handling-body-id high byte (asm 1606), NOT the +26392 game-mode word -- use
        // GetHandlingBodyIdHighByte() (see header note).
        //
        // ⭐⭐⭐ CORRECTED 2026-08-15 (walls leg 8). This was a TWO-way select writing honest zeros in
        // the else arm. The X360 (@0x826079E0..0x82607A34) is a **THREE-way** select, and the arm the
        // shipped game actually takes was the missing one:
        //     0x826079E4  lbz   r10, kbAllowDriveTimeDeformation (0x82F2A346)
        //     0x826079F4  lvx128 v0, &unk_82FB9520          ; the drive-time deformation row
        //     0x826079FC  stvx128 v0 -> params +0x90        ; mvfAllowedCompressionFactor
        //     0x82607A04  stvx128 v0 -> params +0xA0        ; mvfMaximumAllowedAbsorption
        //     0x82607A08  bne  -> keep the row              ; flag SET  -> the row
        //     0x82607A0C  stvx128 v125 (== vspltisw128 0)   ; flag CLEAR -> zeros
        // ⚠️⚠️ SO THE OLD "HONEST ZERO" WAS THE **OTHER ARM'S** VALUE. It looked defensible precisely
        // because zero really is what the console writes when drive-time deformation is OFF -- but the
        // shipped image has that byte SET (0x82F2A346 == 0x01), so the live path is the 0.2 row, and
        // this build was running the deformation-disabled branch unconditionally.
        // ⛔ AND ZERO IS NOT THIS TERM'S IDENTITY: mvfMaximumAllowedAbsorption is a min() clamp on the
        // absorption fraction AND the base of DeformationSensor::ApplyLocalImpulse's powf, so a zero
        // made the absorbed impulse identically zero -- i.e. an ordinary world contact banked NO
        // momentum, which is exactly the "car drives through walls" symptom. mvfAllowedCompressionFactor
        // multiplies the compression limit, so a zero also removed every sensor's room to dent.
        // ⭐ RECOVERED FROM THE INITIALISER, not guessed: unk_82FB9520 is dynamic-init (it reads 0.0
        // straight out of the image, like the AbsorptionTable rows); its initialiser @0x82C5D818..
        // 0x82C5D83C loads flt_82004744 (== 0.2), splats it and stores it.
        //
        // ⛔⛔ SETTLED 2026-09-07 (budget wave) -- "THE WALL IMPACT RUNS AT 0.2, SO THE CAR DEFORMS
        //     FIVE TIMES TOO LITTLE" IS **REFUTED**. DO NOT RE-CHASE IT, AND DO NOT TUNE THIS ROW.
        //   THE CONSOLE MAKES A LATE LATCH IMPOSSIBLE, BY CALL ORDER. In PhysicsModule::Update
        //   @0x825B0640 the crash decision runs ~1,175 instructions BEFORE the deformation consumes
        //   this frame's contacts, inside the SAME update:
        //     0x825B0B24 EndVehicleContactGeneration   0x825B0B60 DoRaceCarWorldContactValidation
        //     0x825B0C20 DoCrashPrediction  -> HandleCrashPredictionForRaceCarAndWorld @0x8264644C
        //                -> HandleRaceCarWorldPotentialContact -> SetRaceCarCrashing @0x82634C90
        //                -> RaceCarPhysics::SetCrashing @0x825B8A70 -> VehiclePhysics::SetCrashing
        //                @0x825FD088 -> SimpleVehiclePhysics::SetCrashing @0x825D98F0
        //                                                       -> `stb r11, 0x710(r3)` @0x825D990C
        //     0x825B0E04 UpdateVehiclePhysics   0x825B0E6C EndPartContactGeneration
        //     0x825B0FB8 UpdateSensorDisplacements   0x825B10BC DeformationManager::Update
        //                -> DeformableObject::Update @0x82649160 -> UpdateContacts @0x826478B0
        //                -> ApplyCarWorldImpulse @0x82624898 -> HERE (lbz 0x710 @0x826079B8).
        //   A whole-image census of +0x710 WRITERS on a vehicle is exactly FIVE STORES in four
        //   roles: SetCrashing @0x825D990C (stores 1), ClearCrashing @0x825B8EAC (stores 0),
        //   SimpleVehiclePhysics::Reset @0x825D9B0C, SimpleVehiclePhysics::Prepare @0x8262FE88 and
        //   VehiclePhysics::Prepare @0x82638088. (The other +0x710 hits in the image belong to
        //   unrelated classes -- TriggerQueryManager, TeamSelectionManager, a WMVideoDec stack
        //   slot.) ⚠️ UpdateCrashing @0x82638810 -- the function the lead named -- does NOT touch
        //   the byte at all: it is the per-frame crash RESPONSE, not the latch. So the flag can
        //   only change at those points, and the only one on the crash path precedes this read.
        //   ⇒ A frame the classifier calls a crash CANNOT deform at the drive-time budget. This
        //   tree has the identical order (BrnPhysicsModuleUpdateFunctions.cpp), so neither can it.
        //   MEASURED, two boots, exe 97de10bb..., same wall, `[world-crash]`+`[dent]`+`[absorb]`:
        //     230 deg / 50 m/s (108 mph closing): crash classified HEAD_ON on sim frame 559 with
        //       `crashing=0`; the FIRST deformation contact of the whole impact is also frame 559
        //       (`[absorb] contacts=1 scratchSum=0.000000` -- the scratch ladder is advanced by
        //       EVERY ApplyLocalImpulse, crashing or not, so a zero there proves no earlier apply).
        //       188 `[dent]` rows inside the crash: `allowed` == 1.000000 on ALL of them, 0 at 0.2.
        //     230 deg / 70 m/s (154 mph): latch frame 546, first contact frame 546, 51 rows, all 1.0.
        //   NEGATIVE CONTROL BIT: the same instrument printed 12,000 rows at 0.2 in run A1 -- every
        //   one of them AFTER `CRASH COMPLETE` (first 0.2 row 528 presents later).
        //   ⚠️⚠️ WHERE THE 0.2 SIGHTING CAME FROM -- A DIAGNOSTIC THAT LIES BY LAST-VALUE. `[dent]`
        //   dumps a CUMULATIVE per-(sensor,dir) table every present and RESETS a row's accumulators
        //   when `allowed` changes, so a row's printed `allowed`/`pcApplied` describe only its most
        //   recent budget. The harness holds the throttle after the crash ends, so the car grinds
        //   into the wall for thousands of drive-time frames and the front rows re-accumulate to the
        //   drive-time ceilings (0.900*0.2 = 0.18, 1.100*0.2 = 0.22) -- which is where "front sensors
        //   pinned at 0.18-0.22" came from. It is the post-crash grind, not the impact.
        //   ⭐ AND RAISING THIS ROW WOULD CHANGE NOTHING: of the crash-time applies, 124/124 (A1)
        //   and 103/103 (A2) on the crumple axes were IMPULSE-limited (`nRoom 0`); the only
        //   room-clamped row is the +Y axis whose authored limit is the 0.01 floor. The budget and
        //   the mLimitVector box never bound a single crumple apply. Any remaining 1:1 gap in dent
        //   MAGNITUDE is on the SUPPLY side (what reaches the sensor), not in this select.
        //   ⚠️⚠️ TWO CORRECTIONS TO THE PARAGRAPH ABOVE, 2026-09-07 (reconciliation wave). The
        //   headline ("the crash-time budget is 1.0, do not tune this row") STANDS -- it is proved
        //   by the console's call order, which no run can weaken. These are the two supporting
        //   numbers, re-derived from the same two logs by reading `nRoom`/`nFree` as the per-row
        //   RUNNING counters they are (last print of each (sensor-offset, dir) block, owner==1,
        //   allowed==1.0 -- which for a race car IS the crash-time population, since the other two
        //   arms of this select are traffic-owner and showtime):
        //     (a) "the only room-clamped row in either run is +Y" is TRUE OF A1 AND FALSE OF A2.
        //         A1: 180 crash-time applies, 56 room-clamped, all 56 on +Y (dir 2, ceiling 0.010,
        //             pinned at 100%); +X and -Z are 0/118.
        //         A2: 628 crash-time applies, 222 room-clamped -- +Y 160/232 (the floor), but ALSO
        //             -X 60/141 (42.6%) and -Z 2/180. So room DOES bind, on a lateral crumple axis,
        //             in the faster run. It still does not bind the deep -Z crush (1.1%).
        //     (b) A1's "124/124 impulse-limited" is TRUE AND VACUOUS. A1's whole impact ran with
        //         meAbsorptionSet == E_ABSORPTIONSET_INVINCIBLE (`[absorb] set 4 noDamageTimer
        //         0.650001` on the first contact frame, 15 sampled frames of it), so lfAbsorbed
        //         was identically 0, lfUnclamped was identically 0, and `lfUnclamped > lfRoom` is
        //         false BY ARITHMETIC on every apply. "nRoom 0" there measures the absence of a
        //         supply, not the presence of headroom. The same window is why A1's "0.045 m of a
        //         0.900 m ceiling" is not a 108 mph crash depth -- see the banner at the `[dent]`
        //         dump filter in BrnDeformationSensor.cpp for the full evidence and the rule.
        //   ⭐ AND THE COMPLAINT IT WAS OPENED AGAINST IS ANSWERED: across five wall-crash
        //   measurements on three binaries (budg_A2 second crash 0.4814/0.900 and 0.5401/1.000;
        //   scorecard 154 mph 0.596/0.900; rmfilm_wall deepest verlet row 0.502; shape_B1 0.8174/
        //   0.900) the deepest crumple sits at 53-91% of the car's OWN authored direction ceiling
        //   and NOTHING has ever exceeded one. The "only 5% of the band" reading was the
        //   invincibility window; the "100% of the band" reading was a HINGE ANGLE, not a
        //   displacement (`[joint-int]` rot vs its authored angular band -- reproduced on
        //   rmfilm_wall: bonnet 59.97 deg of 59.97, door 54.97 of 54.97, bumper 9.99 of 9.99,
        //   grille/wings 5.00 of 5.00, exhaust 3.00 of 3.00). Angle and distance: the two
        //   "contradictory" results were never the same quantity.
        if ( GetHandlingBodyIdHighByte() == KU_GAMEMODE_BOUNCE_ELIGIBLE || lbCrashed || lbIgnoringPassedOn )
        {
            // vcfsx(vspltisw 1, 0) == 1.0 @0x82607A20 -- crash / showtime / bounce-eligible gets the
            // whole budget.
            {
                const VecFloat lAggregateValue(1.0f);
                lParams.mvfAllowedCompressionFactor = lAggregateValue;
            }
            {
                const VecFloat lAggregateValue(1.0f);
                lParams.mvfMaximumAllowedAbsorption = lAggregateValue;
            }
        }
        else if ( kbAllowDriveTimeDeformation )
        {
            lParams.mvfAllowedCompressionFactor = KVF_DRIVING_COMPRESSION_FACTOR;
            lParams.mvfMaximumAllowedAbsorption = KVF_DRIVING_COMPRESSION_FACTOR;
        }
        else
        {
            // v125 == vspltisw128 0 (@0x82607918) -- drive-time deformation disabled.
            {
                const VecFloat lAggregateValue(0.0f);
                lParams.mvfAllowedCompressionFactor = lAggregateValue;
            }
            {
                const VecFloat lAggregateValue(0.0f);
                lParams.mvfMaximumAllowedAbsorption = lAggregateValue;
            }
        }

        // ⭐⭐ 2026-08-16 (walls leg 9) -- THE SIX PER-DIRECTION LIMIT ROWS (+0x40 mLimitVector).
        // The console builds a SIX-ROW stack table immediately before the loop and stores row[dir]
        // into the params block on every iteration. Without it mLimitVector was uninitialised stack
        // for every apply, and it is read by DeformationSensor::ApplyLocalImpulse @0x825E13E0..
        // 0x825E1410 (`dot3(mLimitVector - sphereCentre, hitDir)`) to bound how far a sensor may
        // travel -- i.e. garbage went straight into the compression room, and through it into the
        // per-contact sensor displacement.
        //   0x82607A44  lbz  r10, 0x710(vehicle)   ; IsCrashing() selects the source pair
        //   -- NOT crashing (0x82607A50..0x82607A74):
        //        lwz r11, 0x19C(lpSensor) ; lvx v0 ; vspltw v13, v0, 3   ; the sensor sphere RADIUS
        //        lvx v12, this+0x66F0                                    ; mDriveTimeBBoxLimitMin
        //        lvx v0,  this+0x6700                                    ; mDriveTimeBBoxLimitMax
        //        vsubfp v0, v0, v13   ->  Max - radius      (the ODD rows)
        //        vaddfp v13, v12, v13 ->  Min + radius      (the EVEN rows)
        //   -- crashing (0x82607A78..0x82607AA4): the same shape with the radius padded by 0.5
        //        (vcfsx(vspltisw 1, 1) == 0.5) and the pair taken from vehicle+0x6D0 / vehicle+0x6E0.
        //   0x82607AC4/AE4/AEC/AF4/AFC/B04  stvx v13,v0,v13,v0,v13,v0 -> var_1D0..var_180
        //     i.e. rows {+X,-X,+Y,-Y,+Z,-Z} alternate POSITIVE-limit / NEGATIVE-limit, which is
        //     exactly the ENextSensorDirection order KA_IMPULSE_DIRECTIONS uses.
        // ⭐⭐ CORRECTED 2026-09-02 (deformation wave): the CRASHING arm's pair IS named --
        // vehicle+0x6D0/+0x6E0 is SimpleVehiclePhysics::mDeformableAABB (min @+0, max @+0x10), the
        // very box UpdateDeformedBBox @0x825E0D20 accumulates from the sensors' CURRENT spheres and
        // stores back every frame. The old FLAG fell back to the DRIVE-TIME pair here, and that is
        // load-bearing: ApplyLocalImpulse bounds a sensor's travel by dot3(mLimitVector - centre,
        // hitDir), so with the drive-time rows a sensor stops EXACTLY at the drive-time limit (row =
        // limit -/+ radius) and the deformed box can never exceed it by more than the +0.5 pad. The
        // console's crash rows are measured from the current DEFORMED box instead -- 0.5 m inside
        // its far face -- so in a crash the box constraint effectively re-arms every apply and the
        // per-direction compression limits (spec x scale[set] x 1.0) are what bound the dent.
        //     0x82607A78  vspltisw v0, 1 ; vcfsx v0, v0, 1        ; 0.5
        //     0x82607A7C  lwz r10, 0x19C(r30) ; lvx128 v13 ; vspltw v13, v13, 3   ; radius
        //     0x82607A94  lvx128 v11, r11(vehicle), 0x6D0       ; mDeformableAABB.mMin
        //     0x82607A98  lvx128 v12, r11(vehicle), 0x6E0       ; mDeformableAABB.mMax
        //     0x82607A9C  vaddfp v13, v13, v0                   ; radius + 0.5
        //     0x82607AA0  vsubfp v0, v12, v13                   ; max - (r + 0.5)  (ODD rows)
        //     0x82607AA4  vaddfp v13, v11, v13                  ; min + (r + 0.5)  (EVEN rows)
        Vector3 laLimitRows[KI_NUM_APPLY_DIRECTIONS];
        {
            __vector4 vRadius = __vspltw(lpSensor->GetLocalSpaceSphere()->mData.mV, 3);
            Vector3 lMin = GetDriveTimeLimitsMin();
            Vector3 lMax = GetDriveTimeLimitsMax();
            if (lbCrashed)
            {
                vRadius = __vaddfp(vRadius, __vcfsx(__vspltisw(1), 1));
                lMin = lpVehicle->GetDeformableAABB().mMin;
                lMax = lpVehicle->GetDeformableAABB().mMax;
            }
            const Vector3 lPositive(__vaddfp(lMin.mV, vRadius));
            const Vector3 lNegative(__vsubfp(lMax.mV, vRadius));
            for (s32 liRow = 0; liRow < KI_NUM_APPLY_DIRECTIONS; ++liRow)
                laLimitRows[liRow] = (liRow & 1) ? lNegative : lPositive;
        }

        // ⭐ The world-space body axes the projection below is taken against: the console loads the
        // vehicle transform's three rotation rows ONCE, above the loop, and rotates the selected
        // local axis by them inside it.
        //   0x82607910  lwz r10, 0x194C(this)   ; the attached VehiclePhysics
        //   0x8260791C  addi r10, r10, 0x10     ; -> mTransform
        //   0x82607930  lvx128 v124, r0,  r10   ; row 0 (+0x10)
        //   0x82607928  lvx128 v123, r10, 0x10  ; row 1 (+0x20)
        //   0x82607938  lvx128 v122, r10, 0x20  ; row 2 (+0x30)
        const Matrix44Affine lBodyTransform = lpVehicle->GetTransform();

        // ⭐ v126 == the IMPULSE VECTOR: `vmulfp128 v126, v116, v120` @0x82607AB4, where the prologue
        // pinned v116 == lImpulseDir (arg 5) and v120 == lvfImpulseMagnitude (arg 6). Same product
        // leg 7 recovered for the showtime pre-apply -- a direction times a magnitude.
        const Vector3 lImpulseVector = Vector3(__vmulfp(lImpulseDir.mV, lvfImpulseMagnitude.mV));


        // (4) the six-direction apply loop. Accumulates the local impulse the body banks in (5).
        for ( s32 liDir = 0; liDir < KI_NUM_APPLY_DIRECTIONS; ++liDir )
        {
            // direction vector (the switch 0x82607BAC): the six signed unit BODY axes, verbatim the
            // shared KA_IMPULSE_DIRECTIONS table (case 0/2/4 load a row, case 1/3/5 load it and xor
            // the sign bit -- `vspltisw v0,-1 ; vslw v0,v0,v0 ; vxor`).
            const Vector3 lBaseAxis = (liDir < 2) ? Vector3(1.0f, 0.0f, 0.0f)
                                    : (liDir < 4) ? Vector3(0.0f, 1.0f, 0.0f)
                                                  : Vector3(0.0f, 0.0f, 1.0f);
            const __vector4 vDirectionSign = __vslw(__vspltisw(-1), __vspltisw(-1));
            const Vector3 lDirVec((liDir & 1) ? __vxor(lBaseAxis.mV, vDirectionSign) : lBaseAxis.mV);

            // ⭐⭐⭐ 2026-08-16 (walls leg 9) -- THE PROJECTION IS MAGNITUDE-BEARING, AND IT IS WRITTEN
            // BACK INTO THE PARAMS BLOCK. The console:
            //   0x82607C30  vspltw v12, v0, 0 / v10 = splat(y) / v0 = splat(z)   ; the local axis lanes
            //   0x82607C4C  vmaddfp128 v9,   v124, v12, v9      ; v9  = row0 * axis.x
            //   0x82607C60  vmaddfp128 v9,   v123, v10, v9      ; v9 += row1 * axis.y
            //   0x82607C68  vmaddfp128 v127, v122, v0,  v127    ; v127 = v9 + row2 * axis.z
            //                                                   ; == the axis rotated into WORLD
            //   0x82607C6C  vmsum3fp128 v0, v126, v127          ; dot3(impulseVector, worldAxis)
            //   0x82607C70  stvx128 v0, r0, var_280             ; ** lParams.mvfImpulseMagnitude **
            //   0x82607C74  vcmpgtfp128. v0, v0, v125           ; the >0 skip test uses the SAME value
            // ⚠️⚠️ The tree used to compute `dot(lImpulseDir, localAxis)` -- a DIMENSIONLESS cosine in
            // [0,1] -- and never stored it, so the sensor was handed the caller's whole scalar
            // magnitude (leg 8's probe printed `mag 733.59` on every one of up to six directions
            // instead of that direction's component). Since VehicleRigidBody::ApplyImpulseToVehicle
            // banks `KA_IMPULSE_DIRECTIONS[dir] * mvfImpulseMagnitude`, this field IS the number the
            // wall eventually receives.
            // ⭐ INDEPENDENT CORROBORATION that the magnitude belongs here: block (5) shapes the
            // accumulated impulse by KVF_SCRATCH_COEFF == 1.5e-4 and clamps it at
            // KVF_MAX_SCRATCH_IMPULSE == 1000. A clamp at 1000 can only ever bind on a quantity in
            // the hundreds -- a real impulse -- and never on a unit cosine.
            //   ⚠️ vmaddfp128 note: for the VMX128 three-register form the duplicated field is the
            //   ADDEND (vB == vD), so IDA's `vmaddfp128 vD, vA, vC, vB(=vD)` is vD = vA*vC + vD -- a
            //   destructive accumulate. That is NOT leg 8's plain-`vmaddfp` rule ("print position 2
            //   is the addend"), which still holds for the four-distinct-operand form; read the two
            //   separately. Here only the accumulate reading yields a matrix rotation at all.
            __vector4 vWorldAxis = __vmaddfp(lBodyTransform.xAxis.mV, __vspltw(lDirVec.mV, 0), __vspltisw(0));
            vWorldAxis = __vmaddfp(lBodyTransform.yAxis.mV, __vspltw(lDirVec.mV, 1), vWorldAxis);
            vWorldAxis = __vmaddfp(lBodyTransform.zAxis.mV, __vspltw(lDirVec.mV, 2), vWorldAxis);
            const __vector4 vProjection = __vmsum3fp(lImpulseVector.mV, vWorldAxis);
            lParams.mvfImpulseMagnitude.mV = vProjection;
            if (!rw::math::vpu::MaskScalar(__vcmpgtfp(vProjection, __vspltisw(0))).GetBool())
                continue;
            const f32 lfProjection = vProjection.x;

            // per-direction params: the direction index (`stw r30, var_290` @0x82607C8C) and this
            // direction's limit row (`lvx128 v11, dir*16(var_1D0) ; stvx128 v11, var_250`
            // @0x82607C50/0x82607C58).
            // ⚠️ THE SENTENCE THAT USED TO END THIS PARAGRAPH IS STALE AND WAS COSTING WAVES A
            // WRONG CONCLUSION. It said the friendly-fire / double-bounce displacement scaling
            // "folds in here; all rows are FLAGGED-0, so the shaping is inert". They are NOT
            // flagged zeros any more: the four rows were resolved from their CRT init thunks and
            // are named 270 lines below in this same file --
            //   unk_82FB8060 @82C5D610 <- flt_8200426C == 5.0   (world-crash impulse row)
            //   unk_82FB8300 @82C5D638 <- flt_8208F9D4 == 20.0  (car-car crash impulse row)
            //   unk_82FB7F50 @82C5D5E8 <- flt_82005450 == 0.9   (local-force row)
            //   unk_82FB9720 @82C5D840 <- flt_82002540 == 1e-4  (tangential gate)
            // Only unk_82FB9D40 (@82C5D5C0 <- the shared 0.0) is genuinely zero, deliberately.
            // A file's own comment can be the regression: this one was read as evidence that a
            // 20x displacement row was dead, when the block that implements it is right there.
            lParams.meImpulseDirection = static_cast<ENextSensorDirection>(liDir);
            lParams.mLimitVector       = laLimitRows[liDir];   // 0x82607C50 / 0x82607C58

            // ==========================================================================
            // (2b) THE SHOWTIME MAGNITUDE SHAPING -- 0x82607C88..0x82607DE4.
            //
            // ⭐ LANDED 2026-09-03 (drive-spine 1:1 audit). THIS WHOLE BLOCK WAS ABSENT. The
            // per-direction magnitude went into the sensor raw, so Showtime deformation was
            // neither scaled by the attacking car's mass nor amplified on the car being hit.
            // Every branch below is the console's, with its address:
            //
            //   0x82607C94  vtbl +0x10  vehicle->IsPlayerVehicleInShowtime()
            //   ATTACKER ARM (in showtime):
            //     0x82607CB4  vtbl +0x1C  GetShowtimeDeformationScale()  -- mag *= scale
            //                 ⚠️ that override was ALSO missing (only the base's `return 1.0f`
            //                 existed); it is landed this wave in RaceCarPhysics.h and is what
            //                 makes this multiply mean anything.
            //     0x82607CF0  if (lContact.mpOtherVehicle != 0)  mag *= 0.1   (car-car damp)
            //     0x82607D20  vtbl +0x20  GetShowtimePlayerCarStrength()
            //     0x82607D2C..D48  fade = clamp(1.5 - strength, 0.5, 1.5) ; mag *= fade
            //   VICTIM ARM (not in showtime):
            //     0x82607D7C  if (lContact.mpOtherVehicle != 0)
            //     0x82607D90  vtbl +0x10 on the OTHER car, or its +0x672E bounced-this-frame byte
            //     0x82607DD0  mag *= 15.0            <-- being hit BY a Showtime car
            //
            // ⭐ The 15.0 is the one that shows: a car rammed by a Showtime car takes fifteen
            // times the sensor impulse. Neither multiplier existed in this build.
            //
            // AS-SHIPPED: the console dereferences the other object's VehiclePhysics without a
            // null test (`lwz r3,0x194C(r11) ; lwz r11,0(r3) ; bctrl`); reproduced, so no guard
            // is invented here beyond the mpOtherVehicle null test the console itself performs.
            //
            // NOTE what is deliberately NOT shaped: the per-direction accumulator below still
            // uses the RAW projection. The console writes the shaped value only into
            // lParams.mvfImpulseMagnitude (var_280) and never reads that slot again in the loop
            // (its only other readers are the three stores in this block), so the accumulate runs
            // on the register-held projection.
            {
                __vector4 vShaped = vProjection;
                if (lpVehicle->IsPlayerVehicleInShowtime())
                {
                    const Vector3 vScale(lpVehicle->GetShowtimeDeformationScale(), 0.0f, 0.0f);
                    vShaped = __vmulfp(vShaped, __vspltw(vScale.mV, 0));
                    if (lContact.mpOtherVehicle != 0)
                    {
                        vShaped = __vmulfp(vShaped, KF_SHOWTIME_HIT_CAR_DEFORM_SCALE.mV);
                    }
                    const f32 lfRawFade = KF_SHOWTIME_STRENGTH_FADE_MAX - lpVehicle->GetShowtimePlayerCarStrength();
                    const f32 lfLower = __fsel(KF_SHOWTIME_STRENGTH_FADE_MIN - lfRawFade, KF_SHOWTIME_STRENGTH_FADE_MIN, lfRawFade);
                    const f32 lfFade = __fsel(KF_SHOWTIME_STRENGTH_FADE_MAX - lfLower, lfLower, KF_SHOWTIME_STRENGTH_FADE_MAX);
                    const Vector3 vFade(lfFade, 0.0f, 0.0f);
                    vShaped = __vmulfp(vShaped, __vspltw(vFade.mV, 0));
                }
                else if (lContact.mpOtherVehicle != 0)
                {
                    const BrnPhysics::Vehicle::VehiclePhysics* lpOther = lContact.mpOtherVehicle->GetVehiclePhysics();
                    if (lpOther->IsPlayerVehicleInShowtime() || lContact.mpOtherVehicle->HasBouncedThisFrame())
                    {
                        vShaped = __vmulfp(vShaped, KF_SHOWTIME_TRAFFIC_DEFORM_SCALE.mV);
                    }
                }
                lParams.mvfImpulseMagnitude.mV = vShaped;
                CGS_ASSERT(rw::math::vpu::MaskScalar(__vcmpeqfp(vShaped, vShaped)).GetBool(),
                           "Invalid sensor impulse magnitude:\nlfImpulseMagnitude = ");
            }

            // latch the deformation flags (0x82607F1C..0x82607F44): this deformed this frame
            // (this +26408); the owning body has STARTED DEFORMING (`stb 1, 0x712(mpVehicle)`);
            // and, when the owner byte of mGlobalEntityId (+26384) is TRAFFIC_VEHICLE (2), the
            // body has STARTED FATALLY CRASHING (`stb 1, 0x711(mpVehicle)`) -- on the console a
            // traffic car that takes ANY sensor impulse is a wreck.
            // ⭐ 2026-09-02 (traffic-deformation wave): the two body latches were "documented,
            // not poked" here -- a silent drop. MEASURED (run tdef_r2): 526 [impulse] applies
            // into a traffic car, mbIsDeforming 0 on every PhysicalTrafficState it published,
            // so RenderTrafficCar's deforming arm (constant 22 = the live skin block) never ran
            // and no traffic dent could reach the mesh. Both live now, by name.
            mbHasDeformedThisFrame = true;   // this +26408 (deformed-this-frame latch)
            lpVehicle->SetStartedDeforming();                                   // vehicle +0x712
            if ( GetHandlingBodyIdHighByte() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )   // HIBYTE(this+26384) == 2
            {
                lpVehicle->SetStartedFatallyCrashing();                         // vehicle +0x711
            }

            // dispatch into the sensor body: lpSensor->ApplyLocalImpulse(&v215). CollidableBody vtable
            // slot 0 (the `(**a37)(a37, v215)` indirect call).
            lpSensor->ApplyLocalImpulse(&lParams);
        }

        // (5) ⭐⭐ REWRITTEN 1:1 2026-08-24 (deform-land wave, P4) from the asm
        // 0x82607F80..0x8260835C. The previous body banked the ACCUMULATED per-direction impulse
        // shaped by the 1.5e-4 / 1000 / 5.0 rows -- a mis-placement: those rows belong to the
        // SENSOR SCRATCH ladder at the tail. What the console banks is a TANGENTIAL shove.
        //
        // ⭐⭐⭐ THE SCALE-ROW GATE WAS THE WRONG PREDICATE ENTIRELY -- CORRECTED 2026-09-05
        // (crash wave; the same wrong-vtable-slot class 1df609e7 found in
        // GetVehicleWorldRestitution, and this one had a far bigger blast radius).
        // The banner here used to call it "the second IsPlayerVehicleInShowtime consult" and the
        // body spelled `IsPlayerVehicleInShowtime() && IsCrashing()`. The console dispatches TWO
        // DIFFERENT VIRTUALS, and neither is +0x10. Read out of the image, not inferred:
        //     0x82607F74  lwz r3, 0x194C(r17)     ; the vehicle
        //     0x82607F78  lwz r11, 0(r3)          ; its vtable
        //     0x82607F7C  lwz r11, 0x24(r11)      ; <-- SLOT +0x24
        //     0x82607F90  beq cr6, loc_82607FC8   ; predicate FALSE -> straight to the crash ladder
        //     0x82607F9C  lwz r11, 0x14(r11)      ; <-- SLOT +0x14
        //     0x82607FB0  bne cr6, loc_82607FC8   ; predicate TRUE  -> straight to the crash ladder
        //     0x82607FB4..C4  v121 = v10 = unk_82FB9D40 (both rows 0) ; b loc_82608050
        // and the two slots are named off RaceCarPhysics' concrete table (0x820D1034, read with
        // x360rd -- the same table 1df609e7 walked):
        //     +0x14 -> 0x827E42B0  IsPlayerVehicleActuallyInShowtime  (`lbz r3,0x140C`)
        //     +0x24 -> 0x825B8C88  IsUsingAftertouch                  (`lbz r3,0x140D`)
        // ⇒ the rows are zeroed ONLY on `IsUsingAftertouch() && !IsPlayerVehicleActuallyInShowtime()`
        //   -- an AFTERTOUCH-OUTSIDE-SHOWTIME guard, nothing to do with showtime membership. Every
        //   other case falls into the crash ladder at loc_82607FC8:
        //     !mbCrashing (+0x710)                 -> impulseRow = 0.0,  forceRow = 0.0   (0x82608048)
        //     crashing && params.mbWorldContact    -> impulseRow = 5.0,  forceRow = 0.9   (0x82607FE4)
        //     crashing && other car mbCrashing     -> impulseRow = 20.0, forceRow = 0.9   (0x82608018)
        //     crashing && neither                  -> impulseRow = 0.0,  forceRow = 0.9   (0x82608034)
        //   (the four rows and their SOURCE FLOATS re-read this wave through the static-init
        //    writers at 0x82C5D5C0..0x82C5D658, disassembled with tools/re/ppcdis.py and the
        //    constants read with x360rd: unk_82FB9D40 <- flt_82001CC0 == 0.0,
        //    unk_82FB7F50 <- flt_82005450 == 0.9, unk_82FB8060 <- flt_8200426C == 5.0,
        //    unk_82FB8300 <- flt_8208F9D4 == 20.0.)
        // ⛔⛔ WHAT THE OLD GATE COST: an ordinary crash is NOT showtime, so
        // `IsPlayerVehicleInShowtime()` was false on every wall hit, every roof slide and every
        // tumble -- and BOTH rows were therefore zero on the whole crash path. That killed
        //   * the tangential impulse and its ANGULAR half (AddWorldSpaceAngularImpulse @0x82608230),
        //     i.e. the ONLY term that converts a slide into a spin, and
        //   * the AddLocalForce leg entirely (0.9 * mass * |v_t| along -tangential), i.e. the
        //     dominant retarding force on a car sliding on its roof.
        // The console runs both at impulseRow 5.0 against the world. This is the residual the
        // momentum ledger had already measured and could not name: observed dW_roll ran ~+0.2 rad/s
        // per frame ABOVE what the arriving passed-on deposits predict (mwK_h230_s60 f683
        // +0.046 predicted / +0.280 observed, f684 +0.060/+0.291, f685 +0.132/+0.338) -- because
        // this path does NOT go through ImpulsePasser and is invisible to the `arrive` census.
        // ⚠️ The old banner's "unk_82FB9D40 initialises to 0.0 DELIBERATELY: ordinary driving banks
        // its wall momentum through the RecievePassedOnImpulse chain instead" is RETIRED. The row
        // really is 0.0, but it is not the ordinary-driving row: ordinary driving takes the
        // `!mbCrashing` arm at 0x82608048, which is a different zero.
        //   tangential = relMotion - normal * dot3(relMotion, normal)          (vsubfp v123)
        //   gate: |tangential|^2 >= 1e-4 (unk_82FB9720, init 0x82C5D840) else skip to the spy;
        //   dir = -tangential / |tangential| (zero-guarded rsqrt)              (v13)
        //   scaledMag = magnitude * clamp(|tangential| * 1.0, 0, 1)            (v120; the 1.0s are
        //     the lazy first-call cache pair unk_82FBA240/unk_82FBA230 == vcfsx(1) and its refined
        //     reciprocal -- both exactly 1.0, folded here)
        //   bankLocal = dir * scaledMag * impulseRow                           (v118)
        //   GetImpulsesFromLocalImpulse(bankLocal * timestep, space0, mPointOnA, space0, &li, &ai)
        //     (BOTH space tags are the asm's literal `li r4,0 ; li r5,0` -- the tangential motion
        //      and the contact point are already world-space; the old BODY_SPACE guess is retired)
        //   CAR-CAR ATTRIB SCALE (previously MISSING): when !mbWorldContact both outputs are
        //     scaled by mpAttribs->mCollisionAttribs (+0x280) lane .y == CarAngularImpulseScale
        //     (0x826081D0..0x82608208);
        //   AddWorldSpaceImpulse + AddWorldSpaceAngularImpulse;
        //   ADDLOCALFORCE LEG (previously MISSING, 0x82608240..0x826082C0): when mbWorldContact,
        //     AddLocalForce( -tangentialDir * |tangential| * bodyMass(+0xE0 == body mfMass) *
        //     forceRow );
        //   SCRATCH LADDER (0x826082C4..0x82608358 -- where the three rows actually live):
        //     add = |tangential| * timestep * 1.5e-4 (unk_82FB8330) * min(scaledMag, 1000
        //           (unk_82FB95C0)) [* 5.0 (unk_82FB9D30) when crashed]
        //     scratch = min( max(0, scratch + add), max(0.75, scratch) )       (the fsel ladder)
        const __vector4 vZero = __vspltisw(0);
        const __vector4 vOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 vHalf = __vcfsx(__vspltisw(1), 1);
        const __vector4 vSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        __vector4 vImpulseRow = vZero;
        __vector4 vForceRow = vZero;
        if (lpVehicle->IsUsingAftertouch() && !lpVehicle->IsPlayerVehicleActuallyInShowtime())
        {
            // 0x82607FB4..C4: v121 = v10 = unk_82FB9D40 (KVF_AFTERTOUCH_FRICTION_COEFF), both rows
            vImpulseRow = KVF_AFTERTOUCH_FRICTION_COEFF.mV;
            vForceRow = KVF_AFTERTOUCH_FRICTION_COEFF.mV;
        }
        else if (lbCrashed)
        {
            vForceRow = KVF_CRASH_FRICTION_COEFF.mV;
            if (lParams.mbWorldContact)
                vImpulseRow = KVF_WORLD_CRASH_NORMAL_FRICTION_COEFF.mV;
            else if (lContact.mpOtherVehicle->GetVehiclePhysics()->IsCrashing())
                vImpulseRow = KVF_CAR_CRASH_NORMAL_FRICTION_COEFF.mV;
        }
        const __vector4 vNormal = lContact.mNormal.mV;
        const __vector4 vTangential = __vsubfp(lRelativeMotion.mV, __vmulfp(vNormal, __vmsum3fp(lRelativeMotion.mV, vNormal)));
        const __vector4 vTangentialSq = __vmsum3fp(vTangential, vTangential);
        __vector4 vBankLocal = vZero;
        __vector4 vLocalForce = vZero;
        __vector4 vMagnitude = lvfImpulseMagnitude.mV;
        if (rw::math::vpu::MaskScalar(__vcmpgefp(__vandc(vTangentialSq, vSign), KVF_ZERO_FRICTION_TOLLERANCE.mV)).GetBool())
        {
            if (!(sTangentialScaleFlags & 1))
            {
                sTangentialScaleFlags |= 1;
                sTangentialScale.mV = vOne;
            }
            if (!(sTangentialScaleFlags & 2))
            {
                __vector4 vEstimate = __vrefp(sTangentialScale.mV);
                for (u32 step = 0; step < 2; ++step)
                    vEstimate = __vmaddfp(vEstimate, __vnmsubfp(vEstimate, sTangentialScale.mV, vOne), vEstimate);
                sTangentialScaleFlags |= 2;
                sTangentialReciprocalScale.mV = __vmulfp(vEstimate, vOne);
            }
            const __vector4 vNegative = __vxor(vTangential, vSign);
            const __vector4 vSquared = __vmsum3fp(vNegative, vNegative);
            __vector4 vReciprocal = __vrsqrtefp(vSquared);
            for (u32 step = 0; step < 2; ++step)
            {
                const __vector4 vSquare = __vmulfp(vReciprocal, vReciprocal);
                const __vector4 vHalfEstimate = __vmulfp(vReciprocal, vHalf);
                vReciprocal = __vmaddfp(vHalfEstimate, __vnmsubfp(vSquared, vSquare, vOne), vReciprocal);
            }
            const __vector4 vLength = __vsel(__vmulfp(vSquared, vReciprocal), vZero, __vcmpeqfp(vSquared, vZero));
            const __vector4 vDirection = __vmulfp(vNegative, vReciprocal);
            vMagnitude = __vmulfp(vMagnitude, __vminfp(vOne, __vmaxfp(vZero, __vmulfp(vLength, sTangentialReciprocalScale.mV))));
            vBankLocal = __vmulfp(__vmulfp(vDirection, vMagnitude), vImpulseRow);
            const Vector3 lBankImpulse(__vmulfp(vBankLocal, lvfTimeStep.mV));
            Vector3 lWorldImpulse;
            Vector3 lWorldAngularImpulse;
            lpVehicle->GetImpulsesFromLocalImpulse(lBankImpulse, static_cast<rw::physics::InputSpace>(0),
                                                   lContact.mPointOnA, static_cast<rw::physics::InputSpace>(0),
                                                   &lWorldImpulse, &lWorldAngularImpulse);
            if (!lParams.mbWorldContact)
            {
                const __vector4 vCarScale = __vspltw(lpVehicle->GetAttribs()->mCollisionAttribs.mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare.mV, 1);
                lWorldImpulse.mV = __vmulfp(lWorldImpulse.mV, vCarScale);
                lWorldAngularImpulse.mV = __vmulfp(lWorldAngularImpulse.mV, vCarScale);
            }
            ExternalPhysicsBody& lBody = GetVehicleBody();
            lBody.AddWorldSpaceImpulse(lWorldImpulse);
            lBody.AddWorldSpaceAngularImpulse(lWorldAngularImpulse);
            if (lParams.mbWorldContact)
            {
                vLocalForce = __vmulfp(__vmulfp(__vmulfp(vDirection, vLength), lBody.GetMass().mV), vForceRow);
                lBody.AddLocalForce(Vector3(vLocalForce), static_cast<rw::physics::InputSpace>(0),
                                    lContact.mPointOnA, static_cast<rw::physics::InputSpace>(0));
            }
            __vector4 vAdd = __vmulfp(__vmulfp(vLength, lvfTimeStep.mV), KVF_SCRATCH_COEFF.mV);
            vAdd = __vmulfp(vAdd, __vminfp(vMagnitude, KVF_MAX_SCRATCH_IMPULSE.mV));
            if (lpVehicle->IsCrashing())
                vAdd = __vmulfp(vAdd, KVF_MAX_SCRATCH_MULTIPLIER_IF_CRASHING.mV);
            const f32 lfScratch = lpSensor->mfScratchAmount;
            const f32 lfSum = vAdd.x + lfScratch;
            const f32 lfNonnegative = __fsel(-lfSum, 0.0f, lfSum);
            const f32 lfCap = __fsel(0.75f - lfScratch, 0.75f, lfScratch);
            lpSensor->mfScratchAmount = __fsel(lfCap - lfNonnegative, lfNonnegative, lfCap);
        }
        if (lbAddToSpy)
        {
            const __vector4 vOld0 = lpSensor->mContactSpy.mFrictionStress.mV;
            const __vector4 vOld1 = lpSensor->mContactSpy.mNormalStress.mV;
            lpSensor->mContactSpy.mFrictionStress.mV = __vaddfp(vOld0, __vaddfp(vLocalForce, vBankLocal));
            lpSensor->mContactSpy.mNormalStress.mV = __vmaddfp(lImpulseDir.mV, vMagnitude, vOld1);
        }

        (void)lbUseNormalScaledFriction;
        (void)KF_APPLY_EPSILON;
    }

    // :1587 -- ARTIST slot 0x82CD1910 (unk_82FB9AB0 <- 0x82C5D8B8 <- flt_8200426C = 5.0f).
    const VecFloat KVF_SPEED_BELOW_MAX_FOR_EXTREME_DEFORMATION(5.0f);                    // :1587

    // =================================================================================================
    // UpdateAbsorptionSet @ 0x825DF9A0   (PS3 DecFIGS twin @0x6BEDEC names the argument
    //   `EGameModeType leGameMode` and the margin `KVF_SPEED_BELOW_MAX_FOR_EXTREME_DEFORMATION`)
    //   Pick this car's per-frame energy-absorption profile (meAbsorptionSet), the row key of the
    //   AbsorptionTable. Decoded from the raw words (tools/re/ppcdis.py 825DF9A0):
    //     lwz  r11, 0x194C(r3)          the attached VehiclePhysics
    //     lwz  r10, 0x10D4(r11) ; bne   mPreviousControls.meDriverType != E_DRIVER_TYPE_PLAYER(0):
    //       ld 0x6710 ; srdi 32 ; srwi 24 ; cmplwi 1    handling-body owner byte != RACECAR -> set 0
    //       lbz 0x710(r11) ; beq                         !mbCrashing                         -> set 0
    //       cmpwi r4, -1                                 E_MODE_NONE -> set 3 (SHUTDOWN) and
    //                                                    +0x6731 (mi8NumPartsToForceHinging) = 10
    //                                                    any mode    -> set 1 (AI_CRASHING)
    //     player driver (0x825DF9B0..0x825DFA40):
    //       lwz 0x675C ; cmpwi 4          INVINCIBLE holds while lfs 0x671C (mfNoDamageTimer) >= 0.0,
    //                                     else set 0
    //       lbz 0x710 ; beq               !mbCrashing -> set 0
    //       lvx128 [r11+0xEF0]  vspltw 0  mvSpeedOnLastCrashMPH_...  .x
    //       lvx128 [mpAttribs+0x70] vspltw 2   mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.z
    //       vsubfp max - unk_82FB9AB0 ; vcmpgtfp. crash > that -> set 2 (PLAYER_EXTREME_CRASH) else 0
    //
    //   REWRITTEN 2026-09-21 (rival-interaction pass). The previous body pinned every vehicle read to
    //   a constant ("FLAG: not exposed on the frozen VehiclePhysics"): `lbVehicleInCrash = false`
    //   made the first test permanently false, so no car -- rival or player -- could ever leave
    //   NORMAL while crashing. Every AI takedown victim therefore absorbed on the NORMAL row (full
    //   absorption only at 80 mph closing) instead of AI_CRASHING / SHUTDOWN (30 mph), which is the
    //   owner's "rivals deform far less and fly far more when taken down": whatever the sensors do
    //   not absorb, the rigid body keeps. The old banner also misread +4308 as an "in a damaging
    //   crash" flag -- VehiclePhysics_layout_check.cpp pins 0x10D4 to mPreviousControls.meDriverType,
    //   and +1808 (0x710) is mbCrashing. The margin was already recovered as
    //   KVF_SPEED_BELOW_MAX_FOR_EXTREME_DEFORMATION (5.0, dyn-init @82C5D8B8); the PS3 twin confirms its role.
    // =================================================================================================
    void DeformableObject::UpdateAbsorptionSet(s32 liGameMode)
    {
        const BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();   // lwz 0x194C

        // Player-driven car first (0x825DF9AC bne -> the AI arm at 0x825DFA44).
        if (lpVehicle->GetPreviousControls()->GetType() == BrnPhysics::Vehicle::E_DRIVER_TYPE_PLAYER)   // lwz 0x10D4
        {
            // The post-reset cooldown (INVINCIBLE) holds until its timer runs out.
            if (meAbsorptionSet == E_ABSORPTIONSET_INVINCIBLE)   // lwz 0x675C ; cmpwi 4
            {
                if (mfNoDamageTimer < 0.0f)                      // lfs 0x671C ; fcmpu vs flt_82001CC0 (0.0) ; bge
                    meAbsorptionSet = E_ABSORPTIONSET_NORMAL;    // +26460 = 0
            }
            // Crashing player: the EXTREME profile when the crash began within the margin of the car's
            // top speed (lane 0 of +0xEF0 against lane 2 of mpAttribs+0x70, less unk_82FB9AB0).
            // DWARF BrnDeformableObject.cpp:285 calls VehiclePhysics::GetMaxNonBoostSpeedMPH() (VehiclePhysics.h:689, lane z
            // of mpAttribs+0x70) and GetSpeedMPHOnLastCrash() (:681, lane x of +0xEF0), VecFloat operator- and operator>.
            else if (lpVehicle->IsCrashing() &&                  // lbz 0x710 ; beq
                     lpVehicle->mvSpeedOnLastCrashMPH_TimeCrashing_CounterSteerSideMag_Spare.GetX() >
                     VecFloat(lpVehicle->GetAttribs()->mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.GetZ())
                         - KVF_SPEED_BELOW_MAX_FOR_EXTREME_DEFORMATION)
                meAbsorptionSet = E_ABSORPTIONSET_PLAYER_EXTREME_CRASH;   // +26460 = 2
            else
                meAbsorptionSet = E_ABSORPTIONSET_NORMAL;                 // +26460 = 0
        }
        else
        {
            // 0x825DFA44: only a crashing RACE CAR gets a crash profile; anything else is NORMAL.
            if (GetHandlingBodyIdHighByte() != 1u || !lpVehicle->IsCrashing())   // HIBYTE(+26384) ; lbz 0x710
            {
                meAbsorptionSet = E_ABSORPTIONSET_NORMAL;   // +26460 = 0
            }
            else if (liGameMode != -1)   // cmpwi r4, -1 ; beq (0x825DFA68) == E_MODE_NONE: a rival shut down in free burn
            {
                meAbsorptionSet = E_ABSORPTIONSET_AI_CRASHING;   // +26460 = 1
            }
            else
            {
                meAbsorptionSet           = E_ABSORPTIONSET_SHUTDOWN;   // +26460 = 3
                mi8NumPartsToForceHinging = 10;                         // +26417 = 10
            }
        }
    }

    // :1655..:1657 -- Update's Road Rage broken-front-wheel fallback, ARTIST slots 0x82CD1914..0x82CD191C. 0x82C5D8E0 / 0x82C5D908
    // load flt_82001DA0 (0.5) / flt_82001C98 (1.0). 0x82C5D930 loads flt_82004F5C (30.0), splats it and multiplies it by
    // unk_83017FE0 (CgsCore::KVF_MPH_TO_MPS) -- before CRT entry 0x82CD2C50 has initialised that slot, so the row starts as 0 on
    // ARTIST. Do not substitute 30*0.44704: that is not what ARTIST starts with. It stores into unk_82FB9600.
    static VecFloat KVF_MIN_CRASH_TIME_TO_LOCK_WHEEL(0.5f);                                     // :1655
    static VecFloat KVF_MAX_CRASH_TIME_TO_LOCK_WHEEL(1.0f);                                     // :1656
    static VecFloat KVF_MIN_SPEED_TO_LOCK_WHEEL = CgsCore::KVF_MPH_TO_MPS * 30.0f;       // :1657

    // =============================================================================================
    // Update @0x82649160 (289; PS3 0x7585D8, 1069) -- THE PER-MODEL PER-FRAME DRIVER. Returns
    // mbIKUpdateRequired (the manager's IK-budget selector). X360 flow, store for store:
    //   assert mbActive (:1672);
    //   vp = mVehicleBody.GetVehiclePhysics(); if (vp->IsFrozen()) return mbIKUpdateRequired;
    //   if (owner byte == RACECAR && racecar->mbAISlowMo) timeStep *= 0.01  (the AI-crash slow-mo);
    //   SetEntityRadius(scene iface, mGlobalEntityId, GetEntitySphereSize());
    //   assert sphere size <= KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0 (:1687; the KVF == 100.0,
    //     recovered from the PS3 initializer);
    //   if (meAbsorptionSet == 4) mfNoDamageTimer -= timeStep;
    //   UpdateAbsorptionSet(gameMode); UpdateContacts(timeStep, random);
    //   UpdateOutputContactSpies(simOut, contacts);
    //   [kbAllowDeformationDebug -> mbHasDeformedThisFrame = 1 : the dev toggle, absent on host]
    //   UpdateSpinningDetachment(simIn, physOut, partMgr, timeStep, random);
    //   UpdateIKSuspensionOffsets(); UpdateLocators(partMgr);
    //   mAngularVelocitySum = body angular velocity (vehicle row +96 -> this+26304); and the
    //     entity sphere centre re-seeds from the velocity row's xyz (this+26320 keep w);
    //   vp body CalculateNewVelocity(timeStep);
    //   CheckForForcedDetachment(simIn, physOut, partMgr, random, timeStep);
    //   mbIKUpdateRequired |= mbHasDeformedThisFrame; vp->mbDeformedThisFrame = flag;
    //   Road Rage crash fallback: twist one front wheel in the original timing window.
    //   return mbIKUpdateRequired.
    //
    // Road Rage wheel fallback restored from82649400..826495C8 and CRT initialization order.
    // =============================================================================================
    bool DeformableObject::Update(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                  CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpOutput,
                                  const BrnPhysics::PhysicsModuleIO::InputBuffer* lpModuleInput,
                                  BrnPhysics::PhysicsModuleIO::OutputBuffer* lpModuleOutput,
                                  VecFloat lvfTimeStep, DetachedPartManager* lpPartMgr,
                                  DetachedWheelManager* lpWheelMgr,
                                  BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpContacts,
                                  CgsNumeric::Random& lrRandom, s32 liGameMode)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1672);   // :1672

        BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();
        if ( lpVehicle->IsFrozen() )        // *(vp+112) early-out
        {
            return mbIKUpdateRequired;
        }

        // AI-crash slow motion: a RACECAR owner in slow-mo scales the whole deformation step by
        // 0.01 (the 0.0099999998 literal in both asms; racecar mbAISlowMo == *(vp+5172)).
        VecFloat lvfStep = lvfTimeStep;
        if ( ((static_cast<u32>(mGlobalEntityId) >> 24) & 0xFFu) == 1u )   // HIBYTE(+26392) == E_ENTITYTYPE_RACECAR
        {
            BrnPhysics::Vehicle::RaceCarPhysics* lpRaceCar = AsRaceCarPhysics();
            if ( lpRaceCar->IsInAICrashSlowMo() )
            {
                const Vector3 vScale(0.01f, 0.0f, 0.0f);
                lvfStep.mV = __vmulfp(lvfStep.mV, __vspltw(vScale.mV, 0));
            }
        }

        // ARTIST 0x8264924C..0x82649258 appends this scene update unconditionally.
        {
            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpScene =
                lpModuleOutput->GetSceneInputInterface();
            lpScene->SetEntityRadius(CgsSceneManager::EntityId(static_cast<u32>(mGlobalEntityId)),
                                     GetEntitySphereSize().mV.x);
        }
        CGS_ASSERT_AT(GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f),
                   "GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1687);  // :1687

        if ( static_cast<s32>(meAbsorptionSet) == 4 )   // *(this+26460) == 4
        {
            mfNoDamageTimer -= lvfStep.mV.x;               // *(this+26396) -= step
        }

        UpdateAbsorptionSet(liGameMode);
        UpdateContacts(lvfStep, lrRandom);
        UpdateOutputContactSpies(lpOutput, lpContacts);

        if ( kbAllowDeformationDebug )
        {
            mbHasDeformedThisFrame = true;
        }

        UpdateSpinningDetachment(lpInput, lpModuleOutput, lpPartMgr, lvfStep, lrRandom);
        UpdateIKSuspensionOffsets();
        UpdateLocators(lpPartMgr);

        // mLastAngularVelocity <- the body's angular velocity row (0x82649394..0x826493AC: lvx128
        // vehicle+0x60 ; stvx128 -> this+0x66C0 -- DWARF :636; PS3 UpdateVelocity 0x6C8054 `stvx v0,
        // this, 26304`). The spin accumulator (+0xF40) is NOT touched here: until 2026-09-23 this
        // line overwrote it every frame (crash parity G20-D4), so spin-induced hinging could never
        // integrate. The entity sphere centre xyz re-seeds from the body velocity row.
        {
            mLastAngularVelocity = GetVehicleBody().GetAngularVelocity();
            const Vector3 lvLinear = GetVehicleBody().GetLinearVelocity();
            SetLastLinearVelocity(lvLinear);   // this+26320 xyz keep w (the vperm{0,1,2,7} merge)
        }

        GetVehicleBody().CalculateNewVelocity(lvfStep);
        CheckForForcedDetachment(lpInput, lpModuleOutput, lpPartMgr, &lrRandom, lvfStep.mV.x);

        mbIKUpdateRequired = mbIKUpdateRequired || mbHasDeformedThisFrame;   // +26409 |= +26408
        lpVehicle->mbDeformedThisFrame = mbHasDeformedThisFrame;             // *(vp+4954)

        // ARTIST82649400..826495C8: Road Rage's one broken front-wheel fallback.
        // CRT82C5D8E0/82C5D908 produce0.5/1.0 seconds. The speed threshold is
        // an authored startup-order zero: CRT entry82CD191C calls82C5D930,
        // multiplying30 by83017FE0 before entry82CD2C50 initializes that slot.
        // Do not substitute30*0.44704: that is not what ARTIST starts with.
        const VecFloat lvfTimeCrashing = lpVehicle->mvSpeedOnLastCrashMPH_TimeCrashing_CounterSteerSideMag_Spare.GetY();   // :1743
        if (GetHandlingBodyIdHighByte() == 1u
            && liGameMode == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE
            && miNumBrokenWheels == 0
            && lvfTimeCrashing > KVF_MIN_CRASH_TIME_TO_LOCK_WHEEL
            && lvfTimeCrashing < KVF_MAX_CRASH_TIME_TO_LOCK_WHEEL
            && lpVehicle->GetSpeedMPH() > KVF_MIN_SPEED_TO_LOCK_WHEEL
            && lpVehicle->mvTimeStandingStill_CoolDown_TimeWithoutTraction_TimeWithTraction.GetW() > KVF_MIN_CRASH_TIME_TO_LOCK_WHEEL
            && lpVehicle->IsCrashing())
        {
            //826494DC..82649570 is RandomVecFloat's one-lane buffered draw.
            // >0.5 selects front-left; equality and unordered select front-right.
            const BrnPhysics::Vehicle::EVehicleDrivenWheel leWheel = lrRandom.RandomVecFloat().GetFloat() > 0.5f
                ? BrnPhysics::Vehicle::eFrontLeftWheel : BrnPhysics::Vehicle::eFrontRightWheel;
            BrnPhysics::Vehicle::Wheel* lpWheel = lpVehicle->SimpleVehiclePhysics::GetWheel(leWheel);
            // The original assertion text says IsAttached, but its predicate is !=2.
            // An already twisting wheel is accepted; a detached wheel is skipped.
            CGS_ASSERT_AT(!lpWheel->IsDetached(), "lpWheel->IsAttached()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1767);
            if (!lpWheel->IsDetached())
            {
                lpWheel->Twist();
                ++miNumBrokenWheels;
            }
        }

        (void)lpModuleInput;

        return mbIKUpdateRequired;
    }

    // =============================================================================================
    // UpdateIKAndLocators @0x82642230 (117; PS3 0x765220, 740) -- the IK/locator/wheel/glass pass
    // the manager budgets per frame. X360 flow, call for call:
    //   assert mbActive (:1801); assert mbIKUpdateRequired || gboEnableDeformationDebug (:1806);
    //   CheckForDetachment(simIn, physOut, partMgr, timeStep);
    //   UpdateIK(0.05); UpdateIK(0.1); UpdateIK(0.5); UpdateIK(1.0);   (the four-step relaxation)
    //   UpdateSkinningOffsets();
    //   UpdateWheels(simIn, wheelMgr, timeStep, random);   (bodied above, 2026-09-02)
    //   UpdateGlass(timeStep, <the two deformation output interfaces off the module output>);
    //   UpdateDeformedBBox();
    //   mbIKUpdateRequired = false;
    //
    // ONE NAMED GATE left (honest partial, censused):
    //   * UpdateWheels @0x826254C0 was the second gate here until 2026-09-02 (deform close-out
    //     wave); it is reconstructed above, together with DetachedWheelManager::DetachWheel and
    //     PhysicalWheel::Prepare / AddToSim, which its detach arm needs to link.
    //   * UpdateGlass's two output interfaces come off the physics-module output buffer through
    //     accessors not yet homed on the host PhysicsModuleIO::OutputBuffer -- glass pane updates
    //     are dead on the junkyard path (no glass impacts); log-once gate.
    // =============================================================================================
    void DeformableObject::UpdateIKAndLocators(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                               BrnPhysics::PhysicsModuleIO::OutputBuffer* lpOutput,
                                               VecFloat lvfTimeStep, DetachedPartManager* lpPartMgr,
                                               DetachedWheelManager* lpWheelMgr,
                                               CgsNumeric::Random* lpRandom)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1801);                                                    // :1801
        // ARTIST 0x82642298..0x826422B0 also permits the selected debug rig.
        CGS_ASSERT_AT(mbIKUpdateRequired || kbAllowDeformationDebug,
                   "mbIKUpdateRequired || gboEnableDeformationDebug", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1806);   // :1806

        CheckForDetachment(lpInput, lpOutput, lpPartMgr, lvfTimeStep.mV.x);

        { const VecFloat lIKStep(0.05f); UpdateIK(lIKStep); }   // v44[0] = 0.050000001
        { const VecFloat lIKStep(0.1f); UpdateIK(lIKStep); }       // v44[0] = 0.1
        { const VecFloat lIKStep(0.5f); UpdateIK(lIKStep); }       // vcsxwfp128(1,1) == 0.5
        { const VecFloat lIKStep(1.0f); UpdateIK(lIKStep); }       // vcsxwfp128(1,0) == 1.0

        UpdateSkinningOffsets();

        // 0x82642290..0x826422A8: r4 = simIn, r5 = wheelMgr, f1 = timestep lane, r7 = random.
        UpdateWheels(lpInput, lpWheelMgr, lvfTimeStep.mV.x, lpRandom);

        // ⭐ THE GLASS GATE IS GONE 2026-09-06 (contact-spy wave), and BOTH halves of its reason
        // were STALE. It said "module-output deformation interfaces not homed" and "glass pane
        // updates are dead on the junkyard path (no glass impacts)".
        //   * NOT HOMED is false: PhysicsModuleIO::OutputBuffer::GetDeformationOutputInterface
        //     (+148656, X360 0x825A0128) and ::GetDeformationOutputInterfaceForEntityModules
        //     (+159648, X360 0x825A01D0) are both declared, and their Storage typedefs ARE
        //     Deformation::DeformationOutputInterface / ...ForEntityModules -- exactly the two
        //     parameter types UpdateGlass takes. EmitDetachedPartNotification in
        //     BrnPhysicalBodyPart.cpp:2034 has been calling the first of them all along.
        //   * DEAD ON THE JUNKYARD PATH is the [[gates-are-stale-not-dead]] shape: it describes a
        //     boot that never left the junkyard. This build now drives, crashes into walls and
        //     traffic, and sheds panels -- the run this landed with logged 20 crash-exits and
        //     2,646 detach-band rows. A gate whose premise is "nothing ever hits the glass" has
        //     to be re-asked once the car can crash, and the answer changed.
        // ⚠️ MEASURED CONSEQUENCE, stated plainly: with the gate in place the [glass] probe read
        // ZERO, and that zero did NOT mean "no pane crossed the 1 mm threshold" -- it meant the
        // entire leg never executed. A probe inside a function an upstream gate skips reports the
        // absence of the gate, not the absence of the phenomenon. [[diagnostics-that-lie]]
        // ⛔ 59702646 RE-GATED IT on a MEASURED access violation, and that was the right call --
        // but the object it named was the wrong one. The AV was real:
        //     [EXCEPTION] EXCEPTION_ACCESS_VIOLATION (0xC0000005) at module+0x1BA44E
        //       DeformableObject::UpdateGlassSmashedState + 0x3E   <- rcx=0, rdx=0
        //       DeformableObject::UpdateGlass             + 0x54
        //       DeformableObject::UpdateIKAndLocators     + 0x317
        // It was read as "GetGlassPaneSpec returned null, so maGlassPaneData is absent". ⚠️ THAT
        // READING WAS AN INFERENCE FROM A CODE OFFSET, NOT A MEASUREMENT: +0x3E was matched to the
        // first instruction after the GetGlassPaneSpec call by eye, no faulting ADDRESS was
        // recorded, and rcx/rdx are call-clobbered volatiles by the time the handler samples them.
        // There is a SECOND pointer dereference inside the same 62 bytes, and it was a certain bug:
        // UpdateGlassSmashedState read its four control points at `this + 15120 + 32*index` and
        // `this + 19232 + 48*index` -- CONSOLE seats and CONSOLE strides on a WIDENED host object,
        // so neither reached maTagPoints / maDrivenPoints -- and then took *(element+16) as a
        // TagPointSpec* and dereferenced it. Same x64-widening ghost, same file and same function
        // family as the `*(this + 6476)` vehicle read the deform-land wave fixed after an AV at
        // OutputWheelData+0x67. Both are now BY NAME (SIX reads across four functions; see
        // BrnDeformableObject_GlassState.cpp).
        // ⭐ UN-GATED AGAIN 2026-09-06 (glass wave), AND MEASURED. Run glassfix_A, exe
        // d755cea1fb8a, one deterministic 60 m/s wall shot: ZERO access violations and
        //     [glass] ... | events 2542 intact 0 cracked 2532 smashed 10
        //             | crackAmt b0 0 b1 951 b2 291 b3 587 b4 489 b1.0 214
        //             | dispRange 0.001512 .. 0.096470
        // across all six of the car's panes. maGlassPaneData was NOT absent -- the new [glassspec]
        // probe read it live: `GLASS slot 97676272 n 6 ptr 0x05D26BF0` against a spec base of
        // 0x05D20DB0, with all four table slots rebased and sizeof(spec) == 1712. The 402 rigged
        // cars in the staged VEHICLES set all carry a non-zero on-disc glass slot; not one carries
        // a zero slot behind a non-zero count.
        UpdateGlass(lvfTimeStep.mV.x,
                    lpOutput->GetDeformationOutputInterface(),
                    lpOutput->GetDeformationOutputInterfaceForEntityModules());

        UpdateDeformedBBox();

        mbIKUpdateRequired = false;   // *(this+26409) = 0
    }

    // =============================================================================================
    // UpdateContacts @0x826478B0 (348; PS3 0x74715C, 961 -- the PS3 names every piece) -- THE
    // IMPULSE ROUTE. Two phases:
    //
    //  (1) SORT: normalise the body's linear velocity (vmsum3fp + vrsqrtefp + 2 Newton refines);
    //      for each bare sensor, GetImpulse() (X360 inlines it: skip when the record's impact time
    //      > 1.0 -- the disarm sentinel -- else copy the 64-byte record); assert the time is 0..1
    //      ("Impact time is %f on sensor %d/%d", PS3 :1861); build a ContactTime row:
    //        * CAR-CAR records (mpOtherVehicle != 0): sort key = the impact time (earliest first);
    //        * WORLD records: sort key = dot(normalizedVelocity, record.mNormal) -- most head-on
    //          (most negative) first. ⭐ THE [FLAG] ON THIS LINE IS RETIRED (2026-09-05): the
    //          operand is pinned by its displacement, not inferred. The sort loop copies the
    //          64-byte record to var_110 (== r1+0xC0 in the 0x1D0 frame) and the dot's second
    //          operand is loaded from `addi r10, r1, 0x1D0+var_F0` @0x82647BBC == r1+0xE0 ==
    //          copy base + 0x20, and +0x20 is mNormal.
    //      then std::sort the rows (the exported std::_Sort<ContactTime*> over operator<).
    //  (2) APPLY: zero the vehicle's per-frame world-collision count (mi8NumWorldCollisions,
    //      vp+4947); for each sorted row re-read the sensor's record (same >1.0 skip) and route:
    //        * car-car -> ApplyCarCarImpulse(record, timeStep, iteration=0, sensorIdx, random)
    //        * world   -> ApplyCarWorldImpulse(record, timeStep, iteration=0, sensorIdx)
    //      and when an impulse was applied, CalculateNewVelocity(timeStep) on this body (and on
    //      the other car's body for car-car).
    //
    // ⭐⭐ VERIFIED AGAINST THE ARTIST ASM, 2026-09-05 (roll-frequency wave), because the crash
    // campaign's open question was whether the observed 74.55 -> 36.22 m/s one-step collapse --
    // FIVE world impulses from this one call site, J == 17068/13232/14503/9356/4370 N.s, each
    // solved against the already-reduced velocity -- is what the console does. It is, in all
    // three respects the question named:
    //   * THE ITERATION IS A HARD ZERO. `vspltisw128 v126, 0` is hoisted OUT of the loop at
    //     0x82647C94 and `vmr128 v2, v126` feeds it to both Apply* arms at 0x82647D78. There is
    //     no relaxation sweep and no iteration counter -- so the (iteration+1)*0.5 shaping the
    //     Apply arms carry is always exactly x0.5, on every contact.
    //   * CalculateNewVelocity IS INSIDE THE LOOP. The call is at 0x82647DBC and the back-edge
    //     at 0x82647DF0 -> 0x82647CC8. So impulse k+1 IS solved against the velocity impulse k
    //     already reduced; the alternative ("solve them all against the entry velocity") is not
    //     what the binary does.
    //   * THE CONTACT-SET SIZE IS THE CONSOLE'S. The collect loop runs while
    //     `liSensor < *(u8*)(mpDeformationSpec + 0x652)` (0x82647C38..0x82647C4C), and 0x652 ==
    //     1618 == mu8NumDeformationSensors -- i.e. exactly GetNumSensors() - 4, which is the
    //     bound this reconstruction already used. Five applied impulses in one step is therefore
    //     five sensors that had a live stored contact, not an iteration count we invented.
    // ⭐⭐⭐ AND THE MAGNITUDES ARE NOW SETTLED TOO (2026-09-05, momentum wave). The line that used
    // to stand here said "ApplyCarWorldImpulse @0x82624898 is an X360 EXPORT HOLE and its body is
    // derived from the PS3 twin, so nothing above is evidence about whether 17 kN.s is the right
    // number for one sensor". The hole is CLOSED -- all 219 instructions read out of the image (see
    // BrnDeformableObject.cpp's banner) -- and the chain it opens is:
    //     j = -(1 + e) (v_rel . n) / ( 1/m + n . ((I^-1 (r x n)) x r) )    @0x8259C978, EXPORTED
    //     e = 0 out of showtime                                            @0x825E0C78, EXPORTED
    //     the impulse handed to the sensor is  n * |j| * 0.5
    // i.e. a perfectly inelastic solve that removes the whole normal component, halved once, per
    // sensor, five sensors deep. 17 kN.s for one sensor is not a scale factor anybody can be wrong
    // about -- it is what "kill this contact's normal velocity on a 1400 kg car" costs.
    //
    // =============================================================================================
    // ⭐⭐⭐ THE CONTACT-SET VERDICT (2026-09-05, crash-routing wave). The wave before this one
    // ended by naming the contact set as "the only untested link left", and quoted the crash-entry
    // frame as "FOUR contacts delivering 128,921 N.s to a car carrying ~110,000 N.s -- 117 % of the
    // car's entire momentum in one frame". THAT COMPARISON IS BETWEEN TWO DIFFERENT QUANTITIES, and
    // the ledger closes to 2 % once the right one is used. Measured on run mwK_h230_s60 (a 3.6-deg
    // -off HEAD-ON wall hit at 67.73 m/s, absorption set 0 -- noDamageTimer already expired, i.e.
    // the owner's situation), crash-entry frame, from the [kerb-imp] and [crash-response] arrive
    // lines of a single boot:
    //     4 contacts, sensors 9 / 8 / 6 / 7, closing 67.68 / 58.29 / 48.77 / 29.24 m/s
    //     sum of SHAPED magnitudes handed to the four sensors            128,921 N.s   (the 117 %)
    //     vector sum of those, along their four normals                  123,315 N.s
    //     what actually ARRIVES at the rigid body, sum Jbody             ( -5,300, -797, -46,440 )
    //                                                             |J|     46,748 N.s   ( 43.4 % )
    //     the car's entry momentum        1589 kg * 67.73 m/s            107,623 N.s
    //     the frame's OBSERVED dp          1589 * (67.73 - 38.94)         45,747 N.s
    // -- i.e. the crumple chain absorbs 63 % of the shaped magnitude before it reaches the body
    // (ApplySensorImpulse's per-direction absorption rows; the [crash-response] `passed`/`mag` pair
    // prints the split per axis), and what is left agrees with the frame's real momentum change to
    // within 2 %. ⇒ THE CONTACT SET IS NOT OVER-POPULATED AND NOTHING OVERSHOOTS. The four sensors
    // ARE solved as if each alone had to kill its own contact's closing speed (e == 0, the
    // console's rule) -- that is what makes the shaped total exceed the car's momentum -- and the
    // absorption is precisely the mechanism that makes the sum come out right.
    // ⛔ SO DO NOT RE-OPEN "TOO MANY CONTACTS" OR "TOO MUCH IMPULSE" WITHOUT A NEW KIND OF EVIDENCE:
    // both were measured here against the frame's own momentum change and both close.
    //

    void DeformableObject::UpdateContacts(VecFloat lvfTimeStep, CgsNumeric::Random& lrRandom)
    {
        // DWARF BrnDeformableObject.cpp:1847 (locals :1849 lCarDir, :1855 liSensor, :1857 lContact, :1863 lfSeverity,
        // :1861 lStrStream, :1890 liNumIterations, :1892 lvfIteration, :1893 liIter, :1895 liContact, :1897 lContact,
        // :1898 lContactTime, :1899 liSensor).
        const Vector3 lCarDir = vpu::Normalize(mVehicleBody.GetVehiclePhysics()->GetLinearVelocity());

        CgsDev::PerfMonCpu::StartMonitor(siSortContactsPerfMon);
        _mContactOrder.Clear();

        // ---- (1) collect + sort ----------------------------------------------------------------
        for ( s32 liSensor = 0; liSensor < GetNumSensors() - 4; ++liSensor )
        {
            StoredImpulseContact lContact;
            if ( maDeformationSensors[liSensor].GetImpulse(lContact) )
            {
                // "Impact time is %f on sensor %d/%d" (DWARF lStrStream :1861), a streamed tripwire.
                CGS_ASSERT_STREAM_AT(lContact.mfImpactTimeInFrame >= 0.0f && lContact.mfImpactTimeInFrame <= 1.0f,
                                     "Impact time is " << lContact.mfImpactTimeInFrame << " on sensor " << liSensor
                                         << "/" << GetNumSensors() - 4 << "\n",
                                     CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1861);

                // ⭐ THE DISCRIMINATOR IS mpOtherSensor, NOT mpOtherVehicle (ARTIST asm, 2026-09-05):
                // StoredImpulseContact packs mpOtherVehicle at +0x30 and mpOtherSensor at +0x34, and
                // both of this function's car-vs-world tests read the +0x34 word (`lwz r10, 0xF4(r1)`
                // 0x82647BB0 in the sort loop, `lwz r11, 0xB4(r1)` 0x82647D74 in the apply loop).
                f32 lfSeverity;   // :1863
                if ( lContact.mpOtherSensor == 0 )
                {
                    lfSeverity = vpu::Dot(lCarDir, lContact.mNormal);    // world: most head-on first
                }
                else
                {
                    lfSeverity = lContact.mfImpactTimeInFrame;           // car-car: earliest first
                }
                _mContactOrder.AddContact(lfSeverity, static_cast<s16>(liSensor), lContact.mfImpactTimeInFrame);
            }
        }

        // 0x82647C74 bl std::_Sort<ContactTime*,int>
        _mContactOrder.Sort();
        CgsDev::PerfMonCpu::StopMonitor(siSortContactsPerfMon);

        // ---- (2) apply -------------------------------------------------------------------------
        CgsDev::PerfMonCpu::StartMonitor(siSolveContactsPerfMon);
        mVehicleBody.GetVehiclePhysics()->mi8NumWorldCollisions = 0;   // VehiclePhysics::ClearNumWorldCollisions

        // THE ITERATION IS A HARD ZERO (`vspltisw128 v126, 0` hoisted out of the loop at 0x82647C94,
        // `vmr128 v2, v126` feeds both Apply* arms at 0x82647D78): ARTIST's single sweep folds liIter == 0.
        const VecFloat lvfIteration = vpu::GetVecFloat_Zero();   // :1892

        for ( s32 liContact = 0; liContact < _mContactOrder.GetNumContacts(); ++liContact )   // :1895
        {
            StoredImpulseContact lContact;   // :1897
            const ContactTime& lContactTime = _mContactOrder.GetContact(static_cast<s16>(liContact));   // :1898
            const s32 liSensor = lContactTime.mi16SensorIndex;                                         // :1899
            CGS_ASSERT_AT(maDeformationSensors[liSensor].GetImpulse(lContact),
                          "maDeformationSensors[liSensor].GetImpulse(lContact)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1901);   // :1901

            bool lbApplied;
            if ( lContact.mpOtherSensor == 0 )   // +0x34; see the sort-loop note above
            {
                lbApplied = ApplyCarWorldImpulse(lContact, lvfTimeStep, lvfIteration, liSensor);
            }
            else
            {
                lbApplied = ApplyCarCarImpulse(lContact, lvfTimeStep, lvfIteration, liSensor, lrRandom);
            }

            if ( lbApplied )
            {
                mVehicleBody.GetVehiclePhysics()->CalculateNewVelocity(lvfTimeStep);
                if ( lContact.mpOtherSensor != 0 )
                {
                    lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics()->CalculateNewVelocity(lvfTimeStep);
                }
            }
        }
        CgsDev::PerfMonCpu::StopMonitor(siSolveContactsPerfMon);
    }

    // =============================================================================================
    // UpdateOutputContactSpies @0x826251E8. Only the bare deformation sensors
    // (excluding four wheel sensors) output spies. +0x6718 is mGlobalEntityId.
    void DeformableObject::UpdateOutputContactSpies(CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpOutput,
                                                    BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpContacts)
    {
        // DWARF BrnDeformableObject.cpp:1943: one local, liSensor. ARTIST tests the spec's own sensor count
        // (`lwz r11,0x18E0(this) ; lbz r11,0x652(r11) ; cmpw`) on every iteration, which is the bare sensors:
        // the four wheel sensors are not in the spec.
        for (s32 liSensor = 0; liSensor < mpDeformationSpec->GetNumDeformationSensors(); ++liSensor)
            maDeformationSensors[liSensor].OutputContactSpy(lpOutput, lpContacts, mGlobalEntityId);
    }

    // =============================================================================================
    // UpdateIKSuspensionOffsets @0x826083B0 (X360; PS3 0x6D7670, 113) -- keep the four WHEEL tag
    // points glued to their sensors + the live suspension height. Per wheel (0..3):
    //   * liTag = mu8WheelTagPointIndices[wheel]; 255 = no wheel tag point -> skip.
    //   * SNAP the tag point to its two-sensor skinned target (the UpdateIK relaxation at rate 1:
    //     target = (sphereA + offA)*wA + (sphereB + offB)*wB; mPos = target).
    //   * re-blend the tag scratch from the two sensors' accumulators (scalar spec weights).
    //   * if the spec is a SKINNED point: replace the offset's Y with the suspension-corrected Y
    //     ((pos.y - initial.y) + (wheel.mPosition.y - wheel.mStreamedPositionPlusTwistAmount.y) --
    //     the live suspension compression), and write {corrected xyz, w = tag scratch} into the
    //     tag's verlet scratch row (maVerletOffsets_Scratch[tag] -- indexed by the RAW tag index,
    //     `slwi r11, r8, 5` / `(r6 + 0x10E) << 4` on both consoles).
    // =============================================================================================
    void DeformableObject::UpdateIKSuspensionOffsets()
    {
        const BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();

        for ( s32 liWheel = 0; liWheel < 4; ++liWheel )
        {
            const u8 lu8Tag = mu8WheelTagPointIndices[liWheel];
            if ( lu8Tag == KU_INVALID_WHEEL_TAG_POINT_INDEX )
            {
                continue;
            }

            TagPoint& lrTag = maTagPoints[lu8Tag];
            const TagPointSpec* lpSpec = lrTag.GetSpec();

            const Vector3Plus& lrPosA =
                lrTag.GetDeformationSensorA()->GetLocalSpaceSphere()->mData;
            const Vector3Plus& lrPosB =
                lrTag.GetDeformationSensorB()->GetLocalSpaceSphere()->mData;
            const Vector3Plus& lrOffA = lpSpec->GetOffsetAndWeightA();
            const Vector3Plus& lrOffB = lpSpec->GetOffsetAndWeightB();

            const __vector4 vA = __vaddfp(lrPosA.mV, lrOffA.mV);
            const __vector4 vB = __vaddfp(lrPosB.mV, lrOffB.mV);
            const __vector4 vTarget = __vmaddfp(vA, __vspltw(lrOffA.mV, 3), __vmulfp(vB, __vspltw(lrOffB.mV, 3)));
            const __vector4 vOld = lrTag.GetPosition().mV;
            const Vector3 lTarget(__vmaddfp(__vsubfp(vTarget, vOld), __vcfsx(__vspltisw(1), 0), vOld));
            lrTag.SetPosition(lTarget);

            // Scratch re-blend (scalar weight pair spec+48/+52 over the sensors' +420 accumulators).
            lrTag.SetScratchAmount(
                lrTag.GetDeformationSensorB()->GetScratchAmount() * lpSpec->GetWeightB() +
                lrTag.GetDeformationSensorA()->GetScratchAmount() * lpSpec->GetWeightA());

            // Skinned wheel tag: fold the live suspension compression into the Y lane and hand the
            // corrected offset to the skinning scratch row.
            if ( lpSpec->IsSkinned() )   // spec +65 (+0x41)
            {
                const BrnPhysics::Vehicle::Wheel& lrWheel =
                    lpVehicle->GetWheel(static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel));

                const __vector4 vOffset = __vsubfp(lTarget.mV, lpSpec->GetInitialPosition().mV);
                const __vector4 vSuspension = __vsubfp(__vspltw(lrWheel.mPosition.mV, 1),
                                                       __vspltw(lrWheel.mStreamedPositionPlusTwistAmount.mV, 1));
                const __vector4 vCorrected = __vrlimi(vOffset, __vaddfp(vOffset, vSuspension), 4, 0);
                const Vector3 vScratch(lrTag.GetScratchAmount(), 0.0f, 0.0f);
                maVerletOffsets_Scratch[lu8Tag].mV = __vrlimi(vCorrected, __vspltw(vScratch.mV, 0), 1, 0);

                // ---- [restrow-wheel] NOT X360; opt-in BRN_RESTROW_PROBE=1. DELETE-WHEN attributed.
            }
        }
    }

    // =============================================================================================
    // UpdateSpinningDetachment @ 0x8263A748 -- decay the per-frame spin accumulator and, if it is
    // still spinning above the threshold, force a random attached jointed part to hinge off.
    //
    // Gate: the global kbAllowRandomPartDetachment master switch. If off, return. If the
    // attached vehicle is not crashing (body+0x710 == 0), zero the spin accumulator and return.
    //   1) Decay the spin accumulator (+3904) by pow(0.99, timeStep * 60) -- the vexptefp/vlogefp
    //      polynomial the asm builds, with the 60.0 reference rate loaded in the same block.
    //   2) Compare the decayed spin magnitude-squared against KF_ANGULAR_VELOCITY_FOR_DETACHMENT
    //      (vcmpgtfp). Below threshold: return.
    //   3) Over threshold: draw a random attached jointed part, assert it is ATTACHED_IK + joint-count
    //      > 0, draw a random joint, locate its tag point, and DetachPart it AS A HINGE (lbHinge ==
    //      true). (The "Hinging part due to spinning:" trace is a debug-only log; omitted.)
    // (lpInput==a2, lpOutput==a3, lpPartMgr==a4, lrRandom==a5; this==_R29.)
    // =============================================================================================
    void DeformableObject::UpdateSpinningDetachment(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                                    BrnPhysics::PhysicsModuleIO::OutputBuffer* lpOutput,
                                                    DetachedPartManager* lpPartMgr, VecFloat lvfTimeStep,
                                                    CgsNumeric::Random& lrRandom)
    {
        // Master gate. asm @0x8263A748: `if ( !kbAllowRandomPartDetachment ) goto LABEL_17;` -- when the
        // master switch is OFF the function jumps straight to LABEL_17 (restore + return) WITHOUT zeroing
        // the spin accumulator. Do NOT SetZero here.
        if ( !kbAllowRandomPartDetachment )
            return;

        // @0x8263A780/A784 loads the attached VehiclePhysics at this+0x194C, then
        // mbCrashing at vehicle+0x710. The old !IsFrozen proxy also ran this arm
        // during ordinary driving, which the original explicitly excludes.
        if ( !GetVehiclePhysics()->IsCrashing() )
        {
            mAngularVelocitySum.mV = __vspltisw(0);   // stvx128 0 -> +3904
            return;
        }

        // (1) integrate the TOTAL angular travel, then decay it. (Crash parity G20-D3, 2026-09-23 --
        // the tree summed the SIGNED omega per axis with no dt and tested a squared magnitude.)
        //   0x8263A7B0  lvx128 v12, vehicle+0x60                  -- omega
        //   0x8263A7D8/7EC/800  vandc |wx|,|wy|,|wz| (sign mask vslw(-1,-1))
        //   0x8263A7FC/808  vaddfp x2                             -- the L1 norm
        //   0x8263A80C  vmaddfp (D = A*C + B): sum = L1 * dt + sum
        //   then *= pow(0.99, 60*dt) and stvx128 -> +0xF40 (a splat; all four lanes equal)
        const f32 lfTimeStep = lvfTimeStep.mV.v[0];
        const Vector3 lBodyOmega = GetVehicleBody().GetAngularVelocity();   // lvx body+96
        const f32 lfL1 = std::fabs(lBodyOmega.mV.v[0]) + std::fabs(lBodyOmega.mV.v[1]) + std::fabs(lBodyOmega.mV.v[2]);
        f32 lfSum = mAngularVelocitySum.mV.v[0] + lfL1 * lfTimeStep;

        // pow(0.99, timeStep * 60) -- the asm's exp/log polynomial with the 60.0 reference rate the
        // same block loads (flt_82092BC4 @0x8263A7CC). At a 60 fps step this is exactly 0.99 per
        // frame; at any other step it is the frame-rate-independent equivalent, which matters on a
        // host that does not hold 60.
        const f32 lfDecayFactor =
            std::exp( std::log( KF_ANGULAR_VELOCITY_DECAY.GetFloat() ) * ( lfTimeStep * KF_ANGULAR_DECAY_REFERENCE_RATE ) );
        lfSum *= lfDecayFactor;
        {
            const VecFloat lAggregateValue(lfSum);
            mAngularVelocitySum = lAggregateValue;
        }   // 0x8263A99C stvx128 -> +0xF40

        // (2) over-threshold test: 0x8263A9A8 vcmpgtfp. sum > KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT (8.0),
        // all-lanes bit. Below threshold returns (the sum is kept).
        if ( !( lfSum > KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT.GetFloat() ) )
            return;

        // (3) force a random attached jointed part to hinge off. 0x8263A9BC..0x8263AA08: ONE LCG
        // step, (u8)((u32)(oldSeed >> 32) % 20) (mulhwu 0xCCCCCCCD, srwi 4, *20, subf, clrlwi 24;
        // PS3 0x757E80 `% 0x14`). (Crash parity G20-D2: the raw draw made the walk return -1 ~always.)
        const u32 luPartDraw = lrRandom.RandomUInt() % 20u;
        const s32 liPart = GetNonDetachedJointedPart(static_cast<s32>(static_cast<u8>(luPartDraw)));
        if ( liPart == -1 )
            return;   // no zero on this path (the asm returns before 0x8263AB90)

        // (debug log "Hinging part due to spinning: <part> my entity id: <mHandlingBodyID>" is a
        // gxMessageFilterFlags-gated trace; omitted -- no observable state change.)

        CGS_ASSERT_AT(maPartStates[liPart] == KU_PART_STATE_ATTACHED_IK,
                   "maPartStates[ liPartIndex ] == E_PART_STATE_ATTACHED_IK", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2046);

        IKBodyPart& lrPart = maIKParts[liPart];                  // v36 = 16*v27 + _R29
        const u32 luNumJoints = static_cast<u32>(lrPart.GetNumberOfJoints());   // *(*(v36+25388)+452)
        CGS_ASSERT_AT(luNumJoints > 0, "luMod > 0", CGS_ARTIST_CGSRANDOM_H_FILE, 303);                // CgsRandom modulo guard

        // Random joint index in [0, jointCount); locate the matching tag point.
        const u32 luJointDraw = lrRandom.RandomUInt();
        const s32 liTargetJoint = ( luNumJoints != 0 )
                                    ? static_cast<s32>( luJointDraw % luNumJoints )
                                    : 0;
        s32 liTagPoint = 0;                                       // v39
        const s32 liNumTagPoints = lrPart.GetNumberOfTagPoints();
        for ( ; liTagPoint < liNumTagPoints; ++liTagPoint )
        {
            if ( lrPart.GetTagPoint(liTagPoint)->GetJointIndex() == liTargetJoint )
                break;
        }

        // Hinge it (lbHinge == true) hanging from the located tag point.
        DetachPart(lpInput, lpOutput, lpPartMgr, liPart, liTagPoint, /*lbHinge*/ true);

        // 0x8263AB90 stvx128 v127(=0) -> +0xF40: the accumulator restarts after every hinge attempt,
        // including one DetachPart refuses at the 20-part cap.
        mAngularVelocitySum.mV = __vspltisw(0);
    }

    // =============================================================================================
    // GetNonDetachedJointedPart @ 0x825B9D58 -- find the (liIndex+1)-th still-attached IK part that
    // owns at least one deformation joint; return its IK-part index, or -1 if there are fewer.
    //
    // Walk the live IK parts (miNumIKBodyParts). A part qualifies when its state is ATTACHED_IK AND
    // its spec reports a non-zero joint count (spec +452 == GetNumberOfJoints). Skip `liIndex`
    // qualifiers; the one that drives the running skip to -1 (`liSkip-- == 0`) is the answer. The
    // index is advanced + bound-tested at the BOTTOM of the loop, exactly as the asm.
    // =============================================================================================
    s32 DeformableObject::GetNonDetachedJointedPart(s32 liIndex)
    {
        // DWARF locals liPartIndex (cpp:2098) and lpPart (cpp:2100, inner block).
        for ( s32 liPartIndex = 0; liPartIndex < miNumIKBodyParts; ++liPartIndex )
        {
            if ( maPartStates[liPartIndex] == KU_PART_STATE_ATTACHED_IK )
            {
                IKBodyPart* lpPart = &maIKParts[liPartIndex];
                if ( lpPart->GetNumberOfJoints() != 0 )
                {
                    if ( liIndex-- == 0 )   // ARTIST decrements before the branch (0x825B9D90)
                        return liPartIndex;
                }
            }
        }
        return -1;
    }

    // =============================================================================================
    // CheckForDetachment @ 0x8263ABC0 -- per-frame pass over the IK parts deciding which come off.
    //
    // Outer gate: only run when there is room (mi16NumPhysicalParts < 20), the object is not already
    // fully detached (the +26460 overall-state gate), and there are live IK parts (miNumIKBodyParts
    // > 0). Then walk every live IK part:
    //   * ATTACHED_IK (state 2) AND attached-parts-detachable (+26409): ask IKBodyPart::CheckForDetachment
    //     whether the accumulated impulse warrants detaching this panel; if so, DetachPart it as a free
    //     body (lbHinge == false).
    //   * HINGED (state 3): the part is already a hinged joint. If it is NOT structural, or the
    //     structural budget (+26400) still allows it (>1), ask the DetachedPartManager whether the
    //     joint has now broken (TestJointForBreaking). If it broke: assert there is a hinged part,
    //     zero the spin accumulator, mark the slot DETATCHED, drop the hinged count, and (for
    //     structural parts) drop the structural budget too.
    // (lpInput==a2, lpOutput==a3, lpPartMgr==a4; lfTimeStep is the X360-dropped trailing arg.)
    // =============================================================================================
    void DeformableObject::CheckForDetachment(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                              BrnPhysics::PhysicsModuleIO::OutputBuffer* lpOutput,
                                              DetachedPartManager* lpPartMgr, f32 lfTimeStep)
    {
        // Outer gate, re-read from the asm 2026-08-27 (0x8263ABE4..0x8263AC08), store for store:
        //   lhz  r11, 26286(r31) ; extsh ; cmpwi 20 ; bge  -> return   (mi16NumPhysicalParts < 20)
        //   lwz  r11, 26460(r31) ;         cmpwi  4 ; beq  -> return   (meAbsorptionSet != INVINCIBLE)
        //   lwz  r11, 26232(r31) ;         cmpwi  0 ; ble  -> return   (miNumIKBodyParts > 0)
        // The middle test is a 4-BYTE load of +26460 == meAbsorptionSet, NOT the "is every part
        // already shed" predicate this file used to synthesise. An INVINCIBLE car sheds nothing.

        if ( mi16NumPhysicalParts < KI_MAX_PHYSICAL_PARTS
             && meAbsorptionSet != E_ABSORPTIONSET_INVINCIBLE   // +26460 (asm-proven)
             && miNumIKBodyParts > 0 )
        {
            // DWARF liPartIndex (cpp:2185); ARTIST re-reads miNumIKBodyParts every pass (0x8263AD54).
            for ( s32 liPartIndex = 0; liPartIndex < miNumIKBodyParts; ++liPartIndex )
            {

                // asm 0x8263AC3C: `lbz r10, 26409(r31) ; cmplwi 0 ; beq -> next part`. +26409 is a
                // BYTE and it is mbIKUpdateRequired -- the flag UpdateIKAndLocators asserts is set
                // immediately before calling this function, i.e. the gate is OPEN on every
                // deforming frame. (It used to read mbForceWheelsToDetach, which no writer exists
                // for anywhere in the tree -- see the file-header table.)
                if ( maPartStates[liPartIndex] == KU_PART_STATE_ATTACHED_IK && mbIKUpdateRequired )   // +26409 (asm-proven)
                {
                    // IKBodyPart::CheckForDetachment(part, impulse, &detachJointOut). The asm passes
                    // a2 (the accumulated-impulse arg) + a 16-byte scratch out (v17).
                    // DWARF liTagPointToHangFrom (cpp:2200) is not initialised (ARTIST stores nothing to
                    // its stack slot before the call), lbDetachPart (cpp:2201), lbAddJoint (cpp:2222).
                    s32 liTagPointToHangFrom;
                    bool lbDetachPart = maIKParts[liPartIndex].CheckForDetachment(lfTimeStep, liTagPointToHangFrom);
                    if ( lbDetachPart )
                    {
                        // ⭐⭐⭐ CORRECTED 2026-09-05 (detach wave) -- THE HINGE ARGUMENT WAS DROPPED, AND
                        // WITH IT THE CONSOLE'S ENTIRE FIRST STAGE OF SHEDDING A PANEL.
                        // This site used to pass `(/*liJointIndex*/ 0, /*lbHinge*/ false)`, i.e. EVERY
                        // panel that passed the test was blown off as a free rigid body. ARTIST derives
                        // both arguments from the out-param CheckForDetachment just wrote --
                        // 0x8263AC64..0x8263AC8C, register for register:
                        //     0x8263AC64  lwz    r8, var_80(r1)      ; r8  = liDetachJointOut  (arg 6)
                        //     0x8263AC68  add    r7, r27, r29        ; r7  = li, the part index (arg 5)
                        //     0x8263AC70  addi   r11, r8, 1
                        //     0x8263AC78  cntlzw r11, r11            ; 32 iff (out + 1) == 0
                        //     0x8263AC80  extrwi r11, r11, 1,26      ; bit 26 == the 32 bit -> (out == -1)
                        //     0x8263AC88  xori   r9, r11, 1          ; r9  = (out != -1)      (arg 7)
                        //     0x8263AC8C  bl     DetachPart
                        // so  lbHinge == (liDetachJointOut != -1), and liJointIndex is the tag point the
                        // test picked -- the LEAST-deformed tag on the part that actually HAS a joint.
                        // ⛔ WHAT THE DROP COST, and it is the owner's own complaint. A part reaches
                        // liCandidate != -1 exactly when one of its tag points carries a joint index
                        // (TagPointSpec +64 != 255). On PUSMC01's shipped spec that is the front and rear
                        // bumpers, the bonnet, the boot, both grilles, both doors, both front wings, both
                        // exhausts and the underbody trim -- thirteen of the twenty-five IK parts. The
                        // console HINGES every one of them (state 3, ++mi16NumHingedParts) and only lets
                        // them leave later, and separately, when DetachedPartManager::TestJointForBreaking
                        // says the joint broke. The ONLY parts on this car that can reach a free-body
                        // detach through this arm are the two SILLS (part types 24/25, zero joints, the
                        // finite 0.00050625 detach threshold) -- everything else is a hinge first.
                        // With lbHinge hard-false, that whole stage did not exist: measured across the
                        // 750 [detach-gate] lines of run shape_B1, `nHinged` is 0 on EVERY line of EVERY
                        // car, so no part had ever hinged in this build. A wreck therefore threw off the
                        // bumper, grille, bonnet, door and wing that retail leaves swinging on the car.
                        bool lbAddJoint = ( liTagPointToHangFrom != -1 );          // 0x8263AC88 (r9)
                        DetachPart(lpInput, lpOutput, lpPartMgr, liPartIndex,
                                   /*liJointIndex*/ liTagPointToHangFrom,         // 0x8263AC64 (r8)
                                   /*lbHinge*/ lbAddJoint);
                    }
                }
                else if ( maPartStates[liPartIndex] == KU_PART_STATE_HINGED )
                {
                    // Structural-part predicate: type == 84 || type == 85 (the asm's v13/v14 latch).
                    bool lbIsExhaust =                                             // DWARF cpp:2234 (no type local)
                        ( maIKParts[liPartIndex].GetPartType() == KI_BODY_PART_STRUCTURAL_A
                          || maIKParts[liPartIndex].GetPartType() == KI_BODY_PART_STRUCTURAL_B );

                    // Run the joint-break test unless this is an exhaust and it is the last one.
                    // asm 0x8263ACC8: `lhz r11, 0x6720(r31) ; extsh ; cmpwi 1 ; ble -> next part`,
                    // reached only when the type-84/85 latch is set. +26400 is a 16-BIT load and it
                    // is miNumAttachedExhausts -- which is exactly what part types 84/85 are, as
                    // _Lifecycle's seeding loop (count attached type-84/85 parts) confirms.
                    if ( !lbIsExhaust || miNumAttachedExhausts > 1 )    // +26400 (asm-proven, lhz)
                    {
                        // asm 0x8263ACD8: `lhz r11, 4(r28)` (r28 == &maIKParts[liPartIndex].mpSpec, so +4 is
                        // the part's pool index) ; `extsh r4, r11` ; r3=partMgr, r5=lpInput,
                        // r6=lpOutput ; `bl 0x8260E3C0` == DetachedPartManager::TestJointForBreaking.
                        const s32 liJointHandle = maIKParts[liPartIndex].GetPartPoolIndex();   // v9[2]
                        if ( lpPartMgr->TestJointForBreaking(liJointHandle, lpInput, lpOutput) )
                        {
                            // The joint broke. There must be a hinged part to consume.
                            CGS_ASSERT_AT(mi16NumHingedParts > 0, "mi16NumHingedParts > 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2244);

                            // vspltisw v0,0 / stvx128 v0,r31,3904 -> zero the spin accumulator (+3904).
                            mAngularVelocitySum.mV = __vspltisw(0);

                            maPartStates[liPartIndex] = KU_PART_STATE_DETATCHED;   // *v8 = 4
                            --mi16NumHingedParts;                         // --*(_R31 + 26288) (lhz/sth)
                            if ( lbIsExhaust )                            // if ( v16 )
                                --miNumAttachedExhausts;                  // --*(_R31 + 26400) (lhz/sth)
                        }
                    }

                }
            }
        }

        // ⭐ 2026-08-27: the "impulse vs time-step" ambiguity in the note below is now MOOT and the
        // FLAG is retired. The asm at 0x826422DC..0x826422E8 is `lfs f31, 240(r1)` (the x lane of the
        // spilled lvfTimeStep) then `fmr f1, f31` -- the float arg IS lvfTimeStep.mV.v[0]. And
        // IKBodyPart::CheckForDetachment IGNORES it (`(void)lfImpulse;` -- the impulse it actually
        // bands against is folded from the tag points' own sensors). So passing the time-step here is
        // both faithful and observationally inert; it was NOT a fifth kill switch.
        (void)lfTimeStep;


    }

    // =============================================================================================
    // CheckForForcedDetachment @ 0x8263AD78 -- randomly force one still-attached jointed part to
    // detach this frame, used to keep wrecks visually busy.
    //
    // Gate: room for another physical part (mi16NumPhysicalParts < 20) AND the forced-detach budget
    // still has slack (budget - mi16NumHingedParts > 0). Then:
    //   1) Draw a random part ordinal from the supplied Random (the asm advances muSeed inline with
    //      the PCG LCG; modelled via RandomUInt) and resolve it via GetNonDetachedJointedPart.
    //      -1 => nothing to force, return.
    //   2) Assert the chosen part is ATTACHED_IK; assert its joint count > 0 (the "luMod > 0" random
    //      modulo guard).
    //   3) Draw a random joint index in [0, jointCount); find the tag point whose joint index matches,
    //      then DetachPart it AS A HINGE (lbHinge == true) hanging from that tag point.
    // (lpInput==a2, lpOutput==a3, lpPartMgr==a4, lpRandom==a5; lfTimeStep is dropped.)
    // =============================================================================================
    void DeformableObject::CheckForForcedDetachment(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                                    BrnPhysics::PhysicsModuleIO::OutputBuffer* lpOutput,
                                                    DetachedPartManager* lpPartMgr,
                                                    CgsNumeric::Random* lpRandom, f32 lfTimeStep)
    {
        // asm: *(result+26286)<20 && *(result+26417)-*(result+26288)>0.
        // ⛔⛔ POLARITY FIX 2026-08-27: +26417 is mi8NumPartsToForceHinging, NOT the 20-slot cap.
        // The old spelling `20 - mi16NumHingedParts > 0` is TRUE for any car with fewer than 20
        // hinged parts -- i.e. essentially always. This function force-hinges a RANDOM still-attached
        // panel every time it passes, so with the constant substituted AND the MakeDetachedPart
        // forward wired (this wave) the car would have shed a panel per frame until it ran out.
        // The real budget is a per-object latch seeded to 0 by DeformableObject::Reset and armed by
        // UpdateAbsorptionSet's SHUTDOWN arm (10, @0x825DFA7C/84 -- a crashing taken-down rival) and
        // by a damaged CAR_SELECT ResetDeformation ((int)(damage*5)+1).
        if ( mi16NumPhysicalParts < KI_MAX_PHYSICAL_PARTS
             && ( mi8NumPartsToForceHinging - mi16NumHingedParts ) > 0 )   // +26417 - +26288
        {
            // (1) random part ordinal -> resolve to a real attached jointed part.
            // 0x8263ADC4..0x8263AE00: RandomUInt(0, 10) inlined (one LCG step, (u32)(oldSeed >> 32) % 11;
            // PS3 0x757C08 `% 0xB`). GetNonDetachedJointedPart walks that many qualifying parts.
            // (Crash parity G20-D1, 2026-09-23: the tree once passed the raw 32-bit draw as the skip
            // count, so the walk ran off the end and returned -1 ~always.)
            // DWARF locals: liPartIndex (cpp:2285), liJointIndex (cpp:2292), liTagPointIndex (cpp:2295).
            s32 liPartIndex = GetNonDetachedJointedPart(lpRandom->RandomUInt(0, 10));
            if ( liPartIndex != -1 )
            {
                // (2) the chosen part must be ATTACHED_IK.
                CGS_ASSERT_AT(maPartStates[liPartIndex] == KU_PART_STATE_ATTACHED_IK,
                              "maPartStates[ liPartIndex ] == E_PART_STATE_ATTACHED_IK", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2291);

                // (3) random joint index in [0, jointCount): RandomUInt(0, n - 1) inlined, its
                // "luMod > 0" assert on CgsRandom.h:303 (0x8263AE64).
                s32 liJointIndex = lpRandom->RandomUInt(0, maIKParts[liPartIndex].GetNumberOfJoints() - 1);

                // Find the tag point whose joint index matches the drawn joint (the bound is re-read
                // every pass, 0x8263AEF0..0x8263AEF8).
                s32 liTagPointIndex;
                for ( liTagPointIndex = 0; liTagPointIndex < maIKParts[liPartIndex].GetNumberOfTagPoints(); ++liTagPointIndex )
                {
                    if ( maIKParts[liPartIndex].GetTagPoint(liTagPointIndex)->GetJointIndex() == liJointIndex )
                        break;
                }

                // DetachPart as a hinge (lbHinge == true) hanging from the located tag point.
                DetachPart(lpInput, lpOutput, lpPartMgr, liPartIndex, liTagPointIndex, /*lbHinge*/ true);
            }
        }

        (void)lfTimeStep;   // X360-dropped trailing arg.
    }

    // =============================================================================================
    // DetachPart @ 0x826307D0 -- promote IK part `liPartIndex` to a physical body part and notify.
    //
    // (this==a1, lpInput==a2, lpOutput==a3, lpPartMgr==a4, liPartIndex==a5, liJointIndex==a6,
    //  lbHinge==a7.) Flow:
    //   * Cap gate: mi16NumPhysicalParts >= 20 -> log "Warning: detached parts full:" and return.
    //   * Zero the spin accumulator (+3904).
    //   * Read the part's spec; if it carries a valid joint link (spec+456 != -1) it follows the
    //     "may be declined" structural ladder: a structural part (type 84/85) whose budget is spent
    //     (+26400<=1) and which is NOT being force-hinged (lbHinge == false) is NOT detached. (asm:
    //     `if ( spec+456 != -1 ) { if (budget>1) detach; ...; if (!structural || a7) detach; }`.)
    //   * Detach proper (LABEL_11): build the detached body's world transform + linear/angular
    //     velocity from the part's local frames and the vehicle body's motion (the dense vmaddfp
    //     block, modelled below), then DetachedPartManager::MakePart to allocate the PhysicalBodyPart.
    //     On success: assert GetIKPartIndex()==liPartIndex + slot still ATTACHED_IK, cache the new
    //     part handle into maIKParts[liPartIndex] + the pool-index array, mark the slot DETATCHED,
    //     then EITHER hinge it (lbHinge) OR add it to the sim as a free body, emit the
    //     DetachedPartNotificationEvent, and for wheel-panels invalidate the matching wheel tag-point
    //     lane(s).
    // The dense VMX transform/velocity assembly is modelled as a documented block; every named store,
    // assert, branch and call is exact.
    // =============================================================================================
    void DeformableObject::DetachPart(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                      BrnPhysics::PhysicsModuleIO::OutputBuffer* lpOutput,
                                      DetachedPartManager* lpPartMgr,
                                      s32 liPartIndex, s32 liJointIndex, bool lbHinge)
    {
        const s16 li16NumPhysical = mi16NumPhysicalParts;   // v15 = *(a1 + 26286)

        // Cap gate: full -> warn + return (the asm's `else if (gxMessageFilterFlags&1) <log>`).
        if ( li16NumPhysical >= KI_MAX_PHYSICAL_PARTS )
        {
            // "Warning: detached parts full: <count>\n" -- gxMessageFilterFlags-gated debug trace;
            // omitted (no observable state change). The full count is li16NumPhysical (v18).
            (void)li16NumPhysical;
            return;
        }

        IKBodyPart& lrPart = maIKParts[liPartIndex];                 // v16 = 16*a5 + a1 (+25380)

        // vspltisw v0,0 / stvx128 v0,r31,3904 -> zero the spin accumulator.
        mAngularVelocitySum.mV = __vspltisw(0);

        const IKBodyPartSpec* lpSpec = lrPart.GetSpec();            // _R29 = *(v16 + 25388)

        // Joint-link gate: the ENTIRE detach-proper block is nested inside `if ( *(_R29 + 456) != -1 )`
        // with NO else -- when spec+456 == -1 the function FALLS THROUGH and returns WITHOUT detaching.
        // The gate must therefore be REQUIRED to proceed (lbProceed defaults FALSE; only the
        // spec+456 != -1 branch can set it true). FLAG: spec+456 is an unrecovered IKBodyPartSpec field
        // with no named accessor (the next 4-byte slot after miNumJoints by the recovered layout
        // arithmetic == miPartGraphics); reached through the best-fit NAMED frozen member GetMeshId()
        // (== spec+456 by layout order), FLAGGED, so the control flow (required gate, no inverted-
        // polarity substitution of GetNumberOfJoints/spec+452) is faithful and re-homable.
        bool lbProceed = false;
        if ( lpSpec != 0 && lrPart.GetMeshId() != -1 )         // *(_R29 + 456) != -1 (FLAG: +456 proxy)
        {
            // Exhaust-count shortcut: more than one attached exhaust always proceeds
            // (asm: `if (*(_R31+26400) > 1) goto LABEL_11`). +26400 == miNumAttachedExhausts.
            if ( miNumAttachedExhausts > 1 )                          // *(_R31 + 26400) > 1
            {
                lbProceed = true;
            }
            else
            {
                // Structural-part predicate (type 84/85); a structural part NOT being force-hinged
                // (lbHinge == false) is declined here (asm: `if ( !v29 || a7 )`).
                const s32 liType = static_cast<s32>(lrPart.GetPartType());   // *(_R29 + 476)
                const bool lbStructural =
                    ( liType == KI_BODY_PART_STRUCTURAL_A || liType == KI_BODY_PART_STRUCTURAL_B );
                lbProceed = ( !lbStructural || lbHinge );            // `if ( !v29 || a7 )`
            }
        }

        if ( !lbProceed )
            return;

        // -------- LABEL_11: detach proper -----------------------------------------------------
        // ⭐⭐⭐ 2026-09-05 (hinge-geometry wave): THE VMX BLOCK AT 0x826308D0..0x826309B0 IS DECODED.
        // It stood FLAGGED as "NOT decoded" while nothing hinged; the previous wave woke the hinge
        // path, which made every value it produces load-bearing. Register for register:
        //
        //   0x826308D0  lwz  r10, 0x18E0(this)     ; mpDeformationSpec
        //   0x826308DC  lwz  r30, 0x194C(this)     ; the attached vehicle body
        //   0x826308E4  lvx128 v12, r0, r29        ; spec->mGraphicsTransform.xAxis   (spec+0x00)
        //   0x826308F8  lvx128 v0,  r29, 0x30      ; spec->mGraphicsTransform.wAxis   (spec+0x30)
        //   0x82630900  lvx128 v13, r10, 0x670     ; mpDeformationSpec->mMeshOffset   (spec+1648)
        //   0x82630908  vsubfp128 v126, v0, v13    ; v126 = partGraphicsPos - meshOffset
        //   0x8263090C  lvx128 v127, r30, 0x60     ; the body's ANGULAR velocity
        //   0x82630910  lvx128 v10,  r30, 0x50     ; the body's LINEAR velocity
        //   0x8263091C  vpermwi128 v7, v127, 0x63  ; perm_yzx(omega)
        //   0x8263095C  vpermwi128 v8, v126, 0x63  ; perm_yzx(r)
        //   0x82630970  vmulfp128  v8, v127, v8    ; omega * perm_yzx(r)
        //   0x82630990  vnmsubfp   v9, v7, v8, v9  ; v8 - v7*v9 == omega*perm(r) - perm(omega)*r
        //   0x826309A8  vpermwi128 v9, v9, 0x63    ; -> cross(omega, r)
        //   0x826309AC  vaddfp128  v125, v10, v9   ; v1 = linearVel + omega x r
        //   ...stack matrix var_140 = {spec row0, row1, row2, v126}   -> arg lLocalRenderTransform
        //      stack matrix var_100 = body rows +0x10/+0x20/+0x30/+0x40 -> arg lVehicleTransform
        //      v2 = the body's angular velocity
        // `vpermwi128 x, 0x63` selects lanes (1,2,0,3) == yzx, and the two-permute form
        // `perm_yzx(a*perm_yzx(b) - perm_yzx(a)*b)` is the textbook SIMD cross product -- the same
        // one PhysicalBodyPart::TestJointForBreaking's banner already calibrated. `vnmsubfp` prints
        // raw field order D,A,B,C and computes B - A*C.
        //
        // ⇒ THE ONE VALUE EVERYTHING HANGS OFF is `partGraphicsPos - meshOffset`: the panel's rest
        // position expressed in the vehicle's PHYSICS (centre-of-mass) frame. mMeshOffset is the
        // member StreamedDeformationSpec::TransformToNewCOMSpace pulls the opposite way whenever the
        // COM moves, so subtracting it is exactly the graphics->physics frame change. It is (a) the
        // translation row of the render transform, (b) SetJoinedToVehicle's lLocalComPosition,
        // (c) the arm of the omega x r term, and (d) the local point the notification event
        // transforms into world space. All four were {0,0,0} before this wave.
        const Vector3 lPartGraphicsPosition = lpSpec->GetPartGraphicsTransform().wAxis;
        const Vector3 lMeshOffset           = GetDeformationSpec()->mMeshOffset;
        const Vector3 lLocalComPosition(__vsubfp(lPartGraphicsPosition.mV, lMeshOffset.mV));

        // The part's local RENDER frame: the spec's graphics transform with its translation row
        // replaced by the COM-frame position above (the asm stores spec rows 0/1/2 then v126).
        Matrix44Affine lLocalRenderTransform = lpSpec->GetPartGraphicsTransform();
        lLocalRenderTransform.wAxis = lLocalComPosition;

        // omega x r + v -- the world velocity of the part's own origin under the car's rigid motion.
        const Vector3 lBodyAngularVelocity = GetVehicleBody().GetAngularVelocity();
        const Vector3 lBodyLinearVelocity  = GetVehicleBody().GetLinearVelocity();
        const Vector3 lInitialLinearVelocity(
            lBodyLinearVelocity.mV.v[0] + lBodyAngularVelocity.mV.v[1] * lLocalComPosition.mV.v[2]
                                  - lBodyAngularVelocity.mV.v[2] * lLocalComPosition.mV.v[1],
            lBodyLinearVelocity.mV.v[1] + lBodyAngularVelocity.mV.v[2] * lLocalComPosition.mV.v[0]
                                  - lBodyAngularVelocity.mV.v[0] * lLocalComPosition.mV.v[2],
            lBodyLinearVelocity.mV.v[2] + lBodyAngularVelocity.mV.v[0] * lLocalComPosition.mV.v[1]
                                  - lBodyAngularVelocity.mV.v[1] * lLocalComPosition.mV.v[0]
        );

        // =====================================================================================
        // DetachedPartManager::MakePartPhysical @0x82626E30 -- CALLED BY NAME 2026-08-27.
        //
        // ⭐⭐ THE ARGUMENT MAPPING IS NOW ASM-PROVEN, and it retires the "doubly provisional"
        // mu32GameModeState invention that used to stand here. The GPR arg setup immediately before
        // the call at 0x826309B4 reads, register for register:
        //     r3  = a4                     -> lpPartMgr                (the `this`)
        //     r4  = r23 = a2               -> lpSimInput
        //     r5  = lhz  26290(r31)        -> mu16DeformableObjectIndex
        //     r6  = r31                    -> this (the DeformableObject)
        //     r7  = ld   26384(r31)        -> mHandlingBodyID   ⭐ AN 8-BYTE `ld`, not a synthesised
        //                                     high-dword wrap of a 4-byte word
        //     r8  = lwz  26392(r31)        -> mGlobalEntityId   ⭐ the 4-byte load, and at the
        //                                     CORRECTED layout +26392 IS mGlobalEntityId
        //     r9  = r24 = a5               -> liPartIndex
        //     r10 = r28                    -> &maIKParts[liPartIndex]
        // That is exactly the frozen header's (lpSimInput, lu16DeformableObjectIndex,
        // lpDeformableObject, lHandlingBodyId, lGlobalCarId, liPartIndex, lpPart) -- and exactly
        // what the PS3 mangle at 0x756A60 spells. The prior banner read those two seats against the
        // NARROW (4-byte mHandlingBodyID) layout, which is how a "game-mode state word" got invented
        // for a parameter the console fills with the handling body id.
        //
        // ✅ THE FOUR BY-VALUE VMX ARGUMENTS ARE NO LONGER FLAGGED -- see the decode above this
        // block. They are the part's local render transform (spec rows + the COM-frame translation),
        // the VEHICLE'S WORLD TRANSFORM, `bodyLinearVel + bodyAngularVel x r`, and the body's
        // angular velocity.
        // ⛔ THE PREVIOUS BANNER HERE SAID arg 9 "IS A LOCAL BASIS, NOT A WORLD ONE", on the strength
        // of a real measurement (shed panels ~3000 units from the car). The measurement was real and
        // the inference was wrong. The console loads that matrix from the attached vehicle body's own
        // rows +0x10/+0x20/+0x30/+0x40 -- it IS the world transform. What was actually wrong was
        // PhysicalBodyPart::Prepare, which adopted this argument as mBBoxOrientation; on the console
        // mBBoxOrientation comes from the IK spec's OWN BodyPartBBoxSpec::mOrientation and takes no
        // argument at all. That type became reachable by name on 2026-09-05 (BrnBodyPartBBoxSpec.h),
        // so Prepare is reconstructed and identity is retired here. The 3000-unit displacement was
        // the car's world position leaking into a local offset through Prepare, exactly as measured;
        // the fix is in Prepare, not in what this call site passes.
        const Matrix44Affine lVehicleWorldTransform = GetVehicleBody().GetTransform();

        PhysicalBodyPart* lpPhysicalBodyPart = lpPartMgr->MakePartPhysical(
            lpInput,
            mu16DeformableObjectIndex,          // r5  = lhz 26290
            this,                               // r6
            mHandlingBodyID,                    // r7  = ld  26384  (8 bytes)
            mGlobalEntityId,                    // r8  = lwz 26392
            liPartIndex,                        // r9
            &lrPart,                            // r10
            lLocalRenderTransform,             // the part's LOCAL render frame, translation moved
                                               // into the COM frame. VERIFIED against the renderer
                                               // 2026-08-27: the spec transform's .Pos() is
                                               // identical to lpCarGraphicsSpec->GetPartLocators()
                                               // [mesh]'s translation for the same part (e.g. mesh
                                               // 10 -> (-0.000000, 0.664476, 2.148275) on both
                                               // sides); the mesh offset is subtracted from it here
                                               // exactly as the asm's vsubfp does.
            lVehicleWorldTransform,            // r30 rows +0x10/+0x20/+0x30/+0x40
            lInitialLinearVelocity,            // bodyLinearVel + bodyAngularVel x r
            lBodyAngularVelocity);             // the body's spin, straight through (v2)

        // [detach-probe] BOTH outcomes -- a null return (pool full) is a different failure from
        // "the call site was never reached", and printing only the successes would hide it.

        if ( lpPhysicalBodyPart != 0 )
        {
            // The new part must point back at THIS IK part, and the slot must still be ATTACHED_IK.
            CGS_ASSERT_AT(lpPhysicalBodyPart->GetIKPartIndex() == liPartIndex,
                       "lpPhysicalBodyPart->GetIKPartIndex() == liPartIndex", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2460);
            CGS_ASSERT_AT(maPartStates[liPartIndex] == KU_PART_STATE_ATTACHED_IK,
                       "maPartStates[liPartIndex] == E_PART_STATE_ATTACHED_IK", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2461);

            // Cache the new part's pool handle into the IK part (+12) and the pool-index array, then
            // mark the slot DETATCHED. (*(v16+25392)=*(v48+464); *(v49+26180)=4; the appended
            // mau8PhysicalBodyPartPoolIndex[mi16NumPhysicalParts++].)
            const u8 lu8PoolIndex = lpPhysicalBodyPart->GetPoolIndex();   // *(v48 + 464) low byte
            lrPart.SetPartPoolIndex(static_cast<s16>(lu8PoolIndex));      // *(v16 + 25392)
            maPartStates[liPartIndex] = KU_PART_STATE_DETATCHED;          // *(v49 + 26180) = 4
            mau8PhysicalBodyPartPoolIndex[mi16NumPhysicalParts++] = lu8PoolIndex;

            if ( lbHinge )
            {
                // Hinge path. The tag point to hang from (a6 == liJointIndex) must be in range.
                CGS_ASSERT_AT(liJointIndex < lrPart.GetNumberOfTagPoints() && liJointIndex >= 0,
                           "liTagPointToHangFrom < lpPart->GetNumberOfTagPoints() && liTagPointToHangFrom >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2475);

                // The active joint index is the tag point's joint index.
                const s32 liActiveJoint = lrPart.GetTagPoint(liJointIndex)->GetJointIndex();   // v50/v51
                CGS_ASSERT_AT(liActiveJoint < lrPart.GetNumberOfJoints() && liActiveJoint >= 0,
                           "liJointIndex < lpPart->GetNumberOfJoints() && liJointIndex >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2483);

                lrPart.SetActiveJointIndex(liActiveJoint);                // IKBodyPart::SetActiveJointIndex

                // ⭐⭐⭐ 2026-09-05: THE HINGE'S GEOMETRY IS THE CONSOLE'S NOW. Both arguments were
                // Vector3{0,0,0} placeholders, which pinned every hinge at the vehicle origin. The
                // asm calls IKBodyPart::GetAct TWICE (0x82630AF8 and 0x82630B18) around a splat of
                // one scalar, then loads the joint position straight off the spec:
                //     0x82630AF8  bl GetAct ; 0x82630B08 lfs f0, 0x30(r11)   ; mfMaxJointAngle
                //     0x82630B0C  stfs var_150 ; lvlx v0 ; vspltw128 v127, v0, 0  ; splat it
                //     0x82630B18  bl GetAct ; 0x82630B30 lvx128 v1, r0, r11  ; mJointPosition (+0x00)
                //     0x82630B20  vmr128 v3, v127   ; v3 = splat(maxAngle)
                //     0x82630B24  vmr128 v2, v126   ; v2 = the local COM position from the block above
                //     0x82630B28  mr r4, r21        ; the tag-point index
                // DeformationJointSpec's DWARF layout puts mJointPosition at +0x00 and
                // mfMaxJointAngle at +0x30, so both are read through their named accessors here.
                // (SetJoinedToVehicle ignores v2; it is passed because the console passes it.)
                const DeformationJointSpec* lpActiveJoint = lrPart.GetActiveJointSpec();   // GetAct
                const VecFloat lvfMaxJointAngle(lpActiveJoint->GetMaxAngle());
                lpPhysicalBodyPart->SetJoinedToVehicle(lpActiveJoint->GetCarSpacePosition(),
                                                       lLocalComPosition,
                                                       lvfMaxJointAngle,
                                                       /*liActiveJointsTagPointIndex*/ liJointIndex);

                // [hinge-geom] NOT X360. The four numbers this wave recovered, at the one site that
                // consumes them, so "the hinge geometry is real now" is a reading and not a claim.
                // Before this wave every one of them was 0. DELETE-WHEN the hinge pose is banked.

                maPartStates[liPartIndex] = KU_PART_STATE_HINGED;         // *(v49 + 26180) = 3
                ++mi16NumHingedParts;                                     // ++*(_R31 + 26288)
            }
            else
            {
                // Free-body path (asm 0x82630B50..0x82630B64): `vmr128 v2, v127` (the body's angular
                // velocity -- v127 is only overwritten on the HINGE arm, which this branch skips),
                // `addi r5, r1, var_100` (the same vehicle world transform the MakePartPhysical call
                // above was handed), `vmr128 v1, v125` (the omega x r linear seed).
                // ✅ The omega x r arm is no longer missing -- it is decoded at the head of this
                // block. AddToSim itself no longer poses the body either: Prepare does that now, and
                // the console's AddToSim only READS the pose (see its banner).
                lpPhysicalBodyPart->AddToSim(lpInput, lVehicleWorldTransform,
                                             lInitialLinearVelocity,
                                             lBodyAngularVelocity);

                // An exhaust (type 84/85) coming off as a free body decrements the attached-exhaust
                // count. (asm: `v58 = type; if (84/85) --*(_R31 + 26400)`.)
                const s32 liType = static_cast<s32>(lrPart.GetPartType());   // *(*(v16+25388) + 476)
                if ( liType == KI_BODY_PART_STRUCTURAL_A || liType == KI_BODY_PART_STRUCTURAL_B )
                    --miNumAttachedExhausts;                                 // --*(_R31 + 26400)
            }

            // Assemble + emit the DetachedPartNotificationEvent. LANDED 2026-08-27 (detach-2 wave);
            // the `EmitDetachedPartNotification(buffer, const void* blob)` hook is deleted -- its
            // second parameter was an untyped blob standing in for a named 32-byte record.
            // The asm at 0x82630BA0..0x82630C30:
            //     ld 0x6710(this) ; srdi 32 -> event+0x10   mVehicleId == mHandlingBodyID's entity id
            //     lwz 0x632C(ikPart) ; lwz 0x1DC -> +0x14   meType == the IK spec's part type
            //     three vmaddfp of v126's splatted lanes through the four rows at var_100/F0/E0/D0
            //       -> event+0x00   mPointOnA == transform(lVehicleTransform, v126)
            // var_100 is the SAME stack matrix handed to AddToSim as its lVehicleTransform argument
            // (`addi r5, r1, var_100` @0x82630B54), so the transform is the vehicle's world pose and
            // v126 is a part-LOCAL point.
            // ✅ 2026-09-05: THE PLACEHOLDER IT INHERITED IS RETIRED. v126 is the same register the
            // hinge arm hands SetJoinedToVehicle as its lLocalComPosition, and it is now the decoded
            // `partGraphicsPos - meshOffset` from the head of this block, so mPointOnA lands on the
            // panel instead of on the car's origin.
            // ⚠️ NOTHING READS THIS QUEUE YET (Construct/Clear/Append only). Its PS3 consumers
            // are BrnSound; this is the hook crash audio will hang off, not audio itself.
            {
                Deformation::DetachedPartNotificationEvent lNotification;

                const Matrix44Affine& lVehicleTransform = lVehicleWorldTransform;
                __vector4 lvPoint = __vmaddfp(lVehicleTransform.xAxis.mV, __vspltw(lLocalComPosition.mV, 0), lVehicleTransform.wAxis.mV);
                lvPoint = __vmaddfp(lVehicleTransform.yAxis.mV, __vspltw(lLocalComPosition.mV, 1), lvPoint);
                lvPoint = __vmaddfp(lVehicleTransform.zAxis.mV, __vspltw(lLocalComPosition.mV, 2), lvPoint);
                lNotification.mPointOnA.mV = lvPoint; // ARTIST 0x82630C00 stores the full register.

                // The asm's `ld 0x6710(this) ; srdi r8, r8, 32` -- the handling body id's HIGH dword.
                // Two DIFFERENT EntityId types meet here and neither is wrong: RigidBodyId::
                // GetEntityId() hands back a CgsSceneManager::EntityId (the packed scene handle with
                // its owner/index/part accessors), while this event field is the plain 32-bit
                // ::EntityId of BrnCommonTypes.h. They are the same four bytes -- the whole point of
                // the "EntityId GENUINELY IS 32 BITS" note in BrnCommonTypes.h -- so the word is
                // carried across explicitly rather than by a conversion that does not exist.
                lNotification.mVehicleId =
                    static_cast<u32>(mHandlingBodyID.GetEntityId());
                lNotification.meType     = static_cast<EBodyParts>(lrPart.GetPartType());

                lpOutput->GetDeformationOutputInterface()
                        ->mDetachedPartNotificationQueue.AddEventSafe(lNotification);

                // [detach-notify] NOT X360. The queue LENGTH after the add -- the only thing that can
                // tell "the event was appended" from "the emit ran and the queue is still empty",
                // which is exactly the distinction the deleted hook could never make. Latched on
                // BRN_DEFORM_TRACE. DELETE-WHEN a consumer exists and can be measured instead.
            }

            // [detach-probe] the win-condition counter, at the site, after the increment.

            // Wheel-panel tail switch: invalidate the wheel tag-point lane(s) the detached panel
            // carried, so the wheel renderer stops following the now-detached tag point.
            switch ( static_cast<s32>(lrPart.GetPartType()) )           // *(*(v16+25388) + 476)
            {
                case KI_BODY_PART_WHEEL_0:
                    mu8WheelTagPointIndices[0] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    break;
                case KI_BODY_PART_WHEEL_1:
                    mu8WheelTagPointIndices[1] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    break;
                case KI_BODY_PART_WHEEL_2:
                    mu8WheelTagPointIndices[2] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    break;
                case KI_BODY_PART_WHEEL_3:
                    mu8WheelTagPointIndices[3] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    break;
                case KI_BODY_PART_WHEEL_23:   // 0x82: invalidate lanes 2 + 3 (asm falls into the lane-3 store)
                    mu8WheelTagPointIndices[2] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    mu8WheelTagPointIndices[3] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    break;
                case KI_BODY_PART_WHEEL_01:   // 0x83: invalidate lanes 0 + 1
                    mu8WheelTagPointIndices[0] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    mu8WheelTagPointIndices[1] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                    break;
                default:
                    break;
            }
        }
    }

    // =================================================================================================
    // RemovePhysicalPartsAndJoints @ 0x82625250 (155 instr) -- ⭐ BODIED 2026-08-14
    // (deformation-mount wave). Two passes + the count zeroing, asm-complete:
    //
    //  (1) for each live physical part (mau8PhysicalBodyPartPoolIndex[0..mi16NumPhysicalParts)):
    //      part = Pool::GetPart (via the manager -- pool at manager+0; host path is the inline
    //      GetPartFromIndex); partIdx = (packed handle >> 32) & 0x3FF; assert
    //      maPartStates[partIdx] is HINGED(3) or DETATCHED(4) (":2594", fire-and-continue);
    //      maPartStates[partIdx] = ATTACHED_IK(2); Pool::RemovePart(input, scene, poolSlot);
    //      and if the "deformation parts enabled" debug flag (byte_82F2A345) is CLEAR,
    //      maPartStates[partIdx] = NON_DETACHABLE(1) instead (the flag is carried as the
    //      file-static gbDeformationPartsEnabled above, default true == the console's set state,
    //      so the re-write arm is compiled but never taken -- exactly the console default).
    //  (2) consistency sweep over maPartStates[0..miNumIKBodyParts): any state still HINGED or
    //      DETATCHED fires the composed "Part: %d State: %d" assert (":2609", tripwire only).
    //  tail: mi16NumPhysicalParts = 0; mi16NumHingedParts = 0.
    // =================================================================================================
    void DeformableObject::RemovePhysicalPartsAndJoints(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpScene,
        DetachedPartManager* lpPartMgr)
    {
        // ---- pass 1: release every live physical part back to the pool --------------------------
        for (s16 li16Part = 0; li16Part < mi16NumPhysicalParts; ++li16Part)
        {
            const u8 lu8PoolSlot = mau8PhysicalBodyPartPoolIndex[li16Part];
            PhysicalBodyPart* lpPart = lpPartMgr->GetPartFromIndex(lu8PoolSlot);

            const CgsSceneManager::VolumeInstanceId lContactVolume = lpPart->GetContactVolumeInstanceId();
            const CgsSceneManager::EntityId lEntityId(static_cast<u32>(
                lContactVolume.muId >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX));
            const u16 luPartIndex = lEntityId.GetPartIndex();

            // ":2594" tripwire -- the state must be HINGED or DETATCHED to be physical at all.
            CGS_ASSERT_AT(maPartStates[luPartIndex] == static_cast<u8>(E_PART_STATE_HINGED) ||
                       maPartStates[luPartIndex] == static_cast<u8>(E_PART_STATE_DETATCHED),
                       "maPartStates[ liPartIndex ] == E_PART_STATE_HINGED || "
                       "maPartStates[ liPartIndex ] == E_PART_STATE_DETATCHED", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2594);

            maPartStates[luPartIndex] = static_cast<u8>(E_PART_STATE_ATTACHED_IK);   // stbx 2

            // Release the pool slot (posts the rigid-body remove + scene teardown; the manager
            // pointer IS the pool on the console -- host path is the pool via the manager).
            lpPartMgr->RemovePart(lpInput, lpScene, lu8PoolSlot);

            if (!gbDeformationPartsEnabled)
                maPartStates[luPartIndex] = static_cast<u8>(E_PART_STATE_NON_DETACHABLE);   // stbx 1
        }

        // ---- pass 2: consistency sweep (tripwire only; the console composes a diagnostic) -------
        for (s32 liPart = 0; liPart < miNumIKBodyParts; ++liPart)
        {
            CGS_ASSERT_AT(maPartStates[liPart] != static_cast<u8>(E_PART_STATE_HINGED) &&
                       maPartStates[liPart] != static_cast<u8>(E_PART_STATE_DETATCHED),
                       "Part: State: ", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2609);   // the ":2609" composed "Part: %d State: %d" dump
        }

        // ---- tail: no physical or hinged parts remain -------------------------------------------
        mi16NumPhysicalParts = 0;   // sth 0 -> +0x66AE
        mi16NumHingedParts   = 0;   // sth 0 -> +0x66B0
    }

    // :2643 -- UpdateSkinningOffsets' clamp-box inflation row, ARTIST slot 0x82CD1920 (unk_82FB9550 <- 0x82C5D980). NOT a splat: the
    // initialiser builds {flt_82004014 (0.1), 0, 0, 0}, i.e. only the X lane carries the margin (a splat would inflate all three
    // axes; the console inflates one).
    const rw::math::vpu::Vector3 KVF_EXTRA_BOX_SIZE_FOR_DRIVEN_POINT_CLAMP(0.100000001f, 0.0f, 0.0f);   // :2643

    // =============================================================================================
    // UpdateSkinningOffsets @0x825DFA90
    //
    // Drive the IK driven points into each IK part's skin. The asm runs in three passes:
    //  (1) Build the per-frame clamp box from the attached vehicle's DEFORMED bounding box
    //      (`lwz r10, 0x194C(this)` = mVehicleBody's vehicle; `addi r9, r10, 0x6D0` = mDeformableAABB
    //      .mMin, +0x10 = .mMax) inflated by unk_82FB9550 -- used by the box-clamped parts.
    //  (2) Walk the live TAG points (`lwz r9, 0x4B10(this)` == miNumTagPoints; base 0x3B10, stride
    //      0x20); for each SKINNED one (`lbz 0x41(spec)`) gather (mPos - initial, w = scratch) into
    //      maVerletOffsets_Scratch (this+0x10E0); the running row (r29) advances per skinned tag.
    //  (3) Walk every IK part (miNumIKBodyParts): skip parts in state E_PART_STATE_DETATCHED (4);
    //      SILL parts (GetPartType == 24/25) skin through UpdateSkinningOffsetsWithinBox with the
    //      clamp box, all others through UpdateSkinningOffsets. r29 advances by each part's
    //      GetNumberOfDrivenPoints so the scratch slice handed to each part is its own window.
    //
    // ⭐⭐ 2026-09-02 (rest-rows wave) -- TWO TRANSCRIPTION DEFECTS RETIRED HERE, both measured:
    //   (a) The clamp box was built from FLAGGED-ZERO "suspension extents", so the box was
    //       [-0.1,+0.1] x [0,0] x [0,0] around the car origin and UpdateSkinningOffsetsWithinBox
    //       clamped every SILL driven point INTO it: the player's rows 40/41 read
    //       (-0.782, 0.148, 0.004) / (0.819, 0.148, 0.004) at rest == (0.1,0,0) - p0 exactly, the
    //       sedan's row 49 (-0.756, 0.326, 0) is the same arithmetic on its own spec. Those are the
    //       "phantom rest rows" that sailed the panel and tripped the fatal test at first sight.
    //       The console reads vehicle+0x6D0/+0x6E0 == SimpleVehiclePhysics::mDeformableAABB (the
    //       same pair ApplySensorImpulse's crash rows use) -- an ordinary box around the whole car.
    //       A flagged zero is only safe where 0 is the identity; here it was a clamp target.
    //   (b) The gather loop bound is miNumTagPoints (this+0x4B10 -- the word ResetDeformation
    //       @0x82639FD8 stores the tag count into), not miNumDrivenPoints.
    //
    // ⭐⭐⭐ 2026-09-05 (deformation-SHAPE wave) -- THE ROW NUMBERING THIS FUNCTION PRODUCES IS THE
    // ONE THE ARTISTS BAKED INTO THE MESH. Proven on shipped retail bytes, no runtime involved,
    // because "which row is this" is the only thing that decides WHERE a dent lands and it had
    // never been checked end to end. For PUSMC01 (VEHICLES/VEH_PUSMC01_AT.BIN + _GR.BIN, X360):
    //   * the spec has 101 tag points of which 97 carry mbSkinnedPoint, and 31 driven points over
    //     25 IK parts -> 97 + 31 == 128 == KI_MAX_RACE_CAR_VERLET_POINTS, exactly full;
    //   * the four UNSKINNED tags are indices 97..100, i.e. the LAST four, so packed row == raw tag
    //     index for every skinned tag. That is what makes UpdateIKSuspensionOffsets' write at the
    //     RAW wheel-tag index land on the same row this dense walk would give it -- the two
    //     functions only agree because of where the data puts its unskinned tags;
    //   * the car-body renderable's BLENDINDICES reference bones 0..127 with two influences per
    //     vertex whose UBYTE4N weights sum to exactly 255, and for all 36 bones that mesh uses the
    //     weighted centroid of the vertices bound to bone b sits on the SAME corner of the car as
    //     row b's authored rest position (sign of x matches on every row; z matches; the y offset
    //     is a near-constant +0.28 m, sd 0.08 -- panels sit above their tag points).
    // => a row index IS a place on the car, and the physics fills the row the mesh asks for.
    // tools/re/deform_rowmap.py (parent repo) rebuilds that table for any car and annotates a
    // [deform-rows] log line with it.
    // =============================================================================================
    void DeformableObject::UpdateSkinningOffsets()
    {
        s32 liOffsetIndex = 0;
        CgsGeometric::AxisAlignedBox lDeformedBox = mVehicleBody.GetVehiclePhysics()->GetDeformableAABB();
        lDeformedBox.SetMin(lDeformedBox.GetMin() - KVF_EXTRA_BOX_SIZE_FOR_DRIVEN_POINT_CLAMP);
        lDeformedBox.SetMax(lDeformedBox.GetMax() + KVF_EXTRA_BOX_SIZE_FOR_DRIVEN_POINT_CLAMP);

        for (s32 liTagIndex = 0; liTagIndex < miNumTagPoints; ++liTagIndex)
        {
            // ARTIST advances the flag cursor only when a scratch row is written.
            if (maTagPoints[liOffsetIndex].GetSpec()->IsSkinned())
            {
                maVerletOffsets_Scratch[liOffsetIndex].SetVector3(maTagPoints[liTagIndex].GetOffsetFromInitialPosition());
                maVerletOffsets_Scratch[liOffsetIndex].SetPlus(maTagPoints[liTagIndex].GetScratchAmount());
                ++liOffsetIndex;
            }
        }

        for (s32 liPartIndex = 0; liPartIndex < miNumIKBodyParts; ++liPartIndex)
        {
            if (maPartStates[liPartIndex] != E_PART_STATE_DETATCHED)
            {
                if (maIKParts[liPartIndex].GetPartType() != KI_BODY_PART_BOX_CLAMPED_A &&
                    maIKParts[liPartIndex].GetPartType() != KI_BODY_PART_BOX_CLAMPED_B)
                    maIKParts[liPartIndex].UpdateSkinningOffsets(&maVerletOffsets_Scratch[liOffsetIndex]);
                else
                    maIKParts[liPartIndex].UpdateSkinningOffsetsWithinBox(&maVerletOffsets_Scratch[liOffsetIndex], &lDeformedBox);
            }
            liOffsetIndex += maIKParts[liPartIndex].GetNumberOfDrivenPoints();
        }
    }

    // =============================================================================================
    // UpdateIK @0x82608858 (61 insns) -- ⭐ BODIED 2026-08-14 (walls wave; it was ABSENT from the
    // tree altogether, trial-link-measured). PS3 out-of-line twin @0x6D374C confirms structure +
    // the operand roles lane for lane.
    //
    // Two passes:
    //  (1) TAG-POINT RELAXATION (0x8260887C..0x82608900): for each of the miNumTagPoints live tag
    //      points (base this+15120, stride 32), pull the point toward its two-bone skinned target
    //      at a rate of lvfTime per frame:
    //          posA   = mpSensorA->mpLocalSpaceSphere->centre       (`lwz 0x19C(sensor)` -> lvx)
    //          posB   = mpSensorB->mpLocalSpaceSphere->centre
    //          target = (posA + offA)*wA + (posB + offB)*wB          (offsets/weights = spec +0/+16,
    //                                                                 weights in the .w lanes)
    //          mPos  += (target - mPos) * lvfTime                    (vmaddfp on the time broadcast)
    //      then re-blend the point's scratch from the two sensors' accumulated scratch with the
    //      SCALAR weight pair (spec +48/+52 -- a different pair from the .w lanes, exactly as the
    //      asm reads both):
    //          mfScratchAmount = sensorA.scratch*mfWeightA + sensorB.scratch*mfWeightB
    //  (2) IK-PART UPDATE (0x8260891C..0x82608940): for each of the miNumIKBodyParts parts, skip
    //      parts whose state == 4 (E_PART_STATE_DETATCHED, DWARF spelling -- detached parts are
    //      simulated by the part pool, not IK), else IKBodyPart::Update().
    //
    // ⭐⭐⭐ 2026-09-07 (deformation-SHAPE) -- THE REST POSE IS EXACT, FLEET-WIDE. Four candidate
    // causes of the owner's "the car can deform like that while in retail it doesn't" screenshot
    // are CLOSED here, all without a run. Do not re-chase them.
    //   (a) The IK layer cannot smear. IKDrivenPoint::ResolveConstraint re-extends to an EXACT
    //       distance from each endpoint, once per endpoint per Update, so a driven point is a
    //       RIGID two-bone linkage fully determined by its two tag points -- not a spring that
    //       could relax wrongly. Panels cannot stretch unless the TAG POINTS move wrongly.
    //   (b) Pass (1)'s blend reproduces the authored rest pose. At rest the two sensors' live
    //       sphere centres ARE their authored mInitialOffset (spec +272, stride 64), so
    //       (sensorOff[sA]+offA)*wA + (sensorOff[sB]+offB)*wB must equal the tag's own
    //       mInitialPosition. Measured over the shipped bundles: 429 cars, 41,360 tag points,
    //       worst residual 4.17e-07 m, zero weight anomalies of any kind (packed sum, scalar sum,
    //       packed-vs-scalar). tools/re/ik_rest_identity.py (parent repo) re-runs it.
    //       ⚠ THE TAUTOLOGY GUARD IS THE POINT: most tags are single-bone (sA == sB, wA 1, wB 0)
    //       and pass for free. 16,359 rows (39.6%) are genuine two-bone blends where the identity
    //       CANNOT pass for free, and the residual is quoted over those separately. Three negative
    //       controls bite -- a 5 cm sensor nudge gives 2.5 cm (exactly half, since wA=wB=0.5), a
    //       64->80 sensor stride (an x64-widening ghost) gives 2.45 m, an off-by-one record base
    //       gives 2.07 m.
    //   (c) The packed .w weights, the SCALAR pair at spec +48/+52, and the sensor indices at
    //       TagPointSpec +60/+62 are all right, and vehicledeform_transcode.py ports the record
    //       with schema coverage and seven biting negative controls. "The porter broke the
    //       weights" is closed before it starts.
    //   (d) The impulse chain is wired the way the DATA expects. maNextSensor[] indexes
    //       ImpulsePasser::mapCollidableBodies, which is 1-BASED FOR SENSORS: slot 0 is the
    //       vehicle body (Lifecycle :999) and sensor i registers at spec->mu8SceneIndex == i+1
    //       (Lifecycle :1198, `lbz 0x32(spec)`). The authored values span 0..20 for 20 sensors and
    //       never reach 21..24, which is that layout exactly. So `next == 0` means "hand the
    //       remainder to the car body" -- the crumple terminus -- not "no neighbour", and there
    //       are NO self-loops. (Counting self-loops 0-based invents seven of them; that reading is
    //       wrong.) No off-by-one here.
    //   (e) The per-direction CRUSH BUDGET is indexed correctly, on all six axes. SensorSpec::
    //       maDirectionParams[k] is the budget for motion along KA_IMPULSE_DIRECTIONS[k]
    //       (+X,-X,+Y,-Y,+Z,-Z), which the preset-damage path pins independently: its hit rows are
    //       {+-0.7, 0, -1, 0} (motion along -Z) and it scales them by maDirectionParams[5], and
    //       BOTH consoles read [5] there. The authored table then agrees with the car's geometry on
    //       every axis, for PUSMC01:
    //           nose  (z +1.99)  crushes -Z  -> [5] = 1.10  (the largest value in the table, and
    //                                                        the nose's ONLY non-zero entry)
    //           rear  (z -2.02)  crushes +Z  -> [4] = 0.75
    //           left  (x < 0)    crushes +X  -> [0] non-zero;  right (x > 0) -> [1] non-zero
    //           cabin (highest y) crushes -Y -> [3] = 0.30, and ONLY on sensors 0..3
    //       End to end: a head-on wall hit gives an impulse pointing -Z, whose positive projection
    //       selects liDir 5, which reads the nose's 1.10. ⚠️ This is the branch that would have
    //       produced the owner's symptoms exactly -- a nose hit reading a ZERO budget cannot crush,
    //       so nothing is subtracted at the crumple-zone store and the whole impulse arrives at the
    //       rigid body ("the car flies, and does not crumple"). It is NOT what happens.
    //       (57.5% of the 6x20 table is zero, which is BY DESIGN: a sensor has a budget only for
    //       the few axes it can actually crush along. A zero is not a missing value here.)
    // ⇒ WHAT IS LEFT is the crash-time half: where the sensor sphere centres TRAVEL during an
    // impact -- how much of that budget a given impact CONSUMES (`lfRoom` at runtime, and the
    // absorption row that scales it), and how many chain hops an impulse actually makes before it
    // terminates at the body. That needs a run, not a byte audit.
    // =============================================================================================
    void DeformableObject::UpdateIK(VecFloat lvfTime)
    {
        // ---- (1) the tag-point relaxation ------------------------------------------------------
        for (s32 liTag = 0; liTag < miNumTagPoints; ++liTag)
        {
            TagPoint& lrTag = maTagPoints[liTag];
            const TagPointSpec* lpSpec = lrTag.GetSpec();

            const Vector3Plus& lrPosA =
                lrTag.GetDeformationSensorA()->GetLocalSpaceSphere()->mData;
            const Vector3Plus& lrPosB =
                lrTag.GetDeformationSensorB()->GetLocalSpaceSphere()->mData;
            const Vector3Plus& lrOffA = lpSpec->GetOffsetAndWeightA();
            const Vector3Plus& lrOffB = lpSpec->GetOffsetAndWeightB();

            const __vector4 vA = __vaddfp(lrPosA.mV, lrOffA.mV);
            const __vector4 vB = __vaddfp(lrPosB.mV, lrOffB.mV);
            const __vector4 vTarget = __vmaddfp(vA, __vspltw(lrOffA.mV, 3),
                                                __vmulfp(vB, __vspltw(lrOffB.mV, 3)));
            const __vector4 vPosition = lrTag.GetPosition().mV;
            lrTag.SetPosition(Vector3(__vmaddfp(__vsubfp(vTarget, vPosition), lvfTime.mV, vPosition)));

            // Scratch re-blend, SCALAR weight pair (spec +48/+52; sensors' +420 accumulators).
            lrTag.SetScratchAmount(lrTag.GetDeformationSensorA()->GetScratchAmount() * lpSpec->GetWeightA()
                                   + lrTag.GetDeformationSensorB()->GetScratchAmount() * lpSpec->GetWeightB());
        }

        // ---- (2) the IK-part update (skip detached/physical parts) -----------------------------
        for (s32 liPart = 0; liPart < miNumIKBodyParts; ++liPart)
        {
            if (maPartStates[liPart] != static_cast<u8>(E_PART_STATE_DETATCHED))   // `cmplwi 4`
            {
                maIKParts[liPart].Update();
            }
        }
    }

    // =============================================================================================
    // WALLS LEG 4 (2026-08-14): THE PER-FRAME UPDATE SPINE LANDS. Everything below this banner
    // was written this wave: SetTransform / GetWeightFactor (console-inline accessors the
    // penetration solver's read-back needs), the contact-order statics + UpdateContacts (the
    // impulse route), UpdateIKSuspensionOffsets, UpdateIKAndLocators, Update (the per-model
    // per-frame driver) and UpdatePostPhysics (the post-solve sensor maintenance).
    //
    // NOTE on the per-class static perf monitors: the consoles bracket several legs below with
    // per-class STATIC monitor ids (PS3 names them siSortContactsPerfMon / siUpdateSuspensionIK /
    // siUpdateLocators / ...; X360 carries them at dword_82F2A348..) registered by
    // ConstructUpdatePerformanceMonitors. Those statics are not homed on the host yet; the
    // brackets are OMITTED with this note (the manager-level MEMBER monitors that wrap every one
    // of these calls are real). Restore them with ConstructUpdatePerformanceMonitors.
    // =============================================================================================

    // ---------------------------------------------------------------------------------------------
    // SetTransform (DWARF :378) -- console-inline on both consoles (no export). The inlined stores
    // are visible in DeformationManager::SolvePenetration's phase-3 read-back (X360 @0x826223C0..
    // 0x826223E4: four stvx128 of the solved rows into vehiclePhysics +0x10..+0x40 == the
    // ExternallySimulatedBody::mTransform rows). The solver's positional correction reaches the
    // car through exactly this store.
    // ---------------------------------------------------------------------------------------------
    void DeformableObject::SetTransform(const Matrix44Affine* lpTransform)
    {
        GetVehicleBody().SetTransform(*lpTransform);
    }

    // ---------------------------------------------------------------------------------------------
    // GetWeightFactor (DWARF :455) -- console-inline on both consoles. The inlined read is visible
    // in SolvePenetration's phase-1 add loop (X360: `lvx128 v0, vehiclePhysics, 4176 ;
    // vspltw v1, v0, 3` -- the w lane of the +0x1050 packed row, whose named host member carries
    // ...SolvePenetrationWeightFactor in exactly that lane; VehiclePhysics.h seeds it 1.0, the
    // image-read ground truth unk_8208FB18 == 0x3F800000).
    // ---------------------------------------------------------------------------------------------
    VecFloat DeformableObject::GetWeightFactor()
    {
        return VecFloat(__vspltw(mVehicleBody.GetVehiclePhysics()
            ->mvPropSpeedMaintainAlongZ_PropSpeedMaintainAlongVel_TimeSinceLastRaceCarContact_SolvePenetrationWeightFactor.mV, 3));
    }

    // ---------------------------------------------------------------------------------------------
    // DeformableObject::_mContactOrder (DWARF BrnDeformableObject.h:679): the class-static scratch UpdateContacts
    // fills and sorts (ARTIST 0x82FB7B00, 12-byte rows, count word at +0x12C). ContactTime / ContactOrder are the
    // DWARF types of BrnDeformableObject.h.
    // ---------------------------------------------------------------------------------------------
    ContactOrder DeformableObject::_mContactOrder;

    // ===========================================================================================
    // GetWheelTagPoints  @ 0x825DFC20   (const)
    //
    // Write the four wheels' world-space tag-point positions into lpaOut[0..3]. For each wheel:
    //   - resolve the wheel's deformation tag-point index (GetWheelSpec(wheel)->liTagPointIndex);
    //   - if the index is -1 the wheel has no tag point and the output slot is left untouched (the
    //     asm's `if (v11 != -1)` guard -- the slot keeps whatever the caller seeded);
    //   - otherwise transform the tag-point's local position (maTagPoints[index].mPos) by the
    //     attached vehicle's transform (vehicle +16) and store the world position.
    // The asm asserts mpDeformationSpec is non-null and each visited wheel/spec/tag-point index is
    // valid + the tag-point position is finite ("Invalid wheel tag point position ... Please tell
    // Graham D"); all are non-gating tripwires.
    // ===========================================================================================
    void DeformableObject::GetWheelTagPoints(Vector3* lpaOut) const
    {
        CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2733);

        const char* lpcVehicle = reinterpret_cast<const char*>(mVehicleBody.GetVehiclePhysics());
        // ^ BY NAME (fixed 2026-08-24, deform-land wave): the old `*(this + 6476)` read used the
        // CONSOLE offset on the HOST object -- every pointer above the seat widens on x64, so it
        // dereferenced garbage. BOOT-MEASURED: first OutputData frame AV'd at OutputWheelData+0x67
        // (fault 0x123587, event log -> map). KU_VEHICLE_PHYSICS_PTR stays as asm provenance only.
        const Matrix44Affine& lrVehicleTransform =
            *reinterpret_cast<const Matrix44Affine*>(lpcVehicle + KU_VEHICLE_TRANSFORM_OFFSET);

        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            CGS_ASSERT_AT(liWheel < 4, "liWheel < eNumWheels", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 257);

            const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(liWheel);
            CGS_ASSERT_AT(lpWheelSpec != 0, "lpWheelSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2744);

            const s32 liTagPointIndex = lpWheelSpec->liTagPointIndex;
            if (liTagPointIndex != -1)
            {
                // ⭐⭐ BY NAME as of 2026-09-06 (glass wave) -- see OutputState above; the console
                // seat/stride never reached maTagPoints on the widened host object.
                const Vector3 lTagPointLocal = maTagPoints[liTagPointIndex].GetPosition();

                // Validity tripwire (the asm's formatted FireAssert literal; pure tripwire, no side
                // effect). asm string == "Invalid wheel tag point position: <pos> . Please tell Graham D".
                CGS_ASSERT(vpu::IsValid(lTagPointLocal),
                           "Invalid wheel tag point position: . Please tell Graham D");

                // World position = TransformPoint(vehicleTransform, tagPointLocal).
                lpaOut[liWheel] = vpu::TransformPoint(lrVehicleTransform, lTagPointLocal);
            }
            // else: index == -1 -> leave lpaOut[liWheel] untouched (asm skips the store).
        }
    }

    // =============================================================================================
    // File-scope constants of BrnDeformableObject.cpp (DWARF :2765 / :2766). On the X360 both are
    // .bss dyn-init splats -- unk_82FB9740 / unk_82FB9530 read 0 in the image BY DEFINITION -- and
    // their initialiser thunks are export holes, so they were lifted from the raw image
    // (tools/re/x360rd.py, scanned for the `lis 0x82FC ; addi -0x68C0/-0x6AD0` store pairs):
    //   0x82C5D9C0  lis r11,0x820A ; lfs f0,-0x28C4(r11)   ; flt_8209D73C = 0x3FC8F5C3 = 1.57
    //               lis r11,0x82FC ; stfs/lvlx/vspltw       ; stvx128 -> unk_82FB9740
    //   0x82C5D9E8  lis r11,0x820A ; lfs f0,-0x28C0(r11)   ; flt_8209D740 = 0x410F0D84 = 8.9408
    //               lis r11,0x82FC ; ...                    ; stvx128 -> unk_82FB9530
    // 1.57 is pi/2 in radians (the twist band is a quarter turn); 8.9408 m/s is EXACTLY
    // 20 mph * 0.44704. PS3 second witness: DecFIGS __static_initialization_and_destruction_0
    // @0x6C2CCC stores both from the same vector pair (0x6C5C74 / 0x6C5C8C).
    // =============================================================================================
    const VecFloat KVF_MAX_TWIST_ANGLE(1.57f);                         // :2765  0x82CD1924
    const VecFloat KVF_MIN_SPEED_FOR_WHEEL_DETACH(8.9408f);          // :2766  0x82CD1928

    // =============================================================================================
    // ShouldDetachWheel (DWARF BrnDeformableObject.h:814). No X360 emission -- UpdateWheels
    // inlines it three times (0x82625CB8..0x82625D14, 0x82625D98..0x82625DD4, 0x82626500..
    // 0x82626544): `tag pos - spec initial (spec+0x20)`, vmsum3fp128 with itself, vcmpgtfp
    // against the spec's mfDetachThresholdSquared (lfs 0x38(spec)).
    // =============================================================================================
    bool DeformableObject::ShouldDetachWheel(const TagPoint* lpTagPoint)
    {
        return rw::math::vpu::MagnitudeSquared(lpTagPoint->GetOffsetFromInitialPosition())
             > lpTagPoint->GetDetachThresholdSquared();
    }

    // =============================================================================================
    // UpdateWheels @0x826254C0 (1125 insns; PS3 DecFIGS 0x763658, 1778) -- the per-frame wheel
    // deformation pass: seat each wheel on its tag point, and while the car is crashing drive the
    // attached -> twisting -> detached ladder. Bodied 2026-09-02 (deform close-out wave) from the
    // X360 asm with the PS3 twin as second witness; DWARF local names kept (:2777-:2862).
    //
    // X360 flow, store for store (wheel = <physics>+0x130 + 224*i, spec = <spec>+0x50 + 48*i,
    // tag = this+0x3B10 + 32*tagIndex):
    //   assert mVehicleBody.GetVehiclePhysics()                                     (:2775)
    //   for liWheel in 0..3:
    //     assert lpWheel (:2781); if (wheel state == 2 /*detached*/) continue        (0x82625684)
    //     assert mpDeformationSpec (:2788); lpWheelSpec = spec->GetWheelSpec(i) (inline, asserts
    //       "liWheel < eNumWheels" BrnStreamedDeformationSpec.h:257); assert lpWheelSpec (:2790)
    //     if (lpWheelSpec->liTagPointIndex == -1) continue                            (0x8262570C)
    //     assert IsValid(tag pos)   "Invalid wheel tag point position: <v>. Please tell Graham D" (:2795)
    //     assert IsValid(wheel pos) "Invalid wheel position: <v>. Please tell Graham D"           (:2796)
    //     lWheelPos = tag pos with the WHEEL's own y   (vrlimi128 v1(tag), v0(wheel), 4 == y lane)
    //     Wheel::SetPosition(lWheelPos)                                              (0x82625C88)
    //     if (!vehicle->mbCrashing /*lbz 0x710*/) continue                           (0x82625C90)
    //     if (state != 1):                                        -- ATTACHED arm, 0x826264E8
    //       if (ShouldDetachWheel(tag) || mbForceWheelsToDetach /*lbz 0x672D*/):
    //         Wheel::Twist()  (stb 1,0xD7 ; +0x30 x lane = 0)
    //         mWheelTwistLimits[i] = Random::RandomVecFloat() * KVF_MAX_TWIST_ANGLE   (the inlined
    //           LCG + mantissa-splice draw minus 1.0, times unk_82FB9740, vperm'd into lane i via
    //           the unk_8327F140 lane-insert table)
    //         ++miNumBrokenWheels (+0x6770)
    //     else:                                                   -- TWISTING arm, 0x82625CB4
    //       lvfDistanceFromLimitSq = |tag pos - initial|^2 - thresholdSq
    //       lvfTwistAmount = that * 2 * 2 * 2   (three vmulfp128 by vcfsx(2))
    //       lvfTwistLimit  = mWheelTwistLimits[i]
    //       Wheel::SetTwistAmount(Min(lvfTwistLimit, Max(0, lvfTwistAmount)))  (+0x90 w lane)
    //       detach if  (lvfTwistAmount > lvfTwistLimit && speed(+0x1340.w) > KVF_MIN_SPEED_FOR_WHEEL_DETACH)
    //              or  (vehicle->IsPlayerVehicleInShowtime() /*vtbl+0x10*/ && ShouldDetachWheel(tag))
    //              or  mbForceWheelsToDetach
    //       on detach (0x82625DF8):
    //         Wheel::Detach() (stb 2,0xD7)
    //         lVehicleTransform = vehicle->mTransform (+0x10..+0x40)
    //         assert IsOrthogonal3x3(lVehicleTransform, 0.01) (:2832, message = the matrix)
    //         assert IsNormal3x3(lVehicleTransform, 0.01)     (:2833, message = the matrix)
    //         lPartLocalTransform = identity rotation, translation = wheel pos  (:2827)
    //         assert IsNormal3x3(lPartLocalTransform)         (:2838)
    //         assert IsOrthogonal3x3(lPartLocalTransform)     (:2839)
    //         lPartRenderTransform = vehicle->GetWheelsWorldTransfrom(i, TRUE /*li r6,1*/)  (:2828)
    //         lLinVel = vehicle->mLinearVelocity (+0x50)                                     (:2845)
    //         lAngVel = TransformVector(lVehicleTransform, (sign * wheel spin, 0, 0))       (:2846)
    //             sign = (wheel pos x > 0) ? + : -   (vmsum3fp128 with (1,0,0,0), vcmpgtfp vs 0,
    //             vxor with the sign mask on the not-greater path; spin = +0x30 x lane)
    //         lfHalfHeight = GetW(i)->mScale.x * 0.5 ; lfRadius = GetW(i)->mScale.y * 0.5 (:2861/:2862)
    //         DetachedWheelManager::DetachWheel(simIn, mHandlingBodyID (ld 0x6710),
    //             mu16DeformableObjectIndex (lhz 0x66B2), i, lfHalfHeight, lfRadius,
    //             lPartRenderTransform, lVehicleTransform, lLinVel, lAngVel)
    //
    // The timestep (f1) is never read by the body. DWARF :2777 liNumWheels is the eNumWheels
    // bound of the loop. The draw is RandomVecFloat (DWARF), the VECTOR-slot ring draw
    // (slot = (cursor+3)&4, cursor = slot+1) -- not RandomFloat, whose scalar cursor reads a
    // different slot for cursors 1-3 and 5-7 (corrected 2026-09-23, crash parity G19-D2).
    // =============================================================================================
    void DeformableObject::UpdateWheels(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpInput,
                                        DetachedWheelManager* lpWheelMgr, f32 lfTimeStep,
                                        CgsNumeric::Random* lpRandom)
    {
        (void)lfTimeStep;   // f1: passed by UpdateIKAndLocators, never read (no use in the asm)

        BrnPhysics::Vehicle::VehiclePhysics* lpVehiclePhysics = mVehicleBody.GetVehiclePhysics();
        CGS_ASSERT_AT(lpVehiclePhysics != 0, "mVehicleBody.GetVehiclePhysics()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2775);   // :2775

        const s32 liNumWheels = static_cast<s32>(BrnPhysics::Vehicle::eNumDrivenWheels);   // :2777
        for (s32 liWheel = 0; liWheel < liNumWheels; ++liWheel)                              // :2778
        {
            // The DWARF resolves Vehicle::SimpleVehiclePhysics::GetWheel here (:2780) -- the
            // base's mutable accessor, which VehiclePhysics' const-ref overload hides.
            BrnPhysics::Vehicle::Wheel* lpWheel =
                lpVehiclePhysics->SimpleVehiclePhysics::GetWheel(static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel));   // :2780
            CGS_ASSERT_AT(lpWheel != 0, "lpWheel", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2781);   // :2781
            if (lpWheel->IsDetached())            // lbz 0xD7 == 2
                continue;

            CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2788);                       // :2788
            const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(liWheel);       // :2789
            CGS_ASSERT_AT(lpWheelSpec != 0, "lpWheelSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2790);                                   // :2790
            if (lpWheelSpec->liTagPointIndex == -1)                                        // lwz 0x20(spec)
                continue;

            const TagPoint* lpTagPoint = &maTagPoints[lpWheelSpec->liTagPointIndex];       // :2793
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lpTagPoint->GetPosition()),
                       "Invalid wheel tag point position: <tag position>. Please tell Graham D", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2795);   // :2795
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lpWheel->GetPosition()),
                       "Invalid wheel position: <wheel position>. Please tell Graham D", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2796);           // :2796

            // :2798 -- the tag point's xz with the wheel's own y (SetY<VectorAxisY> in the DWARF;
            // vrlimi128 mask 4 on the X360).
            Vector3 lWheelPos = lpTagPoint->GetPosition();
            lWheelPos.mV = __vrlimi(lWheelPos.mV, lpWheel->GetPosition().mV, 4, 0);
            lpWheel->SetPosition(lWheelPos);

            if (!lpVehiclePhysics->IsCrashing())   // lbz 0x710
                continue;

            if (!lpWheel->IsBeingTwisted())
            {
                // ---- ATTACHED arm (0x826264E8..0x826265F4) ----
                if (ShouldDetachWheel(lpTagPoint) || mbForceWheelsToDetach)
                {
                    lpWheel->Twist();
                    // 0x82626580..0x826265E0: the inlined RandomVecFloat -- slot = (cursor+3)&4,
                    // ring[slot] - 1.0, refill ring[slot], cursor = slot+1 -- times 1.57 (unk_82FB9740).
                    // NOT RandomFloat's scalar cursor (crash parity G19-D2, 2026-09-23).
                    const __vector4 vTwistLimit = __vmulfp(lpRandom->RandomVecFloat().mV, KVF_MAX_TWIST_ANGLE.mV);
                    switch (liWheel)   // vperm lane-insert (unk_8327F140 + 64*i) into +0x6760
                    {
                        case 0:  mWheelTwistLimits.mV = __vrlimi(mWheelTwistLimits.mV, vTwistLimit, 8, 0); break;
                        case 1:  mWheelTwistLimits.mV = __vrlimi(mWheelTwistLimits.mV, vTwistLimit, 4, 0); break;
                        case 2:  mWheelTwistLimits.mV = __vrlimi(mWheelTwistLimits.mV, vTwistLimit, 2, 0); break;
                        default: mWheelTwistLimits.mV = __vrlimi(mWheelTwistLimits.mV, vTwistLimit, 1, 0); break;
                    }
                    ++miNumBrokenWheels;   // +0x6770
                }
                continue;
            }

            // ---- TWISTING arm (0x82625CB4..0x82625DF4) ----
            __vector4 vLimit;
            switch (liWheel)
            {
                case 0: vLimit = __vspltw(mWheelTwistLimits.mV, 0); break;
                case 1: vLimit = __vspltw(mWheelTwistLimits.mV, 1); break;
                case 2: vLimit = __vspltw(mWheelTwistLimits.mV, 2); break;
                default: vLimit = __vspltw(mWheelTwistLimits.mV, 3); break;
            }
            const __vector4 vOffset = lpTagPoint->GetOffsetFromInitialPosition().mV;
            const Vector3 vThreshold(lpTagPoint->GetDetachThresholdSquared(), 0.0f, 0.0f);
            __vector4 vTwist = __vsubfp(__vmsum3fp(vOffset, vOffset), __vspltw(vThreshold.mV, 0));
            const __vector4 vTwo = __vcfsx(__vspltisw(2), 0);
            vTwist = __vmulfp(__vmulfp(__vmulfp(vTwist, vTwo), vTwo), vTwo);
            const __vector4 vClamped = __vminfp(vLimit, __vmaxfp(__vspltisw(0), vTwist));
            lpWheel->mStreamedPositionPlusTwistAmount.mV = __vrlimi(lpWheel->mStreamedPositionPlusTwistAmount.mV, vClamped, 1, 0);
            bool lbDetach = false;
            if (rw::math::vpu::MaskScalar(__vcmpgtfp(vTwist, vLimit)).GetBool())
            {
                const __vector4 vSpeed = __vspltw(lpVehiclePhysics->GetNormLinearVelocityMag().mV, 3);
                if (rw::math::vpu::MaskScalar(__vcmpgtfp(vSpeed, KVF_MIN_SPEED_FOR_WHEEL_DETACH.mV)).GetBool())
                    lbDetach = true;
            }
            if (!lbDetach && lpVehiclePhysics->IsPlayerVehicleInShowtime())               // vtbl +0x10
            {
                if (ShouldDetachWheel(lpTagPoint))
                    lbDetach = true;
            }
            if (!lbDetach && mbForceWheelsToDetach)                                        // lbz 0x672D
                lbDetach = true;

            // The twisting arm prints UNCAPPED: it only runs for a wheel that has already twisted
            // (a handful of frames per crash), and the 400-line cap above is spent by the state-0
            // lines long before it (measured wheelw_r4: cap gone, the twisting frames invisible).
            if (!lbDetach)
                continue;

            // ---- DETACH (0x82625DF8..0x826264E0) ----
            lpWheel->Detach();

            const Matrix44Affine lVehicleTransform = lpVehiclePhysics->GetTransform();    // :2826
            // 0.01f: ARTIST 0x82002138 (the literal DeformableObject::UpdateWheels loads at 0x82625560).
            CGS_ASSERT_AT(rw::math::vpu::IsOrthogonal3x3(lVehicleTransform, 0.01f),
                       "IsOrthogonal3x3( lVehicleTransform, 0.01f )", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2832);                       // :2832 (message = the matrix)
            CGS_ASSERT_AT(rw::math::vpu::IsNormal3x3(lVehicleTransform, 0.01f),
                       "IsNormal3x3( lVehicleTransform, 0.01f )", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2833);                           // :2833 (message = the matrix)

            Matrix44Affine lPartLocalTransform;                                            // :2827
            lPartLocalTransform.SetIdentity();
            lPartLocalTransform.wAxis = lpWheel->GetPosition();
            CGS_ASSERT_AT(rw::math::vpu::IsNormal3x3(lPartLocalTransform, 0.01f),
                       "IsNormal3x3( lPartLocalTransform, 0.01f )", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2838);                         // :2838
            CGS_ASSERT_AT(rw::math::vpu::IsOrthogonal3x3(lPartLocalTransform, 0.01f),
                       "IsOrthogonal3x3( lPartLocalTransform, 0.01f )", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2839);                     // :2839

            const Matrix44Affine lPartRenderTransform = lpVehiclePhysics->GetWheelsWorldTransfrom(
                static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel), true);      // :2828 (li r6,1)

            const Vector3 lLinVel = lpVehiclePhysics->GetLinearVelocity();                  // :2845 (+0x50)

            // :2846 -- the wheel spins about the car's x axis; the side flips the sign.
            const f32 lfSpin = lpWheel->mIntegrationVariables.mV.x;
            const Vector3 lLocalSpin((lpWheel->GetPosition().mV.x > 0.0f) ? lfSpin : -lfSpin, 0.0f, 0.0f);
            const Vector3 lAngVel = rw::math::vpu::TransformVector(lVehicleTransform, lLocalSpin);

            const f32 lfHalfHeight = lpWheelSpec->mScale.mV.x * 0.5f;   // :2861  GetW(i)+0x10 lane 0
            const f32 lfRadius     = lpWheelSpec->mScale.mV.y * 0.5f;   // :2862  GetW(i)+0x10 lane 1

            lpWheelMgr->DetachWheel(lpInput, mHandlingBodyID, mu16DeformableObjectIndex, liWheel,
                                    lfHalfHeight, lfRadius, lPartRenderTransform, lVehicleTransform,
                                    lLinVel, lAngVel);
        }
    }

    // :2906..:2909 -- the glass smash / crack displacement bands, ARTIST slots 0x82CD192C..0x82CD1938.
    const VecFloat KVF_SMASH_SENSOR_DISPLACEMENT(0.05f);                                                                   // :2906 0x82FB9650 (init 0x82C5DA10, flt_820047C8)
    const VecFloat KVF_SMASH_SENSOR_DISPLACEMENT_SQ = KVF_SMASH_SENSOR_DISPLACEMENT * KVF_SMASH_SENSOR_DISPLACEMENT;       // :2907 0x82FB9BC0 (init 0x82C5DA38)
    const VecFloat KVF_CRACK_SENSOR_DISPLACEMENT(0.001f);                                                                  // :2908 0x82FB9DF0 (init 0x82C5DA58, flt_82013F90)
    const VecFloat KVF_CRACK_SENSOR_DISPLACEMENT_SQ = KVF_CRACK_SENSOR_DISPLACEMENT * KVF_CRACK_SENSOR_DISPLACEMENT;       // :2909 0x82FB9AD0 (init 0x82C5DA80)

    // ===========================================================================================
    // UpdateGlassSmashedState  @ 0x825B9DB8   (private; called only by UpdateGlass)
    //
    // Advance ONE glass pane's EGlassState. The pane's four control points each have an index
    // (GlassPaneSpec::maiPointIndex[0..3]) and a "skin to control point" flag
    // (GlassPaneSpec::mabSkinToControlPoint[0..3]); the flag selects whether the point's live
    // world position comes from the TagPoint table (skinned) or the IKDrivenPoint table. For each
    // of the four points the asm forms (controlPointRest - livePosition), squares it (vmsum3fp128)
    // and accumulates the four squared displacements into one scalar (v0). It then walks the state
    // machine on the current pane state v25 (== maGlassPaneStates[paneIndex]):
    //   - INTACT (0):  if accumulated >= CRACK threshold*4 -> CRACKED, return true.
    //   - CRACKED (1): if accumulated >= SMASH threshold*4 -> SMASHED, return true; else return false.
    //   - SMASHED (2): nothing to do (it is already at the terminal state) -> falls to the result.
    // Returns true iff the pane's state changed this call (so UpdateGlass emits the event).
    //
    // ASM CONTROL FLOW (faithful): the asm first tests the SMASH band (if state==2 it skips straight
    // to the cracked-band test via LABEL_23). The structure below preserves that exact branch order.
    // ===========================================================================================
    bool DeformableObject::UpdateGlassSmashedState(s32 liGlassPaneState, VecFloat lvfThresholdMultiplier)
    {
        // DWARF BrnDeformableObject.cpp:2915 / :2917 / :2918: lpGlassSpec, lfAverageDeformationSquared (VecFloat, seeded
        // with GetVecFloat_Zero) and liCornerLoop. The threshold multiplier is the parameter UpdateGlass passes in v1
        // (kept in v127 across the body, 0x825B9DD8 vmr128 v127,v1; applied by the vmulfp128 at 0x825B9F78 / 0x825B9FB8).
        const GlassPaneSpec* lpGlassSpec = mpDeformationSpec->GetGlassPaneSpec(liGlassPaneState);


        // Accumulate the four control points' squared rest-to-live displacement (vsubfp + vmsum3fp128 + vaddfp).
        VecFloat lfAverageDeformationSquared = vpu::GetVecFloat_Zero();
        for (s32 liCornerLoop = 0; liCornerLoop < 4; ++liCornerLoop)
        {
            // mabSkinToControlPoint[liCornerLoop] (bool, spec+0x58) is tested before maiPointIndex[liCornerLoop] (s16, spec+0x50) is
            // widened (0x825B9DE8 lbz ; 0x825B9DF4 cmplwi ; 0x825B9DF8 lhz ; extsh).
            // The skin flag selects the point table (0x825B9E00: beq -> maDrivenPoints; else maTagPoints, stride 32 at
            // this+0x3b10 / stride 48 at this+0x4b20). Both offsets are live position minus rest position.
            if (lpGlassSpec->mabSkinToControlPoint[liCornerLoop])
            {
                lfAverageDeformationSquared += vpu::MagnitudeSquared(
                    maTagPoints[lpGlassSpec->maiPointIndex[liCornerLoop]]   /* 0x825B9DF8 lhz spec+0x50+2i */.GetOffsetFromInitialPosition());
            }
            else
            {
                lfAverageDeformationSquared += vpu::MagnitudeSquared(
                    maDrivenPoints[lpGlassSpec->maiPointIndex[liCornerLoop]]   /* 0x825B9E48 lhz spec+0x50+2i */.GetOffsetFromInitialPosition());
            }
        }

        // v25 = current pane state.
        EGlassState& lreState = maGlassPaneStates[liGlassPaneState];

        // The asm tests the SMASH band first ONLY when not already smashed (state != 2). When
        // state == 2 it jumps past the smash test (LABEL_23) into the crack test.
        if (lreState != E_GLASS_STATE_SMASHED &&
            lfAverageDeformationSquared > KVF_SMASH_SENSOR_DISPLACEMENT_SQ * lvfThresholdMultiplier)   // vcmpgtfp. (smash band)
        {
            lreState = E_GLASS_STATE_SMASHED;
            return true;
        }

        // LABEL_23: the crack-band test. If the pane is intact (state == 0) and over the crack
        // band -> CRACKED. Otherwise the result is "did the pane reach the CRACKED state" (the
        // asm's `result = (v25 == 1)` at LABEL_19) -- i.e. a pane already CRACKED reports no
        // change here (it changed on a previous frame), a SMASHED/INTACT pane reports false.
        if (lreState == E_GLASS_STATE_INTACT &&
            lfAverageDeformationSquared > KVF_CRACK_SENSOR_DISPLACEMENT_SQ * lvfThresholdMultiplier)   // vcmpgtfp. (crack band)
        {
            lreState = E_GLASS_STATE_CRACKED;
            return true;
        }
        return lreState == E_GLASS_STATE_CRACKED;
    }

    // ===========================================================================================
    // UpdateGlass  @ 0x82626658
    //
    // Per-frame glass spine. For each of the streamed panes (miNumGlassPanes, read via the spec at
    // *(*(this+6368)+32)) run UpdateGlassSmashedState; if the pane's state changed, emit its
    // crack/smash output event via SendGlassUpdateEvents. After the loop, clear the per-frame
    // "glass smash effect suppressed" latch (asm *(this+26415) = 0). The asm seeds a 4.0 SIMD
    // constant (v127 = vcfsx(2)^2) that it passes to UpdateGlassSmashedState as the displacement
    // pre-scale -- that scale is folded into UpdateGlassSmashedState's threshold compare here.
    // ===========================================================================================
    void DeformableObject::UpdateGlass(f32 lfTimeStep, DeformationOutputInterface* lpOut,
                                       DeformationOutputInterfaceForEntityModules* lpOutEM)
    {
        // DWARF BrnDeformableObject.cpp:2977/:2978/:2985: locals lbSendUpdate, lvfThresholdMultiplierSq (= GetVecFloat_Two() *
        // GetVecFloat_Two(), 0x82626670..0x82626698: vspltisw 2 / vcfsx 0 -> 2.0, vmulfp128 -> v127) and liGlassLoop.
        bool lbSendUpdate;
        VecFloat lvfThresholdMultiplierSq = rw::math::vpu::GetVecFloat_Two() * rw::math::vpu::GetVecFloat_Two();

        // The bound is re-read every iteration through StreamedDeformationSpec::GetNumGlassPanes() (DWARF h:186, uint8_t):
        // lwz 0x18E0(this) ; lwz 0x20(spec) ; clrlwi 24 at 0x82626688..0x82626690 and 0x826266D0..0x826266E0.
        for (s32 liGlassLoop = 0; liGlassLoop < static_cast<u8>(mpDeformationSpec->miNumGlassPanes); ++liGlassLoop)
        {
            lbSendUpdate = UpdateGlassSmashedState(liGlassLoop, lvfThresholdMultiplierSq);
            if (lbSendUpdate)
            {
                SendGlassUpdateEvents(liGlassLoop, lpOut, lpOutEM);
            }
        }

        // *(this+26415) = 0 -- clear the per-frame glass-smash-effect-suppressed latch. FLAG: modelled
        // onto mbDontPlayGlassPaneEffects (no separately-named DWARF member for this byte).
        mbDontPlayGlassPaneEffects = false;

        (void)lfTimeStep;   // unused: the asm never reads it (DWARF :2975 keeps it as a parameter).
    }

    // ===========================================================================================
    // OutputState  @ 0x825C1EA8
    //
    // Serialise this car's per-sensor deformation displacement + wheel handling state into a CarState
    // record (lpCarState). The asm:
    //   1. writes the deformation-sensor count (spec +1618 == mu8NumDeformationSensors) into the
    //      CarState count field (+1700);
    //   2. for each sensor, copies the sensor's displacement vectors into the CarState sensor record
    //      (80-byte stride from +32) and accumulates the summed squared displacement into a scalar
    //      (written to CarState +1696);
    //   3. copies the attached vehicle's deformed AABB (vehicle +0x6D0, TWO rows, 32 bytes) into
    //      CarState::mDeformedBBoxMin/Max (+0x640);
    //   4. for each of the four wheels, asserts (asm order: lpWheel, liWheel < eNumWheels, lpWheelSpec,
    //      liTagPointIndex != -1) and that the wheel's position is finite (non-gating
    //      "Invalid wheel position: , please tell Graham D." tripwire), then writes maTagPoints[idx]
    //      (LOCAL, NOT transformed, Y lane taken from the wheel's position) into
    //      CarState::maWheelTagPoints[i] (+0x660, 16-byte stride).
    //
    // MODELLED-vs-asm: the CarState interior is NOT fully homed (BrnDeformationState.h models only
    // the sensor-count + the opaque per-sensor records), and the DeformationSensor displacement
    // sub-vectors the asm copies are reached through raw offsets within the 432-byte sensor stride.
    // The writes therefore use the asm-authoritative byte offsets via raw pointer arithmetic exactly
    // as BrnStreamedDeformationSpec.cpp does for its un-homed sibling spec types. The bounds asserts
    // are the asm's FireAssert literals; the formatted "Invalid wheel position" message is a pure
    // tripwire modelled as the bounds CGS_ASSERT it gates.
    // ===========================================================================================
    void DeformableObject::OutputState(CarState* lpCarState)
    {
        char*       lpcCarState = reinterpret_cast<char*>(lpCarState);
        const char* lpcSpec     = reinterpret_cast<const char*>(mpDeformationSpec);

        // (1) sensor count: spec +1618 (mu8NumDeformationSensors) -> CarState::mu8NumSensors.
        // ⭐ BY NAME 2026-09-06 (widening-sweep wave). This was
        //     *reinterpret_cast<s32*>(lpcCarState + 1700) = liNumSensors;
        // and it wrote FOUR bytes over a ONE-byte member: Deformation::CarState declares
        // `u8 mu8NumSensors` at +0x6A4 (1700) followed immediately by `u8 maTailPad[11]`
        // (BrnDeformationState.h:83-85), so three bytes of the tail pad were clobbered on every
        // call. It read back correctly only because x64 is little-endian and the count is < 256,
        // so the low byte happened to land on the member -- the console's own reader
        // (CarState::GetSensor @0x825B3678) `lbz`s exactly this one byte.
        // ⚠️ NOT a widening ghost: CarState is an explicitly-padded POD with NO pointers and
        // `static_assert(sizeof(CarState) == 1712)` in BrnDeformationState_DeformationState.cpp,
        // so 1700 IS the host offsetof. The offset was right; the WIDTH was not.
        const s32 liNumSensors = *reinterpret_cast<const u8*>(lpcSpec + 1618);
        lpCarState->mu8NumSensors = static_cast<u8>(liNumSensors);

        // (2) per-sensor displacement copy + summed-squared-displacement accumulate.
        f32 lfScratchSumSq = 0.0f;   // v61 (the running vaddfp accumulator)
        if (liNumSensors)
        {
            char* lpcDst = lpcCarState + KU_CARSTATE_SENSOR_ARRAY;                          // a2+32 (80-byte stride)
            s32   liSensor = 0;
            s32 liRemaining = liNumSensors;
            do
            {
                // The sensor walk is BY NAME (never this+6484 / stride 432 -- X360 values). The
                // three pointers the asm loads out of the sensor record (*v8, v8[102], v8[103]) are
                // mpSpec, mpLocalSpaceSphere and mpWorldSpaceSphere; their INTERIORS (SensorSpec's
                // leading rest vector + its +40 scalar, the spheres' leading Vector4) stay
                // raw-offset because neither type's layout is homed in this TU.
                const DeformationSensor& lrSensor = maDeformationSensors[liSensor];

                const char* lpA = reinterpret_cast<const char*>(lrSensor.mpSpec);              // *v8
                const char* lpB = reinterpret_cast<const char*>(lrSensor.mpLocalSpaceSphere);  // v8[102]

                const Vector3 lDst   = *reinterpret_cast<const Vector3*>(lpcDst);           // current dst row
                const Vector3 lvA    = *reinterpret_cast<const Vector3*>(lpA);
                const Vector3 lvB    = *reinterpret_cast<const Vector3*>(lpB);

                // *(dst+32) = scalar at *(*v8 + 40).
                *reinterpret_cast<f32*>(lpcDst + 32) = *reinterpret_cast<const f32*>(lpA + 40);

                // dst+16 = (B - A) - dst   (vsubfp v12=B-A; vsubfp v0=v12-dst).
                const Vector3 lDelta = vpu::Subtract(vpu::Subtract(lvB, lvA), lDst);
                *reinterpret_cast<Vector3*>(lpcDst + 16) = lDelta;

                // dst-32 = A   (stvx128 v0, r10, r7 with r7 == -32).
                *reinterpret_cast<Vector3*>(lpcDst - 32) = lvA;

                // dst+0 = (B - A); accumulate its squared magnitude into the scratch sum.
                const Vector3 lBminusA = vpu::Subtract(lvB, lvA);
                *reinterpret_cast<Vector3*>(lpcDst) = lBminusA;
                lfScratchSumSq += vpu::MagnitudeSquared(lBminusA);

                // dst-16 = the sensor scalar vector at v8[103]. The asm stores it via
                // stvx128 v12,r8,r7 with r8 = dst+16 and r7 = -32 => (dst+16) + (-32) = dst-16.
                const char* lpC = reinterpret_cast<const char*>(lrSensor.mpWorldSpaceSphere);  // v8[103]
                *reinterpret_cast<Vector3*>(lpcDst - 16) = *reinterpret_cast<const Vector3*>(lpC);

                lpcDst += KU_CARSTATE_SENSOR_STRIDE;      // += 80
                ++liSensor;                               // console: v8 += 108 dwords (432 bytes)
                --liRemaining;
            }
            while (liRemaining);
        }

        // The accumulated scratch displacement sum. BY NAME 2026-09-06 (widening-sweep wave);
        // was `*(f32*)(lpcCarState + 1696)`. CarState::mfSummedDisplacementSquared is at exactly
        // +0x6A0 == 1696 (BrnDeformationState.h:82) and the struct is pointer-free, so this was
        // the right byte -- it is spelled by name so it STAYS the right byte.
        lpCarState->mfSummedDisplacementSquared = lfScratchSumSq;

        // (3) the attached vehicle's deformed AABB -> CarState::mDeformedBBoxMin / mDeformedBBoxMax.
        // BY NAME (the vehicle pointer: fixed 2026-08-24, deform-land wave -- the old `*(this + 6476)`
        // read used the CONSOLE offset on the HOST object and AV'd at OutputWheelData+0x67 on the
        // first OutputData frame; KU_VEHICLE_PHYSICS_PTR stays as asm provenance only).
        // ⭐ SETTLED 2026-09-23 (crash parity G17-D1, FX-DEFORM-LAT): the copy is TWO rows, not four.
        // The 2026-09-06 banner left this OPEN ("four 16-byte rows from +0x640 overlap
        // maWheelTagPoints[0..1] -- real, or one iteration too long?"). Read out of the asm, the copy
        // is not a loop at all: 0x825C1F88 `addi r9,r11,0x6D0` (source = vehicle+0x6D0 ==
        // mDeformableAABB), 0x825C1F78 `addi r10,r4,0x640` (dest), then 0x825C1FB4..0x825C1FD0 FOUR
        // 8-byte `ld/std` pairs == 32 bytes == mMin + mMax. The PS3 twin (OutputSensorState
        // @0x6F3E10) is two `lvx/stvx` at 0x6F3FA8..0x6F3FC0. The +0x660 cursor set up at
        // 0x825C1F94 belongs to the wheel loop below. So the old rows 2-3 (vehicle mOriginalAABB
        // over maWheelTagPoints[0..1]) were a PC-only overrun that step (4) happened to overwrite.
        const Vehicle::SimpleVehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();
        const CgsGeometric::AxisAlignedBox&  lrDeformedAABB = lpVehicle->GetDeformableAABB();
        // ARTIST 0x825C1FB4..0x825C1FD0 copies both full 16-byte rows.
        lpCarState->mDeformedBBoxMin = lrDeformedAABB.mMin;
        lpCarState->mDeformedBBoxMax = lrDeformedAABB.mMax;

        // (4) per-wheel CarState tag-point write. UNLIKE GetWheelTagPoints, the asm does NOT transform
        // the tag point here: it writes maTagPoints[tagIndex] (console this+0x3B10+32*idx, LOCAL)
        // with its Y LANE replaced by the wheel's position y -- the axle row sits at the wheel's
        // suspension height. The per-wheel asserts run in the asm order lpWheel, liWheel <
        // eNumWheels, lpWheelSpec, liTagPointIndex != -1; the finite-position tripwire is on the
        // WHEEL position (Wheel::GetPosition, DWARF Wheel.h:412), not the local tag point.
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            // lpWheel = SimpleVehiclePhysics::GetWheel(i) (console r30 = vehicle + 0x130 + 0xE0*i,
            // `cmplwi r30,0` @0x825C2040 -> "lpWheel" tripwire, line 0x3B8).
            const Vehicle::Wheel* lpWheel = lpVehicle->GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel));
            CGS_ASSERT_AT(lpWheel != 0, "lpWheel", CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 952);

            CGS_ASSERT_AT(liWheel < 4, "liWheel < eNumWheels", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 257);

            const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(liWheel);
            CGS_ASSERT_AT(lpWheelSpec != 0, "lpWheelSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 955);
            CGS_ASSERT_AT(lpWheelSpec->liTagPointIndex != -1, "lpWheelSpec->liTagPointIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 956);

            // Wheel::GetPosition (wheel+0x80: 0x825C20DC `addi r29,r30,0x80`, lvx128 v0 @0x825C20F0
            // and again @0x825C2210). Its finiteness is the "Invalid wheel position: ..., please
            // tell Graham D." tripwire -- a formatted-message tripwire with no side effect.
            const Vector3 lWheelPosition = lpWheel->GetPosition();
            CGS_ASSERT(vpu::IsValid(lWheelPosition), "Invalid wheel position: , please tell Graham D.");

            // maTagPoints[tagIndex] (LOCAL, NOT transformed) with the Y lane taken from the wheel.
            // ⭐⭐ Y, NOT W (crash parity G17-D1, 2026-09-23): 0x825C2214 is `vrlimi128 v127,v0,4,0`
            // (word 0x1BE4071C; vmx128.py: vD=127 vB=0 IMM=4). The vrlimi mask bits are 8=x 4=y
            // 2=z 1=w, so IMM 4 inserts the wheel's Y lane -- the same TU's UpdateSkinningOffsets
            // uses IMM 1 where the PS3 twin is vperm<0,1,2,7> (w). The PS3 twin of THIS merge is
            // 0x6F4190 `vperm v0,v31(tag),v0(wheel+128),VectorPermuteConstant<0,5,2,3>` ==
            // (tag.x, wheel.y, tag.z, tag.w), and the DWARF inline chain is Wheel::GetPosition ->
            // VecFloatRef<VectorAxisY> -> SetY<VectorAxisY>. The old `lTagPoint.w = wheel.w` kept
            // the tag's Y (axle rows ignored suspension travel) and published the wheel's W.
            // (BY NAME since 2026-09-06, glass wave: the console seat/stride +15120/32 is wrong on
            // the widened host object.)
            Vector3 lTagPoint = maTagPoints[lpWheelSpec->liTagPointIndex].GetPosition();   // lvx128 v127 @0x825C20F8
            lTagPoint.SetY(lWheelPosition.Y());                                                // vrlimi128 v127,v0,4,0 @0x825C2214
            lpCarState->maWheelTagPoints[liWheel] = lTagPoint;                             // stvx128 v127 -> +0x660+16*i @0x825C2240
        }
    }

    // ===========================================================================================
    // SendGlassUpdateEvents  @ 0x82608950   (private; called only by UpdateGlass when a pane changed)
    //
    // Build a GlassSmashOrCrackEvent for ONE pane and queue it onto BOTH output interfaces. The
    // event carries: the four world-space corner positions, the world normal, the pane's linear
    // velocity, the world transform, this car's entity id, the pane's body-part type, the new glass
    // state, the crack amount, and the per-frame "don't play smash effect" suppression flag.
    //
    // The world transform used is the attached vehicle's graphics transform
    // (SimpleVehiclePhysics::GetGraphicsVehicleTransform). Each corner is transformed to world by the
    // vehicle physics transform (vehicle +16) applied to (live control-point position +
    // GlassPaneSpec::maCornerPositionOffsets[i], spec +16/+32/+48/+64); the asm runs a vmaddfp
    // transform cascade per corner. The pane's linear velocity is copied from the car velocity vector
    // at vehicle +80. The entity id is mGlobalEntityId (+0x6718, lwz at 0x82608974), copied verbatim.
    //
    // MODELLED-vs-asm: the event payload writes hit the GlassSmashOrCrackEvent fields whose interior
    // layout is homed (BrnDeformationOutputInterface.h). The per-corner world transform reproduces
    // the asm's vmaddfp cascade through the homed TransformPoint/Add vocabulary. The crack-amount
    // shaping reproduces the asm's outer "1 - (1 - clamp)^2" form gated on the CRACKED (==1) state,
    // and ⭐ as of 2026-09-06 the INNER REMAP too: the vrsqrtefp/vrefp block is transcribed operand
    // by operand into a linear ramp of |maxDisplacement| across [unk_82FB9DF0, unk_82FB9650] ==
    // [0.001, 0.05], both read out of the image and both equal to the state machine's own two band
    // edges. The vsel (maxDispSq == 0) NaN guard is the console's and is reproduced. The queue
    // appends call the homed
    // BaseEventQueue::AddEventSafe BY NAME on the two glass queues (render-side @ +6896, entity-
    // module-side @ +15920).
    // ===========================================================================================
    void DeformableObject::SendGlassUpdateEvents(s32 liGlassPaneIndex, DeformationOutputInterface* lpOutput,
                                                 DeformationOutputInterfaceForEntityModules* lpEntityOutput)
    {
        // DWARF BrnDeformableObject.cpp:3019 / :3021 / :3036 / :3038 / :3040 / :3069 / :3074.
        const GlassPaneSpec* lpSpec = mpDeformationSpec->GetGlassPaneSpec(liGlassPaneIndex);
        GlassSmashOrCrackEvent lSmashEvent;

        lSmashEvent.mVehicleEntityId = mGlobalEntityId;
        lSmashEvent.meGlassPart = lpSpec->mePartType;
        lSmashEvent.meNewState = maGlassPaneStates[liGlassPaneIndex];
        lSmashEvent.mLinearVelocity = mVehicleBody.GetVehiclePhysics()->GetLinearVelocity();
        lSmashEvent.mTransform = mVehicleBody.GetVehiclePhysics()->GetGraphicsVehicleTransform();
        lSmashEvent.mNormal = vpu::TransformVector(lpSpec->mNormal, lSmashEvent.mTransform);
        lSmashEvent.mbDontPlaySmashEffect = mbDontPlayGlassPaneEffects;
        lSmashEvent.mfCrackAmount = 0.0f;

        VecFloat lfGreatestDispSq = vpu::GetVecFloat_Zero();
        for (s32 liCornerLoop = 0; liCornerLoop < 4; ++liCornerLoop)
        {
            Vector3 lPointPos;
            if (lpSpec->mabSkinToControlPoint[liCornerLoop])
            {
                lfGreatestDispSq = vpu::Max(lfGreatestDispSq, vpu::MagnitudeSquared(maTagPoints[lpSpec->maiPointIndex[liCornerLoop]].GetOffsetFromInitialPosition()));
                lPointPos = maTagPoints[lpSpec->maiPointIndex[liCornerLoop]].GetPosition();
            }
            else
            {
                lfGreatestDispSq = vpu::Max(lfGreatestDispSq, vpu::MagnitudeSquared(maDrivenPoints[lpSpec->maiPointIndex[liCornerLoop]].GetOffsetFromInitialPosition()));
                lPointPos = maDrivenPoints[lpSpec->maiPointIndex[liCornerLoop]].GetPosition();
            }
            lSmashEvent.maCorners[liCornerLoop] = lPointPos + lpSpec->maCornerPositionOffsets[liCornerLoop];
            lSmashEvent.maCorners[liCornerLoop] = vpu::TransformPoint(lSmashEvent.maCorners[liCornerLoop], mVehicleBody.GetVehiclePhysics()->GetTransform());
        }

        if (lSmashEvent.meNewState == E_GLASS_STATE_CRACKED)
        {
            VecFloat lvfCrackAmount = vpu::Clamp((vpu::SqrtFast(lfGreatestDispSq) - KVF_CRACK_SENSOR_DISPLACEMENT) / (KVF_SMASH_SENSOR_DISPLACEMENT - KVF_CRACK_SENSOR_DISPLACEMENT), vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());
            VecFloat lvfOneMinusCrack = vpu::GetVecFloat_One() - lvfCrackAmount;
            lSmashEvent.mfCrackAmount = vpu::GetVecFloat_One() - lvfOneMinusCrack * lvfOneMinusCrack;
        }

        lpOutput->mGlassSmashOrCrackQueue.AddEventSafe(lSmashEvent);
        lpEntityOutput->GetGlassSmashOrCrackQueue().AddEventSafe(lSmashEvent);
    }

    // =============================================================================================
    // UpdatePostPhysics @0x825DFEB0 (643; PS3 0x74BBE0, 1520) -- the post-solve sensor
    // maintenance, run per live model from DeformationManager::UpdatePostPhysics AFTER the
    // penetration solve wrote the corrected transform back. X360 flow:
    //   assert mbActive (:3110);
    //   (1) per bare sensor: world sphere = bodyTransform * local sphere (keep the radius w lane);
    //       zero the w lane of mPointDisplacement_BiggestImpulseThisFrame (the per-frame
    //       biggest-impulse magnitude reset);
    //   (2) FROZEN body: per sensor ClearNonWorldContacts (compact the car-car scratch);
    //       else: the ClearStoredContacts reset (disarm the impulse record at 100.0, zero the spy
    //       accumulators + spy id, zero the stored-contact count) -- the SAME store list the
    //       committed ClearStoredContacts walks, called here;
    //   (3) per wheel (0..3): re-seed the appended wheel sphere from the wheel's live X/Z and
    //       STREAMED Y (vrlimi mask-4 Y insert -- suspension-neutral height), lifted (0,scale/4,0)
    //       in body space, transformed by the body rows; radius = scale/2 (second vrlimi wins).
    //       The "Invalid wheel position: ... please tell Graham D." NaN screeds are tripwires;
    //   (4) mbDoSweptSphereTests: re-seed maSweptSpheres from the world spheres + the body point
    //       velocities (linVel + angVel x r, 1/60 length) -- the ResetSensors phase-3 math.
    // =============================================================================================
    void DeformableObject::UpdatePostPhysics(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpScene)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3110);   // :3110

        BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();
        const Matrix44Affine& lrT = lpVehicle->GetTransform();

        const s32 liNumSensors = GetNumSensors() - 4;

        // ---- (1) world spheres from the solved transform + biggest-impulse magnitude reset -----
        for ( s32 li = 0; li < liNumSensors; ++li )
        {
            const Vector3Plus& lrLocal = maLocalSensorSpheres[li].mData;
            Vector3Plus&       lrWorld = maWorldSensorSpheres[li].mData;

            __vector4 vWorld = __vmaddfp(lrT.xAxis.mV, __vspltw(lrLocal.mV, 0), lrT.wAxis.mV);
            vWorld = __vmaddfp(lrT.yAxis.mV, __vspltw(lrLocal.mV, 1), vWorld);
            vWorld = __vmaddfp(lrT.zAxis.mV, __vspltw(lrLocal.mV, 2), vWorld);
            lrWorld.mV = __vrlimi(vWorld, lrWorld.mV, 1, 0);
            maDeformationSensors[li].mPointDisplacement_BiggestImpulseThisFrame.mV =
                __vrlimi(maDeformationSensors[li].mPointDisplacement_BiggestImpulseThisFrame.mV, __vspltisw(0), 1, 0);
        }

        // ---- (2) contact-scratch reset ----------------------------------------------------------
        if ( lpVehicle->IsFrozen() )   // *(vp+112)
        {
            for ( s32 li = 0; li < liNumSensors; ++li )
            {
                maDeformationSensors[li].ClearNonWorldContacts();
            }
        }
        else
        {
            ClearStoredContacts();   // the identical per-sensor store list, inlined on console
        }

        // ---- (3) wheel spheres ------------------------------------------------------------------
        for ( s32 liWheel = 0; liWheel < 4; ++liWheel )
        {
            const BrnPhysics::Vehicle::Wheel& lrWheel =
                lpVehicle->GetWheel(static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel));

            // ":3151 !IsZero(...GetStreamedPosition())" + the two "Invalid wheel position" NaN
            // screeds are fire-and-continue tripwires; conditions carried, screeds omitted.
            const __vector4 vScale = __vspltw(mpDeformationSpec->GetWheelSpec(liWheel)->mScale.mV, 0);
            const __vector4 vHalf = __vcfsx(__vspltisw(1), 1);
            const __vector4 vRadius = __vmulfp(vScale, vHalf);
            const Vector3 vUp(0.0f, 1.0f, 0.0f);
            const __vector4 vLift = __vmulfp(__vmulfp(vUp.mV, vRadius), vHalf);
            const __vector4 vLocal = __vaddfp(__vrlimi(lrWheel.mPosition.mV, lrWheel.mStreamedPositionPlusTwistAmount.mV, 4, 0), vLift);
            __vector4 vWorld = __vmaddfp(lrT.xAxis.mV, __vspltw(vLocal, 0), lrT.wAxis.mV);
            vWorld = __vmaddfp(lrT.yAxis.mV, __vspltw(vLocal, 1), vWorld);
            vWorld = __vmaddfp(lrT.zAxis.mV, __vspltw(vLocal, 2), vWorld);
            maWorldSensorSpheres[liNumSensors + liWheel].mData.mV = __vrlimi(vWorld, vRadius, 1, 0);
        }

        if ( mbDoSweptSphereTests )
        {
            const f32 KF_CONSOLE_TIMESTEP = 0.016666668f;   // flt_82095EE0 splat, image-read

            const Vector3& lvCarPos     = lpVehicle->GetPosition();
            const Vector3& lvLinearVel  = lpVehicle->GetLinearVelocity();
            const Vector3& lvAngularVel = lpVehicle->GetAngularVelocity();

            for ( s32 liSphere = 0; liSphere < liNumSensors + 4; ++liSphere )
            {
                const Vector3Plus& lrSphere = maWorldSensorSpheres[liSphere].mData;

                const __vector4 vR = __vsubfp(lrSphere.mV, lvCarPos.mV);
                const __vector4 vAngular = lvAngularVel.mV;
                const __vector4 vProduct = __vmulfp(vAngular, __vpermwi(vR, 0x63));
                const __vector4 vCross = __vpermwi(__vnmsubfp(__vpermwi(vAngular, 0x63), vR, vProduct), 0x63);
                const __vector4 vPointVel = __vaddfp(vCross, lvLinearVel.mV);
                const __vector4 vSquared = __vmsum3fp(vPointVel, vPointVel);
                const __vector4 vOne = __vcfsx(__vspltisw(1), 0);
                const __vector4 vHalf = __vcfsx(__vspltisw(1), 1);
                __vector4 vReciprocal = __vrsqrtefp(vSquared);
                for (u32 step = 0; step < 2; ++step)
                {
                    const __vector4 vSquare = __vmulfp(vReciprocal, vReciprocal);
                    const __vector4 vHalfEstimate = __vmulfp(vReciprocal, vHalf);
                    vReciprocal = __vmaddfp(vHalfEstimate, __vnmsubfp(vSquared, vSquare, vOne), vReciprocal);
                }
                const __vector4 vSpeed = __vsel(__vmulfp(vSquared, vReciprocal), __vspltisw(0), __vcmpeqfp(vSquared, __vspltisw(0)));
                const __vector4 vDirection = __vmulfp(vPointVel, vReciprocal);
                const Vector3 vStep(KF_CONSOLE_TIMESTEP, 0.0f, 0.0f);
                const __vector4 vDistance = __vmulfp(vSpeed, __vspltw(vStep.mV, 0));
                const Vector3Plus lSweptPosition = lrSphere;
                const Vector3Plus lSweptVelocity(__vrlimi(vDirection, vDistance, 1, 0));
                maSweptSpheres[liSphere].Set(lSweptPosition, lSweptVelocity);
            }
        }

        (void)lpScene;   // the scene interface is carried for the detached managers' twin passes
    }

    // =================================================================================================
    // ClearVariables @ DWARF :3250 (the asm body the ctor/Prepare path runs to zero the per-frame state)
    //   Zeroes the 25-dword sphere/scratch header block, the live counts (tag/driven/IK = 0), the
    //   no-damage timer (= 100.0), the cooldown/velocity accumulators (= 0) and the four wheel->sensor
    //   sentinels (= -1). DWARF names the tail: SetZero on the angular-velocity sum, SetLastLinearVelocity,
    //   SetEntitySphereSize.
    //
    //   The asm walks 25 dwords from +6372, then per-sensor-block writes (100.0 default radius, zeroed
    //   spy/contact fields) across the 20 sensors at stride 432, then the four +26336.. = -1 sentinels.
    //   Expressed by member name below.
    // =================================================================================================
    void DeformableObject::ClearVariables()
    {
        // Live element counts -> 0 (asm: *(this+6368)=0 spec slot cleared at +6368 is mpDeformationSpec;
        // the 19216 / 25376 / 26232 zeroes are miNumTagPoints / miNumDrivenPoints / miNumIKBodyParts).
        miNumTagPoints    = 0;
        miNumDrivenPoints = 0;
        miNumIKBodyParts  = 0;

        // No-damage cooldown timer default (asm: *(_R11 - 104) = 100.0 each of the 20 sensor blocks is
        // the per-sensor default; the object-level mfNoDamageTimer is reset on the deformation path).
        mfNoDamageTimer = 100.0f;

        // Per-frame latches the asm clears (+26417 region) -> the reconstructed bounce/parity flags.
        mbHasBouncedThisFrame = 0u;
        // (no +26413 clear here: console ClearVariables @0x82608D58 never touches mbForceWheelsToDetach;
        //  the only console clear is ResetDeformation's @0x8263A63C, below.)

        // Per-sensor state reset across the 20 embedded sensors (asm: the 20-iteration stride-432 loop
        // that zeroes each sensor's accumulated impulse/spy and seeds the 100.0 default). FLAG: the
        // DeformationSensor reset is the sensor's own ClearVariables, but it is not exposed publicly on
        // the frozen sensor header, so the per-sensor field zeroing the asm inlines here is left to the
        // sensor type. The object-level state below is reset by name.

        // The four wheel->sensor map sentinels (asm: *(this+26336..26339) = -1). mau8WheelToSensorMap[4].
        mau8WheelToSensorMap[0] = 0xFFu;
        mau8WheelToSensorMap[1] = 0xFFu;
        mau8WheelToSensorMap[2] = 0xFFu;
        mau8WheelToSensorMap[3] = 0xFFu;

        // DWARF tail: accumulators / derived state reset by name (asm: vspltisw v0,0 over the cooldown
        // sum, then SetLastLinearVelocity / SetEntitySphereSize). mAngularVelocitySum is a VecFloat.
        // 0x82608DAC: the zero goes to +0x66C0 == mLastAngularVelocity. Console ClearVariables never
        // writes the +0xF40 spin accumulator (crash parity G20-D4, 2026-09-23).
        mLastAngularVelocity.mV = __vspltisw(0);
        const Vector3 lvZero(__vspltisw(0));
        const VecFloat lvfZero(__vspltisw(0));
        SetLastLinearVelocity(lvZero);
        SetEntitySphereSize(lvfZero);

        // ⭐⭐ 2026-08-15 (walls leg 8) -- THE IMPULSE-PASSER MAP ZERO, APPLIED. The PS3 out-of-line
        // ClearVariables @0x6BEEC4 runs ImpulsePasser::Construct(&mImpulsePasser): the
        // "+6372 25-dword zero" an earlier read mistook for a scratch header IS the 25-slot chain
        // map. It had been recorded here as "not yet applied" since 2026-08-14.
        // ⛔ WHY IT COULD NOT WAIT ANY LONGER: with DeformationSensor::ApplyLocalImpulse landed this
        // leg, PassOnImpulse finally runs for real -- and it dereferences mapCollidableBodies[index]
        // unconditionally (fire-and-continue past its own NULL assert, as the console does). An
        // uninitialised map is then a wild virtual call, which is exactly the access violation the
        // first live wall-contact run produced (0xC0000005 in ImpulsePasser::PassOnImpulse +0x48,
        // resolved through Burnout_PC.map).
        mImpulsePasser.Construct();

        // ⚠️ RECONCILE NOTE (2026-08-14, walls wave -- still recorded, not yet applied): the same PS3
        // body ALSO runs VehicleRigidBody::Construct(&mVehicleBody), the 20-sensor Construct loop and
        // the mLastAngularVelocity zero. Reconcile when the sensor/rigid-body Constructs land.
    }

    // =============================================================================================
    // RenderSensors @0x825E08C0 -- debug-draw every sensor sphere + the selected sensor's links. const.
    // Caller (X360 xref): DeformationDebugComponent::RenderWorld, under the 'Render deformation rig'
    // toggle (component+0x24), passing r5 = component+0x18 == miSelectedSensor.
    //
    // Rebuilt from the asm (crash parity G17-D2, 2026-09-23). The body was a no-draw stub behind a
    // stale "Debug3DImmediateRender is only forward-declared" FLAG; the renderer is homed with bodied
    // DrawBox / DrawLine. Store for store:
    //   0x825E08F0..0x825E091C  v127..v124 = the attached vehicle's transform rows (vehicle+0x10) --
    //                           GetTransform.
    //   Per sensor li < spec+0x652 (re-read every pass, 0x825E0B70):
    //     0x825E0960..0x825E09B8  L = *mpLocalSpaceSphere (sensor+0x19C); lBox = body rows with
    //                           wAxis = row1*L.y + row0*L.x + row2*L.z + row3 (in that order); r = L.w.
    //     li == liSelectedSensor (0x825E0968 `cmpw r24,r20`):
    //       0x825E09C8..0x825E0A14  for i in 0..5: n = spec->maNextSensor[i] (`lbz 0x2C(spec)`); if
    //                           n > 0: DrawLine(lBox.wAxis, *maDeformationSensors[n -
    //                           mu8NumVehicleBodies (spec+0x651)].mpWorldSpaceSphere, 0xFFFFFFFF).
    //       0x825E0A18..0x825E0A58  DrawBox((-r,-r,-r,0), (r,r,r,0), lBox, 0xFFFFFFFF).
    //     otherwise:
    //       0x825E0A5C..0x825E0A80  GetDeformationSensorSpec(li) (inline assert :201, spec+272+64*li).
    //       0x825E0AAC..0x825E0B14  d = |L.xyz - spec.mInitialOffset.xyz| (rsqrt + 2 Newton, vsel 0
    //                           when d^2 == 0).
    //       0x825E0B1C..0x825E0B44  fsel -d,0,d ; fsel 0.2-f,f,0.2 ; *5 ; *255 ; fctidz ; low byte |
    //                           0xFF000000 -- i.e. clamp(d, 0, 0.2) * 5 * 255, a blue ramp (the old
    //                           banner's "(0.2 - dist)" inverted it).
    //       0x825E0B48..0x825E0B60  DrawBox((-r,-r,-r,0), (r,r,r,0), lBox, colour).
    //   Per wheel j in 0..3 (0x825E0B7C..0x825E0C5C), colour 0xFF00FF00:
    //     W = maWorldSensorSpheres[spec+0x652 + j] (this + 16*(n+j)); lBox = body rows, wAxis = W (all
    //     four lanes); r = W.w; DrawBox((-r,-r,-r,0), (r,r,r,0), lBox, green);
    //     DrawLine(W, *maDeformationSensors[mau8WheelToSensorMap[j] (this+0x66E0)].mpWorldSpaceSphere,
    //     green).
    // Colours: console words are 0xAARRGGBB, spelled rw::RGBA(r, g, b, a) exactly as the
    // DeformationDebugComponent's own KRGBA_* table (BrnDeformationDebugComponent.cpp) does.
    // Constants (x360rd): flt_82001CC0 = 0.0, flt_82004744 = 0.2, flt_8200426C = 5.0,
    // flt_82010C20 = 255.0.
    // =============================================================================================
    void DeformableObject::RenderSensors(CgsDev::Debug3DImmediateRender* lpRender, s32 liSelectedSensor) const
    {
        const f32      KF_SENSOR_RAMP_FLOOR     = 0.0f;     // flt_82001CC0
        const f32      KF_SENSOR_RAMP_CEILING   = 0.2f;     // flt_82004744
        const f32      KF_SENSOR_RAMP_SCALE     = 5.0f;     // flt_8200426C
        const f32      KF_SENSOR_RAMP_BYTE      = 255.0f;   // flt_82010C20
        const rw::RGBA KRGBA_SELECTED_SENSOR    = rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu);   // r25 = -1
        const rw::RGBA KRGBA_WHEEL_SENSOR       = rw::RGBA(0x00u, 0xFFu, 0x00u, 0xFFu);   // 0xFF00FF00

        Matrix44Affine lBodyTransform;
        GetTransform(lBodyTransform);   // the vehicle's mTransform (vehicle+0x10 rows)

        for ( s32 li = 0; li < static_cast<s32>(mpDeformationSpec->mu8NumDeformationSensors); ++li )
        {
            const DeformationSensor& lrSensor     = maDeformationSensors[li];
            const Vector3Plus&           lrLocalSphere = lrSensor.mpLocalSpaceSphere->mData;

            Matrix44Affine lBox = lBodyTransform;
            __vector4 vPosition = __vmulfp(lBodyTransform.yAxis.mV, __vspltw(lrLocalSphere.mV, 1));
            vPosition = __vmaddfp(lBodyTransform.xAxis.mV, __vspltw(lrLocalSphere.mV, 0), vPosition);
            vPosition = __vmaddfp(lBodyTransform.zAxis.mV, __vspltw(lrLocalSphere.mV, 2), vPosition);
            lBox.wAxis.mV = __vaddfp(lBodyTransform.wAxis.mV, vPosition);
            const __vector4 vRadius = __vspltw(lrLocalSphere.mV, 3);
            const __vector4 vSign = __vslw(__vspltisw(-1), __vspltisw(-1));
            const Vector3 lBoxMin(__vrlimi(__vxor(vRadius, vSign), __vspltisw(0), 1, 0));
            const Vector3 lBoxMax(__vrlimi(vRadius, __vspltisw(0), 1, 0));

            if ( li == liSelectedSensor )
            {
                for ( s32 liLink = 0; liLink < 6; ++liLink )
                {
                    const u8 lu8NextSensor = lrSensor.mpSpec->maNextSensor[liLink];
                    if ( lu8NextSensor > 0 )
                    {
                        const DeformationSensor& lrNext =
                            maDeformationSensors[lu8NextSensor - mpDeformationSpec->mu8NumVehicleBodies];
                        const Vector3Plus& lrNextSphere = lrNext.mpWorldSpaceSphere->mData;
                        const Vector3 lNextSpherePoint(lrNextSphere.mV);
                        lpRender->DrawLine(lBox.wAxis, lNextSpherePoint, KRGBA_SELECTED_SENSOR);
                    }
                }
                lpRender->DrawBox(lBoxMin, lBoxMax, lBox, KRGBA_SELECTED_SENSOR);
            }
            else
            {
                const SensorSpec* lpSensorSpec = mpDeformationSpec->GetDeformationSensorSpec(li);
                const Vector3 lDisplacement(__vsubfp(lrLocalSphere.mV, lpSensorSpec->mInitialOffset.mV));
                const f32 lfDisplacement = vpu::Magnitude(lDisplacement);   // |0| == 0: the vsel guard
                f32 lfRamp = ( -lfDisplacement >= 0.0f ) ? KF_SENSOR_RAMP_FLOOR : lfDisplacement;   // fsel @0x825E0B24
                lfRamp = ( KF_SENSOR_RAMP_CEILING - lfRamp >= 0.0f ) ? lfRamp : KF_SENSOR_RAMP_CEILING;  // fsel @0x825E0B2C
                const u8 lu8Blue = static_cast<u8>(static_cast<s64>(lfRamp * KF_SENSOR_RAMP_SCALE * KF_SENSOR_RAMP_BYTE));
                lpRender->DrawBox(lBoxMin, lBoxMax, lBox, rw::RGBA(0x00u, 0x00u, lu8Blue, 0xFFu));   // oris 0xFF00
            }
        }

        for ( s32 lj = 0; lj < 4; ++lj )
        {
            const Vector3Plus& lrWheelSphere =
                maWorldSensorSpheres[mpDeformationSpec->mu8NumDeformationSensors + lj].mData;
            Matrix44Affine lBox = lBodyTransform;
            lBox.wAxis.mV = lrWheelSphere.mV;
            const __vector4 vRadius = __vspltw(lrWheelSphere.mV, 3);
            const __vector4 vSign = __vslw(__vspltisw(-1), __vspltisw(-1));
            const Vector3 lWheelBoxMin(__vrlimi(__vxor(vRadius, vSign), __vspltisw(0), 1, 0));
            const Vector3 lWheelBoxMax(__vrlimi(vRadius, __vspltisw(0), 1, 0));
            lpRender->DrawBox(lWheelBoxMin, lWheelBoxMax, lBox, KRGBA_WHEEL_SENSOR);

            const Vector3Plus& lrMappedSphere =
                maDeformationSensors[mau8WheelToSensorMap[lj]].mpWorldSpaceSphere->mData;
            const Vector3 lMappedSpherePoint(lrMappedSphere.mV);
            lpRender->DrawLine(lBox.wAxis, lMappedSpherePoint, KRGBA_WHEEL_SENSOR);
        }
    }

    // =================================================================================================
    // GetVehicleWorldRestitution @0x825E0C78
    //
    // ⭐⭐⭐ READ THIS BEFORE BLAMING e == 0 FOR "THE CAR SLIDES ON ITS ROOF INSTEAD OF BARREL-ROLLING"
    // (rotation-preservation sweep, 2026-09-05). THE GATE POINTS THE OTHER WAY FROM WHAT THAT STORY
    // NEEDS, AND THIS IS NOT THE ONLY RESTITUTION IN THE CRASH.
    //
    // 1. THIS FUNCTION IS THE TUMBLE-*MAKER*, NOT THE TUMBLE-KILLER, AND IT IS SHOWTIME-ONLY.
    //    restitution = (|n.y| >= 0.5f) ? 1.1f : 0.0f, and only when the showtime predicate is TRUE.
    //    A FLAT ground / roof contact (|n.y| ~ 1) is precisely the case that selects 1.1 -- a
    //    SUPER-ELASTIC bounce, which is what a Hollywood barrel roll is made of. Our build never
    //    reaches it because it never enters showtime; a car that is merely CRASHING gets the zero
    //    arm at 0x825E0CB8. ⛔ So "is e == 0 right for a car-vs-world contact while inverted?" is
    //    answered YES for this function on this path, and the missing tumble is NOT hiding here.
    //
    // 2. THERE IS A SECOND, LARGER RESTITUTION, AND IT IS NOT IN THIS FILE. The car body's normal
    //    response against the world is an rw::physics SOLVER contact, and the potential-contact
    //    builder stamps its material at 0x825A9D68..0x825A9D74:
    //        stfs f31(0x8200473C = 0.4 ), 0x174(r1)   dynamic friction
    //        stfs f30(0x82001DA0 = 0.5 ), 0x170(r1)   static friction
    //        stfs f30(0x82001DA0 = 0.5 ), 0x178(r1)   mRestitution      <-- NOT zero
    //    with per-owner overrides at 0x825A9F54 (detached wheels/parts 9/10: 0.8 / 0.8 / 0.2) and
    //    0x825A9F80 (deformable parts 6/7: 0.4 / 0.6 / 0.05). BrnPhysicsModuleBridgeFunctions.cpp
    //    :918/:1015/:1021 already stamps exactly these. ⇒ THE GROUND IS ELASTIC (e = 0.5) AND
    //    FRICTIONAL (mu 0.4-0.5) AT THE SOLVER, even while the deformation-sensor impulse path runs
    //    at e == 0. The two are different mechanisms on the same collision; do not quote one as
    //    "the console's restitution rule" for the other.
    //
    // 3. AND THERE IS A TANGENTIAL TERM THAT CONVERTS SLIDE INTO SPIN, INSIDE ApplySensorImpulse
    //    @0x826078B0 -- the classic Coulomb form, applied DIRECTLY to the rigid body:
    //        0x82608070  vmsum3fp128 v12, v_rel, n          ; v_rel . n
    //        0x82608078  vsubfp128   v123, v_rel, n(v_rel.n) ; the tangent
    //        0x82608088  vcmpgefp    |v_t|^2 >= 1e-4         ; below eps -> NO impulse at all
    //        0x826081A4  saturate(|v_t| / 1.0)
    //        0x826081B8  * the MODE SCALE  ->  0x826081C0 GetImpulsesFromLocalImpulse
    //        0x8260821C  AddWorldSpaceImpulse
    //        0x82608230  AddWorldSpaceAngularImpulse        <-- the spin deposit
    //        0x826082C0  AddLocalForce (-v_t * physics+0xE0 * 0.9, WORLD contacts only)
    //    MODE SCALE, gated on VehiclePhysics::mbIsCrashing (+0x710, writers SetCrashing
    //    @0x825D990C / ClearCrashing @0x825B8EAC) and on contact+0xB8 (1 == world):
    //        not crashing            -> 0.0   (a world contact deposits NOTHING outside a crash)
    //        crashing, world         -> 5.0
    //        crashing, car-car       -> 20.0  (only when the other car is crashing too; else 0.0)
    //    ⚠️⚠️ THIS PATH DOES NOT GO THROUGH ImpulsePasser, so it is INVISIBLE to the
    //    [crash-response] arrive census, which watches RecievePassedOnImpulse only. Every "the
    //    contacts deposit X" number this campaign has published counts the passed-on chain and
    //    NOT this. The residual it would explain is already on the ledger: over the contact frames
    //    of mwK_h230_s60 the observed dW_roll runs ~+0.2 rad/s per frame ABOVE what the arriving
    //    deposits predict (f683 +0.046 predicted / +0.280 observed, f684 +0.060 / +0.291,
    //    f685 +0.132 / +0.338). Instrument AddWorldSpaceAngularImpulse before theorising further.
    //
    // 4. NO ANGULAR RESTITUTION EXISTS ANYWHERE ON THE CHAIN. Every angular deposit is a bare cross
    //    product: GetImpulsesFromLocalImpulse @0x825A1A80 is vpermwi/vmulfp/vnmsubfp/vpermwi == r x J
    //    and nothing else, and AddWorldSpaceAngularImpulse @0x825BEAA8 is a NaN assert plus
    //    `lvx128 this+0x110 ; vaddfp128` -- a plain accumulate, no scale, no clamp.
    //
    // ⛔ lbUseNormalScaledFriction IS DEAD IN *BOTH* PATHS, not just the world one: ApplySensorImpulse
    //    saves r3/r4/r5/r6/r7 across its `bl memcpy @0x8260790C` and NEVER saves r8, which memcpy then
    //    clobbers. So `li r8,1 @0x82625150` in the car-car sibling is equally dead. The real
    //    world/car-car discriminator is contact+0xB8.
    //
    // Combined restitution for a vehicle-vs-WORLD contact. The asm consults the virtual showtime-style
    // predicate on this car's physics body (mVehicleBody.GetVehiclePhysics(), vtable slot +16 -- the
    // same predicate ApplyCarCarImpulse gates its bounce shaping on). If the predicate is FALSE the
    // restitution is zero. If TRUE it takes |lContact.mNormal.y| (vandc sign-clear of the splatted
    // word-1 lane), and returns ZERO when that abs-Y is BELOW the rodata threshold, else the rodata
    // restitution vector (asm: vcmpgefp threshold then vnot+vsel -> select(value,0, absY < thresh)
    // = ZERO where absY < thresh).
    // Body hint (BrnDeformableObject.cpp:3371): VehicleRigidBody::GetVehiclePhysics, Abs<VectorAxisY>,
    // GetVecFloat_Zero, CompLessThan, Select. The VMX is de-SIMD'd to scalar per project convention.
    // =================================================================================================
    VecFloat DeformableObject::GetVehicleWorldRestitution(const StoredImpulseContact& lContact) const
    {
        // The showtime predicate on this car's physics body, through the race-car downcast guard.
        // ⭐ CORRECTED 2026-09-05: this called IsPlayerVehicleActuallyInShowtime(), which is vtable
        // slot +0x14 (@0x827E42B0, a bare `lbz r3,0x140C(r3)`). The console dispatches slot +0x10 --
        // read out of the image here, not inferred:
        //     0x825E0C90  lwz   r3, 0x194C(r4)     ; the RaceCarPhysics*
        //     0x825E0C98  lwz   r11, 0(r3)         ; its vtable
        //     0x825E0C9C  lwz   r11, 0x10(r11)     ; <-- SLOT +0x10
        //     0x825E0CA4  bctrl
        // and +0x10 on RaceCarPhysics' concrete table (0x820D1034) is IsPlayerVehicleInShowtime
        // @0x825D7B68, the THREE-term predicate (mbPlayerCarInShowtime && !mbDisableShowtime &&
        // mfTimeUntilPush <= 0), not the bare flag. The loose predicate let the super-elastic 1.1
        // arm fire in windows the console excludes. (BrnDeformableObject.cpp's two car-car sites
        // still spell the +0x14 name; they are NOT changed here because their own dispatch offsets
        // have not been read out of the image -- do that before touching them.)
        // DWARF BrnDeformableObject.cpp (GetVehicleWorldRestitution): VehicleRigidBody::GetVehiclePhysics, Abs<VectorAxisY>,
        // GetVecFloat_Zero, CompLessThan, Select. ARTIST 0x825E0C90 dispatches the slot-+0x10 virtual straight on the body's
        // VehiclePhysics (no downcast, no null test); 0x825E0CD4..0x825E0CFC is Select(CompLessThan(Abs(normal.Y()), threshold),
        // value, zero): vandc against the sign mask, vcmpgefp + vnot, vsel.
        if (!mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime())
            return vpu::GetVecFloat_Zero();
        return vpu::Select(vpu::CompLessThan(vpu::Abs(lContact.mNormal.Y()), KVF_Y_COMPONENT_BIG_BOUNCE_MIN),
                           vpu::GetVecFloat_Zero(), KVF_SHOWTIME_RESTITUTION);
    }

    // ===========================================================================================
    // OutputWheelData  @ 0x82608E28
    //
    // Serialise the four wheels' world transforms + physical state into one entry of a
    // DeformationOutputInterfaceForEntityModules (lpOutEM). For each of the four wheels:
    //   - if the wheel is in the "detached" physical state (sensor/part state byte == 2) and a
    //     detached-wheel record exists for it (the asm's sub_825E8308 lookup against the wheel
    //     manager), build the wheel's world transform from that detached record's position;
    //   - otherwise build it from the attached vehicle's live wheel transform
    //     (SimpleVehiclePhysics::GetWheelsWorldTransfrom(wheel, applySteer)) plus the wheel's
    //     body-point velocity and spin (row0 * mIntegrationVariables.x);
    //   - a DETACHED wheel (only) folds its distance + radius into the running entity-sphere-size
    //     bound; both arms stamp the per-wheel state block.
    // Finally it bounds-checks the entity sphere size + the output entry count (non-gating
    // tripwires), writes the per-wheel volume id, copies the assembled WheelPhysicalStates block
    // into the output entry (WheelPhysicalStates::operator=), and bumps the entry count.
    //
    // STATUS (2026-09-23, crash parity G18-D1/D2): the old "FLAG (PARTIAL)" banner is retired. The
    // Hex-Rays text carries the "local variable allocation has failed" marker, so this body is read
    // off the ASSEMBLY: the detached-record path (sub_825E8308 == DetachedWheelManager::GetWheel)
    // landed 2026-09-02, WheelPhysicalStates and the entity-module interface are homed and written
    // by name, and the live arm now publishes all six rows of its 0x60-byte entry (transform,
    // body-point velocity, spin) plus both flags -- with no sphere fold, as on the console.
    // ===========================================================================================
    void DeformableObject::OutputWheelData(s32 /*liWheelIndex*/,
                                           DeformationOutputInterfaceForEntityModules* lpOutEM,
                                           DetachedWheelManager* lpWheelMgr)
    {
        // BY NAME (fixed 2026-08-24, deform-land wave): the old `*(this + 6476)` read used the
        // CONSOLE offset on the HOST object -- every pointer above the seat widens on x64, so it
        // dereferenced garbage. BOOT-MEASURED: first OutputData frame AV'd at OutputWheelData+0x67
        // (fault 0x123587, event log -> map). KU_VEHICLE_PHYSICS_PTR stays as asm provenance only.
        // (2026-08-25: the raw lpcThis/lpcVehicle views are gone with the by-name wheel walk.)
        Vehicle::SimpleVehiclePhysics* lpSimple =
            reinterpret_cast<Vehicle::SimpleVehiclePhysics*>(mVehicleBody.GetVehiclePhysics());

        // The wheel detach flag the asm reads once before the loop (*(spec+112) == -1).
        const char* lpcSpec  = reinterpret_cast<const char*>(mpDeformationSpec);
        const bool  lbApplySteer = (*reinterpret_cast<const s32*>(lpcSpec + 112) == -1);

        // ⭐⭐ CORRECTED 2026-08-24 (deform-land wave; BOOT-MEASURED -- the old model fired the
        // sphere-size tripwire 799 times in one run). The running bound v127 is NOT a scalar
        // seeded from zero and folded with |wheel WORLD position| (a coordinate magnitude, ~3000 m
        // in Paradise City): the asm SEEDS it from this car's OWN entity radius
        // (this+0x66D0 == mLastLinearVelocityPlusEntityRadius, w lane), folds per-wheel
        // DISTANCE-FROM-VEHICLE + radius exactly like UpdateAndOutputJointStates' detached-part
        // fold (the same vaddfp/vcmpgtfp/vmaxfp/vsel cascade @0x8260914C..0x8260915C), and at the
        // tail min-clamps + stores it BACK INTO THE MEMBER (vrlimi mask 1 @0x8260919C ->
        // stvx this+0x66D0) before asserting THE MEMBER.
        f32 lfEntitySphereSize = mLastLinearVelocityPlusEntityRadius.mV.v[3];

        // The assembled per-wheel state block (the stack WheelPhysicalStates the asm copies out
        // with operator= at the tail). The console seeds only the eight flag bytes
        // (0x82608EA8/0x82608EAC `stw r29(0)` -> mabWheelExists / mabWheelAttached); the rows of a
        // detached wheel whose record was reclaimed stay whatever the stack held. The PC zero-fills
        // the whole block -- a deterministic instance of that indeterminate content.
        WheelPhysicalStates lWheelStates;
        std::memset(&lWheelStates, 0, sizeof(lWheelStates));

        // Per-wheel transform assembly (the do/while over the four wheels; the asm walks
        // `vehicle + 304 + 224*wheel` and tests the detached discriminator at +215 from the
        // per-wheel base -- i.e. maWheels[wheel].mu8State: SimpleVehiclePhysics' console
        // wheel array is at +0x130 stride 0xE0 and the state byte is Wheel+0xD7, all three
        // pinned in BrnSimpleVehiclePhysics.h's X360Layout table).
        //
        // ⭐⭐ BY NAME (wheel-blank regression fix, 2026-08-25). The old transcription kept
        // the RAW CONSOLE walk on the HOST object -- the same defect class this function's
        // own vehicle-pointer read was fixed for on 08-24, one paragraph up: the host Wheel
        // carries a widened pointer at +0xD0, so BOTH the stride (224 -> host sizeof(Wheel))
        // AND the state byte's offset moved, and `vehicle+304+224*w+215` read GARBAGE. A
        // garbage byte that happens to read 2 classifies the wheel DETACHED, skips the live
        // arm, and publishes an all-zero row -- which the L3 readback then copies over the
        // real wheel pose: the car renders WHEEL-LESS. This is exactly how the user-visible
        // "no tyres while driving" regression escaped the 08-24 wave's own fix -- that wave
        // fixed the zero-SEEDED block but left the discriminator read raw, so whether a
        // wheel published depended on uninitialised host bytes that flip once the car is
        // driving. (The boot [carrender] snapshot passes because the stand-in pose owns the
        // wheels before the deformation entries exist.)
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            const u8 lu8WheelPhysState =
                lpSimple->GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel))->mu8State;

            if (lu8WheelPhysState == 2)
            {
                // ---- DETACHED arm, LANDED 2026-09-02 (deform close-out wave) ----
                // 0x82608F74  bl sub_825E8308 == DetachedWheelManager::GetWheel(EntityId, liWheel)
                //   (r4 = the handling id's entity word, r5 = the wheel index; the callee matches
                //   owner byte, entity index AND the packed part index == wheel index).
                // 0x82608FDC..0x82608FFC  the record's four render-transform rows -> the output row
                //   (+0x00..+0x30), rec+0x60 mLinearVelocity -> +0x40, a zero vector -> +0x50.
                // 0x82609000..0x826090D0  wheels 0 and 2 (the LEFT pair) are pre-multiplied by
                //   lInverseX (DWARF :3445) == diag(-1, 1, -1) with a zero translation row, i.e.
                //   (-xAxis, yAxis, -zAxis, wAxis): the wheel mesh is authored for the right side.
                // 0x82609114 / 0x82609118  stb 1,-4 ; stb 0,0  ->  exists = 1, attached = 0.
                // 0x826090D4..0x82609154  |rec pos - car pos| (vrsqrtefp + two Newton steps,
                //   zero-guarded) ; radius = rec+0x7C ; if (dist <= KVF_MAX) size = max(size,
                //   dist + radius) -- the loop's ONLY sphere fold (the live arm has none, G18-D2).
                // r4 = the high dword of the handling id (RigidBodyId::GetEntityId, DWARF :3442).
                CgsSceneManager::EntityId lVehicleEntityId;
                lVehicleEntityId = static_cast<u32>(static_cast<u64>(mHandlingBodyID) >> 32);
                const PhysicalWheel* lpPhysWheel = lpWheelMgr->GetWheel(lVehicleEntityId, liWheel);   // :3442
                if (lpPhysWheel != 0)
                {
                    Matrix44Affine lWheelTransform = *lpPhysWheel->GetRenderTransform();
                    if (liWheel == 0 || liWheel == 2)
                    {
                        // ARTIST 0x82609070..0x826090D0: retain the zero
                        // products and fused adds, including W and translation.
                        const __vector4 x = lWheelTransform.xAxis.mV;
                        const __vector4 y = lWheelTransform.yAxis.mV;
                        const __vector4 z = lWheelTransform.zAxis.mV;
                        const __vector4 w = lWheelTransform.wAxis.mV;
                        const __vector4 zero = __vspltisw(0);
                        const __vector4 one = __vcfsx(__vspltisw(1), 0);
                        const __vector4 negOne = __vcfsx(__vspltisw(-1), 0);
                        __vector4 rx = __vmulfp(negOne, x);
                        __vector4 ry = __vmulfp(zero, x);
                        __vector4 rz = __vmulfp(zero, x);
                        __vector4 rw = __vmaddfp(zero, x, w);
                        rx = __vmaddfp(zero, y, rx);
                        ry = __vmaddfp(one, y, ry);
                        rz = __vmaddfp(zero, y, rz);
                        rw = __vmaddfp(zero, y, rw);
                        lWheelTransform.xAxis.mV = __vmaddfp(zero, z, rx);
                        lWheelTransform.yAxis.mV = __vmaddfp(zero, z, ry);
                        lWheelTransform.zAxis.mV = __vmaddfp(negOne, z, rz);
                        lWheelTransform.wAxis.mV = __vmaddfp(zero, z, rw);
                    }
                    lWheelStates.maStates[liWheel].mWorldSpaceTransform       = lWheelTransform;
                    lWheelStates.maStates[liWheel].mWorldSpaceVelocity        = lpPhysWheel->GetLinearVelocity();
                    lWheelStates.maStates[liWheel].mWorldSpaceAngularVelocity.mV = __vspltisw(0);
                    lWheelStates.mabWheelExists[liWheel]   = true;    // stb 1, -4
                    lWheelStates.mabWheelAttached[liWheel] = false;   // stb 0,  0

                    const Vector3 lToWheel = vpu::Subtract(lpPhysWheel->GetRenderTransform()->Pos(),
                                                           lpSimple->GetTransform().Pos());
                    const f32 lfDist = vpu::Magnitude(lToWheel);
                    if (lfDist <= KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x)
                    {
                        const f32 lfReach = lfDist + lpPhysWheel->GetRadius();
                        if (lfReach > lfEntitySphereSize)
                        {
                            lfEntitySphereSize = lfReach;
                        }
                    }
                }
                // No record (the slot was reclaimed): the row stays zero-seeded, exists = 0 --
                // the console leaves the block's seed too (0x82608F7C beq -> loc_82609160).
            }
            else
            {
                // Live: the attached vehicle's world wheel transform (homed call).
                const Matrix44Affine lWheelTransform =
                    lpSimple->GetWheelsWorldTransfrom(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel), lbApplySteer);

                // ⭐ THE LIVE WHEEL ROW IS WRITTEN NOW (2026-08-24, deform-land wave;
                // BOOT-MEASURED: with the block left zero-seeded, the newly-live readback L3
                // published zero transforms + exists=0 over UpdatePhysicsState's good wheel
                // poses and the car rendered WHEEL-LESS). 2026-09-02 (traffic-deformation wave):
                // BY NAME, now that WheelPhysicalStates is homed -- and the SECOND byte the
                // console's live arm writes is restored (the old raw-offset transcription wrote
                // only the exists byte; TrafficEntityModule::ProcessDeformationData reads
                // "exists && !attached" as a torn-off wheel and marks the car FATALLY CRASHING).
                //
                // ⭐ The whole 0x60-byte entry, store for store (crash parity G18-D1, 2026-09-23;
                // r31 = block + 0x60*w + 0x20, r28 = &maWheels[w], r23 = 0xA0):
                //     0x82608F3C..0x82608F4C  the four transform rows       -> entry+0x00..+0x30
                //     0x82608F38 lvx128 v13 = wheel+0xA0 (mBodyPointVelocity)
                //     0x82608F50 stvx128 v13                                -> entry+0x40
                //     0x82608F30/34 lvx128 wheel+0x30 (mIntegrationVariables) ; vspltw 0
                //     0x82608F48 vmulfp128 v0 = row0 * splat(x)  (all four lanes)
                //     0x82608F54 stvx128 v0                                 -> entry+0x50
                //     0x82608F58  stb r24, -4(r10)   mabWheelExists[w]   = 1
                //     0x82608F5C  stb r24,  0(r10)   mabWheelAttached[w] = 1
                // The two velocity rows used to stay at the memset zero under a 'remaining
                // per-wheel scalars stay zero-seeded until the interior is homed' FLAG -- stale
                // once WheelPhysicalStates and Wheel were both named. The angular row is the
                // inlined Wheel::GetAngularVelocity (the spin rate, mIntegrationVariables.x, as a
                // splat -- DWARF :3424 scope) times the wheel's world X axis (vpu::operator*).
                // PS3 twin 0x77781C: `lvx v0,wheel,48 ; vspltw 0 ; vmaddfp row0*splat+0` -> +0x50,
                // `lvx v0,wheel,160` -> +0x40.
                const Vehicle::Wheel* lpWheel = lpSimple->GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel));
                // ARTIST 0x82608F30..0x82608F54: splat spin X and multiply all four lanes.
                const __vector4 lvWheelSpin = __vspltw(lpWheel->mIntegrationVariables.mV, 0);
                lWheelStates.maStates[liWheel].mWorldSpaceTransform       = lWheelTransform;
                lWheelStates.maStates[liWheel].mWorldSpaceVelocity        = lpWheel->mBodyPointVelocity;
                lWheelStates.maStates[liWheel].mWorldSpaceAngularVelocity.mV = __vmulfp(lWheelTransform.xAxis.mV, lvWheelSpin);
                lWheelStates.mabWheelExists[liWheel]   = true;
                lWheelStates.mabWheelAttached[liWheel] = true;

                // ⛔ NO entity-sphere fold on this arm (crash parity G18-D2, 2026-09-23). The live
                // arm ends `b loc_82609160` @0x82608F60 -- the loop increment -- without naming
                // v127 (the running sphere size); the ONLY v127 update in the loop is the detached
                // arm's vaddfp/vcmpgtfp/vmaxfp128/vsel cascade @0x8260914C..0x8260915C. PS3
                // 0x77781C agrees (its live arm never writes v31), and the DWARF scopes the
                // distance locals (lCarToWheelVec, lvfWheelDistance, lIsTooFarAway :3464-:3468)
                // inside the detached-wheel scope only. The PC used to fold |wheel - car| here.
            }
        }

        // Tail: min-clamp + store the member's w lane (vminfp @0x8260917C; vrlimi mask 1 +
        // stvx this+0x66D0 @0x8260919C..0x826091A8), then the bounds tripwire ON THE MEMBER.
        // ⭐ KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE (unk_82FB8070) = splat(100.0), static-init
        // writer @0x82C5D660 -- the old "un-recovered rodata" flag is retired.
        if (lfEntitySphereSize > KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x)
        {
            lfEntitySphereSize = KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x;
        }
        mLastLinearVelocityPlusEntityRadius.SetPlus(lfEntitySphereSize);
        CGS_ASSERT_AT(lfEntitySphereSize <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x + 1.0f),
                   "GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3479);

        // Write into the entity-module output interface entry BY NAME (2026-08-24: the interface
        // interior is homed now; the console offsets the asm indexes with are recorded in the
        // KU_EM_* constants above as provenance).
        const u32 luEntry = lpOutEM->GetNumEntries();

        // muNumEntries < KU_MAX_DEFORMATION_MODELS (non-gating tripwire).
        CGS_ASSERT_AT(luEntry < KU_EM_MAX_ENTRIES, "muNumEntries < KU_MAX_DEFORMATION_MODELS", CGS_ARTIST_BRNDEFORMATIONOUTPUTINTERFACE_H_FILE, 593);

        // Volume id: maBaseIDs[n] = the handling-body VolumeInstanceId with the low 32 bits
        // cleared -- asm 0x826091EC `ld r11, 0x6710(this)` (mHandlingBodyID) then 0x826091F4
        // `clrrdi r31, r11, 32` (keep only the entity word in the high dword) then the stdx.
        // ⭐ CORRECTED 2026-08-24 (deform-land wave): the old FLAG placeholder stored
        // mu16DeformableObjectIndex here, whose entity-owner byte is 0 -- the readback's L3 leg
        // (owner byte must be E_ENTITYTYPE_RACECAR == 1) would have rejected every entry.
        lpOutEM->SetBaseId(luEntry,
                           GetHandlingBodyVolumeInstanceId().muId
                               & CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_MASK);

        // Wheel state: a3[100*n+60] = the assembled WheelPhysicalStates block (homed operator=).
        *reinterpret_cast<WheelPhysicalStates*>(lpOutEM->GetWheelStateSlot(luEntry)) = lWheelStates;

        // ++muNumEntries.
        lpOutEM->SetNumEntries(luEntry + 1u);
    }

    // ===========================================================================================
    // RefreshEntitySphereSizeFromVehicleExtent  (console-INLINE slice of DeformationManager::
    // OutputData @0x826225D8, pass-2 preamble 0x82622A64..0x82622AC8; landed 2026-08-24,
    // deform-land wave -- this store was previously a SILENT DROP behind the "folded into
    // OutputWheelData" comment, which OutputWheelData's body never actually carried.)
    //
    // The asm: load the attached vehicle's half-extent vector (vehicle + 1696 ==
    // SimpleVehiclePhysics::mHalfExtent), compute its magnitude with the zero-guarded
    // rsqrt-Newton idiom (vmsum3fp / vrsqrtefp / two refines / vsel 0), and merge ONLY the w
    // lane into mLastLinearVelocityPlusEntityRadius (vrlimi128 v8, v0, 1, 0) -- i.e. the
    // entity sphere-size seed is |halfExtent| and the xyz (last linear velocity) lanes are
    // untouched.
    // ===========================================================================================
    void DeformableObject::RefreshEntitySphereSizeFromVehicleExtent()
    {
        const Vehicle::SimpleVehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();
        const f32 lfRadius = vpu::Magnitude(lpVehicle->GetHalfExtent());   // zero-guard folded (|0| == 0)
        mLastLinearVelocityPlusEntityRadius.SetPlus(lfRadius);
    }

    // =================================================================================================
    // DoBodyPartWorldContactGeneration @0x82609278 (384 insns) -- TRANSCRIBED CALL-FOR-CALL 2026-08-27.
    //
    // Generate the world contacts for this car's DETACHED and HINGED body parts against the cached
    // collision triangles, and register one ContactGenList entry per emitted primitive list so
    // VehicleManager::EndPartContactGeneration can harvest the results.
    //
    // Argument mapping read from the raw asm prologue (0x82609298..0x826092D8), NOT the pseudocode
    // (which is flagged "local variable allocation has failed" and invents 26 int parameters):
    //     r3  this                r4 -> r29     lpTriCache      r5 -> arg_24  lpGenList
    //     r6  -> arg_2C  lpGen    r7 -> arg_34  lpProducer      r9 -> arg_44  luResultListTag
    //     r8  -> arg_3C  lpPartMgr (the pool fetch at 0x82609408 loads it back)
    //     r10 -> arg_4C  lpAlloc
    //
    // TWO CONSTANTS AND A BRANCH THAT MATTER MORE THAN THEY LOOK -- the CONTACT PADDING BAND.
    // The console does NOT collide the part's bare bounding box. It measures the box's SMALLEST
    // half-extent and pads the primitive by an amount that is LARGER when the box is SMALLER:
    //     0x826095E0..0x826095FC  v127 = min(box.mDimensionsAndFatness.x, .y, .z)   (three vspltw +
    //                             two vminfp -- the three half-extent lanes, reduced)
    //     0x8260962C              vcmpgtfp128. v127 > splat(0.15)  ->  r29, the "fat box" flag
    //     0x826096B8..0x826096D4  fat  -> padding = min(smallest half-extent, 0.5)
    //                             thin -> padding = 0.5                (fmr f1, f31)
    // ⭐⭐ CONSEQUENCE, stated because the next wave would otherwise re-derive it the expensive
    // way: a DEGENERATE part box -- and every part's box is degenerate today, sitting on the 0.05 half
    // floor because PhysicalBodyPart::CalculateSkinnedPoint is still a placeholder -- is handed to the
    // collider with a 0.5 m pad, i.e. an effective ~0.55 m test region, not 0.087 m. The console's own
    // code carries the guard against a small primitive tunnelling, and it is inversely gated on the box
    // size. So the placeholder skin data does NOT gate this chain, and a part that still falls after
    // this commit is NOT explained by its box being small. That is what makes the measurement
    // discriminating, and it is why this wave landed contact generation before the skinning.
    // (The three floats are byte-verified image constants: flt_820047C8 == 0.05 -- the HINGED pad,
    //  flt_82094574 == 0.15 -- the fat threshold, flt_82001DA0 == 0.5 -- the pad ceiling. The last is
    //  the same literal this file's own KF_WORLD_RESTITUTION_NORMAL_Y_THRESHOLD already recovered.)
    //
    // The two static splat vectors the compare uses (unk_82FBA260 == 0.5, unk_82FBA270 == 0.15) are
    // lazily built on first use behind the bit flags in dword_82FBA254. That is a pure compiler
    // materialisation of two constants, not behaviour, so it is spelled as the constants.
    // =================================================================================================
    void DeformableObject::DoBodyPartWorldContactGeneration(const InTriangleCacheInterface* lpTriCache,
                                                            ContactGenList* lpGenList,
                                                            CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
                                                            CgsMemory::SimpleDataStreamProducer* lpProducer,
                                                            const DetachedPartManager* lpPartMgr,
                                                            u32 luResultListTag,
                                                            CgsMemory::LinearMalloc* lpAlloc) const
    {
        typedef CgsSceneManager::CgsCollision::PrimitivePairListBuilder PrimitivePairListBuilder;
        typedef CgsSceneManager::CgsCollision::TriangleList             TriangleList;

        // asm 0x826092D0/0x826092F8: the whole routine is gated on mi16NumPhysicalParts != 0.
        const s16 li16NumPhysicalParts = GetNumPhysicalParts();
        const s16 li16NumHingedParts   = GetNumHingedParts();
        if (li16NumPhysicalParts == 0)
        {
            return;
        }

        // ---- the two scene ids the ContactGenList entries are keyed on ----------------------------
        // asm 0x826092FC..0x82609358. The first EntityId::Set(0,0,0) is the WORLD side and is stashed
        // as var_140; the second re-Sets the same stack id to this car's DEFORMABLE-PART owner and is
        // stashed as var_138. Both are widened into a VolumeInstanceId by shifting the 32-bit entity
        // word into the HIGH dword (`extldi r10,r10,64,32`), which is the packing
        // CgsVolumeInstanceId.h documents (KU_ENTITY_ID_START_INDEX == 32).
        // NOTE: the packing/unpacking type is CgsSceneManager::EntityId (Set/GetOwner/
        // GetEntityIndex live there); the tree's unqualified ::EntityId is the bare 32-bit storage
        // word the ContactGenList and the model members carry. They convert both ways by value.
        CgsSceneManager::EntityId lWorldEntityId;
        lWorldEntityId.Set(0u, 0u, 0u);
        CgsSceneManager::VolumeInstanceId lWorldVolumeInstanceId;
        lWorldVolumeInstanceId.muId = static_cast<u64>(static_cast<u32>(lWorldEntityId)) << 32;

        // ⭐⭐⭐ SOURCE CORRECTED 2026-09-05 (detach wave) -- THIS IS mHandlingBodyID, NOT
        // mGlobalEntityId, AND THE DIFFERENCE CRASHES THE GAME.
        // Every entity word this function derives comes from console +0x6710 == 26384 ==
        // mHandlingBodyID, read as an 8-byte `ld` whose HIGH dword is the entity word:
        //     0x82609314  ld     r11, 0x6710(r20)    ; the 8-byte handling-body id
        //     0x82609320  srdi   r11, r11, 32        ; -> the entity word
        //     0x82609334  srwi   r10, r11, 24        ; -> GetOwner()          (the 1 -> 6 / else 7 map)
        //     0x82609338  extrwi r5,  r11, 14,8      ; -> GetEntityIndex()
        //   ...and again, verbatim, for the hinged block's TRIANGLE-CACHE SLOT:
        //     0x8260977C  ld     r11, 0x6710(r20)
        //     0x82609784  srdi   r11, r11, 32
        //     0x82609788  extrwi r31, r11, 14,8      ; -> the slot handed to GetNumCachedTriangleBatches
        // +26392 (mGlobalEntityId) is never loaded anywhere in this function's 384 instructions.
        // ⛔ WHY IT MATTERS, MEASURED: the two ids are NOT interchangeable. mHandlingBodyID's entity
        // index is the PHYSICS-BODY index -- race cars 0..7, traffic 8.., which is exactly the
        // triangle-cache slot numbering VehicleManager::AddRaceCarTractionLineTests (slot == liCar)
        // and PhysicalTrafficManager::AddTrafficTractionLineTests (slot == i + 8) already use.
        // mGlobalEntityId's index is the WORLD entity index: the traffic cars in run hinge_A1
        // carried global ids 0x02064000 / 0x02070000 / 0x02090000, whose (>>10)&0x3FFF indices are
        // 400 / 448 / 576 -- and TriangleCacheManager::Prepare allocates exactly
        // KU_MAX_CACHED_OBJECTS == 298 CacheSlots. So those three reads land 102, 150 and 278 slots
        // PAST the end of mpaCachedObjectSlots; miIndexIntoTriangleCache came back as heap garbage and
        // TriangleList::ValidateTriangles walked a wild Triangle4* -- measured, a hard
        // EXCEPTION_ACCESS_VIOLATION reading (Triangle4*)0x2CC6F8BF50 + 0x90 (&mValidMasks) in
        // CgsGeometric::Triangle4::AssertIsValid, from exactly this call site.
        // ⚠️ IT WAS LATENT, NOT NEW: the hinged block is gated on the builder having primitives, and
        // until DeformableObject::CheckForDetachment started passing the console's own lbHinge
        // (same wave, BrnDeformableObject_Detach.cpp) NO PART HAD EVER BEEN HINGED in this build,
        // so this code had never run. The two ContactGenList keys above it were wrong all along --
        // silently, because a mis-keyed entry only loses a harvest.
        const CgsSceneManager::EntityId lHandlingEntityId = mHandlingBodyID.GetEntityId();
        // asm: `srwi r10, r11, 24` then `cmplwi 1` -- owner 1 (RACECAR) maps to the RACECAR
        // deformable-part owner 6, anything else (traffic) to 7.
        const u32 luDeformablePartOwner =
            (lHandlingEntityId.GetOwner() == KU_ENTITY_OWNER_RACECAR)
                ? KU_ENTITY_OWNER_RACECAR_DEFORMABLE_PART
                : KU_ENTITY_OWNER_TRAFFIC_DEFORMABLE_PART;
        CgsSceneManager::EntityId lDeformablePartEntityId;
        lDeformablePartEntityId.Set(luDeformablePartOwner, lHandlingEntityId.GetEntityIndex(), 0u);
        CgsSceneManager::VolumeInstanceId lDeformablePartVolumeInstanceId;
        lDeformablePartVolumeInstanceId.muId = static_cast<u64>(static_cast<u32>(lDeformablePartEntityId)) << 32;

        // ---- the HINGED parts' shared builder -----------------------------------------------------
        // asm 0x8260935C/0x82609378: Construct always, Prepare only when there is at least one hinged
        // part, sized by mi16NumHingedParts.
        PrimitivePairListBuilder lHingedPartBuilder;
        lHingedPartBuilder.Construct();
        if (li16NumHingedParts > 0)
        {
            lHingedPartBuilder.Prepare(lpAlloc, static_cast<u16>(li16NumHingedParts));
        }

        // ---- per physical part (asm 0x82609404..0x82609764) ---------------------------------------
        for (s32 liPart = 0; liPart < li16NumPhysicalParts; ++liPart)
        {
            // `lbz r4, 0x667C(this + i)` == mau8PhysicalBodyPartPoolIndex[i], fetched through the
            // manager (its one member mPartPool sits at +0, which is why the console passes the
            // MANAGER address as the pool's `this` -- the GetPartFromIndex inline-forward the
            // DetachedPartManager header documents).
            const PhysicalBodyPart* lpCurrentPart =
                lpPartMgr->GetPartFromIndex(mau8PhysicalBodyPartPoolIndex[liPart]);

            // WARNING: asm 0x8260941C reads `lbz r11, 0x1E6(part)` and SKIPS when it is set. +0x1E6 is
            // mbFrozen, NOT "already in the gen list" as the banner that stood here claimed -- the
            // same wrong-member-named-in-a-comment shape the previous wave found in
            // DetachedPartManager::UpdateTriangleCache (+0x1E4 mbJoinedToVehicle read as IsFrozen).
            // Read the offset, not the name. A settled part generates no world contacts.
            if (lpCurrentPart->IsFrozen())
            {
                continue;
            }

            // The part's oriented bounding box, in world space (asm 0x8260942C).
            CgsGeometric::Box lPartBox;
            lpCurrentPart->GetBoundingBox(&lPartBox);

            // `ld 0x1D0(part) ; srdi 32 ; clrlwi 22` == mRigidBodyId.muEntityWord & 0x3FF ==
            // GetRigidBodyId().GetEntityId().GetPartIndex(), the index into maPartStates.
            const s32 liIKPartIndex = lpCurrentPart->GetIKPartIndex();

            if (GetPartState(liIKPartIndex) == E_PART_STATE_HINGED)
            {
                // asm 0x8260944C..0x82609510. A hinged part is still bolted on: it contributes its
                // box to the car's SHARED hinged list at the fixed 0.05 pad, and is collided once
                // for the whole car in the hinged block below.
                CGS_ASSERT_AT(lpCurrentPart->IsJoinedToVehicle(),
                           "lpCurrentPart->IsJoinedToVehicle()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3572);                              // :3572
                CGS_ASSERT_AT(lpCurrentPart->GetPoolIndex() < KU8_MAX_PART_POOL_INDEX,
                           "Bad Part pool index: ", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3573);                                           // :3573
                lHingedPartBuilder.AddPrimitive(&lPartBox, KF_HINGED_PART_CONTACT_PADDING_BRNDEFORMABLEOBJECTCONTACTS,
                                                lpCurrentPart->GetPoolIndex());
                continue;
            }

            // ---- DETACHED part (asm 0x82609514..0x82609744) ---------------------------------------
            CGS_ASSERT_AT(GetPartState(liIKPartIndex) == E_PART_STATE_DETATCHED,
                       "maPartStates[lpCurrentPart->GetRigidBodyId().GetEntityId().GetPartIndex()] == E_PART_STATE_DETATCHED", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3586); // :3586
            CGS_ASSERT_AT(!lpCurrentPart->IsJoinedToVehicle(),
                       "!lpCurrentPart->IsJoinedToVehicle()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3587);                                 // :3587

            // `ld 0x1D0 ; clrlwi 24 ; addi 0x49` == (pool index) + 73 == GetTriangleCacheSlot().
            const s32 liCacheSlot = static_cast<s32>(lpCurrentPart->GetTriangleCacheSlot());
            const s32 liNumCachedBatches = lpTriCache->GetNumCachedTriangleBatches(liCacheSlot);
            if (liNumCachedBatches <= 0)
            {
                continue;   // nothing cached under this part -- no collision this frame
            }

            TriangleList lTriangleList;
            lTriangleList.mpTriangles =
                const_cast<CgsGeometric::Triangle4*>(lpTriCache->GetCache(liCacheSlot));
            lTriangleList.miNumTriangles = liNumCachedBatches;
            lTriangleList.CheckAlignment();
            lTriangleList.ValidateTriangles();

            // THE PADDING BAND (see the banner). vminfp reduction of the three half-extent lanes,
            // compared against 0.15; the pad is 0.5 for a thin box and min(extent, 0.5) for a fat one.
            const Vector3 lBoxHalfDimensions = lPartBox.GetDimensions();
            const __vector4 lMinYZ = __vminfp(__vspltw(lBoxHalfDimensions.mV, 1),
                                              __vspltw(lBoxHalfDimensions.mV, 2));
            const __vector4 lMinExtent = __vminfp(__vspltw(lBoxHalfDimensions.mV, 0), lMinYZ);
            const bool lbBoxIsFat = (lMinExtent.x > KF_FAT_BOX_HALF_EXTENT_THRESHOLD);
            const __vector4 lFatPadding = __vminfp(lMinExtent, VecFloat(KF_MAX_PART_CONTACT_PADDING).mV);
            const f32 lfContactPadding = lbBoxIsFat ? lFatPadding.x : KF_MAX_PART_CONTACT_PADDING;

            // One fresh single-primitive list per detached part. Prepare fully re-initialises the
            // builder (pointer / used / count / capacity), which is why the console Constructs only
            // the shared hinged one.
            PrimitivePairListBuilder lPartBuilder;
            lPartBuilder.Prepare(lpAlloc, 1u);

            CGS_ASSERT_AT(lpCurrentPart->GetPoolIndex() < KU8_MAX_PART_POOL_INDEX,
                       "Bad Part pool index: ", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3612);                                               // :3612

            lPartBuilder.AddPrimitive(&lPartBox, lfContactPadding, lpCurrentPart->GetPoolIndex());

            // The generator entry point is picked by the global spy-mode byte (byte_82F2A347, image
            // value 1). The two calls carry the SAME six values in the two families' own argument
            // orders -- read register-for-register off 0x826096DC..0x82609720, not inferred.
            if (KU_USE_SPY_WORLD_CONTACT_PATH)
            {
                lpGen->AddPrimitiveListWithTriangleListToStream(&lPartBuilder, &lTriangleList,
                                                                KU16_PART_MAX_RESULTS,
                                                                lbBoxIsFat,
                                                                KU_PART_QUEUE_TAG_A, KU16_PART_TAG_B,
                                                                lpProducer);
            }
            else
            {
                lpGen->CollidePrimitiveListAgainstTriangleList(&lPartBuilder, &lTriangleList,
                                                               KU16_PART_MAX_RESULTS,
                                                               KU_PART_QUEUE_TAG_A, KU16_PART_TAG_B,
                                                               lbBoxIsFat);
            }

            // asm 0x82609724..0x82609744: the entry is keyed (PART, WORLD) -- `ld 0x1D0(part)` whole
            // into r4 and the stashed world id into r5. The WHOLE 8-byte handle, the same full-width
            // read the previous wave had to restore in PhysicalWheel::RemoveFromScene.
            CgsSceneManager::VolumeInstanceId lPartVolumeInstanceId;
            lPartVolumeInstanceId.muId = lpCurrentPart->GetRigidBodyId().GetBaseRigidBodyID();
            lpGenList->AddEntry(lPartVolumeInstanceId, lWorldVolumeInstanceId, 0u, 0u);
        }

        // ---- the HINGED block: one collide for the whole car (asm 0x82609770..0x82609858) ----------
        // ⚠️ THE GATE IS THE BUILDER'S TEST COUNT, NOT mi16NumHingedParts. asm 0x82609770 reads
        // `lhz r11, var_172` -- var_178 is the builder and +6 is its mu16NumTests -- and exits when
        // it is zero. Those differ: a hinged part that was skipped as FROZEN adds no primitive, so a
        // car with hinged parts can still reach here with an empty list. Gating on the count instead
        // would hand the generator a zero-primitive list, which its own
        // "lpPrimitiveList->GetNumTests() > 0" assert (CgsCollisionGenerator.cpp:1942) refuses.
        if (lHingedPartBuilder.GetNumTests() != 0)
        {
            // The car's own triangle-cache slot is the HANDLING BODY's entity index (no +73 base) --
            // 0x8260977C..0x82609788, the same `ld 0x6710 / srdi 32 / extrwi 14,8` triple as the ids
            // above. See the correction banner there for why it is not mGlobalEntityId.
            const s32 liCacheSlot = static_cast<s32>(lHandlingEntityId.GetEntityIndex());
            const s32 liNumCachedBatches = lpTriCache->GetNumCachedTriangleBatches(liCacheSlot);

            if (liNumCachedBatches > 0)
            {
                TriangleList lTriangleList;
                lTriangleList.mpTriangles =
                    const_cast<CgsGeometric::Triangle4*>(lpTriCache->GetCache(liCacheSlot));
                lTriangleList.miNumTriangles = liNumCachedBatches;
                lTriangleList.CheckAlignment();
                lTriangleList.ValidateTriangles();

                // asm 0x826097C4..0x826097D8: `lwz 0x194C(this)` is the attached VehiclePhysics and
                // `lwz 0x10D4(vp)` is mPreviousControls.meDriverType; the cntlzw/extrwi/xori triple
                // is the compiler's (value != 0). It rides the generator's optimised-box-test flag.
                const bool lbDriverTypeSet =
                    (GetVehiclePhysics()->GetPreviousControls()->GetType()
                        != BrnPhysics::Vehicle::E_DRIVER_TYPE_PLAYER);   // E_DRIVER_TYPE_PLAYER == 0

                CGS_ASSERT_AT(luResultListTag > 0, "luResultListTag > 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3675);                        // :3675

                if (KU_USE_SPY_WORLD_CONTACT_PATH)
                {
                    lpGen->AddPrimitiveListWithTriangleListToStream(&lHingedPartBuilder, &lTriangleList,
                                                                    KU16_HINGED_MAX_RESULTS,
                                                                    lbDriverTypeSet,
                                                                    luResultListTag, KU16_PART_TAG_B,
                                                                    lpProducer);
                }
                else
                {
                    lpGen->CollidePrimitiveListAgainstTriangleList(&lHingedPartBuilder, &lTriangleList,
                                                                   KU16_HINGED_MAX_RESULTS,
                                                                   luResultListTag, KU16_PART_TAG_B,
                                                                   lbDriverTypeSet);
                }

                lpGenList->AddEntry(lDeformablePartVolumeInstanceId, lWorldVolumeInstanceId, 0u, 0u);
            }
        }
    }

    // =================================================================================================
    // DoDetachedWheelWorldContactGeneration @0x82609878 (156 insns) -- TRANSCRIBED 2026-08-27.
    //
    // The detached-WHEEL twin. Four fixed iterations (asm: stride 224 over the VehiclePhysics wheel
    // array, bound 896 == 4 * 224); a wheel participates only when its physics-body state byte reads
    // 2 (DETACHED). Unlike the body-part path there is no padding band and no fat/thin branch: a
    // detached wheel is always collided as a CYLINDER at the flat 0.5 pad with the generator flag
    // hard-wired true (`li r7, 1` on the stream arm, `li r9, 1` on the synchronous arm).
    // =================================================================================================
    void DeformableObject::DoDetachedWheelWorldContactGeneration(const InTriangleCacheInterface* lpTriCache,
                                                                 ContactGenList* lpGenList,
                                                                 CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
                                                                 CgsMemory::SimpleDataStreamProducer* lpProducer,
                                                                 const DetachedWheelManager* lpWheelMgr,
                                                                 u32 /*luResultListTag*/,
                                                                 CgsMemory::LinearMalloc* lpAlloc) const
    {
        typedef CgsSceneManager::CgsCollision::PrimitivePairListBuilder PrimitivePairListBuilder;
        typedef CgsSceneManager::CgsCollision::TriangleList             TriangleList;

        // asm 0x82609888: the world side of every entry this routine appends -- EntityId::Set(0,0,0)
        // widened into a VolumeInstanceId's high dword. (There is no second Set here; the wheel path
        // keys its entries on the wheel's own handle, not on a deformable-part entity.)
        CgsSceneManager::EntityId lWorldEntityId;
        lWorldEntityId.Set(0u, 0u, 0u);
        CgsSceneManager::VolumeInstanceId lWorldVolumeInstanceId;
        lWorldVolumeInstanceId.muId = static_cast<u64>(static_cast<u32>(lWorldEntityId)) << 32;

        PrimitivePairListBuilder lWheelBuilder;
        lWheelBuilder.Construct();

        for (s32 liWheel = 0; liWheel < KI_NUM_DETACHABLE_WHEELS; ++liWheel)
        {
            // asm: `*(vehiclePhysics + 224 * wheel + 519) == 2` -- only a DETACHED wheel generates.
            if (GetVehiclePhysics()->GetWheel(
                    static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel)).mu8State
                != KU8_WHEEL_STATE_DETACHED)
            {
                continue;
            }

            // sub_825E8308 == DetachedWheelManager::GetWheel(EntityId, s32).
            // ⛔⛔ 2026-09-05 (hinge-geometry wave): THE KEY WAS mGlobalEntityId AND THE CONSOLE'S IS
            // mHandlingBodyID -- the SAME field confusion that overran the triangle cache by 106
            // slots in DoBodyPartWorldContactGeneration, found by sweeping for it rather than by
            // tripping over it (tools/re/idfield_sweep.py). The asm, 0x82609920..0x82609934:
            //     ld     r11, 0x6710(r18)   ; mHandlingBodyID, the 8-byte handle
            //     srdi   r11, r11, 32       ; its entity word
            //     clrlwi r4, r11, 0         ; all 32 bits -> GetWheel's EntityId argument
            //     bl     sub_825E8308
            // +0x6718 (mGlobalEntityId) is NOT LOADED ONCE in this function's 156 instructions.
            // ⚠️ AND THIS ONE IS SILENT, WHICH IS WHY NOTHING CAUGHT IT: GetWheel is a LOOKUP, not a
            // subscript -- it walks its used-bitmask and matches the owner byte (`r14 >> 24`) then
            // the entity index (`r14 >> 10`), so a wrong key returns null and the loop `continue`s.
            // The observable cost is a DETACHED WHEEL THAT GENERATES NO WORLD CONTACTS: it falls
            // through the road instead of bouncing on it. DeformableObject::OutputWheelData
            // @0x82608E28 already keyed the same manager correctly (`mHandlingBodyID >> 32`,
            // BrnDeformableObject_GlassState.cpp:3442) -- two callers of one lookup, one of them
            // wrong, which is exactly how a silent key error survives.
            CgsSceneManager::EntityId lWheelLookupEntityId;
            lWheelLookupEntityId = static_cast<u32>(static_cast<u64>(mHandlingBodyID) >> 32);
            const PhysicalWheel* lpWheel = lpWheelMgr->GetWheel(lWheelLookupEntityId, liWheel);
            if (lpWheel == 0)
            {
                continue;
            }

            // `lbz 128(wheel)` == mbFrozen, the same settled-body skip the body-part loop does at
            // +0x1E6. (Both are byte reads the pseudocode renders as an anonymous offset.)
            if (lpWheel->IsFrozen())
            {
                continue;
            }

            // The wheel's cache slot base is 123, not the parts' 73 (GetTriangleCacheSlot()).
            const s32 liCacheSlot = static_cast<s32>(lpWheel->GetTriangleCacheSlot());
            const s32 liNumCachedBatches = lpTriCache->GetNumCachedTriangleBatches(liCacheSlot);
            if (liNumCachedBatches <= 0)
            {
                continue;
            }

            TriangleList lTriangleList;
            lTriangleList.mpTriangles =
                const_cast<CgsGeometric::Triangle4*>(lpTriCache->GetCache(liCacheSlot));
            lTriangleList.miNumTriangles = liNumCachedBatches;
            lTriangleList.CheckAlignment();
            lTriangleList.ValidateTriangles();

            lWheelBuilder.Prepare(lpAlloc, 1u);

            // The console INLINES PhysicalWheel::GetCylinder here (four lvx128/stvx128 row moves with
            // one negated row, plus the two scalars) -- de-inlined back to the named helper per the
            // project's inlining-reversal rule. See its body in BrnPhysicalWheel.cpp.
            CgsGeometric::Cylinder lWheelCylinder;
            lpWheel->GetCylinder(lWheelCylinder);

            CGS_ASSERT_AT(lpWheel->GetPoolIndex() < KU8_MAX_WHEEL_POOL_INDEX,
                       "Bad wheel pool index: ", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3767);                                              // :3767

            lWheelBuilder.AddPrimitive(&lWheelCylinder, KF_MAX_PART_CONTACT_PADDING,
                                       lpWheel->GetPoolIndex());

            if (KU_USE_SPY_WORLD_CONTACT_PATH)
            {
                lpGen->AddPrimitiveListWithTriangleListToStream(&lWheelBuilder, &lTriangleList,
                                                                KU16_PART_MAX_RESULTS,
                                                                true,
                                                                KU_PART_QUEUE_TAG_A, KU16_PART_TAG_B,
                                                                lpProducer);
            }
            else
            {
                lpGen->CollidePrimitiveListAgainstTriangleList(&lWheelBuilder, &lTriangleList,
                                                               KU16_PART_MAX_RESULTS,
                                                               KU_PART_QUEUE_TAG_A, KU16_PART_TAG_B,
                                                               true);
            }

            // Keyed (WHEEL, WORLD) -- `ld 112(wheel)`, the whole 8-byte mWheelBodyId.
            lpGenList->AddEntry(lpWheel->GetVolumeInstanceId(), lWorldVolumeInstanceId, 0u, 0u);

        }

    }

    // ===========================================================================================
    // UpdateAndOutputJointStates  @ 0x82609AE8  (183 insns; landed 2026-08-24, deform-land wave)
    //
    // For each of this car's live PHYSICAL parts (mau8PhysicalBodyPartPoolIndex[0..
    // mi16NumPhysicalParts), pool slots resolved through the detached-part manager):
    //   - still JOINTED (part->IsJoinedToVehicle()): emit a JointedPartStateEvent
    //     { vehicle entity id (the handling-body volume id's entity word, `ld 0x6710` hi-dword),
    //       part type (ikPart->spec GetPartType, spec+476),
    //       joint rotation proportion (GetJointRotationProportion),
    //       hinge velocity (mLocalGraphicsPositionPlusJointVelocity.w, part+0x170 lane w) }
    //     via AddEventSafe onto lpOut->mJointedPartStateQueue (lpOut + 0x74).
    //   - DETACHED: grow the running entity sphere size to cover the part --
    //     dist = |part->GetPosition() - vehiclePos| (vehicle transform row 3, vehicle+0x40);
    //     if (dist <= KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE)
    //         size = max(size, dist + part->GetSphereRadius());
    // Tail: mLastLinearVelocityPlusEntityRadius.w = min(size, KVF_MAX) and the non-gating
    // tripwire "GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f)"
    // (BrnDeformableObject.cpp:3959). Per-part asserts as baked: "lpPart != NULL" (:3905),
    // "lpIKPart != NULL" (:3913), "IsJoinedToVehicle()" (BrnPhysicalBodyPart.h:276).
    // ===========================================================================================
    void DeformableObject::UpdateAndOutputJointStates(DeformationOutputInterface* lpOut,
                                                      DetachedPartManager* lpPartMgr)
    {
        f32 lfSphereSize = mLastLinearVelocityPlusEntityRadius.mV.v[3];   // v127 = splat(+0x66D0 lane w)

        const Vehicle::SimpleVehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();
        const Vector3 lVehiclePos = lpVehicle->GetTransform().Pos();  // v125 = vehicle+0x40

        const s32 liNumParts = static_cast<s32>(mi16NumPhysicalParts);
        for (s32 liPart = 0; liPart < liNumParts; ++liPart)
        {
            PhysicalBodyPart* lpPart =
                lpPartMgr->GetPartFromIndex(static_cast<u16>(mau8PhysicalBodyPartPoolIndex[liPart]));
            CGS_ASSERT_AT(lpPart != 0, "lpPart != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3905);

            if (lpPart->IsJoinedToVehicle())
            {
                const IKBodyPart* lpIKPart = lpPart->GetIKPart();
                CGS_ASSERT_AT(lpIKPart != 0, "lpIKPart != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3913);

                JointedPartStateEvent lEvent;
                lEvent.mVehicleId = static_cast<u32>(
                    GetHandlingBodyVolumeInstanceId().muId >> 32);            // `ld 0x6710; srdi 32`
                lEvent.meType = lpIKPart->GetPartType();                        // *(ikPart+8) -> spec+0x1DC
                lEvent.mfCurrentOrientation = lpPart->GetJointRotationProportion().GetFloat();

                // The asm re-tests the jointed flag between the two reads (IsJoinedToVehicle(),
                // BrnPhysicalBodyPart.h:276) -- a non-gating tripwire.
                CGS_ASSERT_AT(lpPart->IsJoinedToVehicle(), "IsJoinedToVehicle()", CGS_ARTIST_BRNPHYSICALBODYPART_H_FILE, 276);
                lEvent.mfHingeVelocity = lpPart->GetJointVelocity().GetFloat();          // part+0x170 lane w

                lpOut->mJointedPartStateQueue.AddEventSafe(lEvent);
            }
            else
            {
                // Detached: cover the part with the entity sphere (zero-guarded magnitude).
                const f32 lfDist =
                    vpu::Magnitude(vpu::Subtract(lpPart->GetPosition(), lVehiclePos));
                if (lfDist <= KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x)            // vcmpgtfp/vsel arm
                {
                    const f32 lfCover = lfDist + lpPart->GetSphereRadius();
                    if (lfCover > lfSphereSize)
                    {
                        lfSphereSize = lfCover;                                 // vmaxfp
                    }
                }
            }
        }

        // Tail: clamp + store the w lane only (vrlimi mask 1), then the sphere-size tripwire.
        if (lfSphereSize > KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x)               // vminfp
        {
            lfSphereSize = KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x;
        }
        mLastLinearVelocityPlusEntityRadius.SetPlus(lfSphereSize);

        CGS_ASSERT_AT(lfSphereSize <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE.mV.x + 1.0f),
                   "GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3959);
    }

    // :3973 -- UpdateDeformedBBox's tolerance, ARTIST slot 0x82CD193C (unk_82FB9B30 <- 0x82C5DAA0 <- flt_82002138 == 0.01).
    const VecFloat KVF_DRIVE_TIME_LIMIT_TOLERANCE(0.00999999978f);                       // :3973

	// [deform-bbox] DIAG only -- defined in BrnDeformableObject_Update.cpp: ApplySensorImpulse calls
	// whose limit rows came from the drive-time pair ([0]) vs the crash pair ([1]).
	// Console-inline accessor used by the deformation debug component.  The live deformed
	// AABB is owned by the attached SimpleVehiclePhysics at its named mDeformableAABB seat.
	void DeformableObject::GetDeformedBoundingBox(CgsGeometric::AxisAlignedBox* lpBoxOut)
	{
		*lpBoxOut = mVehicleBody.GetVehiclePhysics()->GetDeformableAABB();
	}

	// =============================================================================================
	// GetSweptSpheres @ 0x825B4230
	//
	// Expose this car's swept (continuous-collision) sphere array. The asm:
	//   if (!mbDoSweptSphereTests)  assert "mbDoSweptSphereTests"            (non-gating)
	//   *lppSpheresOut = this + 384;          (&maSweptSpheres[0]; maWorldSensorSpheres[24] @ +0)
	//   return *(mpDeformationSpec + 1618) + 4;   (num deformation sensors + KI_MAX_NUM_WHEEL_POINTS)
	// Returns the swept-sphere count (one per deformation sensor + four wheel points).
	// =============================================================================================
	s32 DeformableObject::GetSweptSpheres(const CgsGeometric::SweptSphere** lppSpheresOut)
	{
		CGS_ASSERT_AT(mbDoSweptSphereTests,
		    "mbDoSweptSphereTests",
		        "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h", 446 /* ARTIST 0x825B4260 */);   // BrnDeformableObject.h:446 (non-gating)


		*lppSpheresOut = maSweptSpheres;   // *a2 = a1 + 384
		return static_cast<s32>(SpecNumSensors(mpDeformationSpec)) + KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT;
	}

	// =============================================================================================
	// IsUsingSweptSpheres @ 0x825B42A8
	//
	// Continuous-collision is active when the swept-sphere tests are enabled AND the car is moving
	// fast enough AND it is not currently crashing. The asm:
	//   if (!mbDoSweptSphereTests) return 0;
	//   speedScaled = (*(vehiclePhysics + 0x6C0) /*mfSpeedMPH vector*/) * &unk_83017FE0;  (lane 0)
	//   if (!(speedScaled.x > 6.0)) return 0;
	//   return !*(vehiclePhysics + 0x710);                 (== !IsCrashing())
	// ⭐ &unk_83017FE0 == splat(0.447039992), the MPH -> m/s factor (see the file banner), so this reads
	// "forward speed in m/s > 6 m/s" == 13.4 mph. NOT a placeholder -- the stale "FLAGGED-0" note that
	// stood here was retired 2026-09-03; mbDoSweptSphereTests / IsCrashing reads + early-out structure
	// are byte-faithful.
	// =============================================================================================
	bool DeformableObject::IsUsingSweptSpheres()
	{
		if ( !mbDoSweptSphereTests )
		{
			return false;
		}

		const BrnPhysics::Vehicle::VehiclePhysics* lpPhysics = mVehicleBody.GetVehiclePhysics();

        const __vector4 vSpeed = __vmulfp(lpPhysics->GetSpeedMPH().mV, KVF_SWEPT_SPHERE_SPEED_SCALE.mV);
        unsigned int luSpeedCR = 0;
        __vcmpgtfpR(vSpeed, XMVectorReplicate(KF_MIN_SWEPT_SPHERE_SPEED), &luSpeedCR);
        if (!XMComparisonAllTrue(luSpeedCR))
            return false;

		// return !IsCrashing()  (`*(vehiclePhysics + 0x710)`).
		return !lpPhysics->IsCrashing();
	}

	// =============================================================================================
	// GetBoundingBox @ 0x825E8620
	//
	// Write the car's oriented body bounding box. The asm assembles a CgsGeometric::Box from:
	//   * orientation = the handling body transform rows (mVehicleBody.GetVehiclePhysics()->mTransform
	//     rows @ vehiclePhysics+0x10/+0x20/+0x30, i.e. right/up/at),
	//   * centre      = vehiclePhysics.pos (transform row3 @ +0x40) + *(mpDeformationSpec + 1632)
	//                   (mCurrentCOMOffset; the asm `lvx128 v0, mpDeformationSpec, 1632`),
	//   * dims+fatness = *(mpDeformationSpec + 64) (mHandlingBodyDimensions), fatness lane = 0,
	// The source uses the real Box::Set and named streamed-spec members.
	// =============================================================================================
	void DeformableObject::GetBoundingBox(CgsGeometric::Box* lpBoxOut)
    {
        Matrix44Affine lTransform = mVehicleBody.GetVehiclePhysics()->GetTransform();
        lTransform.wAxis += mpDeformationSpec->mCurrentCOMOffset;   // 0x825E8688 vaddfp row3 + COM offset (spec+0x660)
        lpBoxOut->Set(lTransform, mpDeformationSpec->mHandlingBodyDimensions, VecFloat(0.0f));   // 0x825E8668..0x825E867C: stfs 0.0f (flt_82001CC0), lvlx, vspltw 0
    }


	// =============================================================================================
	// GetAlignedDeformedBoundingBox @ 0x825E86C8
	//
	// Write the car's deformed bounding box as a Box oriented to the handling-body basis. The asm reads
	// the deformed AABB the vehicle physics maintains (SetDeformableBBox stores it at vehiclePhysics
	// +0x6D0 / +0x6E0) and the handling-body transform rows, then:
	//   min = *(vehiclePhysics + 1744 /*0x6D0*/) ; max = *(vehiclePhysics + 1760 /*0x6E0*/)
	//   halfDims = (max - min) * 0.5  -  KVF_CAR_BBOX_SHRINK   (vmulfp128 by 0.5; vsubfp by &unk_82FB95E0)
	//   centreBody = (min + max) * 0.5
	//   centreWorld = transform.right*cx + transform.up*cy + transform.at*cz + transform.pos
	//   CgsGeometric::Box::Set(box, {right, up, at, centreWorld}, {halfDims, fatness = 0})
	//
	// ⭐ KVF_CAR_BBOX_SHRINK (&unk_82FB95E0) is RECOVERED, not FLAGGED-0 -- its initialiser @0x82C5B798
	// is a genuinely PER-AXIS row {0.1, 0.3, 0.05, 0} built from flt_82004014 / flt_82004740 /
	// flt_820047C8 (see :140 and the file banner). The stale "unrecovered rodata -> FLAGGED-0" note that
	// stood here was retired 2026-09-03. The deformed AABB corner pair is read BY NAME through
	// SimpleVehiclePhysics::GetDeformableAABB() supplies the actual stored bounds.
	// =============================================================================================
    void DeformableObject::GetAlignedDeformedBoundingBox(CgsGeometric::Box* lpBoxOut)
    {
        const CgsGeometric::AxisAlignedBox lCarAABB = mVehicleBody.GetVehiclePhysics()->GetDeformableAABB();
        Matrix44Affine lCarBoxTransform = mVehicleBody.GetVehiclePhysics()->GetTransform();
        const Vector3 lOffset = (lCarAABB.mMin + lCarAABB.mMax) * rw::math::vpu::GetVecFloat_Half();
        lCarBoxTransform.wAxis += rw::math::vpu::TransformVector(lOffset, lCarBoxTransform);
        lpBoxOut->Set(lCarBoxTransform,
                      (lCarAABB.mMax - lCarAABB.mMin) * rw::math::vpu::GetVecFloat_Half() - KVF_CAR_BBOX_SHRINK,
                      VecFloat(0.0f));
    }


	// =============================================================================================
	// UpdateDeformedBBox @ 0x825E0D20
	//
	// Accumulate the deformed axis-aligned bounding box over the car's deformation sensors (each
	// sensor's LOCAL collision sphere, centre +/- radius), then -- when the per-car "deformed in
	// crash" gate is set -- latch whether the deformed box has grown past the drive-time limits.
	// The asm:
	//   maxAccum = 0 ; minAccum = 0
	//   for (i = 0; i < mpDeformationSpec.mu8NumDeformationSensors; ++i):
	//       sphere = maDeformationSensors[i].mpLocalSpaceSphere     (`*(this + 432*i + 6892)`)
	//       r = splat(sphere.w)                                      (vspltw v0,v0,3)
	//       maxAccum = max(maxAccum, sphere.centre + r)
	//       minAccum = min(minAccum, sphere.centre - r)
	//   GetVehiclePhysics()->SetDeformableBBox(minAccum, maxAccum)  (INLINED: stores min @ vehiclePhysics
	//       +0x6D0, max @ +0x6E0 -- the producer of the corner pair GetAlignedDeformedBoundingBox reads back)
	//   if (HIBYTE(*(this + 26384)) == 1):
	//       dMin = mDriveTimeBBoxLimitMin - minAccum ; dMax = mDriveTimeBBoxLimitMax - maxAccum
	//       beyond = any axis where (dMin < -tol) or (dMax > tol)   (tol = &unk_82FB9B30 == 0.01, recovered)
	//       *(vehiclePhysics + 5174) = beyond                       (SetDeformedBeyondDriveTimeLimitsInCrash)
	// The accumulation, the SetDeformableBBox producer store, the gate, and the beyond-limits store target
	// are byte-faithful (member reads by name; the gate word + the bool store by asm-proven console offset).
	// ⭐ 2026-09-03: SetDeformableBBox IS homed now (BrnSimpleVehiclePhysics.h:298, DWARF-declared), so the
	// producer no longer writes through +0x6D0/+0x6E0 literals; and the tolerance is 0.01, not a placeholder.
	//
	// ⭐⭐ WHO REACHES THE VERDICT AT ALL. The owner-byte gate is a RACE-CAR gate: `bnelr cr6` at
	// 0x825E0DC4 returns for every owner != E_ENTITYTYPE_RACECAR. A TRAFFIC car (owner 2) therefore gets
	// its deformed AABB stored and then LEAVES -- it never computes dMin/dMax, never writes
	// mbDeformedBeyondDriveTimeLimitsInCrash, and has no drive-time "wrecked" verdict of any kind. That is
	// the CONSOLE's design, not a gap in this port: measured 2026-09-03, a run logs 259 calls with
	// gateOwner 1 and 315 with gateOwner 2, and only the first group reaches the compare. A traffic car's
	// crash severity is decided somewhere else entirely -- VehicleManager::DecideOutcomeOfRaceCarTrafficContact
	// @0x825C70A0, an impulse/mass/speed test (CRASH / CHECK / SLAM), never an extent test.
	// =============================================================================================
    void DeformableObject::UpdateDeformedBBox()
    {
        const u8 lu8NumSensors = static_cast<u8>(mpDeformationSpec->GetNumDeformationSensors());
        Vector3 lvMaxPositions = rw::math::vpu::GetVector3_Zero();
        Vector3 lvMinPositions = rw::math::vpu::GetVector3_Zero();
        for (u8 lu8Index = 0; lu8Index < lu8NumSensors; ++lu8Index)
        {
            Vector3 lvSensorMinValue;
            Vector3 lvSensorMaxValue;
            const DeformationSensor* lpSensor = &maDeformationSensors[lu8Index];
            const VecFloat lfSensorRadius = lpSensor->GetLocalSpaceSphere()->GetRadius();
            lvSensorMaxValue = lpSensor->GetLocalSpaceSphere()->GetPosition() + lfSensorRadius;
            lvSensorMinValue = lpSensor->GetLocalSpaceSphere()->GetPosition() - lfSensorRadius;
            lvMaxPositions = rw::math::vpu::Max(lvMaxPositions, lvSensorMaxValue);
            lvMinPositions = rw::math::vpu::Min(lvMinPositions, lvSensorMinValue);
        }
        CgsGeometric::AxisAlignedBox lTemp;
        lTemp.mMin = lvMinPositions;
        lTemp.mMax = lvMaxPositions;
        mVehicleBody.GetVehiclePhysics()->SetDeformableBBox(lTemp);

        if (GetHandlingBodyIdHighByte() == BrnWorld::E_ENTITYTYPE_RACECAR)
        {
            Vehicle::RaceCarPhysics* lpPhysics = AsRaceCarPhysics();
            const Vector3 lDeformedMinToDriveTimeMin = mDriveTimeBBoxLimitMin - lvMinPositions;
            const Vector3 lDeformedMaxToDriveTimeMax = mDriveTimeBBoxLimitMax - lvMaxPositions;
            const bool lbDeformedPastLimit =
                lDeformedMinToDriveTimeMin.X() < -KVF_DRIVE_TIME_LIMIT_TOLERANCE ||
                lDeformedMinToDriveTimeMin.Y() < -KVF_DRIVE_TIME_LIMIT_TOLERANCE ||
                lDeformedMinToDriveTimeMin.Z() < -KVF_DRIVE_TIME_LIMIT_TOLERANCE ||
                lDeformedMaxToDriveTimeMax.X() >  KVF_DRIVE_TIME_LIMIT_TOLERANCE ||
                lDeformedMaxToDriveTimeMax.Y() >  KVF_DRIVE_TIME_LIMIT_TOLERANCE ||
                lDeformedMaxToDriveTimeMax.Z() >  KVF_DRIVE_TIME_LIMIT_TOLERANCE;
            lpPhysics->SetDeformedBeyondDriveTimeLimitsInCrash(lbDeformedPastLimit);
        }
    }

	// =============================================================================================
	// CalculateDriveTimeLimits @ 0x82609DC8
	//
	// Compute the per-car drive-time deformed-bbox clamp band: the axis-aligned box that encloses
	// every deformation-sensor spec sphere (offset +/- radius), then widened per axis by the car's
	// drive-time deform limits. Stored into mDriveTimeBBoxLimitMin / mDriveTimeBBoxLimitMax. The asm:
	//   maxAccum = 0 ; minAccum = 0
	//   for (i = 0; i < mpDeformationSpec.mu8NumDeformationSensors; ++i):
	//       assert i < mu8NumDeformationSensors                         (non-gating)
	//       offset = maDeformationSensorSpecs[i].mInitialOffset  (`*((i<<6) + spec + 272)`)
	//       r      = maDeformationSensorSpecs[i].mfRadius        (`*((i<<6) + spec + 312)`)
	//       maxAccum = max(maxAccum, offset + r) ; minAccum = min(minAccum, offset - r)
	//   assert mVehicleBody.GetVehiclePhysics() != NULL              (non-gating)
	//   limits = mpAttribs->mBaseAttribs.mDrivetimeDeformLimits  (`*(*(this+6476)+1824) + 64`)
	//       max.x -= limits.x ; max.y -= limits.y ; max.z -= limits.w
	//       min.x += limits.x ; min.y += limitX ; min.z += limits.z
	// (the lane mapping is the recovered vrlimi128/vspltw sequence; see the FLAG on min.y below.)
	// =============================================================================================
	void DeformableObject::CalculateDriveTimeLimits()
    {
        __vector4 vMin = XMVectorZero();
        __vector4 vMax = XMVectorZero();
        const u32 luNumSensors = SpecNumSensors(mpDeformationSpec);
        mDriveTimeBBoxLimitMin.mV = vMin;
        mDriveTimeBBoxLimitMax.mV = vMax;
        for (u32 i = 0; i < luNumSensors; ++i)
        {
            CGS_ASSERT_AT(i < SpecNumSensors(mpDeformationSpec), "liSensorIndex < mu8NumDeformationSensors", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 201);
            const SensorSpec& lSensor = mpDeformationSpec->maDeformationSensorSpecs[i];
            const __vector4 vRadius = XMVectorReplicate(lSensor.mfRadius);
            vMax = __vmaxfp(vMax, __vaddfp(lSensor.mInitialOffset.mV, vRadius));
            vMin = __vminfp(vMin, __vsubfp(lSensor.mInitialOffset.mV, vRadius));
            mDriveTimeBBoxLimitMin.mV = vMin;
            mDriveTimeBBoxLimitMax.mV = vMax;
        }
        BrnPhysics::Vehicle::VehiclePhysics* lpPhysics = mVehicleBody.GetVehiclePhysics();
        CGS_ASSERT_AT(lpPhysics != 0, "mVehicleBody.GetVehiclePhysics() != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4075);
        const __vector4 vLimits = lpPhysics->GetAttribs()->mBaseAttribs.mDrivetimeDeformLimits.mV;
        vMax = __vrlimi(vMax, __vsubfp(vMax, __vspltw(vLimits, 0)), 8, 0);
        vMax = __vrlimi(vMax, __vsubfp(vMax, __vspltw(vLimits, 1)), 4, 0);
        vMax = __vrlimi(vMax, __vsubfp(vMax, __vspltw(vLimits, 3)), 2, 0);
        vMin = __vrlimi(vMin, __vaddfp(vMin, __vspltw(vLimits, 0)), 8, 0);
        vMin = __vrlimi(vMin, __vaddfp(vMin, XMVectorZero()), 4, 0);
        vMin = __vrlimi(vMin, __vaddfp(vMin, __vspltw(vLimits, 2)), 2, 0);
        mDriveTimeBBoxLimitMin.mV = vMin;
        mDriveTimeBBoxLimitMax.mV = vMax;
    }


	// =============================================================================================
	// GetDeformationSensorFromVolumeInstance @ 0x825B4338
	//
	// Map a scene volume-instance id back to one of the car's DeformationSensors. The asm receives the
	// volume index as a u8 (the caller extracts it from the VolumeInstanceId); sensorIndex = u8 - 1.
	//   assert 0 <= sensorIndex < mpDeformationSpec.GetNumDeformationSensors() + KI_MAX_NUM_WHEEL_POINTS
	//   if (sensorIndex >= numDeformationSensors):              -- a WHEEL point
	//       wheel = sensorIndex - numDeformationSensors
	//       assert wheel < KI_MAX_NUM_WHEEL_POINTS
	//       assert mau8WheelToSensorMap[wheel] < numDeformationSensors
	//       return maDeformationSensors[ mau8WheelToSensorMap[wheel] ]   (`432*(map+15)+this`)
	//   else:
	//       return maDeformationSensors[ sensorIndex ]                   (`432*(sensorIndex+15)+this`)
	//
	// FLAG (name): the dossier truncates this symbol to "GetDeform"; its asm returns a DeformationSensor*
	// and its callers are ReadPotentialContact / ReadPotentialVehicleWorldContact, so it is the frozen
	// header's GetDeformationSensorFromVolumeInstance (:415), NOT GetDeformedBoundingBox (:545). The u8
	// is taken as the low byte of the VolumeInstanceId (the asm receives it pre-extracted) -- see FLAG.
	// =============================================================================================
	DeformationSensor& DeformableObject::GetDeformationSensorFromVolumeInstance(CgsSceneManager::VolumeInstanceId lID)
	{
		// DWARF h:1037: the one local, `int32_t liSensorIndex`; the volume index is VolumeInstanceId::GetVolumeIndex()
		// (header-inline, the low byte of the id). The checks re-read mpDeformationSpec->GetNumDeformationSensors() at
		// each use, as ARTIST does (a fresh `lwz 0x18E0 ; lbz 0x652` per test).
		s32 liSensorIndex = static_cast<s32>(lID.GetVolumeIndex()) - 1;

		CGS_ASSERT_AT(liSensorIndex >= 0 && liSensorIndex < mpDeformationSpec->GetNumDeformationSensors() + KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT,
		           "liSensorIndex >= 0 && liSensorIndex < mpDeformationSpec->GetNumDeformationSensors() + KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT",
		           CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 1041);

		if ( liSensorIndex < mpDeformationSpec->GetNumDeformationSensors() )
		{
			return maDeformationSensors[liSensorIndex];
		}

		// A wheel point: the index continues past the sensors.
		liSensorIndex -= mpDeformationSpec->GetNumDeformationSensors();
		CGS_ASSERT_AT(liSensorIndex < KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT,
		           "liSensorIndex < KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT", CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 1050);
		CGS_ASSERT_AT(mau8WheelToSensorMap[liSensorIndex] < mpDeformationSpec->GetNumDeformationSensors(),
		           "mau8WheelToSensorMap[liSensorIndex] < mpDeformationSpec->GetNumDeformationSensors()", CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 1051);
		return maDeformationSensors[mau8WheelToSensorMap[liSensorIndex]];
	}

	// =============================================================================================
	// GetDeformationSphereFromVolumeInstance @ 0x825B4428
	//
	// Map a scene volume-instance id back to one of the car's collision spheres. Same index decode as
	// GetDeformationSensorFromVolumeInstance, but it returns a copy of the Sphere (sret). The asm:
	//   sensorIndex = u8 - 1
	//   assert 0 <= sensorIndex < numDeformationSensors + KI_MAX_NUM_WHEEL_POINTS
	//   if (sensorIndex >= numDeformationSensors):              -- a WHEEL point
	//       assert (sensorIndex - numDeformationSensors) < KI_MAX_NUM_WHEEL_POINTS
	//       src = &maWorldSensorSpheres[sensorIndex]            (`16*sensorIndex + this`)
	//   else:
	//       src = maDeformationSensors[sensorIndex].mpWorldSpaceSphere   (`*(432*sensorIndex + this + 6896)`)
	//   *out = *src   (two 64-bit-word copy of the 16-byte sphere)
	//
	// FLAG: for the wheel branch the asm copies a Sphere straight out of the leading maWorldSensorSpheres
	// array (the wheel sphere overlays the world sensor sphere slot at +16*sensorIndex); for the body
	// branch it follows the sensor's mpWorldSpaceSphere pointer. The u8->index decode FLAG is shared with
	// GetDeformationSensorFromVolumeInstance.
	// =============================================================================================
	CgsGeometric::Sphere DeformableObject::GetDeformationSphereFromVolumeInstance(CgsSceneManager::VolumeInstanceId lID)
	{
		s32 liSensorIndex = static_cast<s32>(lID.GetVolumeIndex()) - 1;   // DWARF h:1065

		CGS_ASSERT_AT(liSensorIndex >= 0 && liSensorIndex < mpDeformationSpec->GetNumDeformationSensors() + KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT,
		           "liSensorIndex >= 0 && liSensorIndex < mpDeformationSpec->GetNumDeformationSensors() + KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT",
		           CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 1069);

		if ( liSensorIndex < mpDeformationSpec->GetNumDeformationSensors() )
		{
			// `*(432 * sensorIndex + this + 6896)` -- maDeformationSensors[sensorIndex].mpWorldSpaceSphere.
			return *maDeformationSensors[liSensorIndex].mpWorldSpaceSphere;
		}

		CGS_ASSERT_AT(liSensorIndex - mpDeformationSpec->GetNumDeformationSensors() < KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT,
		           "liSensorIndex - mpDeformationSpec->GetNumDeformationSensors() < KI_MAX_NUM_WHEEL_POINTS_PER_DEFORMABLE_OBJECT",
		           CGS_ARTIST_BRNDEFORMABLEOBJECT_H_FILE, 1077);
		// `16 * sensorIndex + this` -- the wheel sphere overlays the leading world-sphere array.
		return maWorldSensorSpheres[liSensorIndex];
	}

    // =================================================================================================
    // AddContactsToPenetrationSolver @0x82609F98
    //
    // Push every deformation sensor's stored contacts into the shared penetration solver. The asm:
    //   v11 = *(*(this+6476) + 4955);              // +0x135B == VehiclePhysics::mbAllWheelsHaveTraction
    //                                              // (NOT a "world" flag -- see the body's note)
    //   if ( *(*(this+6368) + 1618) )              // mpDeformationSpec->mu8NumDeformationSensors > 0
    //     do
    //       DeformationSensor::AddContactsToPenetrationSolver(sensor, lpSolver, lpDefObjBase,
    //           liWorldObjectIndex, liObjectIndex, v11);
    //       sensor += 432; ++i;
    //     while ( i < *(*(this+6368) + 1618) );
    // The loop count is the spec's BARE sensor count `*(mpDeformationSpec + 1618)` ==
    // mu8NumDeformationSensors (asm @0x82609F98 bounds the do/while on this exact field, NO +4). The
    // asm-attested identity GetNumSensors() == *(spec+1618) + 4 (dossier `return *(*(a1+6368)+1618)+4`)
    // means the bare count is GetNumSensors() - 4; mu8NumDeformationSensors itself is private on
    // StreamedDeformationSpec with no public accessor, so the bare count is spelled GetNumSensors() - 4
    // here -- matching the committed siblings (Update.cpp UpdateSensorDisplacements etc.). const.
    // =================================================================================================
    void DeformableObject::AddContactsToPenetrationSolver(PenetrationSolver* lpSolver,
                                                          DeformableObject* lpDefObjBase,
                                                          s32 liWorldObjectIndex, s32 liObjectIndex) const
    {
        // The byte the asm reads at physics-body +4955 is +0x135B == VehiclePhysics::
        // mbAllWheelsHaveTraction (VehiclePhysics.h:1584, accessor :1624) -- NOT a "world" flag: the
        // sensor uses it as one half of the vehicle-arm normal-flattening gate, and the DWARF spells
        // the parameter it becomes `lbVehicleWheelsAllHaveTraction` (BrnPhysicsUnity2.cpp:6563).
        // The parameter names here are the DWARF's too (BrnDeformableObject.cpp:1877).
        const bool lbVehicleWheelsAllHaveTraction =
            mVehicleBody.GetVehiclePhysics()->GetAllWheelsHaveTraction();

        // DWARF BrnDeformableObject.cpp:4115..:4117: `lbVehicleWheelsAllHaveTraction`, then a `liSensor` loop. ARTIST 0x82609FB8..0x8260A004
        // re-reads the spec pointer and its sensor count byte (the streamed spec's GetNumDeformationSensors, h:171) after every
        // call, so the bound is that accessor, not a cached local.
        for (s32 liSensor = 0; liSensor < mpDeformationSpec->GetNumDeformationSensors(); ++liSensor)
        {
            maDeformationSensors[liSensor].AddContactsToPenetrationSolver(lpSolver, lpDefObjBase, liWorldObjectIndex,
                                                                          liObjectIndex, lbVehicleWheelsAllHaveTraction);
        }
    }

    // =================================================================================================
    // PrepareLocators @ 0x825BA010
    //   Copy the streamed spec's three locator lists (generic, light, camera) into this car's live
    //   VehicleLocatorData table: for each locator, copy its 4-row Matrix44Affine frame + its tag-point
    //   type, bounds-asserting (index < spec count; tag type < E_TAGPOINT_COUNT==57; live count <
    //   category max). The three live counts are zeroed first.
    //
    //   Seed generic (max 15), light (max 24), then camera (max 1) locators. The live counts
    //   must accompany the transforms: effects use them to find the car's exhaust points.
    // =================================================================================================
    void DeformableObject::PrepareLocators()
    {
        // Clear the three live category counts (asm: result[305]=result[716]=result[975]=0).
        mLocatorData.miNumCameraLocators  = 0;
        mLocatorData.miNumLightLocators   = 0;
        mLocatorData.miNumGenericLocators = 0;

        // --- generic locators (asm: spec+36 count / spec+40 array; dest stride 16 dwords; max 15) ---
        const u32 luNumGeneric = mpDeformationSpec->mGenericTags.GetNumLocatorPoints();
        for (u32 luIndex = 0; luIndex < luNumGeneric; ++luIndex)
        {
            CGS_ASSERT_AT(luIndex < mpDeformationSpec->mGenericTags.GetNumLocatorPoints(), "luIndex < muNumLocators", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 104);
            const LocatorPointSpec* lpLocator = mpDeformationSpec->mGenericTags.GetLocatorSpec(luIndex);
            const ETagPointType leType = lpLocator->meTagPointType;
            CGS_ASSERT_AT(leType < E_TAGPOINT_COUNT, "lpLocator->meTagPointType < E_TAGPOINT_COUNT", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4152);
            CGS_ASSERT_AT(mLocatorData.miNumGenericLocators < KI_NUM_GENERIC_LOCATORS,
                       "mLocatorData.miNumGenericLocators < KI_MAX_GENERIC_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4153);
            mLocatorData.maGenericLocators[mLocatorData.miNumGenericLocators] = lpLocator->mLocatorMatrix;
            mLocatorData.maGenericLocatorTypes[mLocatorData.miNumGenericLocators] = leType;
            ++mLocatorData.miNumGenericLocators;
        }

        // --- light locators (asm: spec+52 count / spec+56 array; dest stride 16; max 24) ------------
        const u32 luNumLight = mpDeformationSpec->mLightTags.GetNumLocatorPoints();
        for (u32 luIndex = 0; luIndex < luNumLight; ++luIndex)
        {
            CGS_ASSERT_AT(luIndex < mpDeformationSpec->mLightTags.GetNumLocatorPoints(), "luIndex < muNumLocators", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 104);
            const LocatorPointSpec* lpLocator = mpDeformationSpec->mLightTags.GetLocatorSpec(luIndex);
            const ETagPointType leType = lpLocator->meTagPointType;
            CGS_ASSERT_AT(leType < E_TAGPOINT_COUNT, "lpLocator->meTagPointType < E_TAGPOINT_COUNT", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4164);
            CGS_ASSERT_AT(mLocatorData.miNumLightLocators < KI_NUM_LIGHT_LOCATORS,
                       "mLocatorData.miNumLightLocators < KI_MAX_LIGHT_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4165);
            mLocatorData.maLightLocators[mLocatorData.miNumLightLocators] = lpLocator->mLocatorMatrix;
            mLocatorData.maLightLocatorTypes[mLocatorData.miNumLightLocators] = leType;
            ++mLocatorData.miNumLightLocators;
        }

        // --- camera locators (asm: spec+44 count / spec+48 array; dest stride 16; max 1) ------------
        const u32 luNumCamera = mpDeformationSpec->mCameraTags.GetNumLocatorPoints();
        for (u32 luIndex = 0; luIndex < luNumCamera; ++luIndex)
        {
            CGS_ASSERT_AT(luIndex < mpDeformationSpec->mCameraTags.GetNumLocatorPoints(), "luIndex < muNumLocators", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 104);
            const LocatorPointSpec* lpLocator = mpDeformationSpec->mCameraTags.GetLocatorSpec(luIndex);
            const ETagPointType leType = lpLocator->meTagPointType;
            CGS_ASSERT_AT(leType < E_TAGPOINT_COUNT, "lpLocator->meTagPointType < E_TAGPOINT_COUNT", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4176);
            CGS_ASSERT_AT(mLocatorData.miNumCameraLocators < KI_NUM_CAMERA_LOCATORS,
                       "mLocatorData.miNumCameraLocators < KI_MAX_CAMERA_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4177);
            mLocatorData.maCameraLocators[mLocatorData.miNumCameraLocators] = lpLocator->mLocatorMatrix;
            mLocatorData.maCameraLocatorTypes[mLocatorData.miNumCameraLocators] = leType;
            ++mLocatorData.miNumCameraLocators;
        }
    }

    // =============================================================================================
    // UpdateLocators @0x8260A018
    //
    // Refresh the camera / light / generic locator transforms from the current graphics-vehicle
    // transform. The asm:
    //   1) fetches the graphics-vehicle transform (SimpleVehiclePhysics::GetGraphicsVehicleTransform)
    //      and inverts it into the parent space passed to every UpdateLocator call (the vsubfp/vmrglw
    //      block builds the inverse-affine).
    //   2) walks the three locator groups in order -- GENERIC (count <= 15), LIGHT (count <= 24), CAMERA
    //      (count <= 1) -- each with a per-group max-count tripwire and a per-iteration index tripwire
    //      (luIndex < muNumLocators).
    //   3) calls UpdateLocator(transformSlot, typeSlot, &locatorSpec, parentTransform, lpPartMgr) for
    //      each locator, advancing the transform slot by 64 bytes (one Matrix44Affine) and the locator
    //      spec by 80 bytes (one LocatorPointSpec).
    // The per-group bounds, the strides + the asserts are exact.
    // =============================================================================================
    void DeformableObject::UpdateLocators(DetachedPartManager* lpPartMgr)
    {
        CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4202);   // line 4202 (non-gating)
        const Matrix44Affine lInverseGraphics =
            rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
                GetVehiclePhysics()->GetGraphicsVehicleTransform());

        // (2a) GENERIC locators (max KI_MAX_GENERIC_LOCATORS == 15).
        const LocatorPointSpecList& lrGeneric = mpDeformationSpec->mGenericTags;
        const s32 liNumGeneric = static_cast<s32>(lrGeneric.GetNumLocatorPoints());
        CGS_ASSERT_AT(liNumGeneric <= 15, "(int32_t)luNumLocators <= KI_MAX_GENERIC_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4205);  // line 4205
        for ( s32 li = 0; li < liNumGeneric; ++li )
        {
            CGS_ASSERT_AT(static_cast<u32>(li) < lrGeneric.GetNumLocatorPoints(),
                       "luIndex < muNumLocators", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 104);  // BrnStreamedDeformationSpec.h:104
            UpdateLocator(mLocatorData.maGenericLocators[li], mLocatorData.maGenericLocatorTypes[li],
                          lrGeneric.GetLocatorSpec(static_cast<u32>(li)), lInverseGraphics, lpPartMgr);
        }

        // (2b) LIGHT locators (max KI_MAX_LIGHT_LOCATORS == 24).
        const LocatorPointSpecList& lrLight = mpDeformationSpec->mLightTags;
        const s32 liNumLight = static_cast<s32>(lrLight.GetNumLocatorPoints());
        CGS_ASSERT_AT(liNumLight <= 24, "(int32_t)luNumLocators <= KI_MAX_LIGHT_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4220);  // line 4220
        for ( s32 li = 0; li < liNumLight; ++li )
        {
            CGS_ASSERT_AT(static_cast<u32>(li) < lrLight.GetNumLocatorPoints(),
                       "luIndex < muNumLocators", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 104);  // BrnStreamedDeformationSpec.h:104
            UpdateLocator(mLocatorData.maLightLocators[li], mLocatorData.maLightLocatorTypes[li],
                          lrLight.GetLocatorSpec(static_cast<u32>(li)), lInverseGraphics, lpPartMgr);
        }

        // (2c) CAMERA locators (max KI_MAX_CAMERA_LOCATORS == 1).
        const LocatorPointSpecList& lrCamera = mpDeformationSpec->mCameraTags;
        const s32 liNumCamera = static_cast<s32>(lrCamera.GetNumLocatorPoints());
        CGS_ASSERT_AT(liNumCamera <= 1, "(int32_t)luNumLocators <= KI_MAX_CAMERA_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4236);  // line 4236
        for ( s32 li = 0; li < liNumCamera; ++li )
        {
            CGS_ASSERT_AT(static_cast<u32>(li) < lrCamera.GetNumLocatorPoints(),
                       "luIndex < muNumLocators", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 104);  // BrnStreamedDeformationSpec.h:104
            UpdateLocator(mLocatorData.maCameraLocators[li], mLocatorData.maCameraLocatorTypes[li],
                          lrCamera.GetLocatorSpec(static_cast<u32>(li)), lInverseGraphics, lpPartMgr);
        }
    }

    // ARTIST 0x825E0EC8: start at the streamed rest frame, apply driven-point skinning,
    // then follow a hinged physical part in the vehicle's graphics frame.
    void DeformableObject::UpdateLocator(Matrix44Affine& lrTransform, ETagPointType& lreType,
                                         const LocatorPointSpec* lpSpec,
                                         const rw::math::vpu::Matrix44Affine& lrInverseVehicleGraphics,
                                         DetachedPartManager* lpPartMgr)
    {
        CGS_ASSERT_AT(lpSpec != 0, "lpLocator", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4272);
        CGS_ASSERT_AT(lpSpec->mu8SkinPoint < 128, "lpLocator->mu8SkinPoint < 128", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4273);
        CGS_ASSERT_AT(lpPartMgr != 0, "lpDetachedPartManager", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4274);

        const s32 liPartIndex = lpSpec->miIkPartIndex;
        CGS_ASSERT_AT(liPartIndex < mpDeformationSpec->GetNumberOfIKParts(),
                   "liPartIndex < mpDeformationSpec->GetNumIKParts()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4277);

        lrTransform = lpSpec->mLocatorMatrix;
        lrTransform.wAxis = rw::math::vpu::Add(
            lrTransform.wAxis, maVerletOffsets_Scratch[lpSpec->mu8SkinPoint].GetVector3());

        if (liPartIndex == -1)
            return;

        if (maPartStates[liPartIndex] == E_PART_STATE_HINGED)
        {
            // Console reloads the rest matrix in this arm, then adds the streamed mesh
            // offset and subtracts both the part graphics position and vehicle COM offset.
            const Vector3& lrMeshOffset = mpDeformationSpec->mMeshOffset;
            const Vector3& lrPartGraphicsPosition =
                maIKParts[liPartIndex].GetSpec()->GetPartGraphicsTransform().wAxis;
            const Vector3& lrCOMOffset =
                GetVehiclePhysics()->GetAttribs()->mBaseAttribs.mCOMOffset;
            lrTransform.wAxis.mV = __vaddfp(lrTransform.wAxis.mV,
                __vsubfp(__vsubfp(lrMeshOffset.mV, lrCOMOffset.mV), lrPartGraphicsPosition.mV));

            const PhysicalBodyPart* lpPart =
                lpPartMgr->GetPartFromIndex(static_cast<u16>(maIKParts[liPartIndex].GetPartPoolIndex()));
            // First product: physical part transform with local graphics minus initial COM
            // offset rotated into world. Second product: world to vehicle graphics space.
            lrTransform = rw::math::vpu::Mult(lrTransform, lpPart->GetEventRenderTransform());
            lrTransform = rw::math::vpu::Mult(lrTransform, lrInverseVehicleGraphics);
        }

        if (maPartStates[liPartIndex] == E_PART_STATE_DETATCHED)
            lreType = E_TAGPOINT_COUNT;
    }

    // =============================================================================================
    // ClearStoredContacts @0x825BA350
    //
    // Reset every deformation sensor's post-physics scratch + stored-contact count to the canonical rest
    // state -- the same reset ClearNonWorldContacts performs at its tail, applied across all bare
    // deformation sensors:
    //   mfMaxPointDisplacement = 100.0  (sensor +280)
    //   maPostPhysicsVec0 / maPostPhysicsVec1 zeroed (sensor +288 / +304, two stvx128 0)
    //   mu32PostPhysicsReset = 0        (sensor +384)
    //   mi32NumStoredContacts = 0       (sensor +408)
    // The mpDeformationSpec tripwire (line 4336) is non-gating.
    // Caller (X360 xref): VehicleManager::ClearSnappedNetworkCarContacts / PhysicalTrafficManager.
    // =============================================================================================
    void DeformableObject::ClearStoredContacts()
    {
        CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp",
            4336);

        const u8 lu8NumSensors = static_cast<u8>(GetNumSensors() - 4);
        if (lu8NumSensors != 0)
        {
            u8 lu8Sensor = 0;
            do
            {
                maDeformationSensors[lu8Sensor].ClearStoredContacts();
                ++lu8Sensor;
            } while (lu8Sensor < lu8NumSensors);
        }
    }

    // :361 / :365 -- the attached vehicle physics body, through the embedded VehicleRigidBody.
    Vehicle::VehiclePhysics* DeformableObject::GetVehiclePhysics()
    {
        return mVehicleBody.GetVehiclePhysics();
    }

    const Vehicle::VehiclePhysics* DeformableObject::GetVehiclePhysics() const
    {
        return mVehicleBody.GetVehiclePhysics();
    }

    // :370 -- the attached body's world transform (vehPhys+0x10), copied out.
    void DeformableObject::GetTransform(Matrix44Affine& lrOut) const
    {
        lrOut = mVehicleBody.GetVehiclePhysics()->GetTransform();
    }

    // :383 -- the world -> model affine inverse of the attached body's transform.
    // NO out-of-line symbol on either console: every caller inlines it.
    // The X360 inlining that forced it is DeformationSensor::ValidateAndAddContact @0x825E1788's
    // vehicle arm -- 0x825E1970..0x825E198C is the vmrglw/vmrghw 3x3 transpose and
    // 0x825E199C..0x825E19A4 the negated-Pos cascade, i.e. exactly
    // rw::math::vpu::InverseOfMatrixWithOrthonormal3x3 over vehPhys+0x10 (mTransform). The DWARF
    // names the pair explicitly in that function's inline list (BrnPhysicsUnity2.cpp:10334:
    // GetInverseTransform -> InverseOfMatrixWithOrthonormal3x3), so this body is that call, not a
    // guess. The 3x3 is a pure rotation on a vehicle body, which is why the cheap orthonormal
    // inverse (transpose + -R^T*Pos) is the one the console uses rather than the general adjugate.
    void DeformableObject::GetInverseTransform(Matrix44Affine& lrOut)
    {
        lrOut = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
            mVehicleBody.GetVehiclePhysics()->GetTransform());
    }

    // :387 -- the attached body's world-space linear velocity (vehPhys+0x50), copied out.
    void DeformableObject::GetLinearVelocity(Vector3& lrOut) const
    {
        lrOut = mVehicleBody.GetVehiclePhysics()->GetLinearVelocity();
    }

    // :394 -- the attached body's body-space box half extents (vehPhys+0x6A0,
    // SimpleVehiclePhysics::mHalfExtent). Named in the shipped WithBoxes assert stream
    // ("lpTrafficModel->GetHalfExtents(): ", BrnDeformationManager.cpp:1580).
    Vector3 DeformableObject::GetHalfExtents()
    {
        return mVehicleBody.GetVehiclePhysics()->GetHalfExtent();
    }
}
}

#undef CGS_ARTIST_FILE_WHEEL_H
