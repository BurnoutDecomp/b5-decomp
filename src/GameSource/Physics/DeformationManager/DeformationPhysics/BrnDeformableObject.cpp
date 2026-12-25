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
    inline Vehicle::RaceCarPhysics* DeformableObject::AsRaceCarPhysics()
    {
        return static_cast<Vehicle::RaceCarPhysics*>(mVehicleBody.GetVehiclePhysics());
    }
    inline const Vehicle::RaceCarPhysics* DeformableObject::AsRaceCarPhysics() const
    {
        return static_cast<const Vehicle::RaceCarPhysics*>(mVehicleBody.GetVehiclePhysics());
    }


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
    // debug-menu global not in-tree; defined here (default: parts enabled == true,
    // i.e. the non-degenerate path the asm takes when the flag is set).
    bool gbDeformationPartsEnabled = true;   // FLAG: byte_82F2A345 (.data, 1 in the image); ARTIST loads it at every test, so it is not const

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

		// unk_82FB9B30 <- flt_82002138 = 0.01, static-init splat @0x82C5DAA0.


        inline u32 SpecNumSensors(const StreamedDeformationSpec* lpSpec)
        {
            return static_cast<u32>(lpSpec->GetNumDeformationSensors());
        }

	}

    DeformableObject::DeformableObject()
    {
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
        mLastLinearVelocityPlusEntityRadius.SetPlus(lvfSize);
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
    bool DeformableObject::Prepare(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput, u16 lu16DeformableObjectIndex,
                                   const AddDeformationModelEvent& lEvent,
                                   CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                                   DetachedPartManager* lpDetachedPartManager, DetachedWheelManager* lpDetachedWheelManager,
                                   CgsNumeric::Random& lRandom)
    {
        mHandlingBodyID = lEvent.mHandlingBodyID;
        mGlobalEntityId = lEvent.mGlobalEntityId;
        mpDeformationSpec = *reinterpret_cast<const StreamedDeformationSpec* const*>(lEvent.mModelHandle.mpResourceMemory);
        mi16NumPhysicalParts = 0;
        mi16NumHingedParts = 0;
        mu16DeformableObjectIndex = lu16DeformableObjectIndex;
        mbDoSweptSphereTests = lEvent.mbDoSweptSphereTests;
        mbActive = true;
        meAbsorptionSet = E_ABSORPTIONSET_NORMAL;
        mi8NumPartsToForceHinging = 0;
        mbDontPlayGlassPaneEffects = false;

        mVehicleBody.Prepare(lEvent.mpVehiclePhysics);
        mImpulsePasser.Prepare();

        ResetDeformation(lpSimInput, lpSceneInterface, lpDetachedPartManager, lpDetachedWheelManager,
                         lEvent.mfInitialDamageAmount, lEvent.meBaseDeformationType, false, lRandom);

        return true;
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

    // ARTIST 0x82639D60 (DWARF BrnDeformableObject.cpp:445). Puts the car back to its built shape, or straight into a damaged one:
    // sensors, tag points, driven points and parts are rebuilt, the IK is settled, and the wheels and glass are made whole again.
    void DeformableObject::ResetDeformation(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                                            DetachedPartManager* lpDetachedPartManager, DetachedWheelManager* lpDetachedWheelManager,
                                            VecFloat lvfInitialDamage, DeformationResetType leDeformationType, bool lbForceFullIKSolve,
                                            CgsNumeric::Random& lRandom)
    {
        s32 i;
        bool lbBeingSetToADamageState = !rw::math::vpu::IsZero(lvfInitialDamage);
        bool lbResetParts = !lbBeingSetToADamageState;
        if (static_cast<s32>(leDeformationType) == 1)
        {
            lbResetParts = true;
        }
        CalculateDriveTimeLimits();
        CGS_ASSERT_AT(lbResetParts || (miNumIKBodyParts != 0), "lbResetParts || (miNumIKBodyParts != 0)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 463);
        if (lbResetParts)
        {
            RemovePhysicalPartsAndJoints(lpSimInput, lpSceneInterface, lpDetachedPartManager);
        }
        else
        {
            ResetJointVelocities(lpDetachedPartManager);
        }
        lpDetachedWheelManager->RemoveVehicleWheels(lpSimInput, lpSceneInterface, mHandlingBodyID);

        Vector3Plus lv3pCompressionScale_Scratch;
        Vector3 lvPosLimits;
        Vector3 lvNegLimits;
        CgsGeometric::AxisAlignedBox lAABB;
        mpDeformationSpec->GetBoundingBox(lAABB);
        Vector3 lDamagePoint;
        if (lRandom.RandomBool())
        {
            lDamagePoint = lAABB.mMax - Vector3(0.3f, 0.0f, 0.3f);
        }
        else
        {
            lDamagePoint = lAABB.mMax;
            lDamagePoint.SetX(-lDamagePoint.GetX());
            lDamagePoint = lDamagePoint - Vector3(-0.3f, 0.0f, 0.3f);
        }
        GetInitialCompressionScalesAndLimits(leDeformationType, lvfInitialDamage, lv3pCompressionScale_Scratch, lvPosLimits, lvNegLimits);
        ResetSensors(lv3pCompressionScale_Scratch, lvPosLimits, lvNegLimits, lDamagePoint);

        miNumTagPoints = mpDeformationSpec->GetNumTagPoints();
        for (s32 liTagPointIndex = 0; liTagPointIndex < miNumTagPoints; ++liTagPointIndex)
        {
            maTagPoints[liTagPointIndex].Construct(mpDeformationSpec->GetTagPointSpec(liTagPointIndex), maDeformationSensors);
        }
        miNumDrivenPoints = mpDeformationSpec->GetNumDrivenPoints();
        for (s32 liDrivenPointIndex = 0; liDrivenPointIndex < miNumDrivenPoints; ++liDrivenPointIndex)
        {
            maDrivenPoints[liDrivenPointIndex].Construct(mpDeformationSpec->GetDrivenPointSpec(liDrivenPointIndex), maTagPoints);
        }
        for (i = 0; i < 128; ++i)
        {
            maVerletOffsets_Scratch[i].SetZero();
        }

        if (lbResetParts)
        {
            s32 liPartIndex;
            IKBodyPart* lpPart;
            miNumIKBodyParts = mpDeformationSpec->GetNumIKParts();
            for (s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
            {
                mu8WheelTagPointIndices[liWheelIndex] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
            }
            for (liPartIndex = 0; liPartIndex < miNumIKBodyParts; ++liPartIndex)
            {
                lpPart = &maIKParts[liPartIndex];
                lpPart->Construct(mpDeformationSpec->GetDrivenPartSpec(liPartIndex), maDrivenPoints, maTagPoints);
                PrepareIKPart(liPartIndex);
                mau8PhysicalBodyPartPoolIndex[liPartIndex] = 255;
            }
            for (liPartIndex = miNumIKBodyParts; liPartIndex < 50; ++liPartIndex)
            {
                maPartStates[liPartIndex] = E_PART_STATE_UNUSED;
                mau8PhysicalBodyPartPoolIndex[liPartIndex] = 255;
            }
        }

        miNumAttachedExhausts = 0;
        for (s32 liPartIndex = 0; liPartIndex < miNumIKBodyParts; ++liPartIndex)
        {
            IKBodyPart* lpPart = &maIKParts[liPartIndex];
            if (lpPart->IsExhaustPart()
                && (maPartStates[liPartIndex] == E_PART_STATE_ATTACHED_IK || maPartStates[liPartIndex] == E_PART_STATE_HINGED))
            {
                ++miNumAttachedExhausts;
            }
        }

        UpdateIK(rw::math::vpu::GetVecFloat_One());
        if (lbBeingSetToADamageState && lbForceFullIKSolve)
        {
            const s32 KI_NUM_ITERS = 50;
            for (s32 liLoop = 0; liLoop < KI_NUM_ITERS; ++liLoop)
            {
                UpdateIK(rw::math::vpu::GetVecFloat_One());
            }
        }
        UpdateSkinningOffsets();
        for (s32 liGlass = 0; liGlass < 10; ++liGlass)
        {
            maGlassPaneStates[liGlass] = E_GLASS_STATE_INTACT;
        }

        for (i = 0; i < 4; ++i)
        {
            Vehicle::Wheel* lpWheel = mVehicleBody.GetVehiclePhysics()->SimpleVehiclePhysics::GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(i));
            const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(i);
            const TagPoint* lpTagPoint = &maTagPoints[lpWheelSpec->liTagPointIndex];
            Vector3 lWheelPos = lpTagPoint->GetPosition();
            lWheelPos.SetY(lpWheel->GetPosition().GetY());
            lpWheel->SetPosition(lWheelPos);
            lpWheel->Attach();
        }
        for (s32 liGlass = 0; liGlass < 10; ++liGlass)
        {
            maGlassPaneStates[liGlass] = E_GLASS_STATE_INTACT;
        }
        if (!gbDeformationPartsEnabled)
        {
            for (i = 0; i < 50; ++i)
            {
                maPartStates[i] = E_PART_STATE_NON_DETACHABLE;
            }
        }
        PrepareLocators();
        mVehicleBody.GetVehiclePhysics()->ClearStartedDeforming();
        mImpulsePasser.SetCollidableBodyMap(0, &mVehicleBody);
        mCullGroup = 1;

        if (lbBeingSetToADamageState && lbResetParts)
        {
            mi8NumPartsToForceHinging = static_cast<s8>(static_cast<u32>(static_cast<f32>(lvfInitialDamage * KVF_DAMAGE_AMOUNT_TO_NUM_DETACHED_PARTS_RECIP)) + 1);
        }
        else
        {
            mi8NumPartsToForceHinging = 0;
        }
        mbBonnetHasOpened = mbBonnetHasOpened && !lbResetParts;
        mbBonnetLatchedDown = mbBonnetLatchedDown && !lbResetParts;
        mbIKUpdateRequired = lbBeingSetToADamageState;
        mbDontPlayGlassPaneEffects = lbBeingSetToADamageState;
        mbForceWheelsToDetach = false;
        mbShowtimeShunting = false;
        meAbsorptionSet = E_ABSORPTIONSET_NORMAL;
        mWheelTwistLimits.SetZero();
        miNumBrokenWheels = 0;
        if (static_cast<s32>(leDeformationType) == 1)
        {
            mfNoDamageTimer = 1.5f;   // ARTIST 0x820945DC
            meAbsorptionSet = E_ABSORPTIONSET_INVINCIBLE;
        }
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

    // ARTIST 0x826074B0 (DWARF BrnDeformableObject.cpp:693). A part's detachable flag seeds its state, then a wheel arch records
    // which tag point carries each wheel: the front / rear pair parts give both sides, the single arches give their own side.
    // The jump table 0x82607550 orders the six cases; the asserted lines (722 .. 777) give their order in the source.
    void DeformableObject::PrepareIKPart(s32 liPartIndex)
    {
        IKBodyPart* lpPart = &maIKParts[liPartIndex];

        if (lpPart->DetachablePart())
        {
            maPartStates[liPartIndex] = E_PART_STATE_ATTACHED_IK;
        }
        else
        {
            maPartStates[liPartIndex] = E_PART_STATE_NON_DETACHABLE;
        }

        if (!gbDeformationPartsEnabled)
        {
            maPartStates[liPartIndex] = E_PART_STATE_NON_DETACHABLE;
        }

        s32 liStartIndexOfTagPoints = mpDeformationSpec->GetDrivenPartSpec(liPartIndex)->GetStartIndexOfTagPoints();
        switch (static_cast<s32>(lpPart->GetPartType()))
        {
            case E_BODY_PART_WHEEL_REAR_PAIR:
            {
                s32 liLeftMostIndex = lpPart->FindLeftMostTagPoint();
                s32 liRightMostIndex = lpPart->FindRightMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 722);
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 723);
                mu8WheelTagPointIndices[2] = static_cast<u8>(liLeftMostIndex + liStartIndexOfTagPoints);
                mu8WheelTagPointIndices[3] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_FRONT_PAIR:
            {
                s32 liLeftMostIndex = lpPart->FindLeftMostTagPoint();
                s32 liRightMostIndex = lpPart->FindRightMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 738);
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 739);
                mu8WheelTagPointIndices[0] = static_cast<u8>(liLeftMostIndex + liStartIndexOfTagPoints);
                mu8WheelTagPointIndices[1] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_FR:
            {
                s32 liRightMostIndex = lpPart->FindRightMostTagPoint();
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 750);
                mu8WheelTagPointIndices[1] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_RR:
            {
                s32 liRightMostIndex = lpPart->FindRightMostTagPoint();
                CGS_ASSERT_AT(liRightMostIndex != -1, "liRightMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 759);
                mu8WheelTagPointIndices[3] = static_cast<u8>(liRightMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_FL:
            {
                s32 liLeftMostIndex = lpPart->FindLeftMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 768);
                mu8WheelTagPointIndices[0] = static_cast<u8>(liLeftMostIndex + liStartIndexOfTagPoints);
                break;
            }
            case E_BODY_PART_WHEEL_RL:
            {
                s32 liLeftMostIndex = lpPart->FindLeftMostTagPoint();
                CGS_ASSERT_AT(liLeftMostIndex != -1, "liLeftMostIndex != -1", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 777);
                mu8WheelTagPointIndices[2] = static_cast<u8>(liLeftMostIndex + liStartIndexOfTagPoints);
                break;
            }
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
            const SensorSpec* lpSensorSpec = mpDeformationSpec->GetSensorSpec(liSensor);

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
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1027);

        u8 lu8NumSensors = mpDeformationSpec->GetNumDeformationSensors();   // :1029

        for ( s32 liSensorIndex = 0; liSensorIndex < lu8NumSensors; ++liSensorIndex )   // :1034
        {
            Vector3 lLocalVel = mVehicleBody.GetVehiclePhysics()->GetLocalVelocity(maDeformationSensors[liSensorIndex].GetLocalPosition(), rw::physics::BODY_SPACE);   // :1037
            maDeformationSensors[liSensorIndex].SetPointDisplacement(lLocalVel * lvfTimeStep);
        }
    }

    bool DeformableObject::ApplyCarWorldImpulse(const StoredImpulseContact& lContact,
                                                VecFloat lvfTimeStep, VecFloat lvfIteration,
                                                s32 liSensorIndex)
    {
        Vector3 lPointVel = mVehicleBody.GetVehiclePhysics()->GetLocalVelocity(lContact.mPointOnA, rw::physics::WORLD_SPACE);   // :1057

        if ( vpu::Dot(lPointVel, lContact.mNormal) >= vpu::GetVecFloat_Zero() )
        {
            return false;
        }

        Vector3  lImpulse;                                                // :1066
        VecFloat lvfRestitution;                                          // :1067
        VecFloat lvfInvInertia;                                           // :1068

        lvfRestitution = GetVehicleWorldRestitution(lContact);
        mVehicleBody.GetVehiclePhysics()->CalculateCollisionImpulseWithInanimateObject(lContact.mPointOnA, lPointVel, lContact.mNormal,
                                                                                      lvfRestitution, &lImpulse, &lvfInvInertia);

        if ( !mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime() )
        {
            lImpulse *= (lvfIteration + vpu::GetVecFloat_One()) * vpu::GetVecFloat_Half();
        }
        else
        {
            Vehicle::RaceCarPhysics* lpRaceCarPhysics = static_cast<Vehicle::RaceCarPhysics*>(mVehicleBody.GetVehiclePhysics());   // :1087

            if ( vpu::Sgn(lContact.mNormal.Y()) * lContact.mNormal.Y() * lContact.mNormal.Y()
                 >= lContact.mNormal.X() * lContact.mNormal.X() + lContact.mNormal.Z() * lContact.mNormal.Z() )
            {
                lpRaceCarPhysics->SetJustBounced(lContact.mPointOnA, false, false, 0);

                if ( lpRaceCarPhysics->ShouldBounceBoostNextImpact() )
                {
                    lImpulse *= KF_SHOWTIME_BOUNCE_BOOST_SCALE;
                    f32 lfMinBouncePower = (KF_SHOWTIME_MIN_WORLD_BOUNCE_POWER * mVehicleBody.GetVehiclePhysics()->GetMass()).GetFloat();   // :1101
                    lImpulse.SetY(rw::math::fpu::Max(lImpulse.Y().GetFloat(), lfMinBouncePower));
                }
            }
        }

        VecFloat lvfImpulseMagnitude = vpu::Magnitude(lImpulse);   // :1108
        lImpulse = vpu::Normalize(lImpulse);

        ImpulseParams lParams;                                     // :1111
        lParams.mImpulsePosition       = lContact.mPointOnA;
        lParams.mvfInverseInertia      = lvfInvInertia;
        lParams.mePositionSpace        = rw::physics::WORLD_SPACE;
        lParams.mpImpulsePasser        = &mImpulsePasser;
        lParams.mvfTimeStep            = lvfTimeStep;
        lParams.mbWorldContact         = true;
        lParams.mvfVelocityAlongNormal = vpu::Abs(vpu::Dot(lPointVel, lContact.mNormal));

        ApplySensorImpulse(lvfTimeStep, lContact, lParams, lPointVel, lImpulse, lvfImpulseMagnitude,
                           GetDeformationSensor(liSensorIndex), true, false);

        return true;
    }

    // ---------------------------------------------------------------------------------------------
    // ApplyCarCarImpulse
    // ---------------------------------------------------------------------------------------------
    bool DeformableObject::ApplyCarCarImpulse(const StoredImpulseContact& lContact, VecFloat lvfTimeStep,
                                              VecFloat lvfIteration, s32 liSensorIndex,
                                              CgsNumeric::Random& lRandom)
    {
        CGS_ASSERT_AT(lContact.mpOtherSensor, "lContact.mpOtherSensor", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1149);
        CGS_ASSERT_AT(lContact.mpOtherVehicle, "lContact.mpOtherVehicle", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1150);

        mVehicleBody.GetVehiclePhysics()->SetFrozen(false);
        mVehicleBody.GetVehiclePhysics()->ResetCoolDown();

        Vector3 lPointVel;         // :1155
        Vector3 lPoint2Vel;        // :1156
        lPointVel = mVehicleBody.GetVehiclePhysics()->GetLocalVelocity(lContact.mPointOnA, rw::physics::WORLD_SPACE);
        lPoint2Vel = lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics()->GetLocalVelocity(lContact.mPointOnB, rw::physics::WORLD_SPACE);
        Vector3 lRelativeMotion = lPointVel - lPoint2Vel;                          // :1160

        VecFloat lvfClosingSpeed = vpu::Dot(lRelativeMotion, -lContact.mNormal);   // :1163
        if ( lvfClosingSpeed <= vpu::GetVecFloat_Zero() )
        {
            return false;
        }

        Vector3  lImpulse;                                      // :1169
        VecFloat lvfInvInertiaA;                                // :1170
        VecFloat lvfInvInertiaB;                                // :1171
        VecFloat lvfRestitution = vpu::GetVecFloat_Zero();      // :1172

        mVehicleBody.GetVehiclePhysics()->CalculateCollisionImpulseWithBody(*lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics(),
                                                                           lContact.mPointOnA, lContact.mPointOnB, lRelativeMotion, -lContact.mNormal,
                                                                           lvfRestitution, &lImpulse, &lvfInvInertiaA, &lvfInvInertiaB);

        if ( !mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime() )
        {
            lImpulse *= (lvfIteration + vpu::GetVecFloat_One()) * vpu::GetVecFloat_Half();

            if ( GetGlobalEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
            {
                if ( lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime()
                     || lContact.mpOtherVehicle->mbShowtimeShunting )
                {
                    mbShowtimeShunting = true;
                    lImpulse *= KF_SHOWTIME_HIT_BY_PLAYER_CAR_IMPULSE_SCALE;
                }
            }
        }
        else
        {
            if ( lContact.mpOtherVehicle->GetGlobalEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
            {
                Vehicle::RaceCarPhysics* lpRaceCarPhysics = static_cast<Vehicle::RaceCarPhysics*>(mVehicleBody.GetVehiclePhysics());   // :1205
                VecFloat lfNormalStressMagnitude = vpu::MagnitudeSquared(lImpulse);                                                    // :1209
                lpRaceCarPhysics->SetJustBounced(lContact.mPointOnA, true, lfNormalStressMagnitude >= KF_SHOWTIME_BIG_IMPACT_MAGNITUDE,
                                                 lContact.mpOtherVehicle->GetGlobalEntityId());

                VecFloat lfMinBouncePower = mVehicleBody.GetVehiclePhysics()->GetMass().GetFloat();                                    // :1218
                if ( lpRaceCarPhysics->IsBounceBoosting() )
                {
                    lfMinBouncePower *= KF_SHOWTIME_MIN_VEHICLE_BOOST_POWER;
                }
                else
                {
                    lfMinBouncePower *= KF_SHOWTIME_MIN_VEHICLE_BOUNCE_POWER;
                }
                lImpulse.SetY(vpu::Max(VecFloat(lImpulse.Y()), lfMinBouncePower));

                VecFloat lfMassFactorScale = vpu::Clamp(lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics()->GetMass() / 1500.0f,   // :1232
                                                        KF_SHOWTIME_MIN_VEHICLE_MASS_SCALE, KF_SHOWTIME_MAX_VEHICLE_MASS_SCALE);
                Vector3 lScale(KF_SHOWTIME_PLAYER_CAR_HIT_IMPULSE_SCALE, lfMassFactorScale, KF_SHOWTIME_PLAYER_CAR_HIT_IMPULSE_SCALE);    // :1237
                lImpulse *= lScale;

                Vector3 lLinearVelocity = mVehicleBody.GetVehiclePhysics()->GetLinearVelocity();                                       // :1244
                lLinearVelocity.SetY(rw::math::fpu::Max(lLinearVelocity.Y().GetFloat(), 0.0f));
                lpRaceCarPhysics->SetLinearVelocity(lLinearVelocity);

                lContact.mpOtherVehicle->mbForceWheelsToDetach = (lRandom.RandomUInt() % 3) == 0;
            }
        }

        VecFloat lvfImpulseMagnitude = vpu::Magnitude(lImpulse);   // :1255
        lImpulse = vpu::Normalize(lImpulse);

        ImpulseParams lParams;                                     // :1258
        lParams.mePositionSpace        = rw::physics::WORLD_SPACE;
        lParams.mImpulsePosition       = lContact.mPointOnA;
        lParams.mvfInverseInertia      = lvfInvInertiaA;
        lParams.mvfVelocityAlongNormal = lvfClosingSpeed;
        lParams.mvfTimeStep            = lvfTimeStep;
        lParams.mbWorldContact         = false;
        lParams.mpImpulsePasser        = &mImpulsePasser;

        ApplySensorImpulse(lvfTimeStep, lContact, lParams, lRelativeMotion, lImpulse, lvfImpulseMagnitude,
                           GetDeformationSensor(liSensorIndex), true, true);

        StoredImpulseContact lReverseContact;                      // :1278
        lContact.GetInverse(lReverseContact);
        lReverseContact.mpOtherVehicle = this;
        lReverseContact.mpOtherSensor  = GetDeformationSensor(liSensorIndex);

        lParams.mImpulsePosition  = lContact.mPointOnB;
        lParams.mvfInverseInertia = lvfInvInertiaB;
        lParams.mpImpulsePasser   = &lContact.mpOtherVehicle->mImpulsePasser;

        lContact.mpOtherVehicle->ApplySensorImpulse(lvfTimeStep, lReverseContact, lParams, -lRelativeMotion, -lImpulse, lvfImpulseMagnitude,
                                                    lContact.mpOtherSensor, false, true);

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
        ImpulseParams  lLocalImpulseParams = lImpulseParams;                              // :1323
        Matrix44Affine lRotation = mVehicleBody.GetVehiclePhysics()->GetTransform();      // :1324
        Vector3        lNormalFrictionImpulse;                                            // :1325
        Vector3        lVelocityFrictionImpulse;                                          // :1326

        lRotation.SetW(vpu::GetVector3_Zero());
        lNormalFrictionImpulse.SetZero();
        lVelocityFrictionImpulse.SetZero();
        lLocalImpulseParams.meAbsorptionSet = meAbsorptionSet;

        lpSensor->SetBiggestImpulseThisFrame(vpu::Max(lvfImpulseMagnitude, lpSensor->GetBiggestImpulseThisFrame()));

        if ( mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime() )
        {
            lLocalImpulseParams.mvfImpulseMagnitude = lvfImpulseMagnitude;
            mVehicleBody.GetVehiclePhysics()->ApplyShowtimeContactImpulse(lImpulseDir * lvfImpulseMagnitude, rw::physics::WORLD_SPACE,
                                                                          lLocalImpulseParams.mImpulsePosition, lLocalImpulseParams.mePositionSpace,
                                                                          lImpulseParams.mbWorldContact);
        }

        if ( mHandlingBodyID.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
             && !mVehicleBody.GetVehiclePhysics()->IsCrashing()
             && !mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime() )
        {
            lLocalImpulseParams.mvfMaximumAllowedAbsorption = KVF_DRIVING_COMPRESSION_FACTOR;
            lLocalImpulseParams.mvfAllowedCompressionFactor = KVF_DRIVING_COMPRESSION_FACTOR;

            if ( !kbAllowDriveTimeDeformation )
            {
                lLocalImpulseParams.mvfMaximumAllowedAbsorption = vpu::GetVecFloat_Zero();
                lLocalImpulseParams.mvfAllowedCompressionFactor = vpu::GetVecFloat_Zero();
            }
        }
        else
        {
            lLocalImpulseParams.mvfAllowedCompressionFactor = vpu::GetVecFloat_One();
            lLocalImpulseParams.mvfMaximumAllowedAbsorption = vpu::GetVecFloat_One();
        }

        lLocalImpulseParams.mWorldImpulseDirection = lImpulseDir;

        Vector3 lBBoxMin;   // :1367
        Vector3 lBBoxMax;   // :1368

        if ( !mVehicleBody.GetVehiclePhysics()->IsCrashing() )
        {
            VecFloat lvfRadius = lpSensor->GetRadius();                                      // :1372
            lBBoxMax = mDriveTimeBBoxLimitMax - lvfRadius;
            lBBoxMin = mDriveTimeBBoxLimitMin + lvfRadius;
        }
        else
        {
            VecFloat lvfLimitDistance = lpSensor->GetRadius() + vpu::GetVecFloat_Half();     // :1380
            lBBoxMax = mVehicleBody.GetVehiclePhysics()->GetDeformableAABB().mMax - lvfLimitDistance;
            lBBoxMin = mVehicleBody.GetVehiclePhysics()->GetDeformableAABB().mMin + lvfLimitDistance;
        }

        Vector3 maDirectionLimits[6];   // :1386
        maDirectionLimits[E_NSD_POS_XAXIS] = lBBoxMin;
        maDirectionLimits[E_NSD_NEG_XAXIS] = lBBoxMax;
        maDirectionLimits[E_NSD_POS_YAXIS] = lBBoxMin;
        maDirectionLimits[E_NSD_NEG_YAXIS] = lBBoxMax;
        maDirectionLimits[E_NSD_POS_ZAXIS] = lBBoxMin;
        maDirectionLimits[E_NSD_NEG_ZAXIS] = lBBoxMax;

        for ( s32 liAxis = 0; liAxis < 6; ++liAxis )   // :1393
        {
            Vector3 lAxisDir = vpu::TransformPoint(GetLocalAxisDirection(static_cast<ENextSensorDirection>(liAxis)), lRotation);   // :1395
            lLocalImpulseParams.mLimitVector = maDirectionLimits[liAxis];

            VecFloat lvfComponent = vpu::Dot(lImpulseDir * lvfImpulseMagnitude, lAxisDir);   // :1399
            lLocalImpulseParams.mvfImpulseMagnitude = lvfComponent;

            if ( lvfComponent > vpu::GetVecFloat_Zero() )
            {
                lLocalImpulseParams.meImpulseDirection = static_cast<ENextSensorDirection>(liAxis);

                if ( mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime() )
                {
                    lLocalImpulseParams.mvfImpulseMagnitude *= mVehicleBody.GetVehiclePhysics()->GetShowtimeDeformationScale();

                    if ( lContact.mpOtherVehicle != 0 )
                    {
                        lLocalImpulseParams.mvfImpulseMagnitude *= KF_SHOWTIME_HIT_CAR_DEFORM_SCALE;
                    }

                    f32 lfStrength = mVehicleBody.GetVehiclePhysics()->GetShowtimePlayerCarStrength();   // :1417
                    f32 lfImpulseStrength = rw::math::fpu::Clamp(1.5f - lfStrength, 0.5f, 1.5f);         // :1418, 0x820945DC / 0x82001DA0
                    lLocalImpulseParams.mvfImpulseMagnitude *= lfImpulseStrength;
                }
                else if ( lContact.mpOtherVehicle != 0
                          && ( lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime()
                               || lContact.mpOtherVehicle->mbShowtimeShunting ) )
                {
                    lLocalImpulseParams.mvfImpulseMagnitude *= KF_SHOWTIME_TRAFFIC_DEFORM_SCALE;
                }

                CGS_ASSERT_STREAM_AT(vpu::IsValid(lLocalImpulseParams.mvfImpulseMagnitude),
                                     "Invalid sensor impulse magnitude:\nlfImpulseMagnitude = " << lvfImpulseMagnitude.GetFloat()
                                         << "\nlAxisDir = " << lAxisDir << "\nlImpulseDir = " << lImpulseDir << "\n",
                                     CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1430);

                mbHasDeformedThisFrame = true;
                mVehicleBody.GetVehiclePhysics()->SetStartedDeforming();

                if ( mHandlingBodyID.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
                {
                    mVehicleBody.GetVehiclePhysics()->SetFatallyCrashing();
                }

                lpSensor->ApplyLocalImpulse(&lLocalImpulseParams);
            }
        }

        VecFloat lvfFrictionCo;         // :1447
        VecFloat lvfNormalFrictionCo;   // :1448

        if ( mVehicleBody.GetVehiclePhysics()->IsUsingAftertouch() && !mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleActuallyInShowtime() )
        {
            lvfFrictionCo = KVF_AFTERTOUCH_FRICTION_COEFF;
            lvfNormalFrictionCo = KVF_AFTERTOUCH_FRICTION_COEFF;
        }
        else if ( mVehicleBody.GetVehiclePhysics()->IsCrashing() )
        {
            if ( lLocalImpulseParams.mbWorldContact )
            {
                lvfNormalFrictionCo = KVF_WORLD_CRASH_NORMAL_FRICTION_COEFF;
                lvfFrictionCo = KVF_CRASH_FRICTION_COEFF;
            }
            else if ( lContact.mpOtherVehicle->mVehicleBody.GetVehiclePhysics()->IsCrashing() )
            {
                lvfNormalFrictionCo = KVF_CAR_CRASH_NORMAL_FRICTION_COEFF;
                lvfFrictionCo = KVF_CRASH_FRICTION_COEFF;
            }
            else
            {
                lvfNormalFrictionCo = vpu::GetVecFloat_Zero();
                lvfFrictionCo = KVF_CRASH_FRICTION_COEFF;
            }
        }
        else
        {
            lvfFrictionCo = vpu::GetVecFloat_Zero();
            lvfNormalFrictionCo = vpu::GetVecFloat_Zero();
        }

        Vector3 lMovementInPlane = lRelativeMotion - lContact.mNormal * vpu::Dot(lRelativeMotion, lContact.mNormal);   // :1482
        vpu::MaskScalar lvbIMagnitudeNoneZero = vpu::CompGreaterEqual(vpu::Abs(vpu::MagnitudeSquared(lMovementInPlane)), KVF_ZERO_FRICTION_TOLLERANCE);   // :1484

        if ( lvbIMagnitudeNoneZero.GetBool() )
        {
            Vector3  lFrictionDirection;                                                                                              // :1490
            VecFloat lvfSpeedInPlane;                                                                                                 // :1491
            VecFloat lvfFrictionSpeedFactor;                                                                                          // :1492
            static const VecFloat KVF_SPEED_TO_DAMPEN_FRICTION = vpu::GetVecFloat_One();                                              // :1494
            static const VecFloat KVF_SPEED_TO_DAMPEN_FRICTION_RECIP = vpu::GetVecFloat_One() / KVF_SPEED_TO_DAMPEN_FRICTION;         // :1495

            lvfSpeedInPlane = vpu::NormalizeReturnMagnitude(-lMovementInPlane, lFrictionDirection);
            lvfFrictionSpeedFactor = vpu::Clamp(lvfSpeedInPlane * KVF_SPEED_TO_DAMPEN_FRICTION_RECIP, vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());
            lvfImpulseMagnitude *= lvfFrictionSpeedFactor;
            lNormalFrictionImpulse = lFrictionDirection * lvfImpulseMagnitude * lvfNormalFrictionCo;

            Vector3 lLinearImpulse;    // :1512
            Vector3 lAngularImpulse;   // :1513
            mVehicleBody.GetVehiclePhysics()->GetImpulsesFromLocalImpulse(lNormalFrictionImpulse * lvfTimeStep, rw::physics::WORLD_SPACE,
                                                                         lContact.mPointOnA, rw::physics::WORLD_SPACE, &lLinearImpulse, &lAngularImpulse);

            if ( !lLocalImpulseParams.mbWorldContact )
            {
                VecFloat lvfImpulseScale = mVehicleBody.GetVehiclePhysics()->GetAttribs()->mCollisionAttribs.GetCarAngularImpulseScale();   // :1524
                lAngularImpulse *= lvfImpulseScale;
                lLinearImpulse *= lvfImpulseScale;
            }

            mVehicleBody.GetVehiclePhysics()->AddWorldSpaceImpulse(lLinearImpulse);
            mVehicleBody.GetVehiclePhysics()->AddWorldSpaceAngularImpulse(lAngularImpulse);

            if ( lLocalImpulseParams.mbWorldContact )
            {
                Vector3  lFrictionDirection;                                                            // :1538
                VecFloat lvfSpeedInPlane;                                                               // :1542
                lvfSpeedInPlane = vpu::NormalizeReturnMagnitude(-lMovementInPlane, lFrictionDirection);
                lVelocityFrictionImpulse = lFrictionDirection * lvfSpeedInPlane * mVehicleBody.GetVehiclePhysics()->GetMass() * lvfFrictionCo;
                mVehicleBody.GetVehiclePhysics()->AddLocalForce(lVelocityFrictionImpulse, rw::physics::WORLD_SPACE, lContact.mPointOnA, rw::physics::WORLD_SPACE);
            }

            VecFloat lfScratchAmount = lvfSpeedInPlane * lvfTimeStep * KVF_SCRATCH_COEFF * vpu::Min(lvfImpulseMagnitude, KVF_MAX_SCRATCH_IMPULSE);   // :1558
            if ( mVehicleBody.GetVehiclePhysics()->IsCrashing() )
            {
                lfScratchAmount *= KVF_MAX_SCRATCH_MULTIPLIER_IF_CRASHING;
            }
            lpSensor->AddScratch(lfScratchAmount);
        }

        if ( lbAddToSpy )
        {
            Vector3 lNormalStress = lImpulseDir * lvfImpulseMagnitude;                        // :1570
            Vector3 lFrictionStress = lVelocityFrictionImpulse + lNormalFrictionImpulse;      // :1571
            lpSensor->AddToContactSpy(lNormalStress, lFrictionStress);
        }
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

    // ARTIST 0x82649160 (DWARF BrnDeformableObject.cpp:1665): one frame of the deforming car. An AI car in its crash slow motion
    // gets a hundredth of the step; in road rage a crash of moderate age may twist a front wheel.
    bool DeformableObject::Update(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                  CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimOutput,
                                  const BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
                                  BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
                                  VecFloat lvfTimeStep, DetachedPartManager* lpDetachedPartManager,
                                  DetachedWheelManager* lpDetachedWheelManager,
                                  BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpContacts,
                                  CgsNumeric::Random& lRandom, s32 leGameMode)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1672);

        if (!GetVehiclePhysics()->IsFrozen())
        {
            if (mGlobalEntityId.GetOwner() == 1u && AsRaceCarPhysics()->IsInAICrashSlowMo())
            {
                lvfTimeStep = lvfTimeStep / 100.0f;
            }

            lpPhysicsModuleOutputBuffer->GetSceneInputInterface()->SetEntityRadius(mGlobalEntityId, GetEntitySphereSize());
            CGS_ASSERT_AT(GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f),
                          "GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1687);

            if (static_cast<s32>(meAbsorptionSet) == 4)
            {
                mfNoDamageTimer -= lvfTimeStep;
            }
            UpdateAbsorptionSet(leGameMode);
            UpdateContacts(lvfTimeStep, lRandom);
            UpdateOutputContactSpies(lpSimOutput, lpContacts);
            if (kbAllowDeformationDebug)
            {
                mbHasDeformedThisFrame = true;
            }
            UpdateSpinningDetachment(lpSimInput, lpPhysicsModuleOutputBuffer, lpDetachedPartManager, lvfTimeStep, lRandom);

            CgsDev::PerfMonCpu::StartMonitor(siUpdateSuspensionIK);
            UpdateIKSuspensionOffsets();
            CgsDev::PerfMonCpu::StopMonitor(siUpdateSuspensionIK);
            CgsDev::PerfMonCpu::StartMonitor(siUpdateLocators);
            UpdateLocators(lpDetachedPartManager);
            CgsDev::PerfMonCpu::StopMonitor(siUpdateLocators);

            mLastAngularVelocity = GetVehiclePhysics()->GetAngularVelocity();
            SetLastLinearVelocity(GetVehiclePhysics()->GetLinearVelocity());
            GetVehiclePhysics()->CalculateNewVelocity(lvfTimeStep);
            CheckForForcedDetachment(lpSimInput, lpPhysicsModuleOutputBuffer, lpDetachedPartManager, &lRandom, lvfTimeStep.GetFloat());

            mbIKUpdateRequired = mbIKUpdateRequired | mbHasDeformedThisFrame;
            GetVehiclePhysics()->mbDeformedThisFrame = mbHasDeformedThisFrame;

            BrnPhysics::Vehicle::VehiclePhysics* lpVehiclePhysics = GetVehiclePhysics();
            VecFloat lvfTimeCrashing = lpVehiclePhysics->GetTimeCrashing();
            if (GetHandlingBodyIdHighByte() == 1u
                && leGameMode == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE
                && miNumBrokenWheels == 0
                && lvfTimeCrashing > KVF_MIN_CRASH_TIME_TO_LOCK_WHEEL
                && lvfTimeCrashing < KVF_MAX_CRASH_TIME_TO_LOCK_WHEEL
                && lpVehiclePhysics->GetSpeedMPH() > KVF_MIN_SPEED_TO_LOCK_WHEEL
                && lpVehiclePhysics->GetTimeWithTraction() > KVF_MIN_CRASH_TIME_TO_LOCK_WHEEL
                && lpVehiclePhysics->IsCrashing())
            {
                BrnPhysics::Vehicle::Wheel* lpWheel = lRandom.RandomVecFloat() > rw::math::vpu::GetVecFloat_Half()
                    ? lpVehiclePhysics->SimpleVehiclePhysics::GetWheel(BrnPhysics::Vehicle::eFrontLeftWheel)
                    : lpVehiclePhysics->SimpleVehiclePhysics::GetWheel(BrnPhysics::Vehicle::eFrontRightWheel);
                CGS_ASSERT_AT(!lpWheel->IsDetached(), "lpWheel->IsAttached()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1767);
                if (!lpWheel->IsDetached())
                {
                    lpWheel->Twist();
                    ++miNumBrokenWheels;
                }
            }
        }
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
    void DeformableObject::UpdateIKAndLocators(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                               BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
                                               VecFloat lvfTimeStep, DetachedPartManager* lpDetachedPartManager,
                                               DetachedWheelManager* lpDetachedWheelManager,
                                               CgsNumeric::Random* lpRandom)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1801);
        CGS_ASSERT_AT(mbIKUpdateRequired || kbAllowDeformationDebug,
                      "mbIKUpdateRequired || gboEnableDeformationDebug", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1806);

        CgsDev::PerfMonCpu::StartMonitor(siCheckDetaching);
        CheckForDetachment(lpSimInput, lpPhysicsModuleOutputBuffer, lpDetachedPartManager, lvfTimeStep.GetFloat());
        CgsDev::PerfMonCpu::StopMonitor(siCheckDetaching);

        CgsDev::PerfMonCpu::StartMonitor(siUpdateIK);
        UpdateIK(0.05f);   // 0x820047C8
        UpdateIK(0.1f);    // 0x82004014
        UpdateIK(vpu::GetVecFloat_Half());
        UpdateIK(vpu::GetVecFloat_One());
        CgsDev::PerfMonCpu::StopMonitor(siUpdateIK);

        CgsDev::PerfMonCpu::StartMonitor(siUpdateSkinningOffsets);
        UpdateSkinningOffsets();
        CgsDev::PerfMonCpu::StopMonitor(siUpdateSkinningOffsets);

        CgsDev::PerfMonCpu::StartMonitor(siUpdateWheelsAndGlassPerfMon);
        UpdateWheels(lpSimInput, lpDetachedWheelManager, lvfTimeStep.GetFloat(), lpRandom);
        UpdateGlass(lvfTimeStep.GetFloat(),
                    lpPhysicsModuleOutputBuffer->GetDeformationOutputInterface(),
                    lpPhysicsModuleOutputBuffer->GetDeformationOutputInterfaceForEntityModules());
        CgsDev::PerfMonCpu::StopMonitor(siUpdateWheelsAndGlassPerfMon);

        UpdateDeformedBBox();
        mbIKUpdateRequired = false;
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
        for ( s32 liSensor = 0; liSensor < mpDeformationSpec->GetNumDeformationSensors(); ++liSensor )
        {
            StoredImpulseContact lContact;
            if ( maDeformationSensors[liSensor].GetImpulse(lContact) )
            {
                // "Impact time is %f on sensor %d/%d" (DWARF lStrStream :1861), a streamed tripwire.
                CGS_ASSERT_STREAM_AT(lContact.mfImpactTimeInFrame >= 0.0f && lContact.mfImpactTimeInFrame <= 1.0f,
                                     "Impact time is " << lContact.mfImpactTimeInFrame << " on sensor " << liSensor
                                         << "/" << mpDeformationSpec->GetNumDeformationSensors() << "\n",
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
        const s32 liNumIterations = 1;                           // :1890
        const VecFloat lvfIteration = vpu::GetVecFloat_Zero();   // :1892

        for ( s32 liIter = 0; liIter < liNumIterations; ++liIter )   // :1893
        {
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
        s32                                     liTagPointIndex;   // :1960
        BrnPhysics::Vehicle::EVehicleDrivenWheel leWheelEnum;      // :1961
        const Vehicle::Wheel*                   lpWheel;           // :1962
        Vector3                                 lOffset;           // :1963

        for ( s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex )   // :1966
        {
            if ( mu8WheelTagPointIndices[liWheelIndex] != KU_INVALID_WHEEL_TAG_POINT_INDEX )
            {
                liTagPointIndex = mu8WheelTagPointIndices[liWheelIndex];
                maTagPoints[liTagPointIndex].Update(vpu::GetVecFloat_One());

                leWheelEnum = static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheelIndex);
                lpWheel = &mVehicleBody.GetVehiclePhysics()->GetWheel(leWheelEnum);

                lOffset = maTagPoints[liTagPointIndex].GetOffsetFromInitialPosition();
                lOffset.Y() += lpWheel->GetSuspensionLength();

                if ( maTagPoints[liTagPointIndex].GetSpec()->IsSkinned() )
                {
                    maVerletOffsets_Scratch[liTagPointIndex].SetVector3(lOffset);
                    maVerletOffsets_Scratch[liTagPointIndex].SetPlus(maTagPoints[liTagPointIndex].GetScratchAmount());
                }
            }
        }
    }

    // ARTIST 0x8263A748 (DWARF BrnDeformableObject.cpp:2013). While the car crashes, its decaying spin total hinges one random
    // jointed part each time it passes KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT.
    void DeformableObject::UpdateSpinningDetachment(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                    BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
                                                    DetachedPartManager* lpDetachedPartManager, VecFloat lvfTimeStep,
                                                    CgsNumeric::Random& lRandom)
    {
        if (kbAllowRandomPartDetachment)
        {
            if (GetVehiclePhysics()->IsCrashing())
            {
                mAngularVelocitySum += (rw::math::vpu::Abs(GetVehiclePhysics()->GetAngularVelocity().GetX())
                                        + rw::math::vpu::Abs(GetVehiclePhysics()->GetAngularVelocity().GetY())
                                        + rw::math::vpu::Abs(GetVehiclePhysics()->GetAngularVelocity().GetZ())) * lvfTimeStep;
                mAngularVelocitySum *= rw::math::vpu::Pow(KF_ANGULAR_VELOCITY_DECAY, VecFloat(60.0f) * lvfTimeStep);
                if (mAngularVelocitySum > KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT)
                {
                    u8 luRandomPart = static_cast<u8>(lRandom.RandomUInt(0, 19));
                    s32 liPartIndex = GetNonDetachedJointedPart(luRandomPart);
                    if (liPartIndex != -1)
                    {
                        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        {
                            *CgsDev::Log::gpDebugPrint << "Hinging part due to spinning: " << liPartIndex << " my entity id: "
                                                       << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u64>(mHandlingBodyID) << "\n";
                        }
                        CGS_ASSERT_AT(maPartStates[ liPartIndex ] == E_PART_STATE_ATTACHED_IK,
                                      "maPartStates[ liPartIndex ] == E_PART_STATE_ATTACHED_IK", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2046);

                        s32 liJointIndex = lRandom.RandomUInt(0, maIKParts[liPartIndex].GetNumberOfJoints() - 1);
                        s32 liTagPointIndex;
                        for (liTagPointIndex = 0; liTagPointIndex < maIKParts[liPartIndex].GetNumberOfTagPoints(); ++liTagPointIndex)
                        {
                            if (maIKParts[liPartIndex].GetTagPoint(liTagPointIndex)->GetJointIndex() == liJointIndex)
                            {
                                break;
                            }
                        }
                        DetachPart(lpSimInput, lpPhysicsModuleOutputBuffer, lpDetachedPartManager, liPartIndex, liTagPointIndex, true);
                        mAngularVelocitySum = rw::math::vpu::GetVecFloat_Zero();
                    }
                }
            }
            else
            {
                mAngularVelocitySum = rw::math::vpu::GetVecFloat_Zero();
            }
        }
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

    // ARTIST 0x826307D0 (DWARF BrnDeformableObject.cpp:2395). Turns a skinned part into a physical one, hinged at a tag point's joint
    // or free, tells the other modules, and forgets the wheel tag points the part carried. The last exhaust only ever hinges.
    void DeformableObject::DetachPart(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                      BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
                                      DetachedPartManager* lpDetachedPartManager,
                                      s32 liPartIndex, s32 liTagPointToHangFrom, bool lbHinge)
    {
        IKBodyPart* lpPart = &maIKParts[liPartIndex];
        if (mi16NumPhysicalParts >= KI_MAX_PHYSICAL_PARTS)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Warning: detached parts full: " << mi16NumPhysicalParts << "\n";
            }
        }
        else
        {
            mAngularVelocitySum = rw::math::vpu::GetVecFloat_Zero();
            if (lpPart->GetMeshId() != -1 && (miNumAttachedExhausts > 1 || !lpPart->IsExhaustPart() || lbHinge))
            {
                Matrix44Affine lVehicleTransform;
                Matrix44Affine lPartLocalTransform;
                Vector3 lPartLinearVelocity;
                Vector3 lPartAngularVelocity;
                Vector3 lVehicleLinearVelocity;
                Vector3 lVehicleAngularVelocity;

                lPartLocalTransform = lpPart->GetPartGraphicsTransform();
                lPartLocalTransform.Pos() -= mpDeformationSpec->mMeshOffset;
                GetTransform(lVehicleTransform);
                lVehicleLinearVelocity = GetVehiclePhysics()->GetLinearVelocity();
                lVehicleAngularVelocity = GetVehiclePhysics()->GetAngularVelocity();
                lPartLinearVelocity = lVehicleLinearVelocity + rw::math::vpu::Cross(lVehicleAngularVelocity, lPartLocalTransform.Pos());
                lPartAngularVelocity = lVehicleAngularVelocity;

                PhysicalBodyPart* lpPhysicalBodyPart = lpDetachedPartManager->MakePartPhysical(
                    lpSimInput, mu16DeformableObjectIndex, this, mHandlingBodyID, mGlobalEntityId, liPartIndex, lpPart,
                    lPartLocalTransform, lVehicleTransform, lPartLinearVelocity, lPartAngularVelocity);
                if (lpPhysicalBodyPart != 0)
                {
                    DetachedPartNotificationEvent lEvent;
                    CGS_ASSERT_AT(lpPhysicalBodyPart->GetIKPartIndex() == liPartIndex,
                                  "lpPhysicalBodyPart->GetIKPartIndex() == liPartIndex", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2460);
                    CGS_ASSERT_AT(maPartStates[liPartIndex] == E_PART_STATE_ATTACHED_IK,
                                  "maPartStates[liPartIndex] == E_PART_STATE_ATTACHED_IK", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2461);

                    lpPart->SetPartPoolIndex(static_cast<s16>(lpPhysicalBodyPart->GetPoolIndex()));
                    maPartStates[liPartIndex] = E_PART_STATE_DETATCHED;
                    mau8PhysicalBodyPartPoolIndex[mi16NumPhysicalParts] = static_cast<u8>(lpPhysicalBodyPart->GetPoolIndex());
                    ++mi16NumPhysicalParts;

                    if (lbHinge)
                    {
                        CGS_ASSERT_AT(liTagPointToHangFrom < lpPart->GetNumberOfTagPoints() && liTagPointToHangFrom >= 0,
                                      "liTagPointToHangFrom < lpPart->GetNumberOfTagPoints() && liTagPointToHangFrom >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2475);
                        TagPoint* lpTagPoint = lpPart->GetTagPoint(liTagPointToHangFrom);
                        s32 liJointIndex = lpTagPoint->GetJointIndex();
                        CGS_ASSERT_AT(liJointIndex < lpPart->GetNumberOfJoints() && liJointIndex >= 0,
                                      "liJointIndex < lpPart->GetNumberOfJoints() && liJointIndex >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2483);
                        lpPart->SetActiveJointIndex(liJointIndex);
                        lpPhysicalBodyPart->SetJoinedToVehicle(lpPart->GetActiveJointSpec()->GetCarSpacePosition(), lPartLocalTransform.Pos(),
                                                               lpPart->GetActiveJointSpec()->GetMaxAngle(), liTagPointToHangFrom);
                        maPartStates[liPartIndex] = E_PART_STATE_HINGED;
                        ++mi16NumHingedParts;
                    }
                    else
                    {
                        lpPhysicalBodyPart->AddToSim(lpSimInput, lVehicleTransform, lPartLinearVelocity, lPartAngularVelocity);
                        if (lpPart->IsExhaustPart())
                        {
                            --miNumAttachedExhausts;
                        }
                    }

                    lEvent.mPointOnA = rw::math::vpu::TransformPoint(lPartLocalTransform.Pos(), lVehicleTransform);
                    lEvent.mVehicleId = mHandlingBodyID.GetEntityId();
                    lEvent.meType = maIKParts[liPartIndex].GetPartType();
                    lpPhysicsModuleOutputBuffer->GetDeformationOutputInterface()->AddDetachedPartNotification(lEvent);

                    switch (static_cast<s32>(lpPart->GetPartType()))
                    {
                        case E_BODY_PART_WHEEL_REAR_PAIR:
                            mu8WheelTagPointIndices[2] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            mu8WheelTagPointIndices[3] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            break;
                        case E_BODY_PART_WHEEL_FRONT_PAIR:
                            mu8WheelTagPointIndices[0] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            mu8WheelTagPointIndices[1] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            break;
                        case E_BODY_PART_WHEEL_FL:
                            mu8WheelTagPointIndices[0] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            break;
                        case E_BODY_PART_WHEEL_FR:
                            mu8WheelTagPointIndices[1] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            break;
                        case E_BODY_PART_WHEEL_RL:
                            mu8WheelTagPointIndices[2] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            break;
                        case E_BODY_PART_WHEEL_RR:
                            mu8WheelTagPointIndices[3] = KU_INVALID_WHEEL_TAG_POINT_INDEX;
                            break;
                    }
                }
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
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
        DetachedPartManager* lpDetachedPartManager)
    {
        s16 li16CurrentPart;   // :2585

        for ( li16CurrentPart = 0; li16CurrentPart < mi16NumPhysicalParts; ++li16CurrentPart )
        {
            s32 liPartIndex = lpDetachedPartManager->GetPartFromIndex(mau8PhysicalBodyPartPoolIndex[li16CurrentPart])->GetIKPartIndex();   // :2591

            CGS_ASSERT_AT(maPartStates[liPartIndex] == E_PART_STATE_HINGED || maPartStates[liPartIndex] == E_PART_STATE_DETATCHED,
                          "maPartStates[ liPartIndex ] == E_PART_STATE_HINGED || maPartStates[ liPartIndex ] == E_PART_STATE_DETATCHED",
                          CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2594);

            maPartStates[liPartIndex] = E_PART_STATE_ATTACHED_IK;
            lpDetachedPartManager->RemovePart(lpSimInput, lpSceneInterface, mau8PhysicalBodyPartPoolIndex[li16CurrentPart]);

            if ( !gbDeformationPartsEnabled )
            {
                maPartStates[liPartIndex] = E_PART_STATE_NON_DETACHABLE;
            }
        }

        for ( s32 liIKPartIndex = 0; liIKPartIndex < miNumIKBodyParts; ++liIKPartIndex )   // :2606
        {
            CGS_ASSERT_STREAM_AT(maPartStates[liIKPartIndex] != E_PART_STATE_HINGED && maPartStates[liIKPartIndex] != E_PART_STATE_DETATCHED,
                                 "Part: " << liIKPartIndex << " State: " << maPartStates[liIKPartIndex] << "\n",
                                 CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2609);
        }

        mi16NumPhysicalParts = 0;
        mi16NumHingedParts = 0;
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
    void DeformableObject::UpdateIK(VecFloat lfAmount)
    {
        for ( s32 liTagIndex = 0; liTagIndex < miNumTagPoints; ++liTagIndex )   // :2702
        {
            maTagPoints[liTagIndex].Update(lfAmount);
        }

        for ( s32 liPartIndex = 0; liPartIndex < miNumIKBodyParts; ++liPartIndex )   // :2708
        {
            if ( maPartStates[liPartIndex] != E_PART_STATE_DETATCHED )
            {
                maIKParts[liPartIndex].Update();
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
        mVehicleBody.GetVehiclePhysics()->SetTransform(*lpTransform);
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
        return mVehicleBody.GetVehiclePhysics()->GetSolvePenetrationWeightFactor();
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
    void DeformableObject::GetWheelTagPoints(Vector3* lpaOutWheelTagPoints) const
    {
        CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2733);

        s32 liNumWheels = 4;   // :2735
        s32 liWheel;           // :2736

        for ( liWheel = 0; liWheel < liNumWheels; ++liWheel )
        {
            const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(liWheel);   // :2742
            CGS_ASSERT_AT(lpWheelSpec, "lpWheelSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2744);

            if ( lpWheelSpec->liTagPointIndex != -1 )
            {
                const TagPoint* lpTagPoint = &maTagPoints[lpWheelSpec->liTagPointIndex];   // :2748
                CGS_ASSERT_STREAM_AT(vpu::IsValid(lpTagPoint->GetPosition()),
                                     "Invalid wheel tag point position: " << lpTagPoint->GetPosition() << ". Please tell Graham D",
                                     CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2750);
                lpaOutWheelTagPoints[liWheel] = vpu::TransformPoint(lpTagPoint->GetPosition(), Matrix44Affine(mVehicleBody.GetVehiclePhysics()->GetTransform()));
            }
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


    // ARTIST 0x826254C0 (DWARF BrnDeformableObject.cpp:2773). Every wheel still on the car follows its tag point (at its own
    // height). In a crash a wheel whose tag point is stretched past its threshold starts to twist, up to a random limit, and comes
    // off once it is twisted further at speed, once more is asked of it in showtime, or when wheels are forced to detach.
    void DeformableObject::UpdateWheels(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                        DetachedWheelManager* lpDetachedWheelManager, f32 lfTimeStep,
                                        CgsNumeric::Random* lpRandom)
    {
        CGS_ASSERT_AT(mVehicleBody.GetVehiclePhysics(), "mVehicleBody.GetVehiclePhysics()", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2775);

        s32 liNumWheels = 4;
        for (s32 liWheel = 0; liWheel < liNumWheels; ++liWheel)
        {
            Vehicle::Wheel* lpWheel = mVehicleBody.GetVehiclePhysics()->SimpleVehiclePhysics::GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel));
            CGS_ASSERT_AT(lpWheel, "lpWheel", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2781);
            if (!lpWheel->IsDetached())
            {
                CGS_ASSERT_AT(mpDeformationSpec, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2788);
                const WheelSpec* lpWheelSpec = mpDeformationSpec->GetWheelSpec(liWheel);
                CGS_ASSERT_AT(lpWheelSpec, "lpWheelSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2790);
                if (lpWheelSpec->liTagPointIndex != -1)
                {
                    const TagPoint* lpTagPoint = &maTagPoints[lpWheelSpec->liTagPointIndex];
                    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lpTagPoint->GetPosition()),
                                         "Invalid wheel tag point position: " << lpTagPoint->GetPosition() << ". Please tell Graham D",
                                         CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2795);
                    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lpWheel->GetPosition()),
                                         "Invalid wheel position: " << lpWheel->GetPosition() << ". Please tell Graham D",
                                         CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2796);

                    Vector3 lWheelPos = lpTagPoint->GetPosition();
                    lWheelPos.SetY(lpWheel->GetPosition().GetY());
                    lpWheel->SetPosition(lWheelPos);

                    if (mVehicleBody.GetVehiclePhysics()->IsCrashing())
                    {
                        if (lpWheel->IsBeingTwisted())
                        {
                            VecFloat lvfDistanceFromLimitSq = rw::math::vpu::MagnitudeSquared(lpTagPoint->GetOffsetFromInitialPosition())
                                                              - lpTagPoint->GetDetachThresholdSquared();
                            VecFloat lvfTwistAmount = lvfDistanceFromLimitSq * rw::math::vpu::GetVecFloat_Two() * rw::math::vpu::GetVecFloat_Two()
                                                      * rw::math::vpu::GetVecFloat_Two();
                            VecFloat lvfTwistLimit = mWheelTwistLimits[liWheel];
                            lpWheel->SetTwistAmount(rw::math::vpu::Clamp(lvfTwistAmount, rw::math::vpu::GetVecFloat_Zero(), lvfTwistLimit));

                            if ((lvfTwistAmount > lvfTwistLimit
                                 && mVehicleBody.GetVehiclePhysics()->GetLinearVelocityMagnitude() > KVF_MIN_SPEED_FOR_WHEEL_DETACH)
                                || (mVehicleBody.GetVehiclePhysics()->IsPlayerVehicleInShowtime() && ShouldDetachWheel(lpTagPoint))
                                || mbForceWheelsToDetach)
                            {
                                Matrix44Affine lVehicleTransform;
                                Matrix44Affine lPartLocalTransform;
                                Matrix44Affine lPartRenderTransform;

                                lpWheel->Detach();
                                lVehicleTransform = mVehicleBody.GetVehiclePhysics()->GetTransform();
                                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsOrthogonal3x3(lVehicleTransform, 0.01f), lVehicleTransform,
                                                     CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2832);
                                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsNormal3x3(lVehicleTransform, 0.01f), lVehicleTransform,
                                                     CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2833);

                                lPartLocalTransform.SetIdentity();
                                lPartLocalTransform.Pos() = lpWheel->GetPosition();
                                CGS_ASSERT_AT(rw::math::vpu::IsNormal3x3( lPartLocalTransform, 0.01f ), "IsNormal3x3( lPartLocalTransform, 0.01f )",
                                              CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2838);
                                CGS_ASSERT_AT(rw::math::vpu::IsOrthogonal3x3( lPartLocalTransform, 0.01f ), "IsOrthogonal3x3( lPartLocalTransform, 0.01f )",
                                              CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 2839);

                                lPartRenderTransform = mVehicleBody.GetVehiclePhysics()->GetWheelsWorldTransfrom(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel), true);
                                Vector3 lLinVel = mVehicleBody.GetVehiclePhysics()->GetLinearVelocity();
                                Vector3 lAngVel;
                                lAngVel.SetZero();
                                if (rw::math::vpu::Dot(lPartLocalTransform.Pos(), Vector3(1.0f, 0.0f, 0.0f)) > 0.0f)
                                {
                                    lAngVel.SetX(lpWheel->GetAngularVelocity());
                                }
                                else
                                {
                                    lAngVel.SetX(-lpWheel->GetAngularVelocity());
                                }
                                lAngVel = rw::math::vpu::TransformVector(lAngVel, lVehicleTransform);

                                f32 lfHalfHeight = mpDeformationSpec->GetWheelSpec(liWheel)->mScale.GetX() / 2.0f;
                                f32 lfRadius = mpDeformationSpec->GetWheelSpec(liWheel)->mScale.GetY() / 2.0f;
                                lpDetachedWheelManager->DetachWheel(lpSimInput, mHandlingBodyID, mu16DeformableObjectIndex, liWheel, lfHalfHeight, lfRadius,
                                                                    lPartRenderTransform, lVehicleTransform, lLinVel, lAngVel);
                            }
                        }
                        else if (ShouldDetachWheel(lpTagPoint) || mbForceWheelsToDetach)
                        {
                            lpWheel->Twist();
                            mWheelTwistLimits[liWheel] = lpRandom->RandomVecFloat() * KVF_MAX_TWIST_ANGLE;
                            ++miNumBrokenWheels;
                        }
                    }
                }
            }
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
    void DeformableObject::UpdatePostPhysics(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        CGS_ASSERT_AT(mbActive, "mbActive", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3110);

        Matrix44Affine lVehicleTransform = mVehicleBody.GetVehiclePhysics()->GetTransform();       // :3112
        s32            liNumDeformationSensors = mpDeformationSpec->GetNumDeformationSensors();    // :3113

        CgsDev::PerfMonCpu::StartMonitor(siUpdateWorldSpheres);

        for ( s32 liSensorIndex = 0; liSensorIndex < liNumDeformationSensors; ++liSensorIndex )    // :3120
        {
            maWorldSensorSpheres[liSensorIndex].SetPosition(vpu::TransformPoint(maLocalSensorSpheres[liSensorIndex].GetPosition(), lVehicleTransform));
            maDeformationSensors[liSensorIndex].ClearBiggestImpulseThisFrame();
        }

        if ( mVehicleBody.GetVehiclePhysics()->IsFrozen() )
        {
            for ( s32 liSensorIndex = 0; liSensorIndex < liNumDeformationSensors; ++liSensorIndex )   // :3130
            {
                maDeformationSensors[liSensorIndex].ClearNonWorldContacts();
            }
        }
        else
        {
            for ( s32 liSensorIndex = 0; liSensorIndex < liNumDeformationSensors; ++liSensorIndex )   // :3137
            {
                maDeformationSensors[liSensorIndex].ClearStoredContacts();
            }
        }

        for ( s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex )   // :3144
        {
            BrnPhysics::Vehicle::EVehicleDrivenWheel leWheelIndex = static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheelIndex);   // :3146
            VecFloat lvfRadius = mpDeformationSpec->GetWheelSpec(liWheelIndex)->mScale.GetX() * vpu::GetVecFloat_Half();                   // :3147
            Vector3  lMoveUp = vpu::GetVector3_YAxis() * lvfRadius * vpu::GetVecFloat_Half();                                              // :3148
            Vector3  lPosition;                                                                                                            // :3149

            CGS_ASSERT_AT(!vpu::IsZero(mVehicleBody.GetVehiclePhysics()->GetWheel(leWheelIndex).GetStreamedPosition()),
                          "!IsZero(mVehicleBody.GetVehiclePhysics()->GetWheel(leWheelIndex)->GetStreamedPosition())",
                          CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3151);

            lPosition = mVehicleBody.GetVehiclePhysics()->GetWheel(leWheelIndex).GetPosition();
            lPosition.SetY(mVehicleBody.GetVehiclePhysics()->GetWheel(leWheelIndex).GetStreamedPosition().GetY());
            lPosition = vpu::TransformPoint(lPosition + lMoveUp, Matrix44Affine(mVehicleBody.GetVehiclePhysics()->GetTransform()));

            CGS_ASSERT_STREAM_AT(!vpu::IsZero(lPosition),
                                 "Wheel position is zero. Vehicle transform: " << Matrix44Affine(mVehicleBody.GetVehiclePhysics()->GetTransform())
                                     << "\n Wheel position: " << mVehicleBody.GetVehiclePhysics()->GetWheel(leWheelIndex).GetPosition()
                                     << "\n lMoveUp: " << lMoveUp << "\n Handling body ID: " << static_cast<u64>(mHandlingBodyID) << "\n",
                                 CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3161);

            s32 liSphereIndex = liNumDeformationSensors + liWheelIndex;   // :3163
            maWorldSensorSpheres[liSphereIndex].Set(lPosition, lvfRadius);
        }

        CgsDev::PerfMonCpu::StopMonitor(siUpdateWorldSpheres);

        CgsDev::PerfMonCpu::StartMonitor(siUpdateSweptSpherePerfMon);

        if ( mbDoSweptSphereTests )
        {
            Vector3     lVelocity;                                                                          // :3172
            Vector3     lDir;                                                                               // :3173
            Vector3     lSensorPosition;                                                                    // :3174
            Vector3     lVehiclePosition = mVehicleBody.GetVehiclePhysics()->GetPosition();                 // :3175
            Vector3     lVehicleLinearVelocity = mVehicleBody.GetVehiclePhysics()->GetLinearVelocity();     // :3176
            Vector3     lVehicleAngularVelocity = mVehicleBody.GetVehiclePhysics()->GetAngularVelocity();   // :3177
            Vector3Plus lDirAndMag;                                                                         // :3178
            VecFloat    lvfLength;                                                                          // :3179
            VecFloat    lvfHackedOneOver60;                                                                 // :3180

            lvfHackedOneOver60 = 1.0f / 60.0f;   // 0x82095EE0

            for ( s32 liSensorIndex = 0; liSensorIndex < liNumDeformationSensors; ++liSensorIndex )   // :3188
            {
                lSensorPosition = maWorldSensorSpheres[liSensorIndex].GetPosition();
                lVelocity = lSensorPosition;
                lVelocity -= lVehiclePosition;
                lVelocity = vpu::Cross(lVehicleAngularVelocity, lVelocity);
                lVelocity += lVehicleLinearVelocity;
                lvfLength = vpu::NormalizeReturnMagnitude(lVelocity, lDir);
                lDirAndMag.Set(lDir.GetX(), lDir.GetY(), lDir.GetZ(), lvfLength * lvfHackedOneOver60);
                maSweptSpheres[liSensorIndex].Set(maWorldSensorSpheres[liSensorIndex].mData, lDirAndMag);
            }

            for ( s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex )   // :3213
            {
                s32 liSphereIndex = liNumDeformationSensors + liWheelIndex;   // :3215
                lSensorPosition = maWorldSensorSpheres[liSphereIndex].GetPosition();
                lVelocity = lSensorPosition;
                lVelocity -= lVehiclePosition;
                lVelocity = vpu::Cross(lVehicleAngularVelocity, lVelocity);
                lVelocity += lVehicleLinearVelocity;
                lvfLength = vpu::NormalizeReturnMagnitude(lVelocity, lDir);
                lDirAndMag.Set(lDir.GetX(), lDir.GetY(), lDir.GetZ(), lvfLength * lvfHackedOneOver60);
                maSweptSpheres[liSphereIndex].Set(maWorldSensorSpheres[liSphereIndex].mData, lDirAndMag);
            }
        }

        CgsDev::PerfMonCpu::StopMonitor(siUpdateSweptSpherePerfMon);
    }

    void DeformableObject::ClearVariables()
    {
        mpDeformationSpec = 0;
        mImpulsePasser.Construct();
        mVehicleBody.Construct();
        miNumTagPoints = 0;
        miNumDrivenPoints = 0;
        miNumIKBodyParts = 0;
        mi8NumPartsToForceHinging = 0;
        mLastAngularVelocity.SetZero();
        SetLastLinearVelocity(vpu::GetVector3_Zero());
        SetEntitySphereSize(vpu::GetVecFloat_Zero());
        meAbsorptionSet = E_ABSORPTIONSET_NORMAL;

        for ( s32 i = 0; i < 20; ++i )   // :3267
        {
            maDeformationSensors[i].Construct();
        }

        for ( s32 i = 0; i < 4; ++i )
        {
            mau8WheelToSensorMap[i] = 0xFF;
        }
    }

    // ARTIST 0x825E08C0 (DWARF BrnDeformableObject.cpp:3295). Debug boxes at the deformation sensors: the selected one is white and
    // linked to its neighbours, the others turn red with their displacement (full at 0.2 m), the wheel spheres are green.
    void DeformableObject::RenderSensors(CgsDev::Debug3DImmediateRender* lpDisplay, s32 liSelectedSensor) const
    {
        Matrix44Affine lTransform;
        Matrix44Affine lSensorTransform;
        Vector3 lSensorPosition;
        GetTransform(lTransform);

        for (s32 i = 0; i < mpDeformationSpec->GetNumDeformationSensors(); ++i)
        {
            lSensorPosition = maDeformationSensors[i].GetLocalPosition();
            lSensorTransform = lTransform;
            lSensorTransform.Pos() += lTransform.GetX() * lSensorPosition.GetX() + lTransform.GetY() * lSensorPosition.GetY()
                                      + lTransform.GetZ() * lSensorPosition.GetZ();
            f32 lfRadius = maDeformationSensors[i].GetRadius();
            if (i == liSelectedSensor)
            {
                for (s32 liConnectedSensorIndex = 0; liConnectedSensorIndex < 6; ++liConnectedSensorIndex)
                {
                    s32 liNextSensorIndex = maDeformationSensors[i].GetNextSensor(static_cast<ENextSensorDirection>(liConnectedSensorIndex));
                    if (liNextSensorIndex > 0)
                    {
                        const DeformationSensor* lpNextSensor = &maDeformationSensors[liNextSensorIndex - mpDeformationSpec->mu8NumVehicleBodies];
                        lpDisplay->DrawLine(lSensorTransform.Pos(), lpNextSensor->GetWorldPosition(), rw::RGBA(255, 255, 255, 255));
                    }
                }
                lpDisplay->DrawBox(Vector3(-lfRadius, -lfRadius, -lfRadius), Vector3(lfRadius, lfRadius, lfRadius), lSensorTransform,
                                   rw::RGBA(255, 255, 255, 255));
            }
            else
            {
                f32 lfDefAmount = rw::math::vpu::Magnitude(maDeformationSensors[i].GetLocalPosition()
                                                           - mpDeformationSpec->GetSensorSpec(static_cast<u8>(i))->GetInitialOffset());
                lfDefAmount = rw::math::fpu::Clamp(lfDefAmount, 0.0f, 0.2f) * 5.0f;
                lpDisplay->DrawBox(Vector3(-lfRadius, -lfRadius, -lfRadius), Vector3(lfRadius, lfRadius, lfRadius), lSensorTransform,
                                   rw::RGBA(static_cast<u8>(lfDefAmount * 255.0f), 0, 0, 255));
            }
        }

        for (s32 liSphereIndex = 0; liSphereIndex < 4; ++liSphereIndex)
        {
            lSensorPosition = maWorldSensorSpheres[mpDeformationSpec->GetNumDeformationSensors() + liSphereIndex].GetPosition();
            lSensorTransform = Matrix44Affine(lTransform.GetX(), lTransform.GetY(), lTransform.GetZ(), lSensorPosition);
            f32 lfRadius = maWorldSensorSpheres[mpDeformationSpec->GetNumDeformationSensors() + liSphereIndex].GetRadius();
            lpDisplay->DrawBox(Vector3(-lfRadius, -lfRadius, -lfRadius), Vector3(lfRadius, lfRadius, lfRadius), lSensorTransform,
                               rw::RGBA(0, 255, 0, 255));
            const DeformationSensor* lpNextSensor = &maDeformationSensors[mau8WheelToSensorMap[liSphereIndex]];
            lpDisplay->DrawLine(lSensorTransform.Pos(), lpNextSensor->GetWorldPosition(), rw::RGBA(0, 255, 0, 255));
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

    // ARTIST 0x82608E28 (DWARF BrnDeformableObject.cpp:3397). An attached wheel is placed by the car, a detached one by its own
    // body (the left-hand models are turned round); a detached wheel near enough widens the car's bounding sphere.
    void DeformableObject::OutputWheelData(s32 liIndex, DeformationOutputInterfaceForEntityModules* lpOutput,
                                           DetachedWheelManager* lpDetachedWheelMan)
    {
        VecFloat lvfVehicleRadius = GetEntitySphereSize();
        Matrix44Affine lCarTransform;
        GetTransform(lCarTransform);
        Vector3 lCarPosition = lCarTransform.Pos();
        bool lbHackIsOldCar = false;
        if (mpDeformationSpec->maWheelSpecs[0].liTagPointIndex == -1)
        {
            lbHackIsOldCar = true;
        }

        WheelPhysicalStates lWheelStates;
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            Vehicle::Wheel* lpWheel = GetVehiclePhysics()->SimpleVehiclePhysics::GetWheel(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel));
            if (!lpWheel->IsDetached())
            {
                lWheelStates.maStates[liWheel].mWorldSpaceTransform =
                    GetVehiclePhysics()->GetWheelsWorldTransfrom(static_cast<Vehicle::EVehicleDrivenWheel>(liWheel), lbHackIsOldCar);
                lWheelStates.maStates[liWheel].mWorldSpaceVelocity = lpWheel->mBodyPointVelocity;
                lWheelStates.maStates[liWheel].mWorldSpaceAngularVelocity =
                    lWheelStates.maStates[liWheel].mWorldSpaceTransform.GetX() * lpWheel->GetAngularVelocity();
                lWheelStates.mabWheelExists[liWheel] = true;
                lWheelStates.mabWheelAttached[liWheel] = true;
            }
            else
            {
                const PhysicalWheel* lpPhysWheel = lpDetachedWheelMan->GetWheel(mHandlingBodyID.GetEntityId(), liWheel);
                if (lpPhysWheel != 0)
                {
                    Matrix44Affine lInverseX;
                    lInverseX.SetIdentity();
                    lWheelStates.maStates[liWheel].mWorldSpaceVelocity = lpPhysWheel->GetLinearVelocity();
                    lWheelStates.maStates[liWheel].mWorldSpaceAngularVelocity = Vector3(0.0f, 0.0f, 0.0f);
                    lWheelStates.maStates[liWheel].mWorldSpaceTransform = *lpPhysWheel->GetRenderTransform();
                    if (liWheel == 0 || liWheel == 2)
                    {
                        lInverseX.SetX(Vector3(-1.0f, 0.0f, 0.0f));
                        lInverseX.SetZ(Vector3(0.0f, 0.0f, -1.0f));
                        lWheelStates.maStates[liWheel].mWorldSpaceTransform = lInverseX * lWheelStates.maStates[liWheel].mWorldSpaceTransform;
                    }
                    lWheelStates.mabWheelExists[liWheel] = true;
                    lWheelStates.mabWheelAttached[liWheel] = false;

                    Vector3 lWheelPosition = lpPhysWheel->GetRenderTransform()->Pos();
                    Vector3 lCarToWheelVec = lWheelPosition - lCarPosition;
                    VecFloat lvfWheelDistance = rw::math::vpu::Magnitude(lCarToWheelVec);
                    VecFloat lvfWheelRadius = lpPhysWheel->GetRadius();
                    rw::math::vpu::MaskScalar lIsTooFarAway = rw::math::vpu::CompGreaterThan(lvfWheelDistance, KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE);
                    lvfVehicleRadius = rw::math::vpu::Select(lIsTooFarAway, lvfVehicleRadius,
                                                             rw::math::vpu::Max(lvfVehicleRadius, lvfWheelDistance + lvfWheelRadius));
                }
            }
        }

        SetEntitySphereSize(rw::math::vpu::Min(lvfVehicleRadius, KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE));
        CGS_ASSERT_AT(GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f),
                      "GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f)", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3479);

        CgsSceneManager::VolumeInstanceId lId;
        lId.Set(mHandlingBodyID.GetEntityId(), 0);
        lpOutput->AddWheelStates(lId, lWheelStates);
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

    // ARTIST 0x82609AE8 (DWARF BrnDeformableObject.cpp:3886). Reports each hinged part's orientation and speed; a part that has
    // left the car instead grows the car's bounding sphere while it is near enough.
    void DeformableObject::UpdateAndOutputJointStates(DeformationOutputInterface* lpOutput,
                                                      DetachedPartManager* lpDetachedPartManager)
    {
        PhysicalBodyPart* lpPart;
        const IKBodyPart* lpIKPart;
        s32 liPartListIndex;
        JointedPartStateEvent lEvent;
        VecFloat lvfVehicleRadius = GetEntitySphereSize();
        Matrix44Affine lCarTransform;
        GetTransform(lCarTransform);
        Vector3 lCarPosition = lCarTransform.Pos();

        for (liPartListIndex = 0; liPartListIndex < mi16NumPhysicalParts; ++liPartListIndex)
        {
            lpPart = lpDetachedPartManager->GetPartFromIndex(mau8PhysicalBodyPartPoolIndex[liPartListIndex]);
            CGS_ASSERT_AT(lpPart != 0, "lpPart != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3905);
            if (lpPart->IsJoinedToVehicle())
            {
                lpIKPart = lpPart->GetIKPart();
                CGS_ASSERT_AT(lpIKPart != 0, "lpIKPart != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 3913);
                lEvent.mVehicleId = mHandlingBodyID.GetEntityId();
                lEvent.meType = lpIKPart->GetPartType();
                lEvent.mfCurrentOrientation = lpPart->GetJointRotationProportion().GetFloat();
                lEvent.mfHingeVelocity = lpPart->GetJointVelocity();
                lpOutput->AddJointedPartStateEvent(lEvent);
            }
            else
            {
                s32 liPartPoolIndex = mau8PhysicalBodyPartPoolIndex[liPartListIndex];
                PhysicalBodyPart* lpPart = lpDetachedPartManager->GetPartFromIndex(static_cast<u16>(liPartPoolIndex));
                Vector3 lPartPosition = lpPart->GetRigidBodyTransform().Pos();
                Vector3 lCarToPartVec = lPartPosition - lCarPosition;
                VecFloat lvfPartDistance = rw::math::vpu::Magnitude(lCarToPartVec);
                VecFloat lvfPartRadius = lpPart->GetSphereRadius();
                rw::math::vpu::MaskScalar lIsTooFarAway = rw::math::vpu::CompGreaterThan(lvfPartDistance, KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE);
                lvfVehicleRadius = rw::math::vpu::Select(lIsTooFarAway, lvfVehicleRadius,
                                                         rw::math::vpu::Max(lvfVehicleRadius, lvfPartDistance + lvfPartRadius));
            }
        }

        SetEntitySphereSize(rw::math::vpu::Min(lvfVehicleRadius, KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE));
        CGS_ASSERT_AT(GetEntitySphereSize() <= (KVF_MAX_DEFORMABLE_OBJECT_SPHERE_SIZE + 1.0f),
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
		Matrix44Affine lTransform = GetVehiclePhysics()->GetTransform();
		lTransform.SetW(lTransform.GetW() + mpDeformationSpec->mCurrentCOMOffset);
		lpBoxOut->Set(lTransform, mpDeformationSpec->mHandlingBodyDimensions, 0.0f);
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
        Matrix44Affine lCarBoxTransform;
        GetTransform(lCarBoxTransform);
        const Vector3 lOffset = (lCarAABB.mMin + lCarAABB.mMax) * rw::math::vpu::GetVecFloat_Half();
        lCarBoxTransform.Pos() += rw::math::vpu::TransformVector(lOffset, lCarBoxTransform);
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

	void DeformableObject::CalculateDriveTimeLimits()
	{
		const SensorSpec* lpSensorSpec;                                                     // :4040
		u8                lu8NumSensors = mpDeformationSpec->GetNumDeformationSensors();    // :4041

		mDriveTimeBBoxLimitMin = vpu::GetVector3_Zero();
		mDriveTimeBBoxLimitMax = vpu::GetVector3_Zero();

		for ( u8 lu8Index = 0; lu8Index < lu8NumSensors; ++lu8Index )   // :4047
		{
			Vector3  lvSensorMinValue;    // :4049
			Vector3  lvSensorMaxValue;    // :4050
			Vector3  lvSensorPosition;    // :4051
			VecFloat lfSensorRadius;      // :4052

			lpSensorSpec = mpDeformationSpec->GetSensorSpec(lu8Index);
			lvSensorPosition = lpSensorSpec->GetInitialOffset();
			lfSensorRadius = lpSensorSpec->GetRadius();
			lvSensorMinValue = lvSensorPosition - lfSensorRadius;
			lvSensorMaxValue = lvSensorPosition + lfSensorRadius;

			mDriveTimeBBoxLimitMax = vpu::Max(mDriveTimeBBoxLimitMax, lvSensorMaxValue);
			mDriveTimeBBoxLimitMin = vpu::Min(mDriveTimeBBoxLimitMin, lvSensorMinValue);
		}

		CGS_ASSERT_AT(mVehicleBody.GetVehiclePhysics() != 0, "mVehicleBody.GetVehiclePhysics() != NULL", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4075);

		const BrnPhysics::Vehicle::VehicleAttribs::VehicleBaseAttribs* lpBaseAttribs = &mVehicleBody.GetVehiclePhysics()->GetAttribs()->mBaseAttribs;   // :4069
		VecFloat lvfDriveTimeDeformLimitX = lpBaseAttribs->GetDriveTimeDeformLimitX();          // :4070
		VecFloat lvfDriveTimeDeformLimitNegY = lpBaseAttribs->GetDriveTimeDeformLimitNegY();    // :4071
		VecFloat lvfDriveTimeDeformLimitPosZ = lpBaseAttribs->GetDriveTimeDeformLimitPosZ();    // :4072
		VecFloat lvfDriveTimeDeformLimitNegZ = lpBaseAttribs->GetDriveTimeDeformLimitNegZ();    // :4073

		mDriveTimeBBoxLimitMax.X() -= lvfDriveTimeDeformLimitX;
		mDriveTimeBBoxLimitMax.Y() -= lvfDriveTimeDeformLimitNegY;
		mDriveTimeBBoxLimitMax.Z() -= lvfDriveTimeDeformLimitNegZ;
		mDriveTimeBBoxLimitMin.X() += lvfDriveTimeDeformLimitX;
		mDriveTimeBBoxLimitMin.Y() += 0.0f;
		mDriveTimeBBoxLimitMin.Z() += lvfDriveTimeDeformLimitPosZ;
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

    // ARTIST 0x825BA010 (DWARF BrnDeformableObject.cpp:4140): copies the spec's generic, light and camera locators, in this order.
    // The camera count is cleared twice (stores 0x825BA038 and 0x825BA04C).
    void DeformableObject::PrepareLocators()
    {
        mLocatorData.miNumCameraLocators = 0;
        mLocatorData.miNumLightLocators = 0;
        mLocatorData.miNumGenericLocators = 0;

        u32 luNumLocators = mpDeformationSpec->GetGenericLocators().GetNumLocatorPoints();
        mLocatorData.miNumCameraLocators = 0;
        for (u32 luIndex = 0; luIndex < luNumLocators; ++luIndex)
        {
            const LocatorPointSpec* lpLocator = mpDeformationSpec->GetGenericLocators().GetLocatorSpec(luIndex);
            CGS_ASSERT_AT(lpLocator->meTagPointType < E_TAGPOINT_COUNT, "lpLocator->meTagPointType < E_TAGPOINT_COUNT", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4152);
            CGS_ASSERT_AT(mLocatorData.miNumGenericLocators < KI_NUM_GENERIC_LOCATORS,
                       "mLocatorData.miNumGenericLocators < KI_MAX_GENERIC_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4153);
            mLocatorData.maGenericLocators[mLocatorData.miNumGenericLocators] = lpLocator->mLocatorMatrix;
            mLocatorData.maGenericLocatorTypes[mLocatorData.miNumGenericLocators] = lpLocator->meTagPointType;
            ++mLocatorData.miNumGenericLocators;
        }

        luNumLocators = mpDeformationSpec->GetLightLocators().GetNumLocatorPoints();
        for (u32 luIndex = 0; luIndex < luNumLocators; ++luIndex)
        {
            const LocatorPointSpec* lpLocator = mpDeformationSpec->GetLightLocators().GetLocatorSpec(luIndex);
            CGS_ASSERT_AT(lpLocator->meTagPointType < E_TAGPOINT_COUNT, "lpLocator->meTagPointType < E_TAGPOINT_COUNT", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4164);
            CGS_ASSERT_AT(mLocatorData.miNumLightLocators < KI_NUM_LIGHT_LOCATORS,
                       "mLocatorData.miNumLightLocators < KI_MAX_LIGHT_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4165);
            mLocatorData.maLightLocators[mLocatorData.miNumLightLocators] = lpLocator->mLocatorMatrix;
            mLocatorData.maLightLocatorTypes[mLocatorData.miNumLightLocators] = lpLocator->meTagPointType;
            ++mLocatorData.miNumLightLocators;
        }

        luNumLocators = mpDeformationSpec->GetCameraLocators().GetNumLocatorPoints();
        for (u32 luIndex = 0; luIndex < luNumLocators; ++luIndex)
        {
            const LocatorPointSpec* lpLocator = mpDeformationSpec->GetCameraLocators().GetLocatorSpec(luIndex);
            CGS_ASSERT_AT(lpLocator->meTagPointType < E_TAGPOINT_COUNT, "lpLocator->meTagPointType < E_TAGPOINT_COUNT", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4176);
            CGS_ASSERT_AT(mLocatorData.miNumCameraLocators < KI_NUM_CAMERA_LOCATORS,
                       "mLocatorData.miNumCameraLocators < KI_MAX_CAMERA_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4177);
            mLocatorData.maCameraLocators[mLocatorData.miNumCameraLocators] = lpLocator->mLocatorMatrix;
            mLocatorData.maCameraLocatorTypes[mLocatorData.miNumCameraLocators] = lpLocator->meTagPointType;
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
        // DWARF cpp:4201..4240: lInvCarGraphTrans, one luNumLocators for the three lists, a u32 luIndex and a lpLocator
        // per loop. ARTIST builds the inverse transform first (0x8260A028), then asserts the spec (cpp:4202).
        Matrix44Affine lInvCarGraphTrans =
            rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(GetVehiclePhysics()->GetGraphicsVehicleTransform());
        CGS_ASSERT_AT(mpDeformationSpec != 0, "mpDeformationSpec", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4202);

        u32 luNumLocators = mpDeformationSpec->GetGenericLocators().GetNumLocatorPoints();
        CGS_ASSERT_AT(static_cast<s32>(luNumLocators) <= KI_NUM_GENERIC_LOCATORS,
                      "(int32_t)luNumLocators <= KI_MAX_GENERIC_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4205);
        for (u32 luIndex = 0; luIndex < luNumLocators; ++luIndex)
        {
            const LocatorPointSpec* lpLocator = mpDeformationSpec->GetGenericLocators().GetLocatorSpec(luIndex);
            UpdateLocator(mLocatorData.maGenericLocators[luIndex], mLocatorData.maGenericLocatorTypes[luIndex],
                          lpLocator, lInvCarGraphTrans, lpPartMgr);
        }

        luNumLocators = mpDeformationSpec->GetLightLocators().GetNumLocatorPoints();
        CGS_ASSERT_AT(static_cast<s32>(luNumLocators) <= KI_NUM_LIGHT_LOCATORS,
                      "(int32_t)luNumLocators <= KI_MAX_LIGHT_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4220);
        for (u32 luIndex = 0; luIndex < luNumLocators; ++luIndex)
        {
            const LocatorPointSpec* lpLocator = mpDeformationSpec->GetLightLocators().GetLocatorSpec(luIndex);
            UpdateLocator(mLocatorData.maLightLocators[luIndex], mLocatorData.maLightLocatorTypes[luIndex],
                          lpLocator, lInvCarGraphTrans, lpPartMgr);
        }

        luNumLocators = mpDeformationSpec->GetCameraLocators().GetNumLocatorPoints();
        CGS_ASSERT_AT(static_cast<s32>(luNumLocators) <= KI_NUM_CAMERA_LOCATORS,
                      "(int32_t)luNumLocators <= KI_MAX_CAMERA_LOCATORS", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4236);
        for (u32 luIndex = 0; luIndex < luNumLocators; ++luIndex)
        {
            const LocatorPointSpec* lpLocator = mpDeformationSpec->GetCameraLocators().GetLocatorSpec(luIndex);
            UpdateLocator(mLocatorData.maCameraLocators[luIndex], mLocatorData.maCameraLocatorTypes[luIndex],
                          lpLocator, lInvCarGraphTrans, lpPartMgr);
        }
    }

    // ARTIST 0x825E0EC8 (DWARF BrnDeformableObject.cpp:4268). A locator follows its skinned point; on a hinged part it also takes
    // the part's own transform, brought back into the car's space, and on a detached part it is marked unused.
    void DeformableObject::UpdateLocator(Matrix44Affine& lOutputMatrix, ETagPointType& lOutType,
                                         const LocatorPointSpec* lpLocator,
                                         Matrix44Affine::InParam lInverseCarGraphicsTransorm,
                                         DetachedPartManager* lpDetachedPartManager)
    {
        CGS_ASSERT_AT(lpLocator, "lpLocator", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4272);
        CGS_ASSERT_AT(lpLocator->mu8SkinPoint < 128, "lpLocator->mu8SkinPoint < 128", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4273);
        CGS_ASSERT_AT(lpDetachedPartManager, "lpDetachedPartManager", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4274);

        Vector3 lPosition;
        s32 liPartIndex = lpLocator->miIkPartIndex;
        CGS_ASSERT_AT(liPartIndex < mpDeformationSpec->GetNumIKParts(), "liPartIndex < mpDeformationSpec->GetNumIKParts()",
                      CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 4277);

        lOutputMatrix = lpLocator->mLocatorMatrix;
        lOutputMatrix.Pos() += maVerletOffsets_Scratch[lpLocator->mu8SkinPoint].GetVector3();

        if (liPartIndex != -1)
        {
            if (maPartStates[liPartIndex] == E_PART_STATE_HINGED)
            {
                lOutputMatrix = lpLocator->mLocatorMatrix;
                lOutputMatrix.Pos() += maVerletOffsets_Scratch[lpLocator->mu8SkinPoint].GetVector3();
                Matrix44Affine::InParam lPartMat = maIKParts[liPartIndex].GetPartGraphicsTransform();
                lPosition = mpDeformationSpec->mMeshOffset - GetVehiclePhysics()->GetAttribs()->mBaseAttribs.mCOMOffset
                            - lPartMat.Pos();
                lOutputMatrix.Pos() += lPosition;

                Matrix44Affine lRenderTransform = lpDetachedPartManager->GetPartFromIndex(maIKParts[liPartIndex].GetPartPoolIndex())->GetRenderTransform();
                lOutputMatrix = lOutputMatrix * lRenderTransform;
                lOutputMatrix = lOutputMatrix * lInverseCarGraphicsTransorm;
            }
            if (maPartStates[liPartIndex] == E_PART_STATE_DETATCHED)
            {
                lOutType = E_TAGPOINT_COUNT;
            }
        }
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

    // :361 / :365 / :370 (GetVehiclePhysics x2, GetTransform) are header-inline now: see BrnDeformableObject.h.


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
