#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint (walls leg 4 gates)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define KAC_BRNPHYSICALBODYPART_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnPhysicalBodyPart.h"  // ARTIST 0x820936F8 (header-inline bodies' asserts)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"           // IKBodyPart, GetActiveJointSpec/Index, CheckSensorForcesForJointDetachment
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"      // DeformableObject (GetVehicleBody / transform delta path)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"                   // VehiclePhysics::GetTransformDelta
#include "SharedClasses/Physics/Deformation/BrnIKBodyPartSpec.h"                               // IKBodyPartSpec
#include "SharedClasses/Physics/Deformation/BrnBodyPartBBoxSpec.h"                             // BodyPartBBoxSpec / BBoxPointSkinData (CalculateSkinnedPoint's argument + the ten control points)
#include "SharedClasses/Physics/Deformation/BrnDeformationJointSpec.h"                         // DeformationJointSpec::GetMaxStress/GetMaxAngle/...
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"                 // InSceneUpdateInterface remove/set producers
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                                   // CgsSceneManager::EntityId
#include "GameShared/GameClasses/Core/CgsAssert.h"                                             // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"                                   // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Numeric/CgsVectorUtilities.h"                                 // CgsNumeric::IsRightHanded
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"                                     // the register-level blend of CalculateSkinnedPoint
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/vpu/vector3_operation.h"                                                     // rw::math::vpu::IsValid (UpdateRW finiteness tripwires)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"                       // InputBuffer::GetAddRigidBodyQueue (AddToSim)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"                      // InAddRigidBody / NewRigidBody / OutUpdateRigidBody
#include "rw/physics/rigidbody.h"                                                              // rw::physics::ACTIVE_BODY / FROZEN_BODY, RigidBody::GetTransform
#include "rw/physics/inertia.h"                                                                // Inertia setters + ComputeFatBoxInertia
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                                             // PhysicsModuleIO::OutputBuffer::GetDeformationOutputInterface
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"          // DeformationOutputInterface::mDetachedPartNotificationQueue
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationEvents.h"                    // DetachedPartNotificationEvent
#include "GameSource/Physics/ContactSpies/BrnContactSpyData.h"                                  // ContactSpy::ContactSpyData::AddContact (AddContactSpy's sink)
#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"                                // ContactSpy::HingedPartContact (the record AddContactSpy builds)
#define CGS_ARTIST_BRNPHYSICALBODYPART_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.cpp"
#include <cstring>   // memset (matching the X360 memset of the BBox scratch tail)
#include <xboxmath.h>
#include <cmath>     // std::sqrt / std::fabs (the vrsqrtefp magnitude refinements + the skin self-check)
#include "types.hpp"   // uintptr_t (the console's 16-byte alignment assert on the skin record)
#define CGS_ARTIST_BRNIKBODYPART_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"

// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.cpp
//
// BrnPhysics::Deformation::PhysicalBodyPart -- the PHYSICS side of one breakable car
// panel. Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. This file owns the
// part lifecycle (Construct/Prepare), scene IO (RemoveFromScene/SetRigidBodyTransform/
// Update), the oriented-bounding-box build (CalcBoundingBox / CalculateAABBExtents /
// CalculateBoundingBoxExtents / UpdateBoundingBox / GetBoundingBox), the velocity caps
// (LimitVelocities), the per-frame contact accumulation (AddContact), the joint model
// (SetJoinedToVehicle / UpdateJoint / GetJointRotationProportion), and the joint-break
// test (TestJointForBreaking) -- the deformation-physics core of the wave.
//
//   Construct                    @ 0x825B4178
//   GetBoundingBox               @ 0x825E7D28
//   GetJointRotationProportion   @ 0x825C1B38
//   Prepare                      @ 0x82626700
//   RemoveFromScene              @ 0x825E7818
//   SetRigidBodyTransform        @ 0x825E7778
//   Update                       @ 0x825E78C8
//   SetJoinedToVehicle           @ 0x825BA4A8
//   LimitVelocities              @ 0x825BA5C0
//   AddContact                   @ 0x825E2FC8
//   CalcBoundingBox              @ 0x8260ABB0
//   CalculateAABBExtents         @ 0x825E2EA0
//   CalculateBoundingBoxExtents  @ 0x825E2B80
//   UpdateBoundingBox            @ 0x8260ACC8
//   UpdateJoint                  @ 0x8260B0F8
//   TestJointForBreaking         @ 0x8260C0F8
//
// MODELLED-vs-asm conventions (same as the committed sibling slices
// BrnStreamedDeformationSpec.cpp / BrnAbsorptionTable.cpp / BrnDeformationSensor.cpp):
//
//  * VMX128 vector math is modelled lane-by-lane in scalar f32. A `vspltw v,v,N` broadcast
//    is modelled by reading lane N and replicating it; a `vmsum3fp128` is the xyz dot
//    product; a `vmaddfp` is a fused multiply-add per lane; `vrlimi128 v,w,1,0` preserves
//    the w lane while replacing xyz (the Vector3Plus "Plus" lane). The packed Vector3Plus
//    members carry their scalar in the w lane exactly as the asm does.
//
//  * Asserts are NON-GATING tripwires: a failed CGS_ASSERT runs Begin/Fire/End and
//    execution CONTINUES past it, exactly as the X360 BeginAssert/FireAssert/EndAssert
//    triple does (no early-out). The assert message strings are the asm's FireAssert
//    strings (source paths/line numbers stripped per project rule).
//
//  * ⭐⭐ 2026-08-27 (detach wave): SIX of the "not in the exports" SIMD constants are RECOVERED --
//    K_COLLISION_STRESS_MULTIPLIER (0.4), K_LIMIT_STRESS_MULTIPLIER (1.5), &unk_82FB96E0 min-bbox extent
//    (0.1, K_MIN_BOX_DIMENSIONS), &unk_82FB9DD0 min-bbox half (0.05, KV_MIN_BBOX_SIZE), &unk_82FB9B00 KV_BIG_VECTOR (100000) and (earlier)
//    &unk_82FB9E00 (0.3). They were never rodata CONSTANTS: each is a runtime-initialised VMX splat
//    written by its own tiny initialiser block in 0x82C5D700-0x82C5DE00, so an image dump of the
//    static reads zero and the value only exists after the boot initialisers run. THAT is why sweep
//    after sweep recorded them "unrecoverable" -- the method, not the data, was missing.
//  * FLAGGED-0 / placeholder rodata that IS still outstanding: &unk_82FB9AC0 / &unk_82FB95F0 /
//    &unk_82FB9D60 / &unk_82FB9E30 joint integration tuning, and the chebyshev/atan polynomial
//    tables &unk_82000BD0.. They are NOT in the per-function exports. Per project rule they are carried as correctly-shaped,
//    clearly-labelled placeholders (honest zeros / best-guess) -- NEVER fabricated numbers.
//    The control flow (which lane, which compare, which store, which call) is exact; the
//    numeric output of the gated tuning stays inert until the real rodata is recovered.
//
//  * Console member byte offsets the asm indexes (this+0..this+488) map onto the frozen
//    header members BY NAME as follows (cross-checked against the asm of every function in
//    this TU and the Construct/Prepare zero-init stores):
//       +0   mRwBody (ExternalPhysicsBody, embeds the +16 mTransform rows the asm reads as
//            the rigid-body transform; +64 linear vel, +80 angular vel, +208 mfMass=5.0)
//       +288 mBBoxOrientation (Matrix44Affine: rows +288/+304/+320/+336)
//       +352 mLocalJointPositionPlusRotation
//       +368 mLocalGraphicsPositionPlusJointVelocity
//       +384 mLocalInitialComPositionPlusMaxJointAngle
//       +400 mLocalInitialJointPositionPlusLimitStress
//       +416 mBoundingBoxHalfDimensions
//       +432 mWorldPenetrationPlusCollisionMagnitude
//       +448 mAverageCollisionPointPlusNumCollisions
//       +464 mRigidBodyId (8 bytes)   +472 mGlobalVehicleId   +476 mpIKPart
//       +480 mpDeformableObject       +484 mbJoinedToVehicle  +485 mbAddedToScene
//       +486 mbFrozen                 +487 mbNeedsWritingIntoRenderware
//       +488 mi8ActiveJointsTagPointIndex
//    Because every access here is BY MEMBER NAME, the 64-bit host recomputes the addresses
//    and semantic parity (which member, which lane) is exact without reproducing the
//    console offsets as padding.
// ============================================================================

namespace BrnPhysics
{
namespace Deformation
{
    // ----- maBoxInitialiseBuffer MOVED OUT 2026-08-27 (detached-part collision wave) --------------
    // The DWARF static (BrnPhysicalBodyPart.h:297, `extern char[96]`, X360 0x82FB7C30) used to sit
    // here, zero-filled and DEAD, with a banner calling it "transient working space ... its concrete
    // seed contents are not in the exports". Both halves of that were wrong: it is not scratch and
    // it has no seed contents. It is the memory block `rw::collision::BoxVolume` is placement-new'd
    // into by PhysicalBodyPart::AddToScene @0x8260A938 -- its ONLY user in the whole X360 export set
    // -- so it now lives in AddToScene's TU, BrnPhysicalBodyPart_Remove.cpp, where its size, its
    // alignment and the consumer's 128-byte over-read are all documented and measured.

    // ----- part rigid-body tuning (DWARF BrnPhysicalBodyPart.cpp:28-33) ---------------------------
    // ⭐⭐⭐ ALL SIX RECOVERED 2026-08-27 (detach-2 wave). The banner that stood here said they were
    // "not in the exports and are carried as honest zeros". They were never rodata-invisible at all:
    // they are a contiguous run of PLAIN .data floats at 0x82F2A370..0x82F2A384, and every one of
    // them reads its real value straight out of the image. What was missing was a reader that went
    // to the DATA section rather than to the pseudocode -- the same shape as the six VMX splats the
    // previous wave recovered. [[literal-scans-miss-real-stores]].
    //
    // Each address is the `lis rX,@ha ; lfs f0,@l(rX)` pair AddToSim @0x8260AD38 itself materialises,
    // decoded from the raw instruction words (not from the IDA label text):
    //     kfPartLinearDrag         0x82F2A370  @0x8260ADE4/EC  = 0.005
    //     kfPartAngularDrag        0x82F2A374  @0x8260ADDC/E0  = 0.005
    //     kfPartMaxLinearVelocity  0x82F2A378  @0x8260ADFC/AE04= 30.0
    //     kfPartMaxAngularVelocity 0x82F2A37C  @0x8260ADF0/F8  = 30.0
    //     kfPartMass               0x82F2A380  @0x8260AD6C/AE10= 100.0
    //     kfPartInertiaMultiplier  0x82F2A384  @0x8260AE80/84  = 1.2
    // CALIBRATION CONTROL, same decoder, same instruction shape, on a value already committed in
    // this tree: the pair at 0x8260AD68/0x8260AD84 resolves to 0x82001C98 = 1.0f, which
    // rw/physics/inertia.h:63 already carries as the byte-verified reciprocal numerator. And the
    // run is the same .data block that holds kbAllowRandomPartDetachment @0x82F2A344 (recovered
    // last wave), so the section reading is corroborated by an independent prior result.
    //
    // ⛔ AND THE CONFLATION THE OLD BANNER SHIPPED: "the Construct asm seeds mfMass = 5.0 ... which
    // is the only concrete value recovered" read the 5.0 as if it WERE kfPartMass. It is not.
    // Construct @0x825B4178 loads an UNNAMED rodata literal flt_8200426C (= 5.0) for
    // ExternalPhysicsBody::SetMass; kfPartMass is a DIFFERENT symbol at 0x82F2A380 holding 100.0,
    // and it is what AddToSim divides into 1.0 for the event's inverse mass. Two masses, both real:
    // the body carries 5.0, the sim is told 100.0. Neither is a stand-in for the other, and
    // BrnPhysicalBodyPart_Construct.cpp's own copy is renamed to say so.
    f32 kfPartLinearDrag          = 0.0049999999f; // RECOVERED 0x82F2A370
    f32 kfPartAngularDrag         = 0.0049999999f; // RECOVERED 0x82F2A374
    f32 kfPartMaxLinearVelocity   = 30.0f;         // RECOVERED 0x82F2A378
    f32 kfPartMaxAngularVelocity  = 30.0f;         // RECOVERED 0x82F2A37C
    f32 kfPartMass                = 100.0f;        // RECOVERED 0x82F2A380 (NOT the 5.0)
    f32 kfPartInertiaMultiplier   = 1.2f;          // RECOVERED 0x82F2A384
    // The two joint multipliers (K_LIMIT_STRESS_MULTIPLIER / K_COLLISION_STRESS_MULTIPLIER) are defined further down, after
    // KVF_MIN_COLLISION_MAGNITUDE: their dynamic initialisers come after it in ARTIST's table (0x82CD1978 / 0x82CD197C).

    // The additive inertia FLOOR of the vmaddfp at 0x8260AEE0 (`unk_82FB95B0`). ⭐ RECOVERED
    // 2026-08-27 by the same initialiser-scan the previous wave calibrated: it reads all-zero on
    // disk because it is a runtime VMX splat, and its block is at 0x82C5DBA8..0x82C5DBDC --
    //   lfs f0, flt_82004744 ; three stfs into -16(r1) ; stw 0 into the w lane ; lvx ; stvx 0x82FB95B0
    // with flt_82004744 = 0.2f. ⭐ CALIBRATION: flt_8200473C (= 0.4, K_COLLISION_STRESS_MULTIPLIER) and
    // flt_82004740 (= 0.30000001, KVF_MIN_ROTATION_FOR_DETACHMENT) sit in the SAME rodata run and both
    // match values this tree already carries; the very next initialiser block in the image
    // (0x82C5DBE0) materialises flt_820047C8 = 0.05, which FatBoxInertia.cpp already carries
    // byte-verified as KF_FivePct. Three independent controls on one reader.
    // ⛔ AND THE ZERO WAS NOT INERT. It is the ADDEND of `fatBox*mass*multiplier + floor`, and with
    // CalculateSkinnedPoint still a placeholder the fat-box term is tiny, so a zero floor makes the
    // inverse inertia enormous -- a shed panel would spin up violently on the first contact.
    // 0.2 is what keeps it bounded. FLAG on the NAME only (role-derived from the arithmetic); the
    // VALUE is measured.
    // DWARF BrnPhysicalBodyPart.cpp:43 `const Vector3 K_PART_INERTIA_PADDING`: _cinit 0x82CD1950, thunk 0x82C5DBA8 (a Vector3
    // of one value, w stored as integer 0). The first of this file's dynamic initialisers, read only by AddToSim
    // 0x8260AD38 (the vmaddfp addend at 0x8260AEE0). ("KV_PART_INERTIA_FLOOR" was a name made up from the arithmetic.)
    const Vector3 K_PART_INERTIA_PADDING(0.2f, 0.2f, 0.2f);  // 0x82FB95B0

    // (AddContactSpy's second gate, KVF_MIN_COLLISION_MAGNITUDE, is defined below with the other file-scope VecFloats.)

    namespace
    {
        // ----- min-bbox clamp vector + the two box magnitude bounds ---------------------------------
        // ⭐⭐⭐ ALL THREE RECOVERED 2026-08-27 (detach wave), by the same initialiser-scan method
        // that recovered the two joint multipliers above -- they are runtime-initialised VMX splats,
        // not rodata, which is why five sweeps recorded them "not in the exports". Each has the same
        // three-lane block shape (`lfs f0,<rodata>` ; three `stfs` into the -16(r1) scratch ; `stw 0`
        // into the w lane ; `lvx` ; `stvx <0x82FBxxxx>`), i.e. each is Vector3(v,v,v) with w == 0:
        //     0x82C5DC50  flt_82004014 = 0.1      -> 0x82FB96E0   K_MIN_BOX_DIMENSIONS
        //     0x82C5DBE0  flt_820047C8 = 0.05     -> 0x82FB9DD0   the CalcBoundingBox HALF-dim floor
        //     0x82C5DC18  flt_820080E8 = 100000.0 -> 0x82FB9B00   KV_BIG_VECTOR (seed + upper bound)
        // ⭐ THE READING SELF-CHECKS: CalcBoundingBox computes half = extent * 0.5 and floors it at
        // 0x82FB9DD0, while CalculateBoundingBoxExtents floors the FULL extent at 0x82FB96E0.
        // 0.05 is EXACTLY half of 0.1. Two independently-read statics that must be in a 2:1 ratio,
        // and are. (The 1.0e30 that stood in for KV_BIG_VECTOR.x was five orders too big.)
        //
        // ⛔ AND THE ZERO HERE WAS A LIVE DEFECT, not an inert default. [[placeholder-identity-element]]
        // again: this floor is applied with vmaxfp, and 0 IS NOT the identity of max for a quantity
        // that is itself 0. With CalculateSkinnedPoint still a documented placeholder returning the
        // origin, every corner reduces to 0, extent = 0, and `max(0, 0.0f)` left it 0 -- so the very
        // first part ever detached on this build fired
        //   "Magnitude(lBoundingBoxMax - lBoundingBoxMin) > 0.00001f"  (:693)
        // on the frame the detach path went live. With the real 0.1 floor the clamp does its job,
        // |extent| = sqrt(3*0.01) = 0.1732, and BOTH tripwires pass -- as they must on the console,
        // whose skinned points are real. The assert is NOT suppressed; it now measures something.
    }

    // DWARF BrnPhysicalBodyPart.cpp:273 / :327 / :328: three `const Vector3` (w stored as integer 0), ARTIST _cinit
    // 0x82CD1954 / 0x82CD1958 / 0x82CD195C (thunks 0x82C5DBE0 / 0x82C5DC18 / 0x82C5DC50). By the readers:
    //   KV_MIN_BBOX_SIZE      0.05    CalcBoundingBox 0x8260ABB0 and UpdateBoundingBox 0x8260ACC8 floor the HALF extent with it
    //   KV_BIG_VECTOR         100000  CalculateBoundingBoxExtents 0x825E2B80 (seed and upper bound)
    //   K_MIN_BOX_DIMENSIONS  0.1     CalculateBoundingBoxExtents 0x825E2B80 (floor of the full extent)
    // (the names these replace, KV_MIN_BBOX_HALF_SIZE / KV_MIN_BBOX_SIZE / KF_BIG_VECTOR_X, were made up from the arithmetic.)
    const Vector3 KV_MIN_BBOX_SIZE(0.05f, 0.05f, 0.05f);         // 0x82FB9DD0 <- flt_820047C8
    const Vector3 KV_BIG_VECTOR(100000.0f, 100000.0f, 100000.0f);// 0x82FB9B00 <- flt_820080E8
    const Vector3 K_MIN_BOX_DIMENSIONS(0.1f, 0.1f, 0.1f);        // 0x82FB96E0 <- flt_82004014

    // DWARF BrnPhysicalBodyPart.cpp:727..:731 `const VecFloat`, _cinit 0x82CD1960..0x82CD1970: the integrator's five
    // VecFloats, in DWARF's order, all read by UpdateJoint 0x8260B0F8 (the thunk's source word is on each line):
    const VecFloat KVF_HINGED_PART_GRAVITY(9.8100004f);                  // :727 0x82FB9AC0 @82C5DC88 <- flt_8208F83C
    const VecFloat KVF_JOINT_RESTITUTION(0.1f);                          // :728 0x82FB95F0 @82C5DCB0 <- flt_82004014
    const VecFloat KVF_JOINT_PENETRATION_RESOLUTION(1.0f);               // :729 0x82FB9E30 @82C5DCD8 <- flt_82001C98
    const VecFloat KVF_COLLISION_DISTANCE_RESOLVE_MODIFIER(3.0f);        // :730 0x82004270, stored to 82FB9D60 by thunk 82C5DD00
    const VecFloat KVF_COLLISION_DISTANCE_LOWER_LIMIT(1.0f);             // :731 0x82FB9750 @82C5DD28 <- flt_82001C98
    // DWARF :864 `const VecFloat KVF_MIN_COLLISION_MAGNITUDE`, _cinit 0x82CD1974, thunk 0x82C5DD50 (lfs flt_82002540
    // == 1e-4, vspltw, stvx128 -> 0x82FB9620). Its only reader is AddContactSpy 0x8260B8D8 (0x8260B930).
    // ⭐ RECOVERED 2026-09-06 (contact-spy wave). AddContactSpy's SECOND gate -- and it really is a
    // gate, not a tripwire: 0x8260B950's `vcmpgtfp` result is vperm-compressed to a word, stored,
    // read back with `lwz`, and `beq`'d straight to the function epilogue at 0x8260C0E0. (The
    // store/`lwz`/compare round trip is just how X360 moves a VMX compare mask into a GPR; the
    // 0x0004080C vperm control gathers lane byte 0 of each of the four lanes.)
    //   findinit.py 0x82FB9620 -> exactly 2 sites: the reader @0x8260B930 (this gate, its only
    //   consumer in the image) and the writer @0x82C5DD68, whose thunk is
    //   `lfs f0, flt_82002540 ; vspltw ; stvx128 -> unk_82FB9620` with flt_82002540 == 1e-4.
    const VecFloat KVF_MIN_COLLISION_MAGNITUDE(9.99999975e-05f);         // :864 0x82FB9620 <- flt_82002540

    // The two joint-break multipliers: DWARF BrnPhysicalBodyPart.cpp:915 / :916 `extern VecFloat K_LIMIT_STRESS_MULTIPLIER` /
    // `K_COLLISION_STRESS_MULTIPLIER`, ARTIST _cinit 0x82CD1978 (1.5, thunk 0x82C5DD78 -> 0x82FB95D0, the penetration / limit-stress
    // arm) and 0x82CD197C (0.4, thunk 0x82C5DDA0 -> 0x82FB96F0, the force / collision-stress arm). BrnDeformationDebugComponent.cpp
    // republishes its sliders into them, so they are mutable and external. (Called kfJointPenetrationMultiplier /
    // kfJointForceMultiplier before; the order and the arithmetic -- LimitStress lane * 1.5, force * 0.4 -- agree with DWARF.)
    VecFloat K_LIMIT_STRESS_MULTIPLIER(1.5f);
    VecFloat K_COLLISION_STRESS_MULTIPLIER(0.40000001f);

    namespace
    {
        // DWARF BrnPhysicalBodyPart.cpp:921 `const VecFloat KVF_MIN_ROTATION_FOR_DETACHMENT`: a file-scope VecFloat
        // whose dynamic initialiser (0x82C5DDC8, lfs flt_82004740 -> vspltw -> stvx) fills 0x82FB9E00; TestJointForBreaking
        // lvx128s it (0x8260C19C) and compares with vcmpgtfp128 (0x8260C1A8).
        const VecFloat KVF_MIN_ROTATION_FOR_DETACHMENT(0.300000012f);

        // The active-joint-spec word the asm reaches at +0x14 / +0x20 inside the streamed joint record
        // (the rotation-axis lane source for the joint force vector). Reached through the
        // DeformationJointSpec accessors below; no raw-offset access needed.

        // Broadcast a scalar into all four lanes (the vspltw idiom).
        inline VecFloat Splat(f32 lfValue) { return VecFloat(lfValue); }
    }

    // ==========================================================================================
    // PhysicalBodyPart::Construct @0x825B4178 MOVED OUT on 2026-08-03 (task #116) to
    // BrnPhysicalBodyPart_Construct.cpp, verbatim. WHY: PhysicsModule::Construct @0x825AE308 was
    // a live empty stub; un-stubbing it reaches DetachedPartManager::Construct ->
    // PhysicalBodyPartPool::Construct -> this, 50 times.
    // ⛔ STALE BANNER, CORRECTED 2026-08-27: the text below ("THIS TU cannot be mounted") describes
    // the state on 2026-08-03. THIS TU IS MOUNTED (build_game_exe.bat: BrnPhysicalBodyPart.cpp) and
    // has been since the deformation-mount wave; the 16 unresolved externals were closed. The
    // re-merge note is kept for the history of WHY Construct lives next door.
    // (historic) a MEASURED trial link (task #116, M2) put it at 16 unresolved externals from TestJointForBreaking /
    // RemoveFromScene / SetJoinedToVehicle / UpdateJoint / UpdateRW / AddContact. Exactly ONE of
    // the 16 was referenced from Construct -- ExternalPhysicsBody::SetMass, which was declare-only
    // everywhere and is now bodied in its own home, ExternalPhysicsBody.cpp (already mounted).
    // TO RE-MERGE: close the other 15, mount this TU, move the body back.
    // ==========================================================================================

    // Prepare, ARTIST 0x82626700, DWARF BrnPhysicalBodyPart.cpp:62.
    void PhysicalBodyPart::Prepare(BurnoutBodyPartID lPartId, CgsSceneManager::EntityId lGlobalVehicleId,
                                   const DeformableObject* lpDeformableObject, const IKBodyPart* lpIKPart,
                                   Matrix44Affine::InParam lGraphicsTransform, Matrix44Affine::InParam lVehicleTransform)
    {
        Matrix44Affine lTransform;   // DWARF :69

        mRigidBodyId                 = lPartId;
        mGlobalVehicleId             = lGlobalVehicleId;
        mi8ActiveJointsTagPointIndex = -1;
        mpDeformableObject           = lpDeformableObject;
        mpIKPart                     = lpIKPart;
        mbAddedToScene               = false;
        // stb 0x1E6 @0x82626750: a slot freed while its part lay frozen must not be re-prepared frozen.
        mbFrozen                     = false;
        mbJoinedToVehicle            = false;

        mRwBody.Construct();
        mbNeedsWritingIntoRenderware = false;

        // 0x8262675C..0x826267DC: the bounding box's own orientation, inverted.
        mBBoxOrientation = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(mpIKPart->GetSpec()->GetBBoxSpec().mOrientation);
        CGS_ASSERT_AT(CgsNumeric::IsRightHanded( mBBoxOrientation ).GetBool(), "CgsNumeric::IsRightHanded( mBBoxOrientation ).GetBool()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 83);

        mLocalGraphicsPositionPlusJointVelocity.SetVector3(lGraphicsTransform.Pos());
        mLocalGraphicsPositionPlusJointVelocity.SetPlus(rw::math::vpu::GetVecFloat_Zero());
        mLocalJointPositionPlusRotation.SetZero();
        mLocalInitialJointPositionPlusLimitStress.SetZero();
        mLocalInitialComPositionPlusMaxJointAngle.SetZero();
        mWorldPenetrationPlusCollisionMagnitude.SetZero();
        mAverageCollisionPointPlusNumCollisions.SetZero();

        // 0x82626894..0x82626938: the part where it is drawn on the car.
        lTransform = lGraphicsTransform * lVehicleTransform;
        mRwBody.SetTransform(lTransform);

        // Writes the part's local centre of mass, on which the body is then posed (0x82626940..0x82626978).
        CalcBoundingBox(lVehicleTransform);
        lTransform.Pos() = rw::math::vpu::TransformPoint(mLocalInitialComPositionPlusMaxJointAngle.GetVector3(), lVehicleTransform);
        mRwBody.SetTransform(lTransform);
    }

    // =========================================================================================
    // GetJointRotationProportion @ 0x825C1B38
    //
    // The joint rotation angle (the w lane of mLocalJointPositionPlusRotation @+352) as a proportion
    // of the joint's max angle (the w lane of mLocalInitialComPositionPlusMaxJointAngle @+384).
    //   asm: v0 = reciprocal(maxAngle.w) refined (vrefp + two Newton steps) ; result = rotation.w * recip.
    // Tripwire: IsJoinedToVehicle().
    //
    // ⛔ NO ZERO GUARD (crash parity G28-D3, 2026-09-23). After the tripwire the console is straight
    // line (0x825C1B80..0x825C1BC0), classic VA fields read off the raw words (D = A*C + B):
    //   v12 = vcfsx(vspltisw 1) = 1.0 ; v13 = vrefp(m)                   (m = splat +0x180.w)
    //   0x825C1BAC vnmsubfp v0,v13,v12,v0   e1 = 1 - est*m
    //   0x825C1BB0 vmaddfp  v0,v13,v13,v0   y1 = est*e1 + est
    //   0x825C1BB4 vnmsubfp v13,v0,v12,v9   e2 = 1 - y1*m
    //   0x825C1BB8 vmaddfp  v0,v0,v0,v13    y2 = y1*e2 + y1
    //   0x825C1BBC vmulfp128 v0,v0,v11      y2 * r                     (r = splat +0x160.w)
    // There is no compare or branch on m. At m = +-0, vrefp gives +-inf, inf*0 is NaN, and the
    // result is NaN whatever the rotation -- TestJointForBreaking's 0.3 gate (vcmpgtfp) then does NOT
    // exit. The tree returned 0 there (an invented arm); a plain rotation/m would give +-inf, and
    // -inf would take the gate exit NaN skips. So the refinement is the rwmath Reciprocal (two Newton
    // steps), where inf*0 stays NaN; for m != 0 it stays within an ulp of rotation/m. The 30
    // retail zero-angle joints (6458 surveyed) never reach it for breaking (gate 1, thresh -1 < -0.9);
    // UpdateAndOutputJointStates publishes the NaN for a hung part on both builds now.
    // =========================================================================================
    // ARTIST 0x825C1B68: the header-inline body's assert (BrnPhysicalBodyPart.h:743), then
    // Reciprocal(maxAngle) * rotation -- the rwmath two-Newton-step Reciprocal (vrefp, vnmsubfp / vmaddfp
    // twice, each with its own vcfsx one) and the vmulfp128 against the splatted rotation.
    VecFloat PhysicalBodyPart::GetJointRotationProportion() const
    {
        CGS_ASSERT_AT(mbJoinedToVehicle, "IsJoinedToVehicle()", KAC_BRNPHYSICALBODYPART_H, 743);

        const VecFloat lvfMaxJointAngle = mLocalInitialComPositionPlusMaxJointAngle.GetPlus();
        const VecFloat lvfJointRotation = mLocalJointPositionPlusRotation.GetPlus();
        return rw::math::vpu::Reciprocal(lvfMaxJointAngle) * lvfJointRotation;
    }

    // =========================================================================================
    // GetJointVelocity (DWARF BrnPhysicalBodyPart.h:275; bodied 2026-08-24, deform-land wave).
    // The packed joint angular velocity -- the w lane of mLocalGraphicsPositionPlusJointVelocity
    // (part+0x170). The one landed consumer (DeformableObject::UpdateAndOutputJointStates
    // @0x82609AE8) reads it as `lvx128 part+0x170 ; vspltw lane 3` for the JointedPartStateEvent's
    // hinge-velocity field.
    // =========================================================================================
    VecFloat PhysicalBodyPart::GetJointVelocity() const
    {
        return VecFloat(__vspltw(mLocalGraphicsPositionPlusJointVelocity.mV, 3));
    }

    // =========================================================================================
    // GetPosition (DWARF BrnPhysicalBodyPart.h:215; bodied 2026-08-24, deform-land wave).
    // The part's world position -- the rigid-body transform's translation row (part+0x30, the
    // `lvx128 v13, r3, r25(0x30)` UpdateAndOutputJointStates' detached arm loads).
    // =========================================================================================
    Vector3 PhysicalBodyPart::GetPosition() const
    {
        return mRwBody.GetTransform().wAxis;
    }

    // =========================================================================================
    // GetGlobalEntityId (DWARF BrnPhysicalBodyPart.h:164; bodied 2026-08-24, deform-land wave).
    // The owning vehicle's global entity id (part+0x1D8 = mGlobalVehicleId -- the `lwz r10,
    // 0x1D8(r31)` both detached-part output events copy into their id field).
    // =========================================================================================
    CgsSceneManager::EntityId PhysicalBodyPart::GetGlobalEntityId() const
    {
        return mGlobalVehicleId;
    }

    // =========================================================================================
    // RemoveFromScene @ 0x825E7818 -- ⭐ MOVED (deformation-mount wave) to the mounted slice TU
    // BrnPhysicalBodyPart_Remove.cpp (the authoritative body, with the four scene removals + the
    // tri-cache eviction). The stale duplicate that stood HERE was deleted 2026-08-14 (walls
    // leg 4) when this home TU first mounted -- the link's LNK2005 found it.
    // =========================================================================================

    // SetRigidBodyTransform, ARTIST 0x825E7778.
    void PhysicalBodyPart::SetRigidBodyTransform(Matrix44Affine::InParam lTransform,
                                                 CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        mRwBody.SetTransform(lTransform);

        if ( mbAddedToScene )
        {
            lpSceneInterface->SetVolumeInstanceTransform(GetVolumeInstanceId(), GetRigidBodyTransform());
        }
    }

    // =========================================================================================
    // Update @ 0x825E78C8
    //
    // Apply a post-physics rigid-body update event. First mirror the event's frozen flag into mbFrozen
    // (+486 = (lpUpdateEvent->flags & 2) != 0). Tripwire: !IsJoinedToVehicle() (a joined part must not
    // be physics-updated). When NOT frozen, copy the event's transform rows (+16..+96) into a local
    // matrix, push them through SetRigidBodyTransform (republishing to the scene), then read the body's
    // pose + properties back out of RenderWare (ReadFromRenderware / ReadPropertiesFromRenderware).
    // =========================================================================================
    // ⛔⛔ RE-SPELLED 2026-08-27 (detach-2 wave) -- THE RAW OFFSETS HERE WERE A LIVE HOST DEFECT,
    // and it was the SECOND of three silent breaks on the sim-echo path.
    // The body used to read the frozen flag as `*(u32*)((char*)event + 156)`, transcribed from the
    // console's `lwz r11, 0x9C(r31)`. On the X360 that word IS RigidBody::mState, because the console
    // packs mState into the mIsplt register's w lane. THIS TREE DOES NOT: rw/physics/rigidbody.h
    // promotes all ten packed scalars (mId/mRight/mLeft/mStasis/mInertia/mTag/mInvm/mState/mKine/
    // mCool) out of the w lanes into real members past the eleven vectors, precisely because five of
    // them are POINTERS that widen on x64. So event+156 on the host is mIsplt's unused PADDING lane,
    // and mbFrozen was being set from whatever happened to be in it. [[serialized-slots-stay-32-bit]]
    // -- a raw offset read off a big-endian asm dump, applied to a type that was deliberately widened.
    // No gate could see it: the read is well-formed, in-bounds, and produces a plausible bool.
    // The transform rows happened to survive (the eleven Vector4s still lead the record at the same
    // offsets) but they are spelled through GetTransform() now for the same reason.
    void PhysicalBodyPart::Update(const CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody* lpUpdateEvent,
                                  CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        // The event carries a whole rw::physics::RigidBody by value at +0x10 (DWARF lists no local for it).
        // *(this+486) = (mState & 2) != 0 -- the asm's `lwz 0x9C(event)` + `extrwi r11,r11,1,30`,
        // i.e. bit 1 of the body state == rw::physics::FROZEN_BODY.
        mbFrozen = (lpUpdateEvent->mRigidBody.GetState() & rw::physics::FROZEN_BODY) != 0;

        // Tripwire: !IsJoinedToVehicle().
        CGS_ASSERT_AT(!mbJoinedToVehicle, "!IsJoinedToVehicle()", KAC_BRNPHYSICALBODYPART_H, 621);

        if ( !mbFrozen )   // if ( !*(this+486) )
        {
            // The asm's four lvx128 from event+0x50/+0x60/+0x70/+0x20 into the by-value matrix it
            // hands SetRigidBodyTransform. Those are mRi / mUp / mAt / mCom -- i.e. exactly
            // RigidBody::GetTransform(), whose committed body reads the same four registers.
            SetRigidBodyTransform(lpUpdateEvent->mRigidBody.GetTransform(), lpSceneInterface);

            // Read the body's pose + physical properties back out of the RW rigid body (r4 = the
            // event's embedded RigidBody in both calls).
            mRwBody.ReadFromRenderware(&lpUpdateEvent->mRigidBody);
            mRwBody.ReadPropertiesFromRenderware(&lpUpdateEvent->mRigidBody);
        }
    }

    // =========================================================================================
    // SetJoinedToVehicle @ 0x825BA4A8
    //
    // Join the part to the vehicle as an active joint. The DWARF signature is
    // `SetJoinedToVehicle(Vector3, Vector3, VecFloat, int32_t)`; the console body reads only v1
    // (the local joint position, `vmr128 v127,v1`) and v3 (the max-joint-angle splat, `vmr128
    // v126,v3`) plus the r4 tag index. v2 -- the part's local COM position -- IS PASSED AND NEVER
    // READ here; DeformableObject::DetachPart computes it for its own DetachedPartNotificationEvent
    // and hands it across anyway. Its ONLY calls are savegpr / BeginAssert / FireAssert / EndAssert:
    // it does NOT call GetActiveJointSpec() or GetMaxAngle() (the caller does, twice). The five
    // vrlimi128 lane writes (mask 1, shift 0 == replace the w lane, keep xyz) resolve to:
    //   +352 mLocalJointPositionPlusRotation        double-store -> {v1.xyz, 0}   (jointpos, rotation=0)
    //   +400 mLocalInitialJointPositionPlusLimitStress -> {v1.xyz, OLD w preserved} (limit stress NEVER
    //          written -- no argument carries it)
    //   +384 mLocalInitialComPositionPlusMaxJointAngle -> {OLD xyz preserved, w = -(v3.w)} (the max
    //          angle, negated via a `vslw -1,-1` sign mask + vxor)
    //   +368 mLocalGraphicsPositionPlusJointVelocity -> {OLD xyz preserved, w = 0} (joint velocity = 0)
    // Then mi8ActiveJointsTagPointIndex (+488) = arg, mbJoinedToVehicle (+484) = 1.
    // Tripwires: GetActiveJointIndex() != KU8_NO_ACTIVE_JOINT ; GetActiveJointSpec() != NULL.
    // ⚠️ +384's xyz is deliberately PRESERVED: CalcBoundingBox (run from Prepare, before this) owns
    // that lane -- it is the part's local COM, and GetEventRenderTransform subtracts it. Overwriting
    // it here with the passed COM would double-count.
    // =========================================================================================
    void PhysicalBodyPart::SetJoinedToVehicle(const Vector3 lLocalJointPosition, const Vector3 lInitialPartPosition,
                                              const VecFloat lvfMaxAngle, s32 liJointsTagPointIndex)
    {
        (void)lInitialPartPosition; // Retained native v2 argument, unused by ARTIST.
        CGS_ASSERT_AT(mpIKPart->GetActiveJointSpec() != 0, "mpIKPart->GetActiveJointSpec() != NULL", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 119);

        mLocalJointPositionPlusRotation.SetVector3(lLocalJointPosition);
        mLocalInitialJointPositionPlusLimitStress.SetVector3(lLocalJointPosition);
        mLocalInitialComPositionPlusMaxJointAngle.SetPlus(-lvfMaxAngle);
        mLocalGraphicsPositionPlusJointVelocity.SetPlus(rw::math::vpu::GetVecFloat_Zero());
        mLocalJointPositionPlusRotation.SetPlus(rw::math::vpu::GetVecFloat_Zero());
        mi8ActiveJointsTagPointIndex = static_cast<s8>(liJointsTagPointIndex);
        mbJoinedToVehicle = true;
    }

    // LimitVelocities, ARTIST 0x825BA5C0.
    bool PhysicalBodyPart::LimitVelocities(VecFloat lvfTimeStep)
    {
        bool lbRequiresUpdate = false;

        if ( mbJoinedToVehicle )
        {
            return false;
        }

        // DWARF :591..:598. Only the two gradients keep storage (0x82FB9FB8 / 0x82FB9FB4, guard word 0x82FB9FBC).
        static const f32 kfMAX_LIN_VEL_AT_60          = 60.0f;    // 0x82092BC4
        static const f32 kfMAX_ANG_VEL_AT_60          = 5.0f;     // 0x8200426C
        static const f32 kfMAX_LIN_VEL_AT_INF         = 120.0f;   // 0x82092BC8
        static const f32 kfMAX_ANG_VEL_AT_INF         = 100.0f;   // 0x820049E0
        static const f32 kfONE_OVER_60                = 1.0f / 60.0f;
        static const f32 kfLIN_VEL_GRADIENT           = (kfMAX_LIN_VEL_AT_60 - kfMAX_LIN_VEL_AT_INF) / kfONE_OVER_60;   // 0x82092BD0
        static const f32 kfANG_VEL_GRADIENT           = (kfMAX_ANG_VEL_AT_60 - kfMAX_ANG_VEL_AT_INF) / kfONE_OVER_60;   // 0x82092BCC
        static const f32 kfPROPORTION_OF_MAX_TO_CAP_TO = 0.8f;    // 0x8208F9C8

        f32 lfTimeStep = lvfTimeStep.GetFloat();
        f32 lfMaxLinVel = rw::math::vpu::Clamp(lfTimeStep * kfLIN_VEL_GRADIENT + kfMAX_LIN_VEL_AT_INF, kfMAX_LIN_VEL_AT_60, kfMAX_LIN_VEL_AT_INF);
        f32 lfMaxAngVel = rw::math::vpu::Clamp(lfTimeStep * kfANG_VEL_GRADIENT + kfMAX_ANG_VEL_AT_INF, kfMAX_ANG_VEL_AT_60, kfMAX_ANG_VEL_AT_INF);

        CGS_ASSERT_AT(lfMaxLinVel >= 0.0f && lfMaxLinVel <= kfMAX_LIN_VEL_AT_INF,
                      "lfMaxLinVel >= 0.0f && lfMaxLinVel <= kfMAX_LIN_VEL_AT_INF", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 613);
        CGS_ASSERT_AT(lfMaxAngVel >= 0.0f && lfMaxAngVel <= kfMAX_ANG_VEL_AT_INF,
                      "lfMaxAngVel >= 0.0f && lfMaxAngVel <= kfMAX_ANG_VEL_AT_INF", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 614);

        f32 lfMaxLinVelSquared = lfMaxLinVel * lfMaxLinVel;
        f32 lfMaxAngVelSquared = lfMaxAngVel * lfMaxAngVel;

        Vector3 lLinVel = mRwBody.GetLinearVelocity();
        if ( rw::math::vpu::MagnitudeSquared(lLinVel) > lfMaxLinVelSquared )
        {
            mRwBody.SetLinearVelocity(rw::math::vpu::Normalize(lLinVel) * lfMaxLinVel * kfPROPORTION_OF_MAX_TO_CAP_TO);
            lbRequiresUpdate = true;
        }

        Vector3 lAngVel = mRwBody.GetAngularVelocity();
        if ( rw::math::vpu::MagnitudeSquared(lAngVel) > lfMaxAngVelSquared )
        {
            mRwBody.SetAngularVelocity(rw::math::vpu::Normalize(lAngVel) * lfMaxAngVel * kfPROPORTION_OF_MAX_TO_CAP_TO);
            lbRequiresUpdate = true;
        }

        return lbRequiresUpdate;
    }

    // AddContact, ARTIST 0x825E2FC8.
    void PhysicalBodyPart::AddContact(const PotentialContact& lContact)
    {
        Matrix44Affine lPartTransform;
        Matrix44Affine lVehicleDeltaTransform;
        Vector3        lNewPointOnA;

        CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityIDOwner() == 6 || lContact.muVolumeInstanceIdA.GetEntityIDOwner() == 7,
                   "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || "
                   "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 678);

        lPartTransform         = GetRigidBodyTransform();
        lVehicleDeltaTransform = mpDeformableObject->GetTransformDelta();
        lNewPointOnA           = rw::math::vpu::TransformPoint(lContact.mPointOnA, lVehicleDeltaTransform);

        // How far the point has to move back along the contact normal; only a penetrating contact counts.
        Vector3 lResolve = lNewPointOnA - lContact.mPointOnB;
        lResolve = lContact.mNormal * rw::math::vpu::Min(rw::math::vpu::Dot(lResolve, lContact.mNormal), rw::math::vpu::GetVecFloat_Zero());

        VecFloat lResolveMagnitudeSquared    = rw::math::vpu::MagnitudeSquared(lResolve);
        VecFloat lOldResolveMagnitudeSquared = rw::math::vpu::MagnitudeSquared(mWorldPenetrationPlusCollisionMagnitude.GetVector3());
        rw::math::vpu::MaskScalar lBiggerResolve = rw::math::vpu::CompGreaterEqual(lResolveMagnitudeSquared, lOldResolveMagnitudeSquared);
        Vector3 lNewResolve = rw::math::vpu::Select(lBiggerResolve, lResolve, mWorldPenetrationPlusCollisionMagnitude.GetVector3());
        mWorldPenetrationPlusCollisionMagnitude.SetVector3(lNewResolve);

        // Keep the point furthest from the part's position; the "number" of collisions latches at one.
        VecFloat lNewMagSq     = rw::math::vpu::MagnitudeSquared(lPartTransform.Pos() - lNewPointOnA);
        VecFloat lCurrentMagSq = rw::math::vpu::MagnitudeSquared(lPartTransform.Pos() - mAverageCollisionPointPlusNumCollisions.GetVector3());
        rw::math::vpu::MaskScalar lFurtherPoint = rw::math::vpu::CompGreaterEqual(lNewMagSq, lCurrentMagSq);
        rw::math::vpu::MaskScalar lFirstContact = rw::math::vpu::CompEqual(mAverageCollisionPointPlusNumCollisions.GetPlus(), rw::math::vpu::GetVecFloat_Zero());
        rw::math::vpu::MaskScalar lStorePoint   = rw::math::vpu::Or(lFurtherPoint, lFirstContact);
        Vector3  lPointOnAToStore     = rw::math::vpu::Select(lStorePoint, lNewPointOnA, mAverageCollisionPointPlusNumCollisions.GetVector3());
        VecFloat lNumCollisionsToStore = rw::math::vpu::Select(lStorePoint, rw::math::vpu::GetVecFloat_One(), mAverageCollisionPointPlusNumCollisions.GetPlus());
        mAverageCollisionPointPlusNumCollisions.SetVector3(lPointOnAToStore);
        mAverageCollisionPointPlusNumCollisions.SetPlus(lNumCollisionsToStore);
    }

    // CalculateSkinnedPoint, ARTIST 0x825E2560.
    Vector3 PhysicalBodyPart::CalculateSkinnedPoint(const BBoxPointSkinData& lPoint)
    {
        Vector3 lResult;
        {
            lResult = lPoint.mVertex;

            s32 liNumTagPoints = mpIKPart->GetNumberOfTagPoints();
            for ( s32 liBone = 0; liBone < BBoxPointSkinData::KI_NUM_SKIN_INFLUENCES; ++liBone )
            {
                Vector3 lOffset;
                if ( lPoint.mauBoneIndices[liBone] >= liNumTagPoints )
                {
                    lOffset = mpIKPart->GetDrivenPoint(lPoint.mauBoneIndices[liBone] - liNumTagPoints)->GetOffsetFromInitialPosition();
                }
                else
                {
                    lOffset = mpIKPart->GetTagPoint(lPoint.mauBoneIndices[liBone])->GetOffsetFromInitialPosition();
                }
                lResult = lResult + lOffset * lPoint.mafWeights[liBone];
            }
        }

        rw::math::vpu::VectorIntrinsic lvResult = rw::math::vpl::VecLoadLeftAligned(&lPoint.mVertex, 0);
        {
            using namespace rw::math::vpl;   // DWARF :211

            s32 liNumTagPoints = mpIKPart->GetNumberOfTagPoints();
            CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(&lPoint) & 0xFu) == 0u,
                "Expected lPoint.mafWeights to be 16 byte aligned\n", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 218);

            rw::math::vpu::VectorIntrinsic lvPointWeights = VecLoadLeftAligned(lPoint.mafWeights, 0);
            rw::math::vpu::VectorIntrinsic lvPointWeight0 = VecSplat_Word<0>(lvPointWeights);
            rw::math::vpu::VectorIntrinsic lvPointWeight1 = VecSplat_Word<1>(lvPointWeights);
            rw::math::vpu::VectorIntrinsic lvPointWeight2 = VecSplat_Word<2>(lvPointWeights);

            Vector3 lOffset;
            if ( lPoint.mauBoneIndices[0] >= liNumTagPoints )
            {
                lOffset = mpIKPart->GetDrivenPoint(lPoint.mauBoneIndices[0] - liNumTagPoints)->GetOffsetFromInitialPosition();
            }
            else
            {
                lOffset = mpIKPart->GetTagPoint(lPoint.mauBoneIndices[0])->GetOffsetFromInitialPosition();
            }
            lvResult = VecAdd(lvResult, VecMult(lOffset.GetVector(), lvPointWeight0));

            if ( lPoint.mauBoneIndices[1] >= liNumTagPoints )
            {
                lOffset = mpIKPart->GetDrivenPoint(lPoint.mauBoneIndices[1] - liNumTagPoints)->GetOffsetFromInitialPosition();
            }
            else
            {
                lOffset = mpIKPart->GetTagPoint(lPoint.mauBoneIndices[1])->GetOffsetFromInitialPosition();
            }
            lvResult = VecAdd(lvResult, VecMult(lOffset.GetVector(), lvPointWeight1));

            if ( lPoint.mauBoneIndices[2] >= liNumTagPoints )
            {
                lOffset = mpIKPart->GetDrivenPoint(lPoint.mauBoneIndices[2] - liNumTagPoints)->GetOffsetFromInitialPosition();
            }
            else
            {
                lOffset = mpIKPart->GetTagPoint(lPoint.mauBoneIndices[2])->GetOffsetFromInitialPosition();
            }
            lvResult = VecAdd(lvResult, VecMult(lOffset.GetVector(), lvPointWeight2));
        }

        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsZero(lResult - Vector3(lvResult), VecFloat(0.01f /* 0x82002138 */)),
            "Mismatch Opt: " << Vector3(lvResult) << ", Unopt: " << lResult, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 257);

        return Vector3(lvResult);
    }

    // CalculateBoundingBoxExtents, ARTIST 0x825E2B80.
    void PhysicalBodyPart::CalculateBoundingBoxExtents(Vector3& lBoundingBoxMin, Vector3& lBoundingBoxMax)
    {
        const IKBodyPartSpec*   lpSpec    = mpIKPart->GetSpec();
        const BodyPartBBoxSpec* lpBoxSpec = &lpSpec->GetBBoxSpec();

        lBoundingBoxMax = -KV_BIG_VECTOR;
        lBoundingBoxMin = KV_BIG_VECTOR;

        Vector3 lPointPos;
        for ( s32 liCorner = 0; liCorner < BodyPartBBoxSpec::KI_NUM_BBOX_CORNER_POINTS; ++liCorner )
        {
            lPointPos       = CalculateSkinnedPoint(lpBoxSpec->maCornerSkinData[liCorner]);
            lPointPos       = rw::math::vpu::TransformPoint(lPointPos, lpBoxSpec->mOrientation);
            lBoundingBoxMin = rw::math::vpu::Min(lBoundingBoxMin, lPointPos);
            lBoundingBoxMax = rw::math::vpu::Max(lBoundingBoxMax, lPointPos);
        }

        lPointPos       = CalculateSkinnedPoint(lpBoxSpec->mCentreSkinData);
        lPointPos       = rw::math::vpu::TransformPoint(lPointPos, lpBoxSpec->mOrientation);
        lBoundingBoxMin = rw::math::vpu::Min(lBoundingBoxMin, lPointPos);
        lBoundingBoxMax = rw::math::vpu::Max(lBoundingBoxMax, lPointPos);

        lPointPos       = CalculateSkinnedPoint(lpBoxSpec->mJointSkinData);
        lPointPos       = rw::math::vpu::TransformPoint(lPointPos, lpBoxSpec->mOrientation);
        lBoundingBoxMin = rw::math::vpu::Min(lBoundingBoxMin, lPointPos);
        lBoundingBoxMax = rw::math::vpu::Max(lBoundingBoxMax, lPointPos);

        Vector3 lBoxDimensions = rw::math::vpu::Max(lBoundingBoxMax - lBoundingBoxMin, K_MIN_BOX_DIMENSIONS);
        lBoundingBoxMax = lBoundingBoxMin + lBoxDimensions;

        CGS_ASSERT_AT(rw::math::vpu::Magnitude(lBoundingBoxMax - lBoundingBoxMin) > 0.00001f,
                      "Magnitude(lBoundingBoxMax - lBoundingBoxMin) > 0.00001f", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 374);
        CGS_ASSERT_AT(rw::math::vpu::Magnitude(lBoundingBoxMax - lBoundingBoxMin) < KV_BIG_VECTOR.GetX(),
                      "Magnitude(lBoundingBoxMax - lBoundingBoxMin) < KV_BIG_VECTOR.GetX()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 375);
    }

    // =========================================================================================
    // CalcBoundingBox @ 0x8260ABB0
    //
    // (Re)build the oriented bounding box from a transform. Calls CalculateBoundingBoxExtents to get
    // local min/max, sets mBoundingBoxHalfDimensions (+416) = (max-min) * 0.5 max'd against the
    // min-bbox floor (&unk_82FB9DD0), and stores the box centre into mLocalInitialComPositionPlusMax-
    // JointAngle (+384, w lane preserved by vrlimi128 mask 1,0). The centre = (max+min)*0.5 is
    // transformed through the part's OWN mBBoxOrientation rows (this+288/+304/+320, translation +336),
    // NOT the passed lTransform arg (they coincide for the Prepare call but differ for UpdateJoint,
    // which passes GetRigidBodyTransform()), then offset by the spec mesh offset
    // *(mpDeformableObject->...+6368) (v8 = lvx[r8+1664] - lvx[r8+1632]).
    // =========================================================================================
    void PhysicalBodyPart::CalcBoundingBox(Matrix44Affine::InParam lVehicleTransform)
    {
        (void)lVehicleTransform; // The ARTIST body leaves the ABI argument unused.
        Vector3 lBoundingBoxMin;
        Vector3 lBoundingBoxMax;
        CalculateBoundingBoxExtents(lBoundingBoxMin, lBoundingBoxMax);

        mBoundingBoxHalfDimensions = (lBoundingBoxMax - lBoundingBoxMin) * rw::math::vpu::GetVecFloat_Half();
        mBoundingBoxHalfDimensions = rw::math::vpu::Max(mBoundingBoxHalfDimensions, Vector3(KV_MIN_BBOX_SIZE.mV));
        Vector3 lBoundingBoxPos = (lBoundingBoxMin + lBoundingBoxMax) * rw::math::vpu::GetVecFloat_Half();

        lBoundingBoxPos = rw::math::vpu::TransformPoint(lBoundingBoxPos, mBBoxOrientation);
        const Matrix44Affine lPartGraphicsTransform = mpIKPart->GetSpec()->GetPartGraphicsTransform();
        lBoundingBoxPos = rw::math::vpu::TransformPoint(lBoundingBoxPos, lPartGraphicsTransform) -
            (mpDeformableObject->GetDeformationSpec()->mRigidBodyOffset -
             mpDeformableObject->GetDeformationSpec()->mCurrentCOMOffset);
        mLocalInitialComPositionPlusMaxJointAngle.SetVector3(lBoundingBoxPos);
    }

    // =========================================================================================
    // UpdateBoundingBox @ 0x8260ACC8  (the no-publish, recompute-only overload)
    //
    // Recompute mBoundingBoxHalfDimensions (+416) from CalculateBoundingBoxExtents:
    //   half = (max - min) * 0.5, max'd against the min-bbox floor (&unk_82FB9DD0). No scene publish.
    // =========================================================================================
    void PhysicalBodyPart::UpdateBoundingBox()
    {
        Vector3 lBoundingBoxMin;
        Vector3 lBoundingBoxMax;
        CalculateBoundingBoxExtents(lBoundingBoxMin, lBoundingBoxMax);
        mBoundingBoxHalfDimensions =
            (lBoundingBoxMax - lBoundingBoxMin) * rw::math::vpu::GetVecFloat_Half();
        mBoundingBoxHalfDimensions =
            rw::math::vpu::Max(mBoundingBoxHalfDimensions, Vector3(KV_MIN_BBOX_SIZE.mV));
    }

    // CalculateAABBExtents, ARTIST 0x825E2EA0.
    Vector3 PhysicalBodyPart::CalculateAABBExtents()
    {
        Matrix44Affine lBoxOrientation = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(mpIKPart->GetSpec()->GetBBoxSpec().mOrientation);
        lBoxOrientation.xAxis *= mBoundingBoxHalfDimensions.GetX();
        lBoxOrientation.yAxis *= mBoundingBoxHalfDimensions.GetY();
        lBoxOrientation.zAxis *= mBoundingBoxHalfDimensions.GetZ();

        Vector3 laCorners[8];
        laCorners[0] = lBoxOrientation.xAxis + lBoxOrientation.yAxis + lBoxOrientation.zAxis;
        laCorners[1] = lBoxOrientation.xAxis + lBoxOrientation.yAxis - lBoxOrientation.zAxis;
        laCorners[2] = lBoxOrientation.xAxis - lBoxOrientation.yAxis + lBoxOrientation.zAxis;
        laCorners[3] = lBoxOrientation.xAxis - lBoxOrientation.yAxis - lBoxOrientation.zAxis;
        laCorners[4] = -lBoxOrientation.xAxis + lBoxOrientation.yAxis + lBoxOrientation.zAxis;
        laCorners[5] = -lBoxOrientation.xAxis + lBoxOrientation.yAxis - lBoxOrientation.zAxis;
        laCorners[6] = -lBoxOrientation.xAxis - lBoxOrientation.yAxis + lBoxOrientation.zAxis;
        laCorners[7] = -lBoxOrientation.xAxis - lBoxOrientation.yAxis - lBoxOrientation.zAxis;

        Vector3 lAABBDimensions;
        lAABBDimensions.SetZero();
        for ( s32 liCornerIndex = 0; liCornerIndex < 8; ++liCornerIndex )
        {
            lAABBDimensions = rw::math::vpu::Max(lAABBDimensions, rw::math::vpu::Abs(laCorners[liCornerIndex]));
        }
        return lAABBDimensions;
    }

    // =========================================================================================
    // GetBoundingBox @ 0x825E7D28
    //
    // Write the part's world oriented bounding box out. The asm transforms the bbox-orientation basis
    // rows (this+288/+304/+320 -- mBBoxOrientation x/y/z axes, broadcast per-lane) through the body's
    // current transform (this+0/+16/+32/+48 -- mRwBody.mTransform rows), producing the world-space box
    // orientation (v26/v27/v28) and centre (v29), then hands them to CgsGeometric::Box::Set with the
    // half-dimensions (this+416 -- mBoundingBoxHalfDimensions).
    //
    // CgsGeometric::Box is forward-declared only here. The world box rows the asm builds are computed
    // here; the Set call is modelled by writing the rows + centre + half-dims into the out-box through
    // a raw-offset layout matching the asm's Box::Set stores.
    // ✅ FLAG CLEARED 2026-08-19 (wave Q6, cluster `addprim`): the layout is no longer provisional and
    // the guess was RIGHT. Box is homed at GameShared/GameClasses/Geometric/Primitives/CgsBox.h --
    // the console's own home, proven by the file string Box::Set @0x825E6918 passes -- with
    // DWARF-authoritative members +0x00 Matrix44Affine mTransform and +0x40 Vector3Plus
    // mDimensionsAndFatness. FOLLOW-UP, deliberately NOT done here: the raw-offset writes below can
    // now become a by-name Box::Set call. That is a separate de-duplication, not a comment fix.
    // =========================================================================================
    void PhysicalBodyPart::GetBoundingBox(CgsGeometric::Box* lpBoxOut) const
    {
        lpBoxOut->Set(mBBoxOrientation * mRwBody.GetTransform(), mBoundingBoxHalfDimensions,
                      rw::math::vpu::GetVecFloat_Zero());
    }

    f32 PhysicalBodyPart::GetSphereRadius() const
    {
        CgsGeometric::Box lBox;
        GetBoundingBox(&lBox);
        const Vector3 lDimensions = lBox.GetDimensions();
        const VecFloat lMagnitude = rw::math::vpu::Magnitude(lDimensions);
        const __vector4 lResult = __vaddfp(lMagnitude.mV, __vspltw(lDimensions.mV, 3));
        return lResult.x;
    }

    // UpdateJoint, ARTIST 0x8260B0F8.
    void PhysicalBodyPart::UpdateJoint(VecFloat lvfTimeStep)
    {
        Matrix44Affine lVehicleTransform;
        Matrix44Affine lInverseVehicleTransform;
        Matrix44Affine lLocalJointTransform;
        Matrix44Affine lPartTransform;
        const DeformationJointSpec* lpJointSpec;

        lPartTransform = GetRigidBodyTransform();
        lpJointSpec    = mpIKPart->GetActiveJointSpec();
        CGS_ASSERT_AT(IsJoinedToVehicle(), "IsJoinedToVehicle()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 746);

        mpDeformableObject->GetTransform(lVehicleTransform);
        lInverseVehicleTransform = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lVehicleTransform);

        // Refreshes the local centre of mass the hinge swings below.
        CalcBoundingBox(lVehicleTransform);

        // The hinge follows the deformation of its tag point.
        Vector3 lJointPosition;
        CGS_ASSERT_AT(mi8ActiveJointsTagPointIndex != -1, "mi8ActiveJointsTagPointIndex != -1", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 756);
        lJointPosition = mLocalInitialJointPositionPlusLimitStress.GetVector3() + mpIKPart->GetTagPoint(mi8ActiveJointsTagPointIndex)->GetOffsetFromInitialPosition();
        mLocalJointPositionPlusRotation.SetVector3(lJointPosition);

        // Gravity along the panel.
        Vector3  lWorldJointDirection = rw::math::vpu::TransformVector(lpJointSpec->GetDefaultDirection(), mRwBody.GetTransform());
        VecFloat lvfAcceleration      = KVF_HINGED_PART_GRAVITY * lWorldJointDirection.GetY();

        // The change of the hinge's velocity since the last frame (the body keeps it in vehicle space, see the last statement).
        Vector3  lWorldVelocity;
        VecFloat lvfVelocityInJointDirection;
        VecFloat lvfAccelFromMomentumChange;
        Vector3 lWorldPerpVec = rw::math::vpu::TransformVector(lpJointSpec->GetDefaultDirection(), lPartTransform);
        lWorldVelocity = mpDeformableObject->GetLocalVelocityFromLocalPoint(lJointPosition);
        lvfVelocityInJointDirection = rw::math::vpu::Dot(lWorldVelocity, lWorldPerpVec);
        lvfAccelFromMomentumChange  = (lvfVelocityInJointDirection
                                       - rw::math::vpu::Dot(rw::math::vpu::TransformVector(mRwBody.GetLinearVelocity(), lVehicleTransform), lWorldJointDirection))
                                      * (rw::math::vpu::GetVecFloat_One() / lvfTimeStep);
        lvfAcceleration += lvfAccelFromMomentumChange;

        VecFloat lvfAccelerationFromAirResistance = rw::math::vpu::Clamp(lvfVelocityInJointDirection, -rw::math::vpu::GetVecFloat_Half(), rw::math::vpu::GetVecFloat_Half());
        lvfAccelerationFromAirResistance *= lvfAccelerationFromAirResistance;
        lvfAcceleration += lvfAccelerationFromAirResistance;

        VecFloat lvfVelocity = mLocalGraphicsPositionPlusJointVelocity.GetPlus();
        lvfVelocity += lvfAcceleration * lvfTimeStep;

        // The angle lies in [max angle, 0], the stored max angle being negative. Outside, the panel bounces.
        VecFloat lvfRotation = mLocalJointPositionPlusRotation.GetPlus();
        if ( lvfRotation > rw::math::vpu::GetVecFloat_Zero() || lvfRotation < mLocalInitialComPositionPlusMaxJointAngle.GetPlus() )
        {
            lvfVelocity = -lvfVelocity * KVF_JOINT_RESTITUTION;
        }
        lvfRotation += lvfVelocity * lvfTimeStep;
        lvfVelocity *= 0.975f /* 0x82057F5C */;

        // Turn the panel out of what it hit, less the further the contact is from the hinge.
        Vector3  lWorldPenetration      = mWorldPenetrationPlusCollisionMagnitude.GetVector3();
        VecFloat lvfPenetrationRotation = rw::math::vpu::Dot(lWorldPenetration, lWorldPerpVec);
        Vector3  lLocalCollisionPoint   = rw::math::vpu::TransformPoint(mAverageCollisionPointPlusNumCollisions.GetVector3(), lInverseVehicleTransform);
        VecFloat lvfCollisionDistanceFromJoint           = rw::math::vpu::Magnitude(lLocalCollisionPoint - lJointPosition);
        VecFloat lvfCollisionDistanceFromJointAboveLimit = rw::math::vpu::Max(lvfCollisionDistanceFromJoint - KVF_COLLISION_DISTANCE_LOWER_LIMIT, rw::math::vpu::GetVecFloat_Zero());
        VecFloat lvfCollisionDistanceModifier            = rw::math::vpu::GetVecFloat_One() + KVF_COLLISION_DISTANCE_RESOLVE_MODIFIER * lvfCollisionDistanceFromJointAboveLimit;
        lvfPenetrationRotation /= lvfCollisionDistanceModifier;
        lvfPenetrationRotation *= KVF_JOINT_PENETRATION_RESOLUTION;
        lvfRotation += lvfPenetrationRotation;

        VecFloat lvfMaxJointAngle   = mLocalInitialComPositionPlusMaxJointAngle.GetPlus();
        VecFloat lvfJointLimitError = rw::math::vpu::Min(lvfRotation - lvfMaxJointAngle, rw::math::vpu::GetVecFloat_Zero()) + rw::math::vpu::Max(lvfRotation, rw::math::vpu::GetVecFloat_Zero());
        lvfRotation -= lvfJointLimitError;
        mLocalInitialJointPositionPlusLimitStress.SetPlus(rw::math::vpu::Magnitude(lWorldPenetration) * rw::math::vpu::GetVecFloat_Two());

        // The contact bounce, when the push opposes the swing.
        if ( lvfPenetrationRotation * lvfVelocity < rw::math::vpu::GetVecFloat_Zero() )
        {
            VecFloat lvfCollisionMagnitude = lvfVelocity * (rw::math::vpu::GetVecFloat_One() + KVF_JOINT_RESTITUTION);
            mWorldPenetrationPlusCollisionMagnitude.SetPlus(rw::math::vpu::Abs(lvfCollisionMagnitude));
            lvfVelocity -= lvfCollisionMagnitude;
        }

        mLocalJointPositionPlusRotation.SetPlus(lvfRotation);
        mLocalGraphicsPositionPlusJointVelocity.SetPlus(lvfVelocity);

        // Swing the centre of mass about the hinge and pose the body with the vehicle.
        lLocalJointTransform = rw::math::vpu::Matrix44AffineFromAxisRotationAngle(lpJointSpec->GetRotationAxis(), lvfRotation);
        Vector3 lComToJointOffset = mLocalJointPositionPlusRotation.GetVector3() - mLocalInitialComPositionPlusMaxJointAngle.GetVector3();
        lLocalJointTransform.Pos() = mLocalJointPositionPlusRotation.GetVector3();
        lLocalJointTransform.Pos() -= rw::math::vpu::TransformVector(lComToJointOffset, lLocalJointTransform);
        mRwBody.SetTransform(lLocalJointTransform * lVehicleTransform);
        mRwBody.SetLinearVelocity(rw::math::vpu::TransformVector(lWorldVelocity, lInverseVehicleTransform));
    }

    // TestJointForBreaking, ARTIST 0x8260C0F8.
    inline bool DeformationJointSpec::IsBreakable() const { return GetMaxStress() > -0.89999998f; }

    bool PhysicalBodyPart::TestJointForBreaking(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                BrnPhysics::PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer)
    {
        Vector3        lWorldPenetration;
        Vector3        lWorldRotationAxis;
        Vector3        lPointVelocity;
        Vector3        lAngularVelocity;
        Vector3        lCollisionNormal;
        Vector3        lPartPosition;
        Matrix44Affine lVehicleTransform;

        // One condition chain (PS3 :935): every test leaves through the same return (0x8260C52C). The sensor test's
        // argument is "a traffic car's part" (0x8260C1D0..0x8260C1E4: the id's owner == 7).
        if ( mpIKPart->GetActiveJointSpec()->IsBreakable()
             && !(GetJointRotationProportion() < KVF_MIN_ROTATION_FOR_DETACHMENT)
             && mpIKPart->GetPartType() != 3
             && mpIKPart->CheckSensorForcesForJointDetachment(
                    mRigidBodyId.GetOwner() == BurnoutBodyPartID::KU_OWNER_TRAFFIC_BODY_PART) )
        {
            mpDeformableObject->GetTransform(lVehicleTransform);
            lPartPosition = GetPosition();
            mpDeformableObject->GetAngularVelocity(lAngularVelocity);
            lPointVelocity = mpDeformableObject->GetLocalVelocityFromWorldPoint(lPartPosition);

            CGS_ASSERT_AT(IsJoinedToVehicle(), "IsJoinedToVehicle()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 949);
            CGS_ASSERT_AT(mpIKPart != 0, "mpIKPart != NULL", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 950);
            CGS_ASSERT_AT(mpIKPart->GetActiveJointSpec() != 0, "mpIKPart->GetActiveJointSpec() != NULL", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 951);

            lWorldRotationAxis = rw::math::vpu::TransformVector(mpIKPart->GetActiveJointSpec()->GetRotationAxis(), mRwBody.GetTransform());
            lWorldPenetration  = mWorldPenetrationPlusCollisionMagnitude.GetVector3();

            bool lbBreakJoint = false;

            // The velocity of the part along the joint's axis, when the penetration has a component along it.
            if ( !rw::math::vpu::IsZero(lWorldRotationAxis * rw::math::vpu::Dot(lWorldRotationAxis, lWorldPenetration)) )
            {
                lPartPosition = GetPosition();
                mpDeformableObject->GetAngularVelocity(lAngularVelocity);
                lPointVelocity = mpDeformableObject->GetLocalVelocityFromWorldPoint(lPartPosition);

                VecFloat lvfImpactVelocity = rw::math::vpu::Dot(lPointVelocity, lWorldRotationAxis);
                if ( rw::math::vpu::Abs(lvfImpactVelocity) * K_COLLISION_STRESS_MULTIPLIER > mpIKPart->GetActiveJointSpec()->GetMaxStress() )
                {
                    lbBreakJoint = true;
                }
            }

            // The stress the angle limit put on the joint.
            if ( mLocalInitialJointPositionPlusLimitStress.GetPlus() * K_LIMIT_STRESS_MULTIPLIER > mpIKPart->GetActiveJointSpec()->GetMaxStress() )
            {
                lbBreakJoint = true;
            }

            if ( lbBreakJoint )
            {
                AddToSim(lpSimInput, lVehicleTransform, lPointVelocity, lAngularVelocity);
                mbJoinedToVehicle = false;

                Deformation::DetachedPartNotificationEvent lEvent;
                lEvent.mPointOnA  = lPartPosition;
                lEvent.mVehicleId = mGlobalVehicleId;
                lEvent.meType     = mpIKPart->GetPartType();
                lpPhysicsModuleOutputBuffer->GetDeformationOutputInterface()->AddDetachedPartNotification(lEvent);
                return true;
            }
        }

        return false;
    }

    // =========================================================================================
    // UpdateRW @ 0x825E7998   [not executed in goal trace]
    //
    // Push this part's pose into the RenderWare physics sim for the current timestep. Skipped
    // entirely (no event emitted) unless the part is dirty -- the asm short-circuits on
    //   if ( mbNeedsWritingIntoRenderware || LimitVelocities(lvfTimeStep) )
    // (the `lbz r11,0x1E7(r30)` / `bne` is the +487 dirty flag; only if it is clear does the
    // `bl LimitVelocities` run, and the body is entered when EITHER is true -- a logical OR with
    // LimitVelocities short-circuited away when already dirty).
    //
    // When entered:
    //   1) mRwBody.CalculateNewVelocity() -- integrate the accumulated forces into the body's
    //      linear/angular velocity (the base integrate checkpoint).
    //   2) Assemble the InUpdateExternalBody event blob from the body's id + freshly-integrated
    //      pose: { mRigidBodyId (qword), mRwBody.GetTransform() (4 rows), mRwBody linear vel,
    //      mRwBody angular vel } -- the asm's `ld r7,0x1D0` (id) + the six `lvx128`/`stvx128`
    //      copies of this+0/+16/+32/+48 (transform), this+64 (linear vel), this+80 (angular vel)
    //      into the stacked event slots starting at &v110.
    //   3) Three non-gating finiteness tripwires on the event (the `vspltw`+`vcmpeqfp.` per-lane
    //      self-equality NaN checks, ANDed across lanes/rows): IsValid(angularVel), IsValid(vel),
    //      IsValid(transform) -- in that asm order.
    //   4) Emit the event onto the sim InputBuffer's InUpdateExternalBody queue
    //      through its write accessor and AddEvent.
    //   5) Clear mbNeedsWritingIntoRenderware (+487 = 0).
    //
    // The canonical InUpdateExternalBody type preserves the original 112-byte record:
    // body ID at +0, transform at +16, linear velocity at +80, angular velocity at +96.
    // =========================================================================================
    void PhysicalBodyPart::UpdateRW(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                    VecFloat lvfTimeStep)
    {
        // Dirty gate: enter only if already flagged for RW write OR a velocity clamp was applied
        // this step. LimitVelocities is short-circuited away when the part is already dirty
        // (matching the asm's `bne` past the `bl LimitVelocities`).
        if ( !mbNeedsWritingIntoRenderware && !LimitVelocities(lvfTimeStep) )   // +487 == 0 && no clamp
        {
            return;
        }

        // Integrate the accumulated forces/torques/impulses into the body velocity (the asm's
        // `mr r3,r30 ; bl CalculateNewVelocity` -- this==&mRwBody since mRwBody is the first member).
        // ⚠️ The TIMESTEP was being dropped here. The X360 stashes this function's own v1 into
        // v127 on entry (0x825E79B0) and replays `vmr128 v1,v127` in the instruction immediately
        // before the branch (0x825E79D4 / 0x825E79DC), so the same dt this function received is
        // what the integrator receives. CalculateNewVelocity's signature has been corrected to
        // take it; without it the body's forces integrated over a zero step.
        mRwBody.CalculateNewVelocity(lvfTimeStep);

        // ARTIST 0x825E79E0 onward builds the canonical 112-byte simulation event.
        CgsPhysics::PhysicsSimulationIO::InUpdateExternalBody lEvent;
        lEvent.mID = mRigidBodyId.GetBaseRigidBodyID();
        lEvent.mTransform   = mRwBody.GetTransform();       // 4 rows, this+0/+16/+32/+48
        lEvent.mVel         = mRwBody.GetLinearVelocity();  // this+64
        lEvent.mAngularVel  = mRwBody.GetAngularVelocity(); // this+80

        // Non-gating finiteness tripwires (the per-lane vcmpeqfp self-equality NaN checks), in the
        // asm's order: angular velocity, then velocity, then the full transform. ARTIST fires them on
        // BrnPhysicalBodyPart.h:686/687/688 (string 0x820936F8): UpdateRW's body sits in the header
        // on the original (DWARF declares it at h:193); the transform check is the SDK's
        // IsValid(Matrix44Affine), whose four row results ARTIST ANDs (0x825E7CC8..0x825E7CD0).
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lEvent.mAngularVel),
                      "rw::math::IsValid( lUpdateEvent.mAngularVel )", KAC_BRNPHYSICALBODYPART_H, 686);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lEvent.mVel),
                      "rw::math::IsValid( lUpdateEvent.mVel )", KAC_BRNPHYSICALBODYPART_H, 687);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lEvent.mTransform),
                      "rw::math::IsValid( lUpdateEvent.mTransform )", KAC_BRNPHYSICALBODYPART_H, 688);

        // 0x825E7D04 calls the write accessor 0x825BCEB0, then AddEvent at 0x825E4340.
        lpSimInput->GetUpdateExternalBodyQueue()->AddEvent(lEvent);

        // *(this+487) = 0 -- the part is no longer dirty for RW.
        mbNeedsWritingIntoRenderware = false;
    }

    // AddContactSpy, ARTIST 0x8260B8D8.
    void PhysicalBodyPart::AddContactSpy(BrnPhysics::ContactSpy::ContactSpyData* lpContactSpyData)
    {
        if ( mAverageCollisionPointPlusNumCollisions.GetPlus() > rw::math::vpu::GetVecFloat_Zero()
             && !rw::math::vpu::IsZero(mWorldPenetrationPlusCollisionMagnitude.GetPlus(), KVF_MIN_COLLISION_MAGNITUDE) )
        {
            BrnPhysics::ContactSpy::HingedPartContact lContact;

            lContact.mEntityIdA.Set(mRigidBodyId.GetOwner(), mGlobalVehicleId.GetEntityIndex(), mRigidBodyId.GetIKPartIndex());
            lContact.mEntityIdB      = 0;
            // The contact point's world velocity, stored whole in the friction stress slot (0x8260BA30).
            lContact.mFrictionStress = mpDeformableObject->GetLocalVelocityFromWorldPoint(mAverageCollisionPointPlusNumCollisions.GetVector3());
            lContact.mNormal         = rw::math::vpu::Normalize(mWorldPenetrationPlusCollisionMagnitude.GetVector3());
            lContact.mNormalStress   = lContact.mNormal * mWorldPenetrationPlusCollisionMagnitude.GetPlus();
            lContact.mPointOnB       = lContact.mPointOnA = mAverageCollisionPointPlusNumCollisions.GetVector3();
            lContact.mCollisionTagB.Construct(0x8000, 0xFFFF);
            lContact.meType          = static_cast<BrnPhysics::ContactSpy::EBodyParts>(mpIKPart->GetPartType());

            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsZero(rw::math::vpu::Magnitude(lContact.mNormal) - rw::math::vpu::GetVecFloat_One(), 0.1f /* 0x82004014 */),
                "Normalise failed for hinged body part normal: " << mWorldPenetrationPlusCollisionMagnitude.GetVector3() << "\n", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 887);
            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lContact.mFrictionStress), lContact.mFrictionStress, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 888);
            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lContact.mNormal), lContact.mNormal, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 889);
            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lContact.mNormalStress), lContact.mNormalStress, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 890);
            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lContact.mPointOnA), lContact.mPointOnA, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 891);
            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lContact.mPointOnB), lContact.mPointOnB, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 892);
            CGS_ASSERT_STREAM_AT(lContact.mFrictionStress == lContact.mFrictionStress, lContact.mFrictionStress, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 893);
            CGS_ASSERT_STREAM_AT(lContact.mNormal == lContact.mNormal, lContact.mNormal, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 894);
            CGS_ASSERT_STREAM_AT(lContact.mNormalStress == lContact.mNormalStress, lContact.mNormalStress, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 895);
            CGS_ASSERT_STREAM_AT(lContact.mPointOnA == lContact.mPointOnA, lContact.mPointOnA, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 896);
            CGS_ASSERT_STREAM_AT(lContact.mPointOnB == lContact.mPointOnB, lContact.mPointOnB, CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 897);
            CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lContact.mNormalStress),
                " Normal Stress: " << lContact.mNormalStress << " Normal: " << lContact.mNormal
                << " Collision magnitude: " << static_cast<f32>(mWorldPenetrationPlusCollisionMagnitude.GetPlus()) << "\n", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 898);

            lpContactSpyData->AddContact(lContact);
        }
    }

    // AddToSim, ARTIST 0x8260AD38.
    void PhysicalBodyPart::AddToSim(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                    Matrix44Affine::InParam lVehicleTransform,
                                    Vector3::InParam lInitialLinearVelocity, Vector3::InParam lInitialAngularVelocity)
    {
        CgsPhysics::PhysicsSimulationIO::InAddRigidBody lAddRigidBodyEvent;

        lAddRigidBodyEvent.meState = rw::physics::ACTIVE_BODY;
        lAddRigidBodyEvent.mID     = mRigidBodyId.GetBaseRigidBodyID();

        // The pose is the part's own, set by Prepare / UpdateJoint: the vehicle's transform is not read (0x8260AD74..0x8260ADB8).
        CgsPhysics::NewRigidBody* lpRigidBody = lAddRigidBodyEvent.mRigidBody.GetObjectPointer();
        lpRigidBody->mTransform       = GetRigidBodyTransform();
        lpRigidBody->mAngularVelocity = lInitialAngularVelocity;
        lpRigidBody->mVelocity        = lInitialLinearVelocity;
        lpRigidBody->mbSpy            = true;
        lpRigidBody->mInertia.SetInverseInertia(Vector3(1.0f, 1.0f, 1.0f));
        lpRigidBody->mInertia.SetAngularDrag(kfPartAngularDrag);
        lpRigidBody->mInertia.SetLinearDrag(kfPartLinearDrag);
        lpRigidBody->mInertia.SetMaxAngularVelocity(kfPartMaxAngularVelocity);
        lpRigidBody->mInertia.SetMaxLinearVelocity(kfPartMaxLinearVelocity);
        lpRigidBody->mInertia.SetInverseMass(1.0f / kfPartMass);

        Vector3 lAABBDimensions = CalculateAABBExtents();

        Vector3 lInertia;
        rw::physics::ComputeFatBoxInertia(lAABBDimensions.GetX(), lAABBDimensions.GetY(), lAABBDimensions.GetZ(), 0.0f, lInertia);
        lInertia *= kfPartMass;
        lInertia *= kfPartInertiaMultiplier;
        lInertia += K_PART_INERTIA_PADDING;
        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lInertia),
            "Bad inertia: " << lInertia << " Bounding box half dimensions: " << lAABBDimensions << "\n", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 548);

        Vector3 lInverseInertia;
        lInverseInertia.Set(1.0f / lInertia.GetX(), 1.0f / lInertia.GetY(), 1.0f / lInertia.GetZ());
        lpRigidBody->mInertia.SetInverseInertia(lInverseInertia);

        Matrix33 lMat;
        lMat.SetIdentity();
        lMat.xAxis.GetX() = lInverseInertia.GetX();
        lMat.yAxis.GetY() = lInverseInertia.GetY();
        lMat.zAxis.GetZ() = lInverseInertia.GetZ();
        mRwBody.SetInverseInertia(&lMat);
        mRwBody.SetLinearVelocity(lInitialLinearVelocity);
        mRwBody.SetAngularVelocity(lInitialAngularVelocity);

        lpSimInput->GetAddRigidBodyQueue()->AddEvent(lAddRigidBodyEvent);
    }

    void PhysicalBodyPart::PostVehicleUpdate()
    {
        // The part moves with its vehicle, and the frame's contact is forgotten.
        Matrix44Affine lTransform = mRwBody.GetTransform();
        lTransform *= mpDeformableObject->GetTransformDelta();
        mRwBody.SetTransform(lTransform);
        mWorldPenetrationPlusCollisionMagnitude.SetZero();
        mAverageCollisionPointPlusNumCollisions.SetZero();
    }

    void RemoveTriangleCacheSlot(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* /*lpSceneInput*/, u16 /*lu16TriangleCacheSlot*/)
    {
        static bool sbLoggedRTCS = false;
        if ( !sbLoggedRTCS )
        {
            sbLoggedRTCS = true;
        }

    }

    // ⛔ EmitDetachedPartNotification's GATE IS DELETED (2026-08-27, detach-2 wave), and so is the
    // free function itself -- see the two call sites (this file's TestJointForBreaking and
    // BrnDeformableObject_Detach.cpp's DetachPart), which now build the real
    // Deformation::DetachedPartNotificationEvent and AddEventSafe it onto the deformation output
    // interface's +0x3A0 queue, exactly as the console does. The hook took a `const void*` blob,
    // which was never a real parameter of anything.

}
}

// FOLDED FROM BrnPhysicalBodyPart_Construct.cpp
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"             // CGS_ASSERT

#include <cstring>   // memset (matching the X360 memset of the BBox scratch tail)

// ==================================================================================================
// BrnPhysics::Deformation::PhysicalBodyPart::Construct @0x825B4178 -- SPLIT OUT of
// BrnPhysicalBodyPart.cpp on 2026-08-03 (task #116). BUILD-MECHANICS SPLIT ONLY: MOVED verbatim.
// See the marker left in that file for the measurement that forced the split.
// ==================================================================================================

namespace BrnPhysics
{
namespace Deformation
{
    // ⛔ RENAMED 2026-08-27 (detach-2 wave) -- IT IS NOT kfPartMass. This 5.0 is an UNNAMED rodata
    // literal, flt_8200426C, that Construct @0x825B41C4/D0 loads for ExternalPhysicsBody::SetMass.
    // The DWARF's namespace-scope `kfPartMass` is a DIFFERENT symbol, at 0x82F2A380, and it holds
    // 100.0 -- see the recovered run in BrnPhysicalBodyPart.cpp. Calling this one KF_PART_MASS made
    // the two look like one value and made the sibling file's placeholder-zero look already solved.
    // Construct passes it as the literal 5.0f (a named const would load from its own symbol; ARTIST lfs-loads the pool).


    // =========================================================================================
    // Construct @ 0x825B4178   [EXECUTED in goal trace]
    //
    // Zero/identity-init the part: zero mLocalJointPositionPlusRotation (+352), seed mRigidBodyId
    // (+464) with K_INVALID_RIGID_BODY_ID, null mpIKPart (+476), mpDeformableObject (+480),
    // mbAddedToScene (+485) and mbFrozen (+486); Construct the embedded body; seed mfMass = 5.0 (the
    // lvlx/vspltw of the 5.0 stack temp into +208); Prepare the body; then zero the packed
    // graphics/COM/initial-joint rows and the two collision accumulators (+368/+384/+400/+432/+448).
    // SIX Vector3Plus rows are zeroed in all (+352 first, the other five last).
    // =========================================================================================
    void PhysicalBodyPart::Construct()
    {
        // Source order: the id first, then the row. ARTIST reads the id before the row's stvx128 (0x825B41A0 ld, 0x825B41A8 stvx128)
        // and stores it right after; the reverse source order emits the std after the byte stores.
        // 0x825B4190 lis r11,0x82F3 ; 0x825B41A0 ld r10,qword_82F2A3A8 ; 0x825B41AC std r10,0x1D0(r31):
        // all EIGHT bytes of the packed id. x360rd reads 0x82F2A3A8..AF as FF x8 -- plain image data
        // (findinit: 9 `ld` readers, no CRT writer), i.e. CgsPhysics::K_INVALID_RIGID_BODY_ID (~0ull),
        // the same constant RemovePart re-seeds from (0x8260CAEC; ClearPoolSlotBindings). Crash parity
        // G28-D2 (2026-09-23): the old "rodata-not-recovered" FLAG seeded only the entity word and left
        // muSubA/muSubB zero, so GetBaseRigidBodyID() read 0xFFFFFFFF00000000 instead of all ones.
        mRigidBodyId.SetInvalid();

        // 0x825B4194 vspltisw128 v127,0 ; 0x825B419C li r9,0x160 ; 0x825B41A8 stvx128 v127,r31,r9
        // (word 0x13FF49CF, the same encoding as the +0x190 store below) -- the FIRST store: all
        // 16 bytes of mLocalJointPositionPlusRotation (+0x160) = 0. Crash parity G28-D1
        // (2026-09-23): Hex-Rays rendered r9 as `HIDWORD(qword_82F2A3A8)` and this line's old comment
        // copied it ("clears the high half" of the id); nothing wrote the row. PhysicalBodyPart::
        // Prepare re-zeroes it before any reader, so only a never-prepared slot differed.
        mLocalJointPositionPlusRotation.SetZero();

        mpIKPart           = 0;       // *(this+476) = 0
        mpDeformableObject = 0;       // *(this+480) = 0
        mbAddedToScene     = false;   // *(this+485) = 0
        mbFrozen           = false;   // *(this+486) = 0

        // BrnPhysics::ExternalPhysicsBody::Construct() on the embedded body.
        mRwBody.Construct();

        // v14 = 5.0 ; lvlx/vspltw v0 ; stvx128 v0 -> this+208  (mfMass = 5.0, broadcast).
        // mfMass lives inside mRwBody (+208 in the console layout). The asm stores 5.0 BETWEEN
        // ExternalPhysicsBody::Construct() (above) and ::Prepare() (below). It is the recovered
        // literal flt_8200426C, not a placeholder -- and not kfPartMass (100.0), see the rename note.
        mRwBody.SetMass(VecFloat(5.0f));   // flt_8200426C: a pooled literal (a named const would load from its own symbol)

        // BrnPhysics::ExternalPhysicsBody::Prepare().
        mRwBody.Prepare();

        // Zero the three packed Vector3Plus rows + the two collision accumulators (the five
        // stvx128 v127 at 0x825B4200..0x825B4210):
        //   +368 mLocalGraphicsPositionPlusJointVelocity
        //   +384 mLocalInitialComPositionPlusMaxJointAngle
        //   +400 mLocalInitialJointPositionPlusLimitStress
        //   +432 mWorldPenetrationPlusCollisionMagnitude
        //   +448 mAverageCollisionPointPlusNumCollisions
        mLocalGraphicsPositionPlusJointVelocity.SetZero();
        mLocalInitialComPositionPlusMaxJointAngle.SetZero();
        mLocalInitialJointPositionPlusLimitStress.SetZero();
        mWorldPenetrationPlusCollisionMagnitude.SetZero();
        mAverageCollisionPointPlusNumCollisions.SetZero();
    }
}
}
