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
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedPartManager.h"   // guDiagDeformationStep ([joint-int] step stamp, DIAG only)
#define CGS_ARTIST_BRNPHYSICALBODYPART_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.cpp"
#include <cstring>   // memset (matching the X360 memset of the BBox scratch tail)
#include <xboxmath.h>
#include <cmath>     // std::sqrt / std::fabs (the vrsqrtefp magnitude refinements + the skin self-check)
#include "types.hpp"   // uintptr_t (the console's 16-byte alignment assert on the skin record)
#include <cstdlib>   // getenv/atoi -- [DIAG] BRN_DEFORM_TRACE only, host-side
#define CGS_ARTIST_BRNIKBODYPART_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"
// [DIAG] the host-side present counter, for EXACT frame correlation -- the same extern the
// other correlated instruments use (BrnPhysicalBodyPartPool.cpp:17, BrnActiveRaceCar.cpp:59).
// BRN_FRAME_DUMP names its BMPs bb_<guPresentCount>.bmp, so the [joint-int] rows below name
// the frame they describe instead of estimating it.
namespace renderengine { extern u32 guPresentCount; }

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
//    kfJointForceMultiplier (0.4), kfJointPenetrationMultiplier (1.5), &unk_82FB96E0 min-bbox extent
//    (0.1), &unk_82FB9DD0 min-bbox HALF (0.05), &unk_82FB9B00 KV_BIG_VECTOR (100000) and (earlier)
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
    f32 kfPartDynamicFriction     = 0.300000012f;  // RECOVERED 0x82F2A140
    f32 kfPartStaticFriction      = 0.300000012f;  // RECOVERED 0x82F2A144
    // VecFloat tunables: the dynamic initialisers 0x82C5DD78 / 0x82C5DDA0 splat flt_820945DC /
    // flt_8200473C into the 16-byte slots 0x82FB95D0 / 0x82FB96F0 (VecFloat(const float&)).
    VecFloat kfJointPenetrationMultiplier(1.5f);
    VecFloat kfJointForceMultiplier(0.40000001f);

    // ----- AddToSim's own three numeric inputs ----------------------------------------------------
    // The fat-box rounding margin AddToSim hands ComputeFatBoxInertia: `lfs f4, flt_82001CC0`
    // @0x8260AE5C, byte-read = 0.0f. (A zero margin means the "fat" box degenerates to the plain
    // box -- the fat-box code path is still the one the console calls, and it is faithful to call it.)
    static const f32 KF_PART_FAT_BOX_MARGIN = 0.0f;                // RECOVERED flt_82001CC0

    // The additive inertia FLOOR of the vmaddfp at 0x8260AEE0 (`unk_82FB95B0`). ⭐ RECOVERED
    // 2026-08-27 by the same initialiser-scan the previous wave calibrated: it reads all-zero on
    // disk because it is a runtime VMX splat, and its block is at 0x82C5DBA8..0x82C5DBDC --
    //   lfs f0, flt_82004744 ; three stfs into -16(r1) ; stw 0 into the w lane ; lvx ; stvx 0x82FB95B0
    // with flt_82004744 = 0.2f. ⭐ CALIBRATION: flt_8200473C (= 0.4, kfJointForceMultiplier) and
    // flt_82004740 (= 0.30000001, KF_ROTATION_PROPORTION_GATE) sit in the SAME rodata run and both
    // match values this tree already carries; the very next initialiser block in the image
    // (0x82C5DBE0) materialises flt_820047C8 = 0.05, which FatBoxInertia.cpp already carries
    // byte-verified as KF_FivePct. Three independent controls on one reader.
    // ⛔ AND THE ZERO WAS NOT INERT. It is the ADDEND of `fatBox*mass*multiplier + floor`, and with
    // CalculateSkinnedPoint still a placeholder the fat-box term is tiny, so a zero floor makes the
    // inverse inertia enormous -- a shed panel would spin up violently on the first contact.
    // 0.2 is what keeps it bounded. FLAG on the NAME only (role-derived from the arithmetic); the
    // VALUE is measured.
    static const Vector4 KV_PART_INERTIA_FLOOR(0.2f, 0.2f, 0.2f, 0.0f);  // RECOVERED 0x82FB95B0

    // The "Bad inertia: " tripwire's threshold -- stru_8208F620 lane 0, byte-read = 1.1920929e-07
    // (FLT_EPSILON). The asm splats lane 0 and tests CR6 bit 2 (== none of the lanes is greater).
    static const f32 KF_INERTIA_DEGENERATE_EPSILON = 1.1920929e-07f;          // RECOVERED 0x8208F620

    // ⭐ RECOVERED 2026-09-06 (contact-spy wave). AddContactSpy's SECOND gate -- and it really is a
    // gate, not a tripwire: 0x8260B950's `vcmpgtfp` result is vperm-compressed to a word, stored,
    // read back with `lwz`, and `beq`'d straight to the function epilogue at 0x8260C0E0. (The
    // store/`lwz`/compare round trip is just how X360 moves a VMX compare mask into a GPR; the
    // 0x0004080C vperm control gathers lane byte 0 of each of the four lanes.)
    //   findinit.py 0x82FB9620 -> exactly 2 sites: the reader @0x8260B930 (this gate, its only
    //   consumer in the image) and the writer @0x82C5DD68, whose thunk is
    //   `lfs f0, flt_82002540 ; vspltw ; stvx128 -> unk_82FB9620` with flt_82002540 == 1e-4.
    static const f32 KF_CONTACT_SPY_MIN_COLLISION_MAGNITUDE = 9.99999975e-05f; // RECOVERED 0x82FB9620 <- flt_82002540

    // AddContactSpy's normalise tripwire tolerance (`lfs f0, flt_82004014` @0x8260BA5C, splatted and
    // compared against |dot(n,n) - 1| for the "Normalise failed for hinged body part normal: "
    // FireAssert). Same rodata word KV_MIN_BBOX_SIZE is built from; read independently here.
    static const f32 KF_CONTACT_SPY_NORMALISE_TOLERANCE = 0.1f;               // RECOVERED flt_82004014

    namespace
    {
        // ----- min-bbox clamp vector + the two box magnitude bounds ---------------------------------
        // ⭐⭐⭐ ALL THREE RECOVERED 2026-08-27 (detach wave), by the same initialiser-scan method
        // that recovered the two joint multipliers above -- they are runtime-initialised VMX splats,
        // not rodata, which is why five sweeps recorded them "not in the exports". Each has the same
        // three-lane block shape (`lfs f0,<rodata>` ; three `stfs` into the -16(r1) scratch ; `stw 0`
        // into the w lane ; `lvx` ; `stvx <0x82FBxxxx>`), i.e. each is Vector3(v,v,v) with w == 0:
        //     0x82C5DC50  flt_82004014 = 0.1      -> 0x82FB96E0   KV_MIN_BBOX_SIZE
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
        const Vector4 KV_MIN_BBOX_SIZE(0.1f, 0.1f, 0.1f, 0.0f);        // RECOVERED 0x82FB96E0
        const Vector4 KV_MIN_BBOX_HALF_SIZE(0.05f, 0.05f, 0.05f, 0.0f);// RECOVERED 0x82FB9DD0

        // The asm asserts Magnitude(max-min) > 0.00001f and < KV_BIG_VECTOR.GetX().
        const f32 KF_MIN_BBOX_MAGNITUDE = 0.00001f;                 // recovered (v37[0])
        const f32 KF_BIG_VECTOR_X       = 100000.0f;                // RECOVERED 0x82FB9B00 <- flt_820080E8

        // ----- LimitVelocities curve constants (recovered from the function's fsel/immediate soup) --
        // The asm computes time-scaled linear/angular velocity caps from a flag-guarded one-shot
        // static init (flt_82FB9FB8/.B4). These literals are the recovered immediates.
        // Lazy slope state at 0x82FB9FB4..0x82FB9FBC, used by LimitVelocities.
        f32 sAngularVelocitySlope;
        f32 sLinearVelocitySlope;
        u32 sVelocitySlopeFlags;
        const f32 KF_MAX_LIN_VEL_AT_60  = 60.0f;    // 0x82092BC4
        const f32 KF_MAX_ANG_VEL_AT_60  = 5.0f;     // 0x8200426C
        const f32 KF_MAX_LIN_VEL_AT_INF = 120.0f;   // upper assert bound (lfMaxLinVel <= this)
        const f32 KF_MAX_ANG_VEL_AT_INF = 100.0f;   // upper assert bound (lfMaxAngVel <= this)
        const f32 KF_PROPORTION_OF_MAX_TO_CAP_TO = 0.80000001f;   // the v55/v51 = 0.8 store

        // ----- joint-break tuning (TestJointForBreaking / UpdateJoint) ------------------------------
        // ⭐⭐⭐ RECOVERED 2026-08-27 (detach wave). kfJointForceMultiplier / kfJointPenetrationMultiplier
        // are NOT rodata constants -- they are runtime-initialised VMX splats, which is why they read
        // as zero in a straight image dump and why five prior sweeps recorded them "not recovered".
        // Each has its own tiny initialiser block that materialises a rodata float, splats it, and
        // stores the splat to the 0x82FBxxxx VMX static the break predicate lvx's:
        //     0x82C5DDA0  lfs f0, flt_8200473C (0.4f) -> vspltw -> stvx 0x82FB96F0   <- FORCE
        //     0x82C5DD78  lfs f0, flt_820945DC (1.5f) -> vspltw -> stvx 0x82FB95D0   <- PENETRATION
        // CALIBRATION CONTROL, same method, on a value this file ALREADY had:
        //     0x82C5DDC8  lfs f0, flt_82004740 (0.30000001) -> stvx 0x82FB9E00 == KF_ROTATION_PROPORTION_GATE.
        // WHICH-IS-WHICH is proven at the two USE sites, not assumed: the force arm materialises
        // 0x82FB96F0 at 0x8260C3D8-E4 (right after the vmsum3fp128 of the assembled joint force at
        // 0x8260C3D4), and the penetration arm materialises 0x82FB95D0 at 0x8260C438-48 (right beside
        // `addi r10, r31, 400` -- the this+0x190 penetration lane).
        // ⛔ [[placeholder-identity-element]] -- WHY THIS MATTERED: the predicate is
        // `magnitude * multiplier > maxStress`, so a placeholder 0 is NOT an inert default; 0 is not
        // the identity of `*`. `x * 0 > maxStress` is false for EVERY finite stress, i.e. the honest
        // zero was a hard kill switch: no joint could break at any energy. The old banner below called
        // that "a documented INERT behaviour-shift" -- it was the single biggest reason no part had
        // ever come off a car on this build.
        // The two multipliers this block used to define as consts now live as the MUTABLE file-scope
        // globals kfJointForceMultiplier (0.40000001f, RECOVERED 0x82FB96F0 @82C5DDA0 <- flt_8200473C)
        // and kfJointPenetrationMultiplier (1.5f, RECOVERED 0x82FB95D0 @82C5DD78 <- flt_820945DC) at
        // the top of this TU: BrnDeformationDebugComponent republishes its sliders into them, and a
        // namespace-scope const would snapshot the value at static-init and leave the sliders dead.
        // Same recovered values, same provenance -- read each time, so the tweakables take effect.
        // ⭐⭐⭐ THE UpdateJoint INTEGRATOR TUNING -- ALL FIVE RECOVERED 2026-09-05 (the recon wave;
        // read through their CRT thunks with tools/re/findinit.py + ppcdis + x360rd, each thunk the
        // same `lfs <rodata> ; stfs ; lvx ; vspltw ; stvx128 <slot>` 4-lane splat shape). They read
        // 0x00000000 straight out of the image BY DEFINITION -- dyn-init VMX splats, not rodata.
        // Every one of them is now CONSUMED by the bodied integrator below.
        const f32 KF_HINGED_PART_GRAVITY          = 9.8100004f;    // RECOVERED 0x82FB9AC0 @82C5DC88 <- flt_8208F83C
        const f32 KF_JOINT_RESTITUTION            = 0.1f;          // RECOVERED 0x82FB95F0 @82C5DCB0 <- flt_82004014
        const f32 KF_JOINT_PENETRATION_RESOLUTION = 1.0f;          // RECOVERED 0x82FB9E30 @82C5DCD8 <- flt_82001C98
        const f32 KF_JOINT_RESOLVE_FALLOFF_SCALE  = 3.0f;          // RECOVERED 0x82FB9D60 @82C5DD00 <- flt_82004270
        const f32 KF_JOINT_RESOLVE_FALLOFF_RADIUS = 1.0f;          // RECOVERED 0x82FB9750 @82C5DD28 <- flt_82001C98
        // The two immediates the same integrator builds in-register rather than loading:
        //   vcfsx(vspltisw 1, 1) == 0.5  -- the anchor-velocity clamp band [-0.5, +0.5]
        //   vcfsx(vspltisw 2, 0) == 2.0  -- the limit-stress scale on |worldPenetration|
        const f32 KF_JOINT_ANCHOR_VELOCITY_CLAMP  = 0.5f;          // vcfsx(vspltisw 1, 1) @0x8260B358
        const f32 KF_JOINT_LIMIT_STRESS_SCALE     = 2.0f;          // vcfsx(vspltisw 2, 0) @0x8260B4F4
        const f32 KF_JOINT_RELAX                  = 0.97500002f;   // recovered (v58[0]) -- flt_82057F5C
        const f32 KF_ROTATION_PROPORTION_GATE     = 0.300000012f;   // unk_82FB9E00 @82C5DDC8 <- flt_82004740

        // The active-joint default-direction "always detaches when bent past -0.9" early gate the
        // TestJointForBreaking asm checks: GetActiveJointSpec()+52 (mfJointDetachThreshold reinterpreted
        // by the asm at +52 in the streamed record) <= -0.89999998 -> skip the break test.
        const f32 KF_JOINT_DETACH_DISABLED_THRESHOLD = -0.89999998f;   // recovered (the -0.9 compare)

        // The active-joint-spec word the asm reaches at +0x14 / +0x20 inside the streamed joint record
        // (the rotation-axis lane source for the joint force vector). Reached through the
        // DeformationJointSpec accessors below; no raw-offset access needed.

        // Broadcast a scalar into all four lanes (the vspltw idiom).
        inline VecFloat Splat(f32 lfValue) { return VecFloat(lfValue); }

        // ------------------------------------------------------------------------------------------
        // The sine/cosine pair UpdateJoint's hinge rotation is built from.
        //
        // The X360 emits this as ~120 straight-line VMX instructions (0x8260B610..0x8260B798) --
        // a 2*pi argument reduction (`vspltw lane3 of unk_82000C60` == 1/(2*pi), `vrfin`, then
        // `x - 2*pi*n` against lane 1 == 6.2831855) followed by two twelve-term Horner
        // polynomials whose coefficient vectors read straight out of .rdata as the odd and even
        // TAYLOR series:
        //     unk_82000BD0 { 1, -1/3!,  1/5!,  -1/7!  }   unk_82000C00 { 1, -1/2!,  1/4!,  -1/6!  }
        //     unk_82000BE0 { 1/9!, -1/11!, 1/13!, -1/15! } unk_82000C10 { 1/8!, -1/10!, 1/12!, -1/14! }
        //     unk_82000BF0 { 1/17!, -1/19!, 1/21!, -1/23! } unk_82000C20 { 1/16!, -1/18!, 1/20!, -1/22! }
        // i.e. sin(x) through x^23 and cos(x) through x^22 -- exact to well under a float ulp for
        // the |x| <= pi the reduction guarantees. That is the compiler's inlined library sin/cos,
        // not authored game code, so per the de-optimisation rule it is reconstructed as the calls
        // the original source wrote. The reduction is kept because it is observable (it is what
        // makes an out-of-range angle wrap rather than diverge), even though the joint rotation is
        // clamped to [-maxAngle, 0] before it ever gets here.
        // ⛔ THE OLD BANNER CALLED THESE "the chebyshev/atan polynomial tables". They are neither
        // Chebyshev nor arctangent; corrected 2026-09-05 on the bytes.
        // ------------------------------------------------------------------------------------------
        inline void JointSinCos(__vector4 vAngle, __vector4& vSinOut, __vector4& vCosOut)
        {
            const __vector4 vTurns = __vrfin(__vmulfp(vAngle, XMVectorReplicate(0.15915493667125702f)));
            const __vector4 x = __vnmsubfp(XMVectorReplicate(6.2831854820251465f), vTurns, vAngle);
            const __vector4 x2 = __vmulfp(x, x);
            const __vector4 x3 = __vmulfp(x2, x);
            const __vector4 x4 = __vmulfp(x2, x2);
            const __vector4 x5 = __vmulfp(x3, x2);
            const __vector4 x6 = __vmulfp(x3, x3);
            const __vector4 x7 = __vmulfp(x4, x3);
            const __vector4 x8 = __vmulfp(x4, x4);
            const __vector4 x9 = __vmulfp(x5, x4);
            const __vector4 x11 = __vmulfp(x6, x5);
            const __vector4 x10 = __vmulfp(x5, x5);
            const __vector4 x13 = __vmulfp(x7, x6);
            const __vector4 x15 = __vmulfp(x8, x7);
            const __vector4 x12 = __vmulfp(x6, x6);
            const __vector4 x19 = __vmulfp(x10, x9);
            const __vector4 x17 = __vmulfp(x9, x8);
            const __vector4 x23 = __vmulfp(x12, x11);
            const __vector4 x21 = __vmulfp(x11, x10);
            const __vector4 x14 = __vmulfp(x7, x7);
            const __vector4 x18 = __vmulfp(x9, x9);
            const __vector4 x20 = __vmulfp(x10, x10);
            const __vector4 x22 = __vmulfp(x11, x11);
            const __vector4 x16 = __vmulfp(x8, x8);

            __vector4 vSin = __vmaddfp(XMVectorReplicate(-0.1666666716337204f), x3, x);
            vSin = __vmaddfp(XMVectorReplicate(0.008333333767950535f), x5, vSin);
            vSin = __vmaddfp(XMVectorReplicate(-0.00019841270113829523f), x7, vSin);
            vSin = __vmaddfp(XMVectorReplicate(2.7557318844628753e-06f), x9, vSin);
            vSin = __vmaddfp(XMVectorReplicate(-2.5052107943679403e-08f), x11, vSin);
            vSin = __vmaddfp(XMVectorReplicate(1.6059044372074283e-10f), x13, vSin);
            vSin = __vmaddfp(XMVectorReplicate(-7.647163609812713e-13f), x15, vSin);
            vSin = __vmaddfp(XMVectorReplicate(2.8114573589663704e-15f), x17, vSin);
            vSin = __vmaddfp(XMVectorReplicate(-8.220635078476521e-18f), x19, vSin);
            vSin = __vmaddfp(XMVectorReplicate(1.9572941524685808e-20f), x21, vSin);
            vSin = __vmaddfp(XMVectorReplicate(-3.868170297964731e-23f), x23, vSin);

            __vector4 vCos = __vmaddfp(XMVectorReplicate(-0.5f), x2, XMVectorReplicate(1.0f));
            vCos = __vmaddfp(XMVectorReplicate(0.0416666679084301f), x4, vCos);
            vCos = __vmaddfp(XMVectorReplicate(-0.0013888889225199819f), x6, vCos);
            vCos = __vmaddfp(XMVectorReplicate(2.4801587642286904e-05f), x8, vCos);
            vCos = __vmaddfp(XMVectorReplicate(-2.755731998149713e-07f), x10, vCos);
            vCos = __vmaddfp(XMVectorReplicate(2.08767581000302e-09f), x12, vCos);
            vCos = __vmaddfp(XMVectorReplicate(-1.147074536050896e-11f), x14, vCos);
            vCos = __vmaddfp(XMVectorReplicate(4.7794772561329454e-14f), x16, vCos);
            vCos = __vmaddfp(XMVectorReplicate(-1.5619206814541513e-16f), x18, vCos);
            vCos = __vmaddfp(XMVectorReplicate(4.110317590937049e-19f), x20, vCos);
            vCos = __vmaddfp(XMVectorReplicate(-8.896790959566848e-22f), x22, vCos);
            vSinOut = vSin;
            vCosOut = vCos;
        }

        // The skin-blend agreement tolerance CalculateSkinnedPoint's opt-vs-unopt self-check uses:
        // `lfs f0, flt_82002138` @0x825E2A48, byte-read from the image == 0x3C23D70A == 0.01f.
        const f32 KF_SKIN_BLEND_TOLERANCE = 0.0099999998f;   // RECOVERED flt_82002138

        // ------------------------------------------------------------------------------------------
        // One skin influence of a bounding-box control point, resolved to its CURRENT-minus-REST
        // offset. The single flat byte index selects a TAG point when it is below the part's tag-point
        // count and a DRIVEN point above it (re-indexed by subtracting that count) -- the branch at
        // 0x825E25D4 / 0x825E278C / 0x825E2874 / 0x825E2958, four identical copies from the loop plus
        // the three unrolled steps.
        //
        // Both point types already carry `current - rest` as GetOffsetFromInitialPosition(), which is
        // exactly the `vsubfp v0, v0, v13` the asm performs after loading the record's own position
        // (+0x00) and its spec's rest position (TagPointSpec +0x20 / IKDrivenPointSpec +0x00).
        // The accessors' own bounds asserts are the console's -- see BrnIKBodyPart.h.
        // ------------------------------------------------------------------------------------------
        inline Vector3 ResolveSkinBoneOffset(const IKBodyPart* lpIKPart, u8 lu8BoneIndex)
        {
            const s32 liIndex        = static_cast<s32>(lu8BoneIndex);
            const s32 liNumTagPoints = lpIKPart->GetNumberOfTagPoints();

            if ( liIndex < liNumTagPoints )
            {
                return lpIKPart->GetTagPoint(liIndex)->GetOffsetFromInitialPosition();
            }
            return lpIKPart->GetDrivenPoint(liIndex - liNumTagPoints)->GetOffsetFromInitialPosition();
        }

        // [DIAG] NOT IN THE X360 BINARY. The same BRN_DEFORM_TRACE latch BrnDeformableObject_Detach.cpp
        // uses, duplicated here (file-local, no ODR surface) so the sim-entry witness is on the SAME
        // switch as the [detach-gate]/[detach-make]/[detach-part] lines it has to be read alongside.
        // DELETE-WHEN the detach question is closed and banked.

        // [DIAG] AddContactSpy's four gate-stage counters. File-local, incremented unconditionally
        // (so the counts are the truth even on a run where the probe is off) and read only under
        // DetachProbeOn(). NOT IN THE X360 BINARY.
        u32 gxSpyCalls = 0, gxSpyGate1 = 0, gxSpyGate2 = 0, gxSpyAppended = 0;

        // [DIAG] NOT IN THE X360 BINARY. TestJointForBreaking's GATE CENSUS. Read-only, file-local,
        // incremented unconditionally so the counts are true even on an unarmed run; printed only
        // under DetachProbeOn().
        //
        // ⭐ WHY A CENSUS AND NOT A MAX. "jointBreaks 0" cannot distinguish six different states:
        // the joint is authored never-to-break (gate 2), the part is the non-breaking type class
        // (gate 3b), the hinge has not rotated far enough (gate 3a), the sensor gate refuses (3c),
        // the force arm's axis gate is idle (4a), or both break arms simply fall short. A single
        // maximum would report the last of those and be read as all six. So: one counter per exit,
        // plus DECADE HISTOGRAMS of how far short each break arm falls (ratio = scaledValue /
        // maxStress; bucket 5 == ratio >= 1, i.e. would have broken).
        // DELETE-WHEN the "no body panel ever leaves the car" question is banked.
        u32 gxJbCalls = 0, gxJbNeverBreak = 0, gxJbRotGate = 0, gxJbType3 = 0, gxJbSensorGate = 0;
        u32 gxJbAxisIdle = 0, gxJbArmA = 0, gxJbBreak = 0;
        u32 gxJbRotHist[7]  = { 0, 0, 0, 0, 0, 0, 0 };   // rotationProportion / 0.3 by decade
        u32 gxJbForceHist[7] = { 0, 0, 0, 0, 0, 0, 0 };  // (|force| * 0.4)   / maxStress by decade
        u32 gxJbPenHist[7]   = { 0, 0, 0, 0, 0, 0, 0 };  // (penetration*1.5) / maxStress by decade

        // ratio -> bucket: 0:NEGATIVE 1:<1e-4 2:<1e-3 3:<1e-2 4:<0.1 5:<1 6:>=1 (would break)
        //
        // ⛔⛔ BUCKET 0 IS SEPARATE FOR A MEASURED REASON. The first version of this folded every
        // ratio <= 0 into the "<1e-4" bucket, so a NEGATIVE rotation proportion and a ZERO one
        // printed the same row -- on precisely the question the census exists to answer.
        // GetJointRotationProportion's denominator is the NEGATED max joint angle: SetJoinedToVehicle
        // @0x825BA4A8 builds a 0x80000000 sign mask (`vspltisw v13,-1 ; vslw v13,v13,v13`
        // @0x825BA548/0x825BA560) and XORs it into the max-angle splat before storing the w lane of
        // mLocalInitialComPositionPlusMaxJointAngle. So the proportion is
        // -rotation/maxAngle and its SIGN is the whole discriminator. [[diagnostics-that-lie]]
        //
        // [DIAG] FX-WITNESS 2026-09-24: JbDecade also RECORDS every ratio it is handed, in call order,
        // into a 4-slot ring. TestJointForBreaking hands it pen/maxStress (after g2), then
        // rotationProportion/0.3 (at g3a), then force/maxStress (only when arm A runs), so the
        // [jb-exit] witness in the forwarder reads the exact ratios the body computed without a new
        // statement inside that body. A store to a file-local diag array; no game code reads it.
        u32 guJbRatioCount = 0;
        f32 gafJbRatios[JointBreakCensusDiag::KU_NUM_RATIO_SLOTS] = { 0.0f, 0.0f, 0.0f, 0.0f };

        inline u32 JbDecade(f32 lfRatio)
        {
            gafJbRatios[guJbRatioCount % JointBreakCensusDiag::KU_NUM_RATIO_SLOTS] = lfRatio;   // [DIAG]
            ++guJbRatioCount;                                                                  // [DIAG]
            if ( lfRatio < 0.0f )    { return 0u; }
            if ( lfRatio >= 1.0f )   { return 6u; }
            if ( lfRatio >= 0.1f )   { return 5u; }
            if ( lfRatio >= 0.01f )  { return 4u; }
            if ( lfRatio >= 0.001f ) { return 3u; }
            if ( lfRatio >= 0.0001f ){ return 2u; }
            return 1u;
        }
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

    // [DIAG] NOT IN THE X360 BINARY (FX-WITNESS, 2026-09-24). The read side of the gate census for
    // the [jb-exit] witness -- see JointBreakCensusDiag in the header. Copies counters; writes nothing.
    void ReadJointBreakCensusDiag(JointBreakCensusDiag& lrOut)
    {
        lrOut.muCalls      = gxJbCalls;
        lrOut.muNeverBreak = gxJbNeverBreak;
        lrOut.muRotGate    = gxJbRotGate;
        lrOut.muType3      = gxJbType3;
        lrOut.muSensorGate = gxJbSensorGate;
        lrOut.muAxisIdle   = gxJbAxisIdle;
        lrOut.muArmA       = gxJbArmA;
        lrOut.muBreak      = gxJbBreak;
        lrOut.muNumRatios  = guJbRatioCount;
        for ( u32 lu = 0u; lu < JointBreakCensusDiag::KU_NUM_RATIO_SLOTS; ++lu )
        {
            lrOut.mafRatios[lu] = gafJbRatios[lu];
        }
    }

    // =========================================================================================
    // Prepare @ 0x82626700
    //
    // Bind the part to its vehicle + IK spec and build the local joint/graphics/COM frames.
    //   this+464 = lPartId (the 8-byte BurnoutBodyPartID); +472 = lGlobalVehicleId;
    //   this+488 = -1 (mi8ActiveJointsTagPointIndex none); +480 = lpDeformableObject;
    //   +476 = lpIKPart; +485 = 0 (mbAddedToScene); +486 = 0 (mbFrozen); +484 = 0 (mbJoinedToVehicle).
    //   (Hex-Rays drops the +486 store; the raw word at 0x82626750 is 0x9BBF01E6 = stb r29,0x1E6(r31).)
    // Construct the embedded body; +487 = 0 (mbNeedsWritingIntoRenderware).
    //
    // ⭐⭐⭐ 2026-09-05 (hinge-geometry wave): THE SECOND MATRIX PARAMETER IS THE VEHICLE'S WORLD
    // TRANSFORM, NOT A BBOX ORIENTATION, AND THAT MISREADING IS WHY A SHED OR HINGED PANEL WAS
    // POSED AT THE WORLD ORIGIN. The body below used to spell `mBBoxOrientation = lBBoxOrientation`
    // and `mRwBody.SetTransform(lBBoxOrientation)`, which forced the ONE call site
    // (DeformableObject::DetachPart) to hand it IDENTITY -- because handing it the real vehicle
    // world transform then injected the car's world position into mBBoxOrientation, which
    // CalcBoundingBox uses as a LOCAL frame. Both halves are decoded now:
    //
    //   (a) mBBoxOrientation is built ENTIRELY from the IK spec, from no argument at all --
    //       0x8262675C..0x826267DC:
    //         lwz r11,0x1DC(this) ; lwz r11,8(r11) ; addi r11,r11,0x40   ; &spec->mBBoxSkinData
    //         lvx128 v12/v11/v13 <- rows +0x00/+0x10/+0x20 ; lvx128 v0 <- +0x30
    //         vsubfp128 v0, 0, v0                                        ; v0 = -translation
    //         six vmrgh/vmrglw            -> the 3x3 TRANSPOSE (columns become rows)
    //         three splats of -t + two vmaddfp -> wAxis = -t.x*X -t.y*Y -t.z*Z
    //       i.e. the AFFINE INVERSE of BodyPartBBoxSpec::mOrientation. The spec type only became
    //       reachable by name on 2026-09-05 (BrnBodyPartBBoxSpec.h -- row 3 used to be called
    //       "SIMD alignment padding"), which is exactly why this was modelled by an argument.
    //
    //   (b) the body pose (this+0x00..0x30 == mRwBody.mTransform) is
    //       lGraphicsTransform composed with lVehicleTransform -- 0x82626894..0x82626938, three
    //       rows of `splat(gfxRow.x)*veh0 + splat(gfxRow.y)*veh1 + splat(gfxRow.z)*veh2` and a
    //       translation of `splat(gfxPos.x)*veh0 + splat(gfxPos.y)*veh1 + splat(gfxPos.z)*veh2
    //       + veh3` -- and is then RE-WRITTEN after CalcBoundingBox (0x82626940..0x82626978) with
    //       the SAME three rotation rows but a translation of vehicleTransform applied to
    //       mLocalInitialComPositionPlusMaxJointAngle.xyz, the local COM CalcBoundingBox has just
    //       computed. That second store is the whole point of the call order: the physics body
    //       sits at the panel's CENTRE OF MASS, and GetEventRenderTransform adds
    //       (localGraphicsPos - localCom) back to draw the panel where the artist put it.
    // ⇒ PhysicalBodyPart::AddToSim's compensating `mRwBody.SetTransform(lVehicleTransform)` (which
    //   the previous wave added precisely because this compose was missing) is DELETED with this;
    //   the console's AddToSim only READS this pose. The two banners were one story, as flagged.
    //
    // The local graphics row (+368) is seeded from the passed graphics transform's translation
    // (w lane zeroed), the +352/+384/+400/+432/+448 zero stores clear the packed joint rows, and
    // CalcBoundingBox(lVehicleTransform) builds the oriented box.
    // =========================================================================================
    void PhysicalBodyPart::Prepare(BurnoutBodyPartID lPartId, CgsSceneManager::EntityId lGlobalVehicleId,
                                   const DeformableObject* lpDeformableObject, const IKBodyPart* lpIKPart,
                                   Matrix44Affine lGraphicsTransform, Matrix44Affine lVehicleTransform)
    {
        mRigidBodyId                 = lPartId;            // +464
        mGlobalVehicleId             = lGlobalVehicleId;   // +472
        mi8ActiveJointsTagPointIndex = -1;                // +488
        mpDeformableObject           = lpDeformableObject; // +480
        mpIKPart                     = lpIKPart;           // +476
        mbAddedToScene               = false;             // +485  stb r29,0x1E5 @0x8262674C
        // +486 stb r29,0x1E6 @0x82626750 -- the reuse reset of the frozen flag. PhysicalBodyPartPool::
        // RemovePart never clears it, so without this a slot freed while its part lay frozen on the
        // road re-Prepares FROZEN: AddPartsToScene skips it and contact generation ignores it, and a
        // HINGED part (never Update()d) stays out of the scene for its whole hinged life -- no
        // contacts, no joint stress, no breaking (crash parity G29-D1, 2026-09-23).
        mbFrozen                     = false;             // +486
        mbJoinedToVehicle            = false;             // +484  stb r29,0x1E4 @0x82626754

        // BrnPhysics::ExternalPhysicsBody::Construct() ; *(this+487) = 0.
        mRwBody.Construct();
        mbNeedsWritingIntoRenderware = false;             // +487

        // ARTIST 82626780..7DC transposes the three rows with word merges,
        // then transforms the negated translation with native fused operations.
        {
            const Matrix44Affine& lSpec = mpIKPart->GetSpec()->GetBBoxSpec().mOrientation;
            const __vector4 zero = __vspltisw(0);
            const __vector4 lo02 = __vmrglw(lSpec.xAxis.mV, lSpec.zAxis.mV);
            const __vector4 lo10 = __vmrglw(lSpec.yAxis.mV, zero);
            const __vector4 hi02 = __vmrghw(lSpec.xAxis.mV, lSpec.zAxis.mV);
            const __vector4 hi10 = __vmrghw(lSpec.yAxis.mV, zero);
            mBBoxOrientation.zAxis.mV = __vmrghw(lo02, lo10);
            mBBoxOrientation.yAxis.mV = __vmrglw(hi02, hi10);
            mBBoxOrientation.xAxis.mV = __vmrghw(hi02, hi10);
            const __vector4 t = __vsubfp(zero, lSpec.wAxis.mV);
            __vector4 r = __vmulfp(mBBoxOrientation.zAxis.mV, __vspltw(t, 2));
            r = __vmaddfp(mBBoxOrientation.yAxis.mV, __vspltw(t, 1), r);
            mBBoxOrientation.wAxis.mV = __vmaddfp(mBBoxOrientation.xAxis.mV, __vspltw(t, 0), r);

            const VecFloat handed = rw::math::vpu::Dot(
                rw::math::vpu::Cross(mBBoxOrientation.xAxis, mBBoxOrientation.yAxis),
                mBBoxOrientation.zAxis);
            const rw::math::vpu::MaskScalar valid(__vcmpgefp(handed.mV, zero));
            CGS_ASSERT_AT(valid.GetBool(), "CgsNumeric::IsRightHanded( mBBoxOrientation ).GetBool()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 83);
        }

        // Seed the local graphics row (+368) from the graphics transform's position relative to the
        // bbox orientation (the +368 store of v0 = compose(graphics, bboxOrient)), then clear the
        // packed joint/COM/initial-joint/collision rows (the +352/+400/+384/+432/+448 zero stores).
        mLocalGraphicsPositionPlusJointVelocity.SetVector3(lGraphicsTransform.Pos());
        mLocalGraphicsPositionPlusJointVelocity.SetPlus(0.0f);

        mLocalJointPositionPlusRotation.SetZero();             // +352
        mLocalInitialJointPositionPlusLimitStress.SetZero();   // +400
        mLocalInitialComPositionPlusMaxJointAngle.SetZero();   // +384
        mWorldPenetrationPlusCollisionMagnitude.SetZero();     // +432
        mAverageCollisionPointPlusNumCollisions.SetZero();     // +448

        // ---- the part's WORLD pose: lGraphicsTransform composed with lVehicleTransform ---------
        // 0x82626894..0x82626938. Row-vector convention throughout this codebase, so each output
        // row is `gfxRow.x*veh.xAxis + gfxRow.y*veh.yAxis + gfxRow.z*veh.zAxis` and the translation
        // additionally picks up veh.wAxis.
        Matrix44Affine lWorldTransform;
        const __vector4 vx = lVehicleTransform.xAxis.mV;
        const __vector4 vy = lVehicleTransform.yAxis.mV;
        const __vector4 vz = lVehicleTransform.zAxis.mV;
        __vector4 v = lGraphicsTransform.xAxis.mV;
        __vector4 r = __vmulfp(vx, __vspltw(v, 0));
        r = __vmaddfp(vy, __vspltw(v, 1), r);
        lWorldTransform.xAxis.mV = __vmaddfp(vz, __vspltw(v, 2), r);
        v = lGraphicsTransform.yAxis.mV;
        r = __vmulfp(vx, __vspltw(v, 0));
        r = __vmaddfp(vy, __vspltw(v, 1), r);
        lWorldTransform.yAxis.mV = __vmaddfp(vz, __vspltw(v, 2), r);
        v = lGraphicsTransform.zAxis.mV;
        r = __vmulfp(vx, __vspltw(v, 0));
        r = __vmaddfp(vy, __vspltw(v, 1), r);
        lWorldTransform.zAxis.mV = __vmaddfp(vz, __vspltw(v, 2), r);
        v = lGraphicsTransform.wAxis.mV;
        r = __vmaddfp(vx, __vspltw(v, 0), lVehicleTransform.wAxis.mV);
        r = __vmaddfp(vy, __vspltw(v, 1), r);
        lWorldTransform.wAxis.mV = __vmaddfp(vz, __vspltw(v, 2), r);
        mRwBody.SetTransform(lWorldTransform);

        // result = CalcBoundingBox(lVehicleTransform) -- the box is built in the vehicle's frame
        // because the part is still exactly where it was drawn on the car. This is also what
        // writes mLocalInitialComPositionPlusMaxJointAngle's xyz (the part's local COM).
        CalcBoundingBox(lVehicleTransform);

        // ---- re-pose the body ON its centre of mass (0x82626940..0x82626978) -------------------
        // Same three rotation rows (the asm re-stores v127/v126/v125 unchanged); the translation is
        // replaced by vehicleTransform applied to the local COM CalcBoundingBox just produced.
        v = mLocalInitialComPositionPlusMaxJointAngle.mV;
        r = __vmaddfp(vx, __vspltw(v, 0), lVehicleTransform.wAxis.mV);
        r = __vmaddfp(vy, __vspltw(v, 1), r);
        lWorldTransform.wAxis.mV = __vmaddfp(vz, __vspltw(v, 2), r);
        mRwBody.SetTransform(lWorldTransform);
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

    // =========================================================================================
    // SetRigidBodyTransform @ 0x825E7778
    //
    // Force the embedded body's transform from the passed matrix (the four lvx128/stvx128 row copies
    // into mRwBody.mTransform @ +0/+16/+32/+48) and, if the part is in the scene (+485), republish the
    // transform to the scene via SetVolumeInstanceTransform keyed on mRigidBodyId.
    // =========================================================================================
    void PhysicalBodyPart::SetRigidBodyTransform(Matrix44Affine lTransform,
                                                 CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        // Copy the four rows into the embedded body's transform (this+0/+16/+32/+48).
        mRwBody.SetTransform(lTransform);

        // if ( mbAddedToScene ) republish; the asm reloads the just-stored rows and feeds them as the
        // new volume-instance transform.
        if ( mbAddedToScene )   // *(this+485)
        {
            // ⭐ walls leg 4: the real bodied SetVolumeInstanceTransform keys on the packed
            // VolumeInstanceId (the part handle IS the volume-instance id -- see the
            // GetContactVolumeInstanceId banner); the old EntityId spelling never compiled.
            lpSceneInterface->SetVolumeInstanceTransform(GetContactVolumeInstanceId(),
                                                         mRwBody.GetTransform());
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
    void PhysicalBodyPart::SetJoinedToVehicle(Vector3 lLocalJointPosition, Vector3 lLocalComPosition,
                                              VecFloat lvfMaxJointAngle, s32 liActiveJointsTagPointIndex)
    {
        // v2 is an ABI argument the console's body never reads (see the banner). Named, not dropped.
        (void)lLocalComPosition;

        // mpIKPart->GetActiveJointIndex() != KU8_NO_ACTIVE_JOINT (the *(v7+14)==255 test).
        CGS_ASSERT_AT(mpIKPart->GetActiveJointIndex() != IKBodyPart::KU8_NO_ACTIVE_JOINT,
                   "mu8ActiveJointIndex != KU8_NO_ACTIVE_JOINT", CGS_ARTIST_BRNIKBODYPART_H_FILE, 566);
        // mpIKPart->GetActiveJointSpec() != NULL (asserted; the spec is NOT otherwise dereferenced here).
        CGS_ASSERT_AT(mpIKPart->GetActiveJointSpec() != 0, "mpIKPart->GetActiveJointSpec() != NULL", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 119);

        // +400 mLocalInitialJointPositionPlusLimitStress: xyz = localJointPos; w (limit stress) is the
        // OLD lane PRESERVED -- the asm never writes it (no limit-stress arg exists).
        mLocalInitialJointPositionPlusLimitStress.SetVector3(lLocalJointPosition);

        // +384 mLocalInitialComPositionPlusMaxJointAngle: xyz is the OLD lane PRESERVED (the local COM
        // CalcBoundingBox wrote); w (max joint angle) = -(v3.w), i.e. the max-angle splat negated
        // (the vxor sign mask).
        const __vector4 lSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        const __vector4 lNegativeAngle = __vxor(lvfMaxJointAngle.mV, lSign);
        mLocalInitialComPositionPlusMaxJointAngle.mV =
            __vrlimi(mLocalInitialComPositionPlusMaxJointAngle.mV, lNegativeAngle, 1, 0);

        // +368 mLocalGraphicsPositionPlusJointVelocity: xyz OLD preserved; w (joint velocity) = 0.
        mLocalGraphicsPositionPlusJointVelocity.SetPlus(0.0f);

        // +352 mLocalJointPositionPlusRotation: the double-store nets {v1.xyz, 0} -- xyz = localJointPos,
        // w (rotation) = 0.
        mLocalJointPositionPlusRotation.SetVector3(lLocalJointPosition);
        mLocalJointPositionPlusRotation.SetPlus(0.0f);

        // *(this+488) = arg ; *(this+484) = 1.
        mi8ActiveJointsTagPointIndex = static_cast<s8>(liActiveJointsTagPointIndex);
        mbJoinedToVehicle            = true;
    }

    // =========================================================================================
    // LimitVelocities @ 0x825BA5C0
    //
    // Clamp the part's linear + angular velocities to time-scaled caps. Early-out (return false) when
    // mbJoinedToVehicle (+484) is set (joined parts are joint-driven, not free). Otherwise build the
    // per-step max linear/angular velocities from a flag-guarded one-shot static init (the
    // flt_82FB9FB8/.B4 lazy seeds), assert them in range, and -- per axis -- if |velocity|^2 exceeds
    // the squared cap, renormalise the velocity to KF_PROPORTION_OF_MAX_TO_CAP_TO * cap and mark the
    // part dirty (return true).
    //
    // Returns true iff a clamp was applied (the v19 result).
    // =========================================================================================
    bool PhysicalBodyPart::LimitVelocities(VecFloat lvfTimeStep)
    {
        bool lbRequiresUpdate = false;   // v19 = 0

        if ( mbJoinedToVehicle )   // if ( *(this+484) ) result = 0
        {
            return false;
        }

        // ARTIST 0x825BA684..0x825BA6C8: fused slopes start at the zero-step
        // ceilings (120 / 100), then fsel clamps them to [60,120] / [5,100].
        // Keep the two selects explicit: an unordered test takes the third operand.
        const f32 lfTimeStep = lvfTimeStep.mV.x;

        if (!(sVelocitySlopeFlags & 1))
        {
            sLinearVelocitySlope = -3599.9998f;
            sVelocitySlopeFlags |= 1;
        }
        if (!(sVelocitySlopeFlags & 2))
        {
            sVelocitySlopeFlags |= 2;
            sAngularVelocitySlope = -5699.9995f;
        }
        const f32 lfLinSlope = lfTimeStep * sLinearVelocitySlope + KF_MAX_LIN_VEL_AT_INF;
        const f32 lfAngSlope = lfTimeStep * sAngularVelocitySlope + KF_MAX_ANG_VEL_AT_INF;

        const f32 lfLinTest  = KF_MAX_LIN_VEL_AT_60 - lfLinSlope;
        const f32 lfAngTest  = KF_MAX_ANG_VEL_AT_60 - lfAngSlope;

        const f32 lfLinSel   = __fsel(lfLinTest, KF_MAX_LIN_VEL_AT_60, lfLinSlope);   // _FP12
        const f32 lfAngSel   = __fsel(lfAngTest, KF_MAX_ANG_VEL_AT_60, lfAngSlope);   // _FP11

        const f32 lfMaxLinVel = __fsel(KF_MAX_LIN_VEL_AT_INF - lfLinSel, lfLinSel, KF_MAX_LIN_VEL_AT_INF);
        const f32 lfMaxAngVel = __fsel(KF_MAX_ANG_VEL_AT_INF - lfAngSel, lfAngSel, KF_MAX_ANG_VEL_AT_INF);

        // Range tripwires (non-gating).
        CGS_ASSERT_AT(lfMaxLinVel >= 0.0f && lfMaxLinVel <= KF_MAX_LIN_VEL_AT_INF,
                   "lfMaxLinVel >= 0.0f && lfMaxLinVel <= kfMAX_LIN_VEL_AT_INF", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 613);
        CGS_ASSERT_AT(lfMaxAngVel >= 0.0f && lfMaxAngVel <= KF_MAX_ANG_VEL_AT_INF,
                   "lfMaxAngVel >= 0.0f && lfMaxAngVel <= kfMAX_ANG_VEL_AT_INF", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 614);

        const f32 lfMaxLinVelSquared = lfMaxLinVel * lfMaxLinVel;   // v51 = _FP31 * _FP31
        const f32 lfMaxAngVelSquared = lfMaxAngVel * lfMaxAngVel;   // v55 = _FP29 * _FP29

        // ARTIST 825BA740..8D4 uses vmsum3fp, two reciprocal-root
        // refinements and three ordered vmulfp operations for each velocity.
        {
            Vector3 lVelocity = mRwBody.GetLinearVelocity();
            const VecFloat lSquared = rw::math::vpu::MagnitudeSquared(lVelocity);
            const rw::math::vpu::MaskScalar lExceeds(
                __vcmpgtfp(lSquared.mV, XMVectorReplicate(lfMaxLinVelSquared)));
            if (lExceeds.GetBool())
            {
                const Vector3 lNormal = rw::math::vpu::Normalize(lVelocity);
                __vector4 v = __vmulfp(lNormal.mV, XMVectorReplicate(lfMaxLinVel));
                v = __vmulfp(v, XMVectorReplicate(KF_PROPORTION_OF_MAX_TO_CAP_TO));
                mRwBody.SetLinearVelocity(Vector3(v));
                lbRequiresUpdate = true;
            }
        }
        {
            Vector3 lVelocity = mRwBody.GetAngularVelocity();
            const VecFloat lSquared = rw::math::vpu::MagnitudeSquared(lVelocity);
            const rw::math::vpu::MaskScalar lExceeds(
                __vcmpgtfp(lSquared.mV, XMVectorReplicate(lfMaxAngVelSquared)));
            if (lExceeds.GetBool())
            {
                const Vector3 lNormal = rw::math::vpu::Normalize(lVelocity);
                __vector4 v = __vmulfp(lNormal.mV, XMVectorReplicate(lfMaxAngVel));
                v = __vmulfp(v, XMVectorReplicate(KF_PROPORTION_OF_MAX_TO_CAP_TO));
                mRwBody.SetAngularVelocity(Vector3(v));
                lbRequiresUpdate = true;
            }
        }

        return lbRequiresUpdate;   // result = v19
    }

    // =========================================================================================
    // AddContact @ 0x825E2FC8 (96 instructions)
    //
    // ⭐⭐⭐ RE-DECODED 2026-09-05 (hinge-geometry wave), INSTRUCTION BY INSTRUCTION, because
    // waking the hinge path made this the first function a hinged panel's contact ever reaches --
    // and what stood here read a DIFFERENT STRUCT through raw byte offsets. See the retired-fork
    // banner in BrnPhysicalBodyPartPool.h. Four separate faults, all invisible while the queues
    // were empty:
    //   (1) the owner tripwire read `*(u32*)(contact+48) >> 24`. The console reads `ld 0x30(r30)`
    //       then `srdi 32 ; srwi 24` -- the TOP byte of an EIGHT-byte field. On big-endian those
    //       coincide; on x64 a 4-byte load at +48 is the field's LOW half, so the byte tested was
    //       never the owner. (The classic width/endianness trap, and the reason 3 owner asserts
    //       fired in run jgeo_A1.)
    //   (2) the point was transformed by the PART'S OWN transform. The console transforms it by
    //       the VEHICLE'S PER-FRAME TRANSFORM DELTA: `lwz r10, 0x1E0(this)` (mpDeformableObject),
    //       `lwz r4, 0x194C(r10)` (its VehiclePhysics), `bl VehiclePhysics::GetTransformDelta`
    //       into the sret buffer var_70..var_40, whose four rows are then the vmaddfp cascade's
    //       basis. "How far the car moved this frame" is the whole point of the resolve.
    //   (3) the CONTACT NORMAL (record +0x20) was not read at all. The console projects the
    //       resolve onto it and CLAMPS THE PROJECTION AT ZERO:
    //           v13 = dot3(resolve, normal) ; vminfp v13, v13, 0 ; v13 = normal * v13
    //       so only a SEPARATING-into-penetrating component survives, and the stored vector is
    //       along the contact normal. Storing the raw resolve, as this body did, both changes the
    //       direction and drops the clamp -- and this member is arm (4a)'s gate input in
    //       TestJointForBreaking, i.e. it is directly part of the joint-break ladder.
    //   (4) the collision counter was `count + 1`. The asm's `vsel v0, v7, v8, v0` selects
    //       between splat(oldCount) and the 1.0f built by `vspltisw v8,1 ; vcfsx v8,v8,0` --
    //       it LATCHES 1, it does not accumulate. The lane is a has-any-contact flag.
    //
    // The two accumulator writes, exactly as the asm spells them (v127 == this+0x30, the part's
    // world position row; both stores go to their own member, w-lane preserved by vrlimi mask 1):
    //   +432 mWorldPenetrationPlusCollisionMagnitude.xyz
    //          = (|projected|^2 >= |old|^2) ? projected : old
    //   +448 mAverageCollisionPointPlusNumCollisions
    //          take = (|partPos - newPointOnA|^2 >= |partPos - storedPoint|^2) || count == 0
    //          .xyz = take ? newPointOnA : stored ;  .w = take ? 1.0f : count
    // Tripwire: the contact's volume-instance-A owner is a deformable part (6 or 7).
    // =========================================================================================
    void PhysicalBodyPart::AddContact(const PotentialContact& lContact)
    {
        // `ld r11, 0x30(contact) ; srdi 32 ; srwi 24` -- the id's top byte.
        const u32 luOwnerA = static_cast<u32>(lContact.muVolumeInstanceIdA.muId >> 56) & 0xFFu;
        CGS_ASSERT_AT(luOwnerA == 6 || luOwnerA == 7,
                   "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || "
                   "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 678);

        // The owning vehicle's per-frame transform delta (`*(*(this+0x1E0)+0x194C)`).
        const Matrix44Affine lVehicleDeltaTransform =
            mpDeformableObject->GetVehiclePhysics()->GetTransformDelta();

        // v127 = *(this + 0x30) -- the part body's own world position row.
        const Vector3 lPartWorldPosition = mRwBody.GetTransform().wAxis;

        // ARTIST 825E3040..3124: all four lanes move through the original
        // fused transform, vector comparisons and lane-preserving selects.
        const __vector4 pointA = lContact.mPointOnA.mV;
        const __vector4 pointB = lContact.mPointOnB.mV;
        const __vector4 normal = lContact.mNormal.mV;
        const __vector4 zero = __vspltisw(0);
        __vector4 point = __vmaddfp(lVehicleDeltaTransform.xAxis.mV, __vspltw(pointA, 0),
                                    lVehicleDeltaTransform.wAxis.mV);
        point = __vmaddfp(lVehicleDeltaTransform.yAxis.mV, __vspltw(pointA, 1), point);
        point = __vmaddfp(lVehicleDeltaTransform.zAxis.mV, __vspltw(pointA, 2), point);
        const __vector4 resolve = __vsubfp(point, pointB);
        const __vector4 along = __vminfp(__vmsum3fp(resolve, normal), zero);
        const __vector4 projected = __vmulfp(normal, along);
        const __vector4 oldPenetration = mWorldPenetrationPlusCollisionMagnitude.mV;
        const __vector4 deeper = __vcmpgefp(__vmsum3fp(projected, projected),
                                           __vmsum3fp(oldPenetration, oldPenetration));
        __vector4 nextPenetration = __vsel(oldPenetration, projected, deeper);
        mWorldPenetrationPlusCollisionMagnitude.mV = __vrlimi(nextPenetration, oldPenetration, 1, 0);

        const __vector4 oldPoint = mAverageCollisionPointPlusNumCollisions.mV;
        const __vector4 newDelta = __vsubfp(lPartWorldPosition.mV, point);
        const __vector4 oldDelta = __vsubfp(lPartWorldPosition.mV, oldPoint);
        const __vector4 farther = __vcmpgefp(__vmsum3fp(newDelta, newDelta),
                                            __vmsum3fp(oldDelta, oldDelta));
        const __vector4 oldCount = __vspltw(oldPoint, 3);
        const __vector4 take = __vor(farther, __vcmpeqfp(oldCount, zero));
        __vector4 nextPoint = __vsel(oldPoint, point, take);
        const __vector4 count = __vsel(oldCount, XMVectorReplicate(1.0f), take);
        mAverageCollisionPointPlusNumCollisions.mV = __vrlimi(nextPoint, count, 1, 0);
    }

    // =========================================================================================
    // CalculateSkinnedPoint @ 0x825E2560  (392 instructions) -- LANDED 2026-09-05, crash wave 2.
    //
    // Resolve ONE bounding-box control point into the panel's CURRENT deformed pose. The point is
    // skinned to THREE "bones" -- each bone being either a TagPoint or an IKDrivenPoint of the
    // owning IKBodyPart -- and the blend is a pure DELTA skin:
    //
    //     skinned = lrPoint.mVertex + SUM(i=0..2)  weight[i] * (bone[i].current - bone[i].rest)
    //
    // ⛔ THE PREVIOUS BANNER SAID "DELIBERATELY NOT ATTEMPTED ... a realism refinement, not a
    // behaviour", and that judgement was wrong for a reason it could not see from here: with this
    // function absent, every one of the ten control points was the ORIGIN, so the box built below
    // was DEGENERATE, floored at the 0.05 half-extent, and DoBodyPartWorldContactGeneration then
    // padded that "thin" box by the console's full 0.5 m anti-tunnelling ceiling (the inverse gate
    // at 0x8260962C). A flat door was collided as a ~0.55 m near-cube -- which is exactly why
    // detached panels came to rest STANDING ON EDGE in the owner's screenshot. A cube can balance
    // on a corner; a door cannot. The padding constants are the console's own and are untouched.
    //
    // ---- how the three bone indices are resolved (the branch at 0x825E25D4, four times over) ----
    // One BYTE index selects into a single flat numbering: [0 .. numTagPoints) are TAG points and
    // everything above is a DRIVEN point re-indexed by subtracting numTagPoints. The asm reads the
    // count once per path as `*(*(mpIKPart+8) + 0x1D8)` == mpSpec->GetNumberOfTagPoints(), and the
    // driven bound as `+0x1D0` == GetNumberOfDrivenPoints(). Both arrays are reached through the
    // IKBodyPart's own two window pointers (`lwz r10, 4(r30)` == maTagPoints, stride 32;
    // `lwz r10, 0(r30)` == maDrivenPoints, stride 48) -- i.e. the ordinary accessors, whose bounds
    // asserts this function bakes four times each (BrnIKBodyPart.h:243/244 and :264/265).
    //
    // ---- and what is actually differenced (the vsubfp at 0x825E26B0 and its three twins) ----
    //     TAG:     v0 = *(record + 0x00)        == TagPoint::mPos
    //              v13 = *( *(record + 0x10) + 0x20 )
    //                  == mpSpec->mInitialPositionAndDetachThreshold  (TagPointSpec + 0x20)
    //     DRIVEN:  v0 = *(record + 0x00)        == IKDrivenPoint::mPositionPlusDistanceToA
    //              v13 = *( *(record + 0x20) + 0x00 )
    //                  == mpSpec->mInitialPos                         (IKDrivenPointSpec + 0x00)
    // In both cases `current - rest` is exactly the accessor both types already carry,
    // GetOffsetFromInitialPosition() -- so the delta is spelled through it rather than by walking
    // the spec pointer by hand.
    //
    // ---- the two paths and the assert between them are the ORIGINAL SOURCE'S, not an artefact ----
    // The console computes the blend TWICE: once as a 3-iteration loop (the reference), once
    // unrolled with the weight vector loaded whole and lanes 0/1/2 splatted, and then asserts the
    // two agree to 0.01 -- the "Mismatch Opt: (%f, %f, %f), Unopt: (%f, %f, %f)" string pair at
    // BrnPhysicalBodyPart.cpp:257. That is a hand-vectorisation self-check the author wrote, so it
    // is transcribed rather than folded away. ⚠️ STATED PLAINLY: on the host both spellings lower
    // to the same scalar arithmetic, so this assert is FAITHFUL BUT NOT INDEPENDENTLY
    // DISCRIMINATING here -- it cannot fail on a PC build the way it could on VMX. It is kept
    // because deleting it would drop, without saying so, a side effect the binary has.
    //
    // The 16-byte alignment assert is real on the host and does discriminate: BBoxPointSkinData is
    // alignas(16) precisely because mafWeights sits at +0x10 and the console loads it with a single
    // vector load (`lvlx v0, r0, r21` @0x825E2780).
    //
    // Registers: r3 is the hidden sret buffer for the returned Vector3, r4 is `this`, r5 is the
    // point -- read from the prologue (`mr r23, r4` / `mr r20, r5` / `stw r3, arg_14`), not from
    // the pseudocode, which renders the whole function as a nullary `int`.
    // =========================================================================================
    Vector3 PhysicalBodyPart::CalculateSkinnedPoint(const BBoxPointSkinData& lrPoint)
    {
        // ---- the reference blend: the do/while(v11) over three influences ---------------------
        // Seeded from the point's own rest vertex (`lvx128 v123, r0, r20` -- record +0x00), then
        // one fused multiply-add per influence (`vmaddfp128 v123, v0, v13, v123`, classic raw
        // field order D,A,B,C == D = A*C + B, with v13 the splatted scalar weight).
        Vector3 lvUnoptimised = lrPoint.GetVertex();
        for ( s32 liInfluence = 0; liInfluence < BBoxPointSkinData::KI_NUM_SKIN_INFLUENCES; ++liInfluence )
        {
            const Vector3 lvBoneOffset = ResolveSkinBoneOffset(mpIKPart, lrPoint.GetBoneIndex(liInfluence));
            const f32     lfWeight     = lrPoint.GetWeight(liInfluence);

            lvUnoptimised.mV = __vmaddfp(lvBoneOffset.mV, XMVectorReplicate(lfWeight),
                                           lvUnoptimised.mV);
        }

        // ---- the hand-vectorised blend: weights fetched ONCE, the three lanes splatted ---------
        // `clrlwi r10, r20, 28` / `cmplwi r10, 0` @0x825E26EC-0x825E2720 -- the record base, hence
        // mafWeights at +0x10, must be 16-byte aligned for the single unaligned-vector weight load.
        CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(&lrPoint) & 0xFu) == 0u,
            "Expected lPoint.mafWeights to be 16 byte aligned\n", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 218);

        const __vector4 lWeights = __lvlx(lrPoint.mafWeights, 0);
        const Vector3 lvBoneOffset0 = ResolveSkinBoneOffset(mpIKPart, lrPoint.GetBoneIndex(0));
        const Vector3 lvBoneOffset1 = ResolveSkinBoneOffset(mpIKPart, lrPoint.GetBoneIndex(1));
        const Vector3 lvBoneOffset2 = ResolveSkinBoneOffset(mpIKPart, lrPoint.GetBoneIndex(2));

        Vector3 lvOptimised = lrPoint.GetVertex();
        lvOptimised.mV = __vmaddfp(lvBoneOffset0.mV, __vspltw(lWeights, 0), lvOptimised.mV);
        lvOptimised.mV = __vmaddfp(lvBoneOffset1.mV, __vspltw(lWeights, 1), lvOptimised.mV);
        lvOptimised.mV = __vmaddfp(lvBoneOffset2.mV, __vspltw(lWeights, 2), lvOptimised.mV);

        const __vector4 lSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        const __vector4 lDifference = __vandc(__vsubfp(lvUnoptimised.mV, lvOptimised.mV), lSign);
        const __vector4 lCompared = __vrlimi(lDifference, lDifference, 1, 1);
        const rw::math::vpu::MaskScalar lMismatch(
            __vcmpgtfp(lCompared, XMVectorReplicate(KF_SKIN_BLEND_TOLERANCE)));
        CGS_ASSERT_AT(!lMismatch.GetBool(), "Mismatch Opt/Unopt skinned point", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 257);

        // `stvx128 v127, r0, r3` -- the OPTIMISED vector is the one returned.
        return lvOptimised;
    }

    // =========================================================================================
    // CalculateBoundingBoxExtents @ 0x825E2B80
    //
    // Compute the part's local-space bbox min/max by resolving each of the 10 skinned bbox control
    // points (CalculateSkinnedPoint over the IK spec's embedded BodyPartBBoxSpec) and transforming
    // each through that spec's own ORIENTATION matrix, min/max-reducing into lvBoundingBoxMin /
    // lvBoundingBoxMax. The first 8 corners run in a do/while(r27); the centre (+0x140) and joint
    // (+0x160) control points close it out. Two non-gating asserts bound the box magnitude:
    //   Magnitude(max-min) > 0.00001f ; Magnitude(max-min) < KV_BIG_VECTOR.GetX().
    //
    // ⭐⭐ 2026-09-05: THE PER-POINT TRANSFORM WAS MISSING ENTIRELY, and it was invisible because
    // the points were all the origin (0 transformed by anything but a translation is still 0, and
    // the translation row had been modelled as PADDING -- see BrnBodyPartBBoxSpec.h). The asm
    // cascade at 0x825E2C28..0x825E2C3C is an ordinary affine point transform:
    //     out = orientation.xAxis * p.x + orientation.yAxis * p.y + orientation.zAxis * p.z
    //           + orientation.wAxis
    // taken in raw field order (`vmaddfp vD,vA,vB,vC` == vA*vC + vB), with the three lanes of the
    // skinned point splatted into vC by the three vspltw at 0x825E2C08/0C14/0C1C.
    // =========================================================================================
    void PhysicalBodyPart::CalculateBoundingBoxExtents(Vector3& lvBoundingBoxMin, Vector3& lvBoundingBoxMax)
    {
        // 82C5DC18 initializes xyz to 100000 and W to zero; 825E2BC8
        // stores it to min and XORs its sign bits into max.
        const __vector4 lSeed = XMVectorSet(KF_BIG_VECTOR_X, KF_BIG_VECTOR_X, KF_BIG_VECTOR_X, 0.0f);
        const __vector4 lSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        lvBoundingBoxMin.mV = lSeed;
        lvBoundingBoxMax.mV = __vxor(lSeed, lSign);

        const BodyPartBBoxSpec& lrBBoxSpec = mpIKPart->GetSpec()->GetBBoxSpec();
        const Matrix44Affine& lrOrientation = lrBBoxSpec.mOrientation;
        for (s32 i = 0; i < BodyPartBBoxSpec::KI_NUM_BBOX_POINTS; ++i)
        {
            const Vector3 lPoint = CalculateSkinnedPoint(lrBBoxSpec.GetSkinPoint(i));
            __vector4 v = __vmaddfp(lrOrientation.xAxis.mV, __vspltw(lPoint.mV, 0),
                                    lrOrientation.wAxis.mV);
            v = __vmaddfp(lrOrientation.yAxis.mV, __vspltw(lPoint.mV, 1), v);
            v = __vmaddfp(lrOrientation.zAxis.mV, __vspltw(lPoint.mV, 2), v);
            lvBoundingBoxMin.mV = __vminfp(lvBoundingBoxMin.mV, v);
            lvBoundingBoxMax.mV = __vmaxfp(lvBoundingBoxMax.mV, v);
        }

        const __vector4 lExtent = __vmaxfp(
            __vsubfp(lvBoundingBoxMax.mV, lvBoundingBoxMin.mV), KV_MIN_BBOX_SIZE.mV);
        lvBoundingBoxMax.mV = __vaddfp(lvBoundingBoxMin.mV, lExtent);
        const VecFloat lMagnitude = rw::math::vpu::Magnitude(
            Vector3(__vsubfp(lvBoundingBoxMax.mV, lvBoundingBoxMin.mV)));
        const rw::math::vpu::MaskScalar lAboveMinimum(
            __vcmpgtfp(lMagnitude.mV, XMVectorReplicate(KF_MIN_BBOX_MAGNITUDE)));
        CGS_ASSERT_AT(lAboveMinimum.GetBool(), "Magnitude(lBoundingBoxMax - lBoundingBoxMin) > 0.00001f", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 374);
        const rw::math::vpu::MaskScalar lBelowMaximum(
            __vcmpgtfp(XMVectorReplicate(KF_BIG_VECTOR_X), lMagnitude.mV));
        CGS_ASSERT_AT(lBelowMaximum.GetBool(), "Magnitude(lBoundingBoxMax - lBoundingBoxMin) < KV_BIG_VECTOR.GetX()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 375);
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
    void PhysicalBodyPart::CalcBoundingBox(Matrix44Affine lTransform)
    {
        (void)lTransform;
        Vector3 lMin, lMax;
        CalculateBoundingBoxExtents(lMin, lMax);
        const __vector4 half = XMVectorReplicate(0.5f);
        const __vector4 lRawHalf = __vmulfp(__vsubfp(lMax.mV, lMin.mV), half);
        mBoundingBoxHalfDimensions.mV = __vmaxfp(lRawHalf, KV_MIN_BBOX_HALF_SIZE.mV);
        __vector4 centre = __vmulfp(__vaddfp(lMin.mV, lMax.mV), half);

        __vector4 v = __vmaddfp(mBBoxOrientation.xAxis.mV, __vspltw(centre, 0),
                                mBBoxOrientation.wAxis.mV);
        v = __vmaddfp(mBBoxOrientation.yAxis.mV, __vspltw(centre, 1), v);
        v = __vmaddfp(mBBoxOrientation.zAxis.mV, __vspltw(centre, 2), v);
        const Matrix44Affine& lGraphics = mpIKPart->GetSpec()->GetPartGraphicsTransform();
        centre = __vmaddfp(lGraphics.xAxis.mV, __vspltw(v, 0), lGraphics.wAxis.mV);
        centre = __vmaddfp(lGraphics.yAxis.mV, __vspltw(v, 1), centre);
        centre = __vmaddfp(lGraphics.zAxis.mV, __vspltw(v, 2), centre);

        const StreamedDeformationSpec* lpSpec = mpDeformableObject->GetDeformationSpec();
        const __vector4 lOffset = __vsubfp(lpSpec->mRigidBodyOffset.mV, lpSpec->mCurrentCOMOffset.mV);
        centre = __vsubfp(centre, lOffset);
        mLocalInitialComPositionPlusMaxJointAngle.mV =
            __vrlimi(centre, mLocalInitialComPositionPlusMaxJointAngle.mV, 1, 0);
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
            rw::math::vpu::Max(mBoundingBoxHalfDimensions, Vector3(KV_MIN_BBOX_HALF_SIZE.mV));
    }

    // =========================================================================================
    // CalculateAABBExtents @ 0x825E2EA0
    //
    // Compute the world axis-aligned bbox half-extents from mBoundingBoxHalfDimensions (+416) projected
    // through the part's bbox orientation rows (the *(mpIKPart->GetSpec()+8)+64.. matrix). The asm forms
    // the 8 signed combinations of the three oriented half-axes (half.x*row0 +/- half.y*row1 +/-
    // half.z*row2), takes the per-lane abs (vandc against the sign mask), and max-reduces them into the
    // AABB half-extent vector, storing it to the r3 out register (the function returns it as a Vector3).
    // =========================================================================================
    Vector3 PhysicalBodyPart::CalculateAABBExtents()
    {
        const Matrix44Affine& lOrientation = mpIKPart->GetSpec()->GetBBoxSpec().mOrientation;
        const __vector4 zero = __vspltisw(0);
        const __vector4 lo02 = __vmrglw(lOrientation.xAxis.mV, lOrientation.zAxis.mV);
        const __vector4 lo10 = __vmrglw(lOrientation.yAxis.mV, zero);
        const __vector4 hi02 = __vmrghw(lOrientation.xAxis.mV, lOrientation.zAxis.mV);
        const __vector4 hi10 = __vmrghw(lOrientation.yAxis.mV, zero);
        const __vector4 a = __vmulfp(__vmrghw(hi02, hi10), __vspltw(mBoundingBoxHalfDimensions.mV, 0));
        const __vector4 b = __vmulfp(__vmrglw(hi02, hi10), __vspltw(mBoundingBoxHalfDimensions.mV, 1));
        const __vector4 c = __vmulfp(__vmrghw(lo02, lo10), __vspltw(mBoundingBoxHalfDimensions.mV, 2));
        const __vector4 sign = __vslw(__vspltisw(-1), __vspltisw(-1));
        const __vector4 negA = __vxor(a, sign);
        const __vector4 ab = __vaddfp(a, b);
        const __vector4 am = __vsubfp(a, b);
        const __vector4 nb = __vaddfp(negA, b);
        const __vector4 nm = __vsubfp(negA, b);
        __vector4 r = __vmaxfp(zero, __vandc(__vaddfp(ab, c), sign));
        r = __vmaxfp(r, __vandc(__vsubfp(ab, c), sign));
        r = __vmaxfp(r, __vandc(__vaddfp(am, c), sign));
        r = __vmaxfp(r, __vandc(__vsubfp(am, c), sign));
        r = __vmaxfp(r, __vandc(__vaddfp(nb, c), sign));
        r = __vmaxfp(r, __vandc(__vsubfp(nb, c), sign));
        r = __vmaxfp(r, __vandc(__vaddfp(nm, c), sign));
        r = __vmaxfp(r, __vandc(__vsubfp(nm, c), sign));
        return Vector3(r);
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
        const Matrix44Affine lBody = mRwBody.GetTransform();
        Matrix44Affine lBoxTransform;
        const __vector4 lx = lBody.xAxis.mV;
        const __vector4 ly = lBody.yAxis.mV;
        const __vector4 lz = lBody.zAxis.mV;
        const __vector4 a = mBBoxOrientation.xAxis.mV;
        const __vector4 b = mBBoxOrientation.yAxis.mV;
        const __vector4 c = mBBoxOrientation.zAxis.mV;
        const __vector4 d = mBBoxOrientation.wAxis.mV;

        __vector4 r = __vmulfp(lx, __vspltw(a, 0));
        r = __vmaddfp(ly, __vspltw(a, 1), r);
        lBoxTransform.xAxis.mV = __vmaddfp(lz, __vspltw(a, 2), r);
        r = __vmulfp(lx, __vspltw(b, 0));
        r = __vmaddfp(ly, __vspltw(b, 1), r);
        lBoxTransform.yAxis.mV = __vmaddfp(lz, __vspltw(b, 2), r);
        r = __vmulfp(lx, __vspltw(c, 0));
        r = __vmaddfp(ly, __vspltw(c, 1), r);
        lBoxTransform.zAxis.mV = __vmaddfp(lz, __vspltw(c, 2), r);
        r = __vmaddfp(lx, __vspltw(d, 0), lBody.wAxis.mV);
        r = __vmaddfp(ly, __vspltw(d, 1), r);
        lBoxTransform.wAxis.mV = __vmaddfp(lz, __vspltw(d, 2), r);

        lpBoxOut->Set(lBoxTransform, mBoundingBoxHalfDimensions, VecFloat(__vspltisw(0)));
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

    // =========================================================================================
    // UpdateJoint @ 0x8260B0F8 -- 503 instructions, BODIED 2026-09-05 (hinge-integrator wave).
    //
    // Integrate a HINGED panel one step and re-pose it on its hinge. This is what makes a door
    // SWING: everything upstream of it (CheckForDetachment's lbHinge, SetJoinedToVehicle's four
    // arguments, the joint geometry, Prepare's compose) only decides WHERE the hinge is and
    // WHICH parts hang off one. Until this body existed the panel was posed and then frozen, and
    // -- because mLocalJointPositionPlusRotation's w lane is written ONLY here -- the whole
    // joint-break ladder was shut: TestJointForBreaking's first gate is
    // GetJointRotationProportion() >= 0.3 and that proportion was identically 0 on every car.
    //
    // ============================ THE MODEL, REGISTER BY REGISTER ============================
    // The panel is a PENDULUM hanging off the car. Its whole state is two scalars in two w
    // lanes -- the hinge angle (+352 w) and the hinge angular velocity (+368 w) -- and its pose
    // is derived, never stored: the 3x3 is Rodrigues(mJointAxis, angle) composed with the
    // vehicle's, and the translation is the panel's COM swung about the anchor.
    //
    //  1. TRIPWIRES + THE ACTIVE JOINT SPEC (0x8260B12C..0x8260B198). `rotlwi r11, r11, 6` +
    //     `lwz r10, 0x1C0(spec)` is &mpaJointSpecs[mu8ActiveJointIndex] at stride 64 -- i.e.
    //     GetActiveJointSpec(). The body then reads the spec at +0x10 (mJointAxis) and +0x20
    //     (mJointDefaultDirection); this is the FIRST reader of either.
    //
    //  2. THE VEHICLE FRAME + ITS AFFINE INVERSE (0x8260B19C..0x8260B224). `*(this+0x1E0)` is
    //     mpDeformableObject and `+0x194C` its attached VehiclePhysics, whose mTransform starts
    //     at +0x10 (the leaf's vptr owns +0x00), so the four lvx128 are the car's world rows.
    //     Six vmrgh/vmrglw transpose the 3x3 and three splats of the negated translation build
    //     R^T*(-t): the same affine-inverse shape Prepare's mBBoxOrientation build uses. It is
    //     used once, to bring the accumulated collision point back into vehicle-local space.
    //
    //  3. CalcBoundingBox(THE VEHICLE'S WORLD TRANSFORM) -- the stack matrix at var_160 the asm
    //     hands it is {vehX, vehY, vehZ, vehW}, not the part's own pose. It must run BEFORE the
    //     pose maths because it is what writes mLocalInitialComPositionPlusMaxJointAngle.xyz
    //     (the local COM) that step 9 swings.
    //
    //  4. THE HINGE ANCHOR FOLLOWS ITS TAG POINT (0x8260B254..0x8260B2AC). sub_825C1170 is
    //     IKBodyPart::GetTagPoint (its own two asserts are "liIndex >= 0" /
    //     "liIndex < GetNumberOfTagPoints()"), and `tag+0x00 - tag->mpSpec+0x20` is exactly
    //     TagPoint::GetOffsetFromInitialPosition(). So
    //         mLocalJointPositionPlusRotation.xyz = mLocalInitialJointPosition + tagOffset
    //     with the rotation lane preserved by `vrlimi128 v13, v0, 1, 0`. The hinge point MOVES
    //     WITH THE DENT -- deform the wing and its hinge travels with it.
    //     ⚠️ sub_825C1170 IS GetTagPoint, NOT GetJointSpec (the old body called the latter with
    //     a tag index -- an unbounded subscript of a shorter array; kept corrected here).
    //
    //  5. THE PANEL'S REST DIRECTION IN WORLD (0x8260B2B4..0x8260B344, computed twice by the
    //     compiler into v9 and v7): mJointDefaultDirection carried through the PART's own
    //     current rows. Every velocity term below is measured along it.
    //
    //  6. THE ANCHOR'S WORLD VELOCITY ON THE CAR (0x8260B2E0..0x8260B374):
    //         r = R_veh * localJointPosition                        (the arm, car COM -> hinge)
    //         v_anchor = vehicleLinearVelocity + omega x r
    //     with the cross product the textbook two-`vpermwi128 0x63` form (lanes y,z,x,w).
    //
    //  7. THE DRIVE TERM (0x8260B378..0x8260B3E8). The part's OWN mLinearVelocity is not a free
    //     body's velocity while it is joined -- step 10 stores last frame's anchor velocity
    //     there, in VEHICLE-LOCAL axes, precisely so this finite difference can be taken:
    //         a = clamp(v_anchor . dir, -0.5, +0.5)^2
    //           + ( g * dir.y  +  (v_anchor . dir - R_veh*storedVelocity . dir) / dt )
    //         jointVelocity += a * dt
    //     The middle bracket is (pivotAcceleration - gravity) . dir with gravity (0,-9.81,0) --
    //     a pendulum driven by the car's own acceleration -- and the leading square is a
    //     centripetal term with the arm length implied 1 m. The 1/dt is `vrefp128` + two
    //     Newton steps, which converges to the divide written here.
    //     ⚠️ THE SQUARE IS THE CONSOLE'S, not a transcription slip: `vmaddfp v11, v10, v11, v10`
    //     at 0x8260B3E4 has the clamped speed in BOTH the vA and vC fields (word 0x116A5AAE,
    //     A=b11..15=10, C=b21..25=10). [[one-to-one-standard]] -- it is not ours to "fix".
    //
    //  8. THE TWO RESTITUTIONS + THE CLAMP (0x8260B3EC..0x8260B5E4).
    //       a. limit bounce: if the OLD angle is outside (-maxAngle, 0], velocity = -0.1 * v.
    //          (SetJoinedToVehicle stores the max angle NEGATED, so the stored lane IS the low
    //          end of the band; the console compares `stored > rotation` for the far limit.)
    //       b. angle += (pre-relax) velocity * dt; THEN velocity *= 0.975. The order matters and
    //          it is the asm's (`vmr v4,v9` at 0x8260B444 is taken before the 0.975 multiply).
    //       c. penetration resolve: the accumulated world penetration projected on the panel
    //          direction, divided by 1 + 3*max(|contactPoint - hinge| - 1, 0) and scaled by 1.0.
    //       d. angle clamped into [-maxAngle, 0] by the vmin/vmax overshoot pair.
    //       e. mLocalInitialJointPositionPlusLimitStress.w = 2 * |worldPenetration| -- THE LIMIT
    //          STRESS, and the input to TestJointForBreaking's penetration arm (4b). Nothing
    //          else in the program writes it; it was a permanently-zero lane before this body.
    //       f. contact bounce: if the resolve opposes the swing, velocity = -0.1 * v again and
    //          mWorldPenetrationPlusCollisionMagnitude.w records |1.1 * v|.
    //
    //  9. THE POSE (0x8260B5E8..0x8260B8C0). sin/cos of the clamped angle (see JointSinCos), a
    //     Rodrigues matrix about mJointAxis, and then
    //         newLocalCom = jointPosition - R * (jointPosition - localCom)
    //         partRows    = R.rows carried through the vehicle's rotation
    //         partPos     = vehicleTransform applied to newLocalCom
    //     i.e. the panel's centre of mass swung about its anchor. The assembled rows are R^T in
    //     the column convention, which under this codebase's ROW-vector convention is a proper
    //     right-handed rotation by +angle about the axis; the `vperm` control at unk_82CDA350
    //     is {00 01 02 03, 14 15 16 17, ...} == {vA.x, vB.y, ...} and the `vrlimi128 ...,2,0`
    //     that follows each one fills lane 2.
    //
    // 10. mLinearVelocity = R_veh^T * v_anchor -- the anchor velocity in vehicle-local axes, the
    //     seed for step 7's next finite difference. The ANGULAR velocity row (+0x50) is NOT
    //     written: a joined panel has no free-body spin.
    //
    // ⭐⭐ THE AXIS IS RIGHT, AND IT IS THE DATA THAT SAYS SO. The two spec vectors are read in
    // DIFFERENT frames here -- mJointAxis untransformed as the Rodrigues axis of a rotation that
    // is then composed on the left by the vehicle's rows (car space), mJointDefaultDirection
    // carried through the PART's own rows (part space) -- and that asymmetry is the console's
    // register plumbing, not an inference. It is also what the shipped bytes are authored for.
    // Read offline out of retail VEH_PUSMC01_AT.BIN with tools/re/joint_spec_dump.py (the layout
    // the vehicledeform porter already proves on 430/430 cars), all 21 of PUSMC01's joints:
    //     |mJointAxis| == 1.00000 and |mJointDefaultDirection| == 1.00000 on every one, both are
    //     always +/- a single car axis, and mJointAxis . mJointDefaultDirection == 0.0000 on
    //     EVERY joint -- an axis of rotation and a lever perpendicular to it, which is exactly
    //     the pair this body needs and is not what a mis-assigned field pair looks like.
    // And each one is the hinge the panel visibly has:
    //     bonnet / boot   axis (+/-1,0,0) TRANSVERSE, lever (0,+1,0) UP,    max 60 deg
    //     both doors      axis (0,+/-1,0) VERTICAL,   lever (+/-1,0,0) OUT, max 60 deg
    //     front bumper    axis (-1,0,0) / (0,0,+/-1), lever (0,-1,0) DOWN,  max 10 deg
    //     grille          axis (-1,0,0),              lever (0,0,+1) FWD,   max  5 deg
    //     exhausts        axis (+1,0,0),              lever (0,-1,0) DOWN,  max  3 deg
    // The gravity term is the control: it is g * lever.y, so it is ZERO for a vertically-hinged
    // door (which is therefore driven only by the car's own acceleration -- correct), NEGATIVE
    // for the bumper (it droops), and POSITIVE for the bonnet (it falls shut). A swapped axis
    // and lever would gravity-drive the door and leave the bonnet inert.
    // ⚠️ WHAT THIS STILL CANNOT DECIDE: the SIGN convention. The band is [-maxAngle, 0] and the
    // rotation is right-handed about mJointAxis, so a panel whose authored axis points the wrong
    // way swings the right plane in the wrong DIRECTION -- and both doors' axes are exact
    // mirrors of each other, so a global sign error would be invisible in the data and would
    // read on film only as "the door opens towards the front instead of the back". Nothing here
    // measures that; a frame-by-frame comparison against retail is what would.
    // =========================================================================================
    void PhysicalBodyPart::UpdateJoint(VecFloat lvfTimeStep)
    {

        // ---- (1) tripwires + the active joint's spec --------------------------------------------
        CGS_ASSERT_AT(mpIKPart->GetActiveJointIndex() != IKBodyPart::KU8_NO_ACTIVE_JOINT,
                   "mu8ActiveJointIndex != KU8_NO_ACTIVE_JOINT", CGS_ARTIST_BRNIKBODYPART_H_FILE, 566);
        const DeformationJointSpec* lpActiveJointSpec = mpIKPart->GetActiveJointSpec();
        CGS_ASSERT_AT(mbJoinedToVehicle, "IsJoinedToVehicle()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 746);

        // ---- (2) the vehicle's world frame + the two frame changes it supplies --------------------
        const ExternalPhysicsBody& lrVehicleBody     = mpDeformableObject->GetVehicleBody();
        const Matrix44Affine       lVehicleTransform = lrVehicleBody.GetTransform();

        // ARTIST 8260B1C0..224 loads the vehicle rows and constructs the
        // transposed inverse and its translation with z/y/x VMX accumulation.
        const __vector4 vVehicleX = lVehicleTransform.xAxis.mV;
        const __vector4 vVehicleY = lVehicleTransform.yAxis.mV;
        const __vector4 vVehicleZ = lVehicleTransform.zAxis.mV;
        const __vector4 vVehicleW = lVehicleTransform.wAxis.mV;
        const __vector4 vHi10 = __vmrghw(vVehicleY, XMVectorZero());
        const __vector4 vHi02 = __vmrghw(vVehicleX, vVehicleZ);
        const __vector4 vLo10 = __vmrglw(vVehicleY, XMVectorZero());
        const __vector4 vLo02 = __vmrglw(vVehicleX, vVehicleZ);
        const __vector4 vInverseX = __vmrghw(vHi02, vHi10);
        const __vector4 vInverseY = __vmrglw(vHi02, vHi10);
        const __vector4 vInverseZ = __vmrghw(vLo02, vLo10);
        const __vector4 vNegativePosition = __vsubfp(XMVectorZero(), vVehicleW);
        __vector4 vInverseW = __vmulfp(vInverseZ, __vspltw(vNegativePosition, 2));
        vInverseW = __vmaddfp(vInverseY, __vspltw(vNegativePosition, 1), vInverseW);
        vInverseW = __vmaddfp(vInverseX, __vspltw(vNegativePosition, 0), vInverseW);

        // ---- (3) rebuild the oriented box for the current pose ------------------------------------
        // The asm's `CalcBoundingBox(this, var_160)` where var_160..var_130 are the four vehicle rows
        // it has just stored. This is also what refreshes the local COM step (9) swings.
        CalcBoundingBox(lVehicleTransform);

        // ---- (4) the hinge anchor follows its own tag point's deformation -------------------------
        CGS_ASSERT_AT(mi8ActiveJointsTagPointIndex != -1, "mi8ActiveJointsTagPointIndex != -1", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 756);
        const TagPoint* lpActiveTagPoint = mpIKPart->GetTagPoint(mi8ActiveJointsTagPointIndex);
        const Vector3   lTagPointOffset  = lpActiveTagPoint->GetOffsetFromInitialPosition();
        const Vector3 lLocalJointPosition(__vaddfp(mLocalInitialJointPositionPlusLimitStress.mV, lTagPointOffset.mV));
        mLocalJointPositionPlusRotation.SetVector3(lLocalJointPosition);   // vrlimi128: w preserved

        // ---- (5) the panel's rest direction, carried into world by the part's own pose -------------
        const Matrix44Affine lPartTransform         = mRwBody.GetTransform();
        const Vector3        lLocalPanelDirection   = lpActiveJointSpec->GetDefaultDirection();
        const __vector4 vPanelLocal = lLocalPanelDirection.mV;
        const __vector4 vPartX = lPartTransform.xAxis.mV;
        const __vector4 vPartY = lPartTransform.yAxis.mV;
        const __vector4 vPartZ = lPartTransform.zAxis.mV;
        __vector4 vPanelWorld = __vmulfp(vPartX, __vspltw(vPanelLocal, 0));
        vPanelWorld = __vmaddfp(vPartY, __vspltw(vPanelLocal, 1), vPanelWorld);
        vPanelWorld = __vmaddfp(vPartZ, __vspltw(vPanelLocal, 2), vPanelWorld);

        // 8260B2FC..32C starts with the Y term before fusing X and Z.
        const __vector4 vJointLocal = lLocalJointPosition.mV;
        __vector4 vJointWorld = __vmulfp(vVehicleY, __vspltw(vJointLocal, 1));
        vJointWorld = __vmaddfp(vVehicleX, __vspltw(vJointLocal, 0), vJointWorld);
        vJointWorld = __vmaddfp(vVehicleZ, __vspltw(vJointLocal, 2), vJointWorld);
        const Vector3 lVehicleLinear = lrVehicleBody.GetLinearVelocity();
        const Vector3 lVehicleAngular = lrVehicleBody.GetAngularVelocity();
        const __vector4 vLinear = lVehicleLinear.mV;
        const __vector4 vAngular = lVehicleAngular.mV;
        const __vector4 vCrossProduct = __vmulfp(vAngular, __vpermwi(vJointWorld, 0x63));
        const __vector4 vCross = __vpermwi(__vnmsubfp(__vpermwi(vAngular, 0x63), vJointWorld, vCrossProduct), 0x63);
        const __vector4 vAnchorVelocity = __vaddfp(vCross, vLinear);

        const Vector3 lPreviousVelocity = mRwBody.GetLinearVelocity();
        const __vector4 vPrevious = lPreviousVelocity.mV;
        __vector4 vPreviousWorld = __vmulfp(vVehicleX, __vspltw(vPrevious, 0));
        vPreviousWorld = __vmaddfp(vVehicleY, __vspltw(vPrevious, 1), vPreviousWorld);
        vPreviousWorld = __vmaddfp(vVehicleZ, __vspltw(vPrevious, 2), vPreviousWorld);
        const __vector4 vAnchorSpeed = __vmsum3fp(vAnchorVelocity, vPanelWorld);
        const __vector4 vPreviousSpeed = __vmsum3fp(vPreviousWorld, vPanelWorld);

        // ARTIST 8260B320..B5E4: reciprocal estimates and refinements,
        // force, penetration, clamping and restitution stay in VMX lanes.
        const __vector4 vZero = XMVectorZero();
        const __vector4 vOne = XMVectorReplicate(1.0f);
        const __vector4 vHalf = XMVectorReplicate(0.5f);
        const __vector4 vDt = lvfTimeStep.mV;
        __vector4 vDtReciprocal = __vrefp(vDt);
        for (u32 luStep = 0; luStep < 2; ++luStep)
        {
            const __vector4 vResidual = __vnmsubfp(vDtReciprocal, vDt, vOne);
            vDtReciprocal = __vmaddfp(vDtReciprocal, vResidual, vDtReciprocal);
        }
        vDtReciprocal = __vmulfp(vDtReciprocal, vOne);
        const __vector4 vClampedAnchor = __vminfp(vHalf, __vmaxfp(XMVectorReplicate(-0.5f), vAnchorSpeed));
        const __vector4 vPivotAcceleration = __vmulfp(__vsubfp(vAnchorSpeed, vPreviousSpeed), vDtReciprocal);
        const __vector4 vGravity = __vmaddfp(XMVectorReplicate(KF_HINGED_PART_GRAVITY),
                                              __vspltw(vPanelWorld, 1), vPivotAcceleration);
        const __vector4 vAcceleration = __vmaddfp(vClampedAnchor, vClampedAnchor, vGravity);
        const __vector4 vOldAngle = __vspltw(mLocalJointPositionPlusRotation.mV, 3);
        const __vector4 vNegatedMax = __vspltw(mLocalInitialComPositionPlusMaxJointAngle.mV, 3);
        __vector4 vVelocity = __vmaddfp(vAcceleration, vDt,
                                         __vspltw(mLocalGraphicsPositionPlusJointVelocity.mV, 3));
        unsigned int luAngleCR = 0;
        __vcmpgtfpR(vOldAngle, vZero, &luAngleCR);
        bool lbRestitution = XMComparisonAllTrue(luAngleCR);
        if (!lbRestitution)
        {
            __vcmpgtfpR(vNegatedMax, vOldAngle, &luAngleCR);
            lbRestitution = XMComparisonAllTrue(luAngleCR);
        }
        const __vector4 vOnes = __vspltisw(-1);
        const __vector4 vSignMask = __vslw(vOnes, vOnes);
        if (lbRestitution)
            vVelocity = __vmulfp(__vxor(vVelocity, vSignMask), XMVectorReplicate(KF_JOINT_RESTITUTION));
        const __vector4 vIntegratedAngle = __vmaddfp(vVelocity, vDt, vOldAngle);
        vVelocity = __vmulfp(vVelocity, XMVectorReplicate(KF_JOINT_RELAX));

        const __vector4 vWorldPenetration = mWorldPenetrationPlusCollisionMagnitude.mV;
        const __vector4 vPenetrationAlongPanel = __vmsum3fp(vWorldPenetration, vPanelWorld);
        const Vector3 lWorldCollisionPoint = mAverageCollisionPointPlusNumCollisions.GetVector3();
        const __vector4 vCollision = lWorldCollisionPoint.mV;
        __vector4 vLocalCollision = __vmaddfp(vInverseX, __vspltw(vCollision, 0), vInverseW);
        vLocalCollision = __vmaddfp(vInverseY, __vspltw(vCollision, 1), vLocalCollision);
        vLocalCollision = __vmaddfp(vInverseZ, __vspltw(vCollision, 2), vLocalCollision);
        const __vector4 vContactDelta = __vsubfp(vLocalCollision, vJointLocal);
        const __vector4 vDistanceSq = __vmsum3fp(vContactDelta, vContactDelta);
        __vector4 vDistanceReciprocal = __vrsqrtefp(vDistanceSq);
        for (u32 luStep = 0; luStep < 2; ++luStep)
        {
            const __vector4 vSquare = __vmulfp(vDistanceReciprocal, vDistanceReciprocal);
            const __vector4 vHalfEstimate = __vmulfp(vDistanceReciprocal, vHalf);
            const __vector4 vResidual = __vnmsubfp(vDistanceSq, vSquare, vOne);
            vDistanceReciprocal = __vmaddfp(vHalfEstimate, vResidual, vDistanceReciprocal);
        }
        const __vector4 vDistance = __vsel(__vmulfp(vDistanceSq, vDistanceReciprocal), vZero,
                                           __vcmpeqfp(vZero, vDistanceSq));
        const __vector4 vFalloff = __vmaxfp(__vsubfp(vDistance, XMVectorReplicate(KF_JOINT_RESOLVE_FALLOFF_RADIUS)), vZero);
        const __vector4 vDenominator = __vmaddfp(XMVectorReplicate(KF_JOINT_RESOLVE_FALLOFF_SCALE), vFalloff, vOne);
        __vector4 vDenomReciprocal = __vrefp(vDenominator);
        for (u32 luStep = 0; luStep < 2; ++luStep)
        {
            const __vector4 vResidual = __vnmsubfp(vDenomReciprocal, vDenominator, vOne);
            vDenomReciprocal = __vmaddfp(vDenomReciprocal, vResidual, vDenomReciprocal);
        }
        const __vector4 vResolve = __vmulfp(__vmulfp(vDenomReciprocal, vPenetrationAlongPanel),
                                             XMVectorReplicate(KF_JOINT_PENETRATION_RESOLUTION));
        const __vector4 vUnclampedAngle = __vaddfp(vIntegratedAngle, vResolve);
        const __vector4 vBelowLimit = __vminfp(__vsubfp(vUnclampedAngle, vNegatedMax), vZero);
        const __vector4 vAboveRest = __vmaxfp(vUnclampedAngle, vZero);
        const __vector4 vAngle = __vsubfp(vUnclampedAngle, __vaddfp(vBelowLimit, vAboveRest));

        const __vector4 vPenetrationSq = __vmsum3fp(vWorldPenetration, vWorldPenetration);
        __vector4 vPenetrationReciprocal = __vrsqrtefp(vPenetrationSq);
        for (u32 luStep = 0; luStep < 2; ++luStep)
        {
            const __vector4 vSquare = __vmulfp(vPenetrationReciprocal, vPenetrationReciprocal);
            const __vector4 vHalfEstimate = __vmulfp(vPenetrationReciprocal, vHalf);
            const __vector4 vResidual = __vnmsubfp(vPenetrationSq, vSquare, vOne);
            vPenetrationReciprocal = __vmaddfp(vHalfEstimate, vResidual, vPenetrationReciprocal);
        }
        const __vector4 vPenetrationLength = __vsel(__vmulfp(vPenetrationSq, vPenetrationReciprocal), vZero,
                                                     __vcmpeqfp(vZero, vPenetrationSq));
        mLocalInitialJointPositionPlusLimitStress.mV = __vrlimi(mLocalInitialJointPositionPlusLimitStress.mV, __vmulfp(vPenetrationLength, XMVectorReplicate(2.0f)), 1, 0);
        unsigned int luResolveCR = 0;
        __vcmpgtfpR(vZero, __vmulfp(vResolve, vVelocity), &luResolveCR);
        if (XMComparisonAllTrue(luResolveCR))
        {
            const __vector4 vBounce = __vmulfp(vVelocity, __vaddfp(vOne, XMVectorReplicate(KF_JOINT_RESTITUTION)));
            mWorldPenetrationPlusCollisionMagnitude.mV = __vrlimi(mWorldPenetrationPlusCollisionMagnitude.mV, __vandc(vBounce, vSignMask), 1, 0);
            vVelocity = __vsubfp(vVelocity, vBounce);
        }
        mLocalJointPositionPlusRotation.mV = __vrlimi(mLocalJointPositionPlusRotation.mV, vAngle, 1, 0);
        mLocalGraphicsPositionPlusJointVelocity.mV = __vrlimi(mLocalGraphicsPositionPlusJointVelocity.mV, vVelocity, 1, 0);

        // ---- (9) pose the panel on its hinge -------------------------------------------------------------
        __vector4 vSin;
        __vector4 vCos;
        JointSinCos(vAngle, vSin, vCos);
        const Vector3 lJointAxis = lpActiveJointSpec->GetRotationAxis();

        // ARTIST 8260B7A0..B804: form the three Rodrigues rows with the
        // original VMX multiplies, fused operations and lane selection.
        const __vector4 vAxis = lJointAxis.mV;
        const __vector4 vAxisX = __vspltw(vAxis, 0);
        const __vector4 vAxisY = __vspltw(vAxis, 1);
        const __vector4 vAxisZ = __vspltw(vAxis, 2);
        const __vector4 vSinX = __vmulfp(vSin, vAxisX);
        const __vector4 vSinY = __vmulfp(vSin, vAxisY);
        const __vector4 vSinZ = __vmulfp(vSin, vAxisZ);
        const __vector4 vOneMinusCos = __vsubfp(XMVectorReplicate(1.0f), vCos);
        const __vector4 vScaleY = __vmulfp(vOneMinusCos, vAxisY);
        const __vector4 vScaleX = __vmulfp(vOneMinusCos, vAxisX);
        const __vector4 vScaleZ = __vmulfp(vOneMinusCos, vAxisZ);
        const __vector4 vYX = __vmulfp(vScaleY, vAxisX);
        const __vector4 vYZPlusSinX = __vmaddfp(vScaleY, vAxisZ, vSinX);
        const __vector4 vYY = __vmaddfp(vScaleY, vAxisY, vCos);
        const __vector4 vXYPlusSinZ = __vmaddfp(vScaleX, vAxisY, vSinZ);
        const __vector4 vZY = __vmulfp(vScaleZ, vAxisY);
        const __vector4 vXZ = __vmulfp(vScaleX, vAxisZ);
        const __vector4 vXX = __vmaddfp(vScaleX, vAxisX, vCos);
        const __vector4 vZXPlusSinY = __vmaddfp(vScaleZ, vAxisX, vSinY);
        const __vector4 vZZ = __vmaddfp(vScaleZ, vAxisZ, vCos);
        const __vector4 vYXMinusSinZ = __vsubfp(vYX, vSinZ);
        const __vector4 vZYMinusSinX = __vsubfp(vZY, vSinX);
        const __vector4 vXZMinusSinY = __vsubfp(vXZ, vSinY);
        // unk_82CDA350: select first lane from A, second lane from B,
        // then the first lane of A twice. vrlimi inserts each Z lane.
        CGS_ALIGN(16) static const u32 kauJointPermute[4] = { 0x00010203u, 0x14151617u, 0x00010203u, 0x00010203u };
        const __vector4 vPermute = __lvx(kauJointPermute, 0);
        const __vector4 vRowX = __vrlimi(__vperm(vXX, vXYPlusSinZ, vPermute), vXZMinusSinY, 2, 0);
        const __vector4 vRowY = __vrlimi(__vperm(vYXMinusSinZ, vYY, vPermute), vYZPlusSinX, 2, 0);
        const __vector4 vRowZ = __vrlimi(__vperm(vZXPlusSinY, vZYMinusSinX, vPermute), vZZ, 2, 0);
        const Vector3 lRowX(vRowX);
        const Vector3 lRowY(vRowY);
        const Vector3 lRowZ(vRowZ);
        Matrix44Affine lJointRotationMatrix;
        lJointRotationMatrix.xAxis = lRowX;
        lJointRotationMatrix.yAxis = lRowY;
        lJointRotationMatrix.zAxis = lRowZ;
        // ARTIST 8260B810..B8BC: rotate the COM-to-joint vector in the
        // reconstructed joint basis, then compose the three rows and COM
        // with the vehicle frame using the original VMX fused order.
        const Vector3 lLocalComPosition = mLocalInitialComPositionPlusMaxJointAngle.GetVector3();
        const __vector4 vJoint = lLocalJointPosition.mV;
        const __vector4 vCom = lLocalComPosition.mV;
        const __vector4 vComToJoint = __vsubfp(vJoint, vCom);
        const __vector4 vJointX = lRowX.mV;
        const __vector4 vJointY = lRowY.mV;
        const __vector4 vJointZ = lRowZ.mV;
        __vector4 vRotatedCom = __vmulfp(vJointX, __vspltw(vComToJoint, 0));
        vRotatedCom = __vmaddfp(vJointY, __vspltw(vComToJoint, 1), vRotatedCom);
        vRotatedCom = __vmaddfp(vJointZ, __vspltw(vComToJoint, 2), vRotatedCom);
        const __vector4 vNewLocalCom = __vsubfp(vJoint, vRotatedCom);
        const __vector4 vVehX = lVehicleTransform.xAxis.mV;
        const __vector4 vVehY = lVehicleTransform.yAxis.mV;
        const __vector4 vVehZ = lVehicleTransform.zAxis.mV;
        const __vector4 vVehW = lVehicleTransform.wAxis.mV;
        const __vector4 vLocalRows[4] = { vJointX, vJointY, vJointZ, vNewLocalCom };
        Matrix44Affine lNewPartTransform;
        Vector3* lpRows[4] = { &lNewPartTransform.xAxis, &lNewPartTransform.yAxis,
                              &lNewPartTransform.zAxis, &lNewPartTransform.wAxis };
        for (u32 luRow = 0; luRow < 4; ++luRow)
        {
            const __vector4 vLocal = vLocalRows[luRow];
            __vector4 vWorld = (luRow == 3)
                ? __vmaddfp(vVehX, __vspltw(vLocal, 0), vVehW)
                : __vmulfp(vVehX, __vspltw(vLocal, 0));
            vWorld = __vmaddfp(vVehY, __vspltw(vLocal, 1), vWorld);
            vWorld = __vmaddfp(vVehZ, __vspltw(vLocal, 2), vWorld);
            const Vector3 lRow(vWorld);
            *lpRows[luRow] = lRow;
        }
        mRwBody.SetTransform(lNewPartTransform);

        // ---- (10) the anchor velocity, kept in VEHICLE-LOCAL axes for next frame's difference --------
        __vector4 vLocalAnchor = __vmulfp(vInverseX, __vspltw(vAnchorVelocity, 0));
        vLocalAnchor = __vmaddfp(vInverseY, __vspltw(vAnchorVelocity, 1), vLocalAnchor);
        vLocalAnchor = __vmaddfp(vInverseZ, __vspltw(vAnchorVelocity, 2), vLocalAnchor);
        const Vector3 lLocalAnchor(vLocalAnchor);
        mRwBody.SetLinearVelocity(lLocalAnchor);      // stvx128 this+0x40

        // [DIAG] NOT IN THE X360 BINARY. The witness for the integrator itself: the hinge angle and
        // its velocity, the band they live in, the drive term that moves them, and the axis/direction
        // pair the model is built on. A hinged panel that "does not move" and one that moves in the
        // wrong plane are indistinguishable from a pose dump, and these are the numbers that tell them
        // apart. Rate-limited; DELETE-WHEN the swing is banked.
        // ⭐ FX-WITNESS 2026-09-24: the line ends with ` step S` (guDiagDeformationStep, the stamp the
        // [jb-exit] line carries for the break test that reads THIS state), and under
        // BRN_JB_EXIT_DIAG=1 the cap rises from 40000 to 250000 so a whole organic run is covered (at
        // 40000 the live_final runs lost everything after their first 2100-3900 presents).
    }

    // =========================================================================================
    // TestJointForBreaking @ 0x8260C0F8
    //
    // Decide whether the joint breaks this frame; if so, detach the part onto the sim/output buffers.
    // Returns true iff it broke.
    //
    // The X360 control flow (reproduced exactly):
    //   1. tripwire GetActiveJointIndex() != KU8_NO_ACTIVE_JOINT.
    //   2. EARLY "no break": if the active joint's detach threshold (spec+52) <= -0.89999998 -> goto
    //      LABEL_20 (return false) -- this joint never breaks.
    //   3. EARLY "no break" if ANY of:
    //        a. rotation proportion (GetJointRotationProportion) <= the rotation gate (&unk_82FB9E00); OR
    //        b. the IK spec's part-type word (*(spec+8)+476) == 3 (a non-breaking part class); OR
    //        c. !IKBodyPart::CheckSensorForcesForJointDetachment().
    //   4. Otherwise compute the joint force / penetration magnitude and break if EITHER:
    //        a. force-along-axis * kfJointForceMultiplier > GetActiveJointSpec()->GetMaxStress(); OR
    //        b. penetration.w * kfJointPenetrationMultiplier > GetActiveJointSpec()->GetMaxStress().
    //      (v34 is the OR of the two break predicates.)
    //   5. On break: AddToSim(this, transform, &velocity) (hand the part to the sim as a free body),
    //      clear mbJoinedToVehicle (+484 = 0), build the DetachedPartNotificationEvent and
    //      AddEventSafeAppend it onto the sim OutputBuffer's notification queue, return true.
    //
    // Tripwires inside the break path: IsJoinedToVehicle() (:949), mpIKPart != NULL (:950),
    // GetActiveJointSpec() != NULL (:951).
    //
    // ⭐ 2026-08-27: kfJointForceMultiplier (0.4) / kfJointPenetrationMultiplier (1.5) and the
    // rotation-proportion gate (0.3) are ALL RECOVERED now -- see the constant block at the top of this
    // file for the initialiser addresses and the calibration control. Arm (4b) is therefore FAITHFUL
    // end to end (its magnitude was already the asm's own +400 w lane).
    // ⭐⭐⭐ 2026-08-27 (detach-2 wave): ARM (4a) IS NOW FAITHFUL TOO. The vperm/vaddfp chain at
    // 0x8260C390..0x8260C3CC IS DECODED -- it is a cross product, and the whole arm was carrying an
    // invented magnitude AND was missing a gate the console has.
    //
    // THE CHAIN, instruction by instruction. `vpermwi128 x, 0x63` is the word-permute-immediate with
    // selector fields [01,10,00,11] == lanes (y, z, x, w) -- the yzx rotation. With A = the vehicle
    // body's angular velocity and D = (part position - vehicle position):
    //     0x8260C3A8  vsubfp128 v13, v126, v0        D   = partPos - bodyPos
    //     0x8260C3B0  vpermwi128 v11, v0, 0x63       perm(A)
    //     0x8260C3BC  vpermwi128 v13, v13, 0x63      perm(D)
    //     0x8260C3C0  vmulfp128  v0, v0, v13         A * perm(D)
    //     0x8260C3C4  vnmsubfp   v0, v11, v0, v10    (A*perm(D)) - perm(A)*D
    //     0x8260C3C8  vpermwi128 v0, v0, 0x63        -> cross(A, D), lanes rotated back
    //     0x8260C3CC  vaddfp128  v124, v0, v12       + the body's LINEAR velocity
    // i.e. v124 = omega x r + v -- THE WORLD VELOCITY OF THE PART'S ORIGIN under the vehicle's rigid
    // motion. (`vnmsubfp vD,vA,vC,vB` is vB - vA*vC, and IDA prints the raw field order (vD,vA,vB,vC);
    // the operand order is the same one calibrated against HandleContactWithLeanProp in AddToSim's
    // banner.) The lane pattern is the textbook SIMD cross product and it closes exactly.
    //
    // ⭐ AND THE POINTER CHAIN CORROBORATES A FINDING THIS TREE ALREADY PAID FOR. The asm does
    //     lwz r10, 0x194C(mpDeformableObject)   ; the attached vehicle physics
    //     addi r11, r10, 0x10                   ; <-- and THEN indexes 0x30/0x40/0x50 off r11
    // The +0x10 is the vptr adjustment: SimpleVehiclePhysics introduces the vtable, so the
    // non-polymorphic ExternalPhysicsBody base subobject sits 16 bytes into the derived object. That
    // is the SAME +16 the walls-leg-4 wave discovered the hard way (BrnDeformableObject.h's
    // GetVehicleBody banner: a reinterpret_cast that missed it read every transform row one row low
    // and stomped the vptr). Two unrelated functions, one adjustment. So r11+0x30/+0x40/+0x50 are
    // ExternallySimulatedBody's mTransform.wAxis / mLinearVelocity / mAngularVelocity, by name.
    //
    // ⛔ AND ARM (4a) IS GATED, WHICH THE PREVIOUS SPELLING DID NOT HAVE AT ALL. Before the chain
    // above, 0x8260C364..0x8260C388 computes `axis * dot(axis, mWorldPenetrationPlusCollisionMagnitude)`
    // , takes its abs, and compares it against a splat of stru_8208F620 lane 0 (== 1.1920929e-07,
    // FLT_EPSILON, byte-read). The branch tests CR6 bit 26 -- the "NONE TRUE" bit -- and jumps PAST
    // arm (4a) when it is set. So arm (4a) only runs when the joint axis has a non-negligible
    // projection of the accumulated world penetration. Running it unconditionally, as this file did,
    // is a strictly LOOSER predicate than the console's.
    // ⇒ the arm's old magnitude (`mWorldPenetrationPlusCollisionMagnitude.GetPlus()`, the +432 w lane)
    // is retired: that scalar's VECTOR half turns out to be the gate's input, not the magnitude.
    // =========================================================================================
    bool PhysicalBodyPart::TestJointForBreaking(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                BrnPhysics::PhysicsModuleIO::OutputBuffer* lpOutput)
    {
        // (1) tripwire.
        CGS_ASSERT_AT(mpIKPart->GetActiveJointIndex() != IKBodyPart::KU8_NO_ACTIVE_JOINT,
                   "mu8ActiveJointIndex != KU8_NO_ACTIVE_JOINT", CGS_ARTIST_BRNIKBODYPART_H_FILE, 566);

        const DeformationJointSpec* lpActiveJoint = mpIKPart->GetActiveJointSpec();

        ++gxJbCalls;   // [DIAG] census -- see the counter block at the top of this file.

        // (2) early "never breaks": detach threshold (asm reads spec+52 == mfJointDetachThreshold)
        // <= -0.9 -> return false. The asm dereferences spec+52 UNCONDITIONALLY (no null guard), so the
        // 'lpActiveJoint &&' guard is removed to match.
        if ( lpActiveJoint->GetMaxStress() <= KF_JOINT_DETACH_DISABLED_THRESHOLD )
        {
            ++gxJbNeverBreak;   // [DIAG]
            return false;   // LABEL_20: _restvmx_121(0)
        }

        // [DIAG] The penetration arm's input, read BEFORE the gates so the census can say how close
        // arm (4b) came even on the frames the early-outs never let it run. A member read; no side
        // effect, no control-flow change.
        {
            const f32 lfCensusMaxStress = lpActiveJoint->GetMaxStress();
            const f32 lfCensusPen = mLocalInitialJointPositionPlusLimitStress.GetPlus()
                                  * kfJointPenetrationMultiplier.GetFloat();
            ++gxJbPenHist[JbDecade(lfCensusMaxStress > 0.0f ? (lfCensusPen / lfCensusMaxStress) : 0.0f)];
        }

        // (3) early "no break" gates.
        //   a. rotation proportion < gate (STRICT). The asm is vcmpgtfp128(gate, proportion) -> the
        //      early-out fires when gate > proportion, i.e. proportion < gate.
        const VecFloat lJointRotationProportion = GetJointRotationProportion();
        ++gxJbRotHist[JbDecade(lJointRotationProportion.mV.x / KF_ROTATION_PROPORTION_GATE)];   // [DIAG]
        if ( lJointRotationProportion.mV.x < KF_ROTATION_PROPORTION_GATE )   // vcmpgtfp gate,proportion
        {
            ++gxJbRotGate;   // [DIAG]
            return false;
        }
        //   b. part-type word == 3 (the *(*(mpIKPart->GetSpec())+476) == 3 test). GetPartType() reads
        //      the same word.
        if ( mpIKPart->GetPartType() == 3 )
        {
            ++gxJbType3;   // [DIAG]
            return false;
        }
        //   c. sensor-force detachment gate.
        // ⭐⭐ FLAG RETIRED 2026-09-07 (part-rest wave). The banner here said "the bool arg (false) is
        // a GUESS -- the X360 Hex-Rays dropped the arg list". The PSEUDOCODE dropped it; the ASSEMBLY
        // computes it branchlessly right before the call, and it is not a constant at all:
        //     0x8260C1D0  ld     r11, 0x1D0(r31)   ; the whole 8-byte mRigidBodyId
        //     0x8260C1D4  srdi   r11, r11, 32      ; -> muEntityWord
        //     0x8260C1D8  srwi   r11, r11, 24      ; -> the owner field == GetOwner()
        //     0x8260C1DC  addi   r11, r11, -7
        //     0x8260C1E0  cntlzw r11, r11          ; 32 iff owner == 7
        //     0x8260C1E4  extrwi r4, r11, 1, 26    ; bit 26 is that "32" -> r4 = (owner == 7)
        //     0x8260C1E8  bl     CheckSensorForcesForJointDetachment
        // i.e. the argument is "is this a TRAFFIC car's body part" (KU_OWNER_TRAFFIC_BODY_PART == 7;
        // the player's is 6). The prologue confirms the callee takes it as a byte
        // (`clrlwi r11, r4, 24 ; cmplwi cr6, r11, 0` @0x825C1818), matching the DWARF
        // `bool CheckSensorForcesForJointDetachment(bool) const`.
        // CALIBRATION: the identical `addi -N ; cntlzw ; extrwi 1,26` idiom appears 40 bytes later at
        // 0x8263AC78..0x8263AC88 to build `(liDetachJointOut != -1)`, whose meaning is independently
        // known -- so the decode is checked against a site whose answer we already had.
        // ⚠️ OBSERVATIONALLY INERT ON EVERY MEASUREMENT THIS TREE HAS: a player car's parts carry
        // owner 6, so the expression is `false`, exactly what the guess supplied. It differs only for
        // TRAFFIC body parts, where the hardcoded false was wrong.
        if ( !mpIKPart->CheckSensorForcesForJointDetachment(
                 mRigidBodyId.GetOwner() == BurnoutBodyPartID::KU_OWNER_TRAFFIC_BODY_PART) )
        {
            ++gxJbSensorGate;   // [DIAG]
            return false;
        }

        // ARTIST8260C1F8..8260C290 seeds detachment from the owning vehicle's
        // rigid motion at the part origin, before either breaking-force arm.
        // v121 is vehicle angular velocity; v124 = velocity + omega x lever.
        const ExternalPhysicsBody& lrVehicleBody = mpDeformableObject->GetVehicleBody();
        const Matrix44Affine lVehicleTransform = lrVehicleBody.GetTransform();
        const Vector3 lPartPosition = mRwBody.GetTransform().wAxis;
        const Vector3 lVehicleAngularVelocity = lrVehicleBody.GetAngularVelocity();
        // ARTIST 8260C22C..290: part offset and angular cross product,
        // with the original VMX fused negative multiply/subtract.
        const Vector3 lVehicleLinearVelocity = lrVehicleBody.GetLinearVelocity();
        const __vector4 vPartPos = lPartPosition.mV;
        const __vector4 vVehiclePos = lVehicleTransform.wAxis.mV;
        const __vector4 vAngular = lVehicleAngularVelocity.mV;
        const __vector4 vLinear = lVehicleLinearVelocity.mV;
        const __vector4 vOffset = __vsubfp(vPartPos, vVehiclePos);
        const __vector4 vAngularPermuted = __vpermwi(vAngular, 0x63);
        const __vector4 vOffsetPermuted = __vpermwi(vOffset, 0x63);
        const __vector4 vCrossPart = __vmulfp(vAngular, vOffsetPermuted);
        const __vector4 vCross = __vpermwi(__vnmsubfp(vAngularPermuted, vOffset, vCrossPart), 0x63);
        const __vector4 vDetach = __vaddfp(vCross, vLinear);
        const Vector3 lDetachVelocity(vDetach);

        // These tripwires precede both stress tests at8260C294..8260C304.
        CGS_ASSERT_AT(mbJoinedToVehicle, "IsJoinedToVehicle()", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 949);
        CGS_ASSERT_AT(mpIKPart != 0, "mpIKPart != NULL", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 950);
        CGS_ASSERT_AT(mpIKPart->GetActiveJointSpec() != 0, "mpIKPart->GetActiveJointSpec() != NULL", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 951);

        // (4) break predicate. Compute the joint force vector (the asm builds it from the body's velocity
        // /transform and the joint's rotation axis -- GetActiveJointSpec()'s rotation-axis lane). The
        // force-along-axis magnitude and the accumulated penetration magnitude (+400 w lane,
        // mLocalInitialJointPositionPlusLimitStress packing, reached as the joint penetration) are each
        // scaled by their multiplier and compared against GetMaxStress().
        const f32 lfMaxStress = lpActiveJoint->GetMaxStress();

        bool lbBreak = false;   // v34

        // (4a) joint force along axis -- FAITHFUL as of 2026-08-27; see the banner for the decode.
        {
            // The joint's rotation axis, rotated out of the part's own frame by its rw-body basis
            // (0x8260C354..0x8260C360: xAxis*s.x + yAxis*s.y + zAxis*s.z, each lane splatted from
            // the spec's mJointAxis at spec+0x10).
            const Vector3 lLocalAxis = lpActiveJoint->GetRotationAxis();
            const Matrix44Affine lPartTransform = mRwBody.GetTransform();
            const __vector4 vAxis = lLocalAxis.mV;
            const __vector4 vRowX = lPartTransform.xAxis.mV;
            const __vector4 vRowY = lPartTransform.yAxis.mV;
            const __vector4 vRowZ = lPartTransform.zAxis.mV;
            __vector4 vWorldAxis = __vmulfp(vRowX, __vspltw(vAxis, 0));
            vWorldAxis = __vmaddfp(vRowY, __vspltw(vAxis, 1), vWorldAxis);
            vWorldAxis = __vmaddfp(vRowZ, __vspltw(vAxis, 2), vWorldAxis);
            const Vector3 lWorldPenetration = mWorldPenetrationPlusCollisionMagnitude.GetVector3();
            const __vector4 vPenetration = lWorldPenetration.mV;
            const __vector4 vOnes = __vspltisw(-1);
            const __vector4 vSign = __vslw(vOnes, vOnes);
            const __vector4 vDot = __vmsum3fp(vWorldAxis, vPenetration);
            __vector4 vProjected = __vandc(__vmulfp(vWorldAxis, vDot), vSign);
            vProjected = __vrlimi(vProjected, vProjected, 1, 1);
            unsigned int luAxisCR = 0;
            __vcmpgtfpR(vProjected, XMVectorReplicate(KF_INERTIA_DEGENERATE_EPSILON), &luAxisCR);
            const bool lbAxisEngaged = XMComparisonAnyTrue(luAxisCR);
            if (lbAxisEngaged)
            {
                const __vector4 vForce = __vmsum3fp(vDetach, vWorldAxis);
                const __vector4 vScaledForce = __vmulfp(__vandc(vForce, vSign), kfJointForceMultiplier.mV);
                unsigned int luForceCR = 0;
                __vcmpgtfpR(vScaledForce, XMVectorReplicate(lfMaxStress), &luForceCR);
                if (XMComparisonAllTrue(luForceCR))
                    lbBreak = true;
            }
        }

        // (4b) joint penetration. The asm reads the joint penetration scalar (this+400 w lane) and
        // scales by kfJointPenetrationMultiplier.
        {
            const f32 lfPenetration = mLocalInitialJointPositionPlusLimitStress.GetPlus();   // +400 w
            const f32 lfScaledPenetration = lfPenetration * kfJointPenetrationMultiplier.GetFloat();
            if ( lfScaledPenetration > lfMaxStress )
            {
                lbBreak = true;   // v34 = 1
            }
        }

        if ( !lbBreak )
        {
            return false;   // LABEL_20: _restvmx_121(0)
        }

        ++gxJbBreak;   // [DIAG]

        //8260C4A0..8260C4B4 passes v124/v121, not the part's cached velocities.
        AddToSim(lpSimInput, lVehicleTransform, lDetachVelocity, lVehicleAngularVelocity);

        // *(this+484) = 0 (no longer joined).
        mbJoinedToVehicle = false;

        // Build + emit the DetachedPartNotificationEvent. FAITHFUL as of 2026-08-27 (detach-2 wave);
        // the `EmitDetachedPartNotification(buffer, const void* blob)` hook this used to go through is
        // DELETED. That hook was a fabricated API in two ways at once: its second parameter was an
        // untyped blob (the event is a named 32-byte record with three named fields), and the pointer
        // handed to it here -- &mRigidBodyId -- is not one of the three fields the console writes.
        // The asm at 0x8260C4B8..0x8260C514 assembles the record on the stack and appends it:
        //     stvx128 v126 -> event+0x00   mPointOnA  == v126 == *(this+0x30), the part's WORLD
        //                                  position (the same register the arm-4a lever arm uses)
        //     lwz 0x1D8(this) -> +0x10     mVehicleId == mGlobalVehicleId
        //     lwz 8(mpIKPart) ; lwz 0x1DC(spec) -> +0x14   meType == the IK spec's part type
        //     bl OutputBuffer::GetDeformationOutputInterface ; addi r3,r3,0x3A0
        //     bl BaseEventQueue<DetachedPartNotificationEvent>::AddEventSafe
        // +0x3A0 is mDetachedPartNotificationQueue, exactly where BrnDeformationOutputInterface.h:77
        // already puts it, so the accessor + offset agree with a layout this tree had committed.
        // ⚠️ HONEST ABOUT THE PAYOFF: NOTHING IN THIS TREE READS THAT QUEUE YET (only Construct /
        // Clear / Append touch it). The PS3 consumers are BrnSound -- this is the hook crash audio
        // will hang off. Landing it retires a stub and an invented signature; it does not yet make a
        // sound. And this particular call site is on the hinge path, which has never run (nHinged 0).
        {
            Deformation::DetachedPartNotificationEvent lNotification;
            lNotification.mPointOnA  = mRwBody.GetTransform().wAxis;
            lNotification.mVehicleId = mGlobalVehicleId;
            lNotification.meType     = static_cast<EBodyParts>(mpIKPart->GetPartType());

            lpOutput->GetDeformationOutputInterface()
                    ->mDetachedPartNotificationQueue.AddEventSafe(lNotification);
        }

        return true;   // _restvmx_121(1)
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

        static u32 luTraceCount = 0;

        // *(this+487) = 0 -- the part is no longer dirty for RW.
        mbNeedsWritingIntoRenderware = false;
    }

    // =============================================================================================
    // LOG-ONCE GATES 2026-08-14 (walls leg 4). Declared methods/hooks the newly-mounted family
    // links against whose real bodies are NOT reconstructed yet.
    // ⛔ "ALL are dead on the junkyard path (0 physical parts / 0 hinged joints)" -- STALE as of
    // 2026-08-27. Parts detach now (mi16NumPhysicalParts 0 -> 7 on the player car in the
    // deterministic junkyard crash), so AddToSim, AddContactSpy, PostVehicleUpdate and
    // EmitDetachedPartNotification are ALL ON THE LIVE PATH. Hinged joints are still 0 -- nothing
    // has taken the hinge arm yet -- so the joint-side gates remain untested rather than dead.
    // Reconstruct and DELETE each gate; AddToSim @0x8260AD38 is the one that matters most (it is
    // why a shed panel never moves). See its own banner below.
    // =============================================================================================
    // =============================================================================================
    // AddContactSpy @0x8260B8D8 (519 instructions) -- RECONSTRUCTED 2026-09-06 (contact-spy wave).
    // THE GATE IS GONE.
    //
    // ⭐⭐ WHY IT MATTERED: this is the ONLY producer of the hinged-part contact queue in the whole
    // image. `BaseEventQueue<HingedPartContact>::AddEvent @0x825E50B8` has exactly one xref, and it
    // is the tail of this function; PhysicsModule::StoreContact @0x825A5DB0 -- which fills the
    // race-car (+0x00000), traffic (+0x070A0), physical-car-part (+0x106C0) and prop (+0x167E0)
    // queues -- has no hinged arm at all. So while this was a log-once stub,
    // ContactSpyData::mHingedPartContactQueue was provably empty on every frame of every run, and
    // BrnEffects::EffectsModule::ProcessHingedPartContacts (the consumer that turns grinding
    // hinged-panel contacts into sparks) had nothing to read. Of the three car-contact queues the
    // effects side drains via ProcessCarContactQueues, this was the one with no producer.
    //
    // THE 519 INSTRUCTIONS ARE MOSTLY TRIPWIRE. Eleven rw::math::IsValid / normalise FireAsserts,
    // each building a formatted StrStream message, account for the bulk; the data path is ~60
    // instructions. Per the file-wide convention the asserts are non-gating CGS_ASSERTs.
    //
    // ⛔ TWO GATES, AND HEX-RAYS SHOWS ONLY ONE OF THEM AS CONTROL FLOW:
    //   (1) 0x8260B908..0x8260B920  mAverageCollisionPointPlusNumCollisions.w > 0  -- "this part
    //       took at least one collision this frame" (the w lane IS the running collision count the
    //       running-average accumulator maintains).
    //   (2) 0x8260B928..0x8260B980  |mWorldPenetrationPlusCollisionMagnitude.w| > 1e-4. The `vandc`
    //       against `vslw128 v124,v124` (all-ones shifted left 31 == 0x80000000) is the sign-bit
    //       clear, i.e. fabs. Hex-Rays renders the compare but folds the `beq cr6, loc_8260C0E0`
    //       into the assert block above it, so reading the pseudocode alone loses a real early-out.
    //       Read from the RAW asm.
    //
    // THE PAYLOAD, store for store (record base = var_120, the HingedPartContact the tail appends):
    //   +0   mEntityIdA     EntityId::Set(owner, entityIndex, partIndex) @0x8260B9A0 -- and the
    //                       three arguments come from TWO DIFFERENT members:
    //                         r4 owner       = *(this+0x1D0) >> 24        (mRigidBodyId's owner tag)
    //                         r5 entityIndex = (*(this+0x1D8) >> 10) & 0x3FFF   (mGlobalVehicleId's)
    //                         r6 partIndex   = *(this+0x1D0) & 0x3FF      (mRigidBodyId's)
    //                       ⚠️ Hex-Rays prints `Set(v337, HIBYTE(*(v0+472)), 0, *(v0+472) & 0x3FF)`
    //                       -- it collapses the two members onto +472 and hard-zeroes the middle
    //                       argument. The `ld 0x1D0 ; srdi 32` pair is a big-endian read of the
    //                       FIRST word of the 8-byte mRigidBodyId, which is its packed entity word
    //                       (owner[24..31] | entityIndex[10..23] | partIndex[0..9], per
    //                       BrnBurnoutBodyPartID.h). Taken from the raw asm, by name.
    //   +4   mEntityIdB     0                          (stw r27 @0x8260B9C4, r27 == 0)
    //   +8   mCollisionTagB 0xFFFF8000                 (sth -1 @+8 ; sth -0x8000 @+10) -- the same
    //                       invalid sentinel BaseContact::Construct writes (BrnContactSpyEvents.cpp).
    //   +16  mFrictionStress   linearVelocity + omega x (contactPoint - bodyPos)
    //   +32  mNormalStress     normalise(penetration) * collisionMagnitude
    //   +48  mNormal           normalise(penetration)
    //   +64  mPointOnA         mAverageCollisionPointPlusNumCollisions.xyz
    //   +80  mPointOnB         the SAME point (both stvx128 v125) -- a hinged panel's contact has
    //                          one point, so the console stores it into both slots.
    //   +96  meType            mpIKPart->GetPartType()  (`lwz 0x1DC ; lwz 8 ; lwz 0x1DC` ==
    //                          mpIKPart->mpSpec->mePartType, the spec+476 word GetPartType reads)
    //
    // ⚠️ mFrictionStress CARRIES A VELOCITY, NOT A STRESS. The console stores the contact point's
    // world velocity into the +16 slot that BaseContact names mFrictionStress. That is what the
    // asm does and it is not ours to rename; flagged here so the next reader does not "fix" it.
    //
    // THE VELOCITY CHAIN is the same one AddToSim and TestJointForBreaking already run, down to the
    // +0x10 vptr adjustment: `lwz 0x1E0` (mpDeformableObject), `lwz 0x194C` (its attached vehicle
    // physics), `addi 0x10` (SimpleVehiclePhysics introduces the vtable, so the non-polymorphic
    // ExternalPhysicsBody base sits 16 bytes in), then +0x30/+0x40/+0x50 == wAxis / mLinearVelocity
    // / mAngularVelocity. The cross product is the textbook two-`vpermwi128 0x63` form
    // (`vmulfp128` + `vnmsubfp`, D = B - A*C in IDA's raw D,A,B,C field order).
    //
    // THE NORMALISE is `vmsum3fp128` + `vrsqrtefp` + TWO Newton refines (0x8260BA0C..0x8260BA54),
    // de-optimised to the exact divide per this subsystem's committed convention. ⚠️ Note it has NO
    // vsel zero guard on this path (unlike the glass remap): the 1e-4 magnitude gate above is what
    // keeps a degenerate penetration vector out, and the "Normalise failed" tripwire at :887 is
    // what reports it if one gets through. Reproduced as the console has it -- no guard added.
    // =============================================================================================
    void PhysicalBodyPart::AddContactSpy(BrnPhysics::ContactSpy::ContactSpyData* lpContactSpyData)
    {

        // [DIAG] NOT IN THE X360 BINARY -- see the [spy] banner at the append below. Counters only;
        // no early-out and no store depends on them.
        ++gxSpyCalls;

        // ---- GATE 1: did this part take a collision this frame? (asm 0x8260B90C..0x8260B920) ----
        if ( !(mAverageCollisionPointPlusNumCollisions.GetPlus() > 0.0f) )
        {
            return;
        }
        ++gxSpyGate1;

        // ---- GATE 2: is the collision magnitude non-negligible? (asm 0x8260B934..0x8260B980) ----
        const f32 lfCollisionMagnitude = mWorldPenetrationPlusCollisionMagnitude.GetPlus();
        const __vector4 vMaskOnes = __vspltisw(-1);
        const __vector4 vSignMask = __vslw(vMaskOnes, vMaskOnes);
        const __vector4 vMagnitude = XMVectorReplicate(lfCollisionMagnitude);
        const __vector4 vAbsMagnitude = __vandc(vMagnitude, vSignMask);
        unsigned int luMagnitudeCR = 0;
        __vcmpgtfpR(vAbsMagnitude, XMVectorReplicate(KF_CONTACT_SPY_MIN_COLLISION_MAGNITUDE), &luMagnitudeCR);
        if (!XMComparisonAllTrue(luMagnitudeCR))
            return;
        ++gxSpyGate2;

        BrnPhysics::ContactSpy::HingedPartContact lEvent;

        // ---- the two ids + the sentinel tag (asm 0x8260B984..0x8260BAA0) ----
        // The console calls CgsSceneManager::EntityId::Set(&record, owner, entityIndex, partIndex)
        // @0x8260B9A0. Our contact records carry the PLAIN 32-bit POD `EntityId` from
        // BrnCommonTypes.h (a bare `u32 muValue`), which has no Set, so the same word is packed
        // here from the SAME three extracts the asm feeds that call -- the field geometry is
        // BurnoutBodyPartIDLayout's, the one place this packing is spelled.
        const u32 luOwner       = mRigidBodyId.GetOwner();                 // srwi r4, r11, 24
        const u32 luPartIndex   = mRigidBodyId.GetIKPartIndex();           // clrlwi r6, r11, 22
        const u32 luEntityIndex =                                          // extrwi r5, r10, 14, 8
            (static_cast<u32>(mGlobalVehicleId) >> BurnoutBodyPartIDLayout::KU_ENTITY_INDEX_BASE)
            & ((1u << BurnoutBodyPartIDLayout::KU_NUM_BITS_FOR_ENTITY_NUM) - 1u);

        lEvent.mEntityIdA =
              (luOwner       << BurnoutBodyPartIDLayout::KU_OWNER_BASE)
            | (luEntityIndex << BurnoutBodyPartIDLayout::KU_ENTITY_INDEX_BASE)
            |  luPartIndex;
        lEvent.mEntityIdB = 0u;
        lEvent.mCollisionTagB.Construct(0x8000, 0xFFFF);

        // ---- the contact point's world velocity under the vehicle's rigid motion ----
        // ARTIST 8260B9A4..BA54: the contact and penetration are full
        // four-lane rows; keep their w lanes through cross and normalisation.
        const Vector3 lContactPoint = mAverageCollisionPointPlusNumCollisions.GetVector3();
        const ExternalPhysicsBody& lrVehicleBody = mpDeformableObject->GetVehicleBody();
        const Vector3 lBodyPos = lrVehicleBody.GetTransform().wAxis;
        const Vector3 lBodyLinVel = lrVehicleBody.GetLinearVelocity();
        const Vector3 lBodyAngVel = lrVehicleBody.GetAngularVelocity();
        const __vector4 vContact = lContactPoint.mV;
        const __vector4 vPosition = lBodyPos.mV;
        const __vector4 vLinear = lBodyLinVel.mV;
        const __vector4 vAngular = lBodyAngVel.mV;
        const __vector4 vLever = __vsubfp(vContact, vPosition);
        const __vector4 vProduct = __vmulfp(vAngular, __vpermwi(vLever, 0x63));
        const __vector4 vCross = __vpermwi(__vnmsubfp(__vpermwi(vAngular, 0x63), vLever, vProduct), 0x63);
        const __vector4 vPointVelocity = __vaddfp(vCross, vLinear);

        const __vector4 vPenetration = mWorldPenetrationPlusCollisionMagnitude.mV;
        const __vector4 vPenetrationSq = __vmsum3fp(vPenetration, vPenetration);
        const __vector4 vOne = XMVectorReplicate(1.0f);
        const __vector4 vHalf = XMVectorReplicate(0.5f);
        __vector4 vReciprocal = __vrsqrtefp(vPenetrationSq);
        for (u32 luStep = 0; luStep < 2; ++luStep)
        {
            const __vector4 vSquare = __vmulfp(vReciprocal, vReciprocal);
            const __vector4 vHalfReciprocal = __vmulfp(vReciprocal, vHalf);
            const __vector4 vResidual = __vnmsubfp(vPenetrationSq, vSquare, vOne);
            vReciprocal = __vmaddfp(vHalfReciprocal, vResidual, vReciprocal);
        }
        const __vector4 vNormal = __vmulfp(vPenetration, vReciprocal);
        const __vector4 vNormalStress = __vmulfp(vNormal, vMagnitude);
        const Vector3 lPointVelocity(vPointVelocity);
        const Vector3 lNormal(vNormal);
        const Vector3 lNormalStress(vNormalStress);
        lEvent.mFrictionStress = lPointVelocity;
        lEvent.mNormalStress = lNormalStress;
        lEvent.mNormal = lNormal;
        lEvent.mPointOnA = lContactPoint;
        lEvent.mPointOnB = lContactPoint;
        // ⚠️ FLAGGED ENUM FORK, NOT A CONVERSION THE CONSOLE DOES. `lwz 0x1DC ; lwz 8 ; lwz 0x1DC`
        // is one 32-bit word copied straight into the record; there is no conversion in the asm.
        // The cast exists only because this tree carries TWO declarations of the same DWARF enum:
        // Deformation::EBodyParts (BrnIKBodyPart.h, what GetPartType returns) and
        // ContactSpy::EBodyParts (BrnContactSpyEvents.h, what the record's meType is typed as,
        // whose own comment says it was "Recovered from BrnIKBodyPart.h"). Both are `: s32` with
        // the same E_BODY_PART_NONE == -1, so the value is identical. NOT unified here on purpose:
        // ContactSpy::EBodyParts also types PhysicalCarPartContact::meType, which the effects lane
        // is actively writing consumers against -- retyping it belongs in a wave that owns both
        // sides. Reported rather than reached across. [[odr-forks-link-silently]]
        lEvent.meType          = static_cast<BrnPhysics::ContactSpy::EBodyParts>(mpIKPart->GetPartType());

        // ---- the eleven finiteness / normalise tripwires (asm :887..:898) ----
        // Non-gating, exactly as the console's BeginAssert/FireAssert/EndAssert triples: execution
        // continues past a failure. The console's :887 message is built from the raw penetration
        // vector and the :898 one additionally prints the normal stress, the normal and the
        // collision magnitude; the formatted-message construction has no observable side effect,
        // so each is modelled as the plain predicate it gates.
        const __vector4 vNormalSq = __vmsum3fp(vNormal, vNormal);
        __vector4 vNormalReciprocal = __vrsqrtefp(vNormalSq);
        for (u32 luStep = 0; luStep < 2; ++luStep)
        {
            const __vector4 vSquare = __vmulfp(vNormalReciprocal, vNormalReciprocal);
            const __vector4 vHalfReciprocal = __vmulfp(vNormalReciprocal, vHalf);
            const __vector4 vResidual = __vnmsubfp(vNormalSq, vSquare, vOne);
            vNormalReciprocal = __vmaddfp(vHalfReciprocal, vResidual, vNormalReciprocal);
        }
        const __vector4 vZero = XMVectorZero();
        const __vector4 vNormalLength = __vsel(__vmulfp(vNormalSq, vNormalReciprocal), vZero,
                                                __vcmpeqfp(vZero, vNormalSq));
        const __vector4 vNormalError = __vandc(__vsubfp(vNormalLength, vOne), vSignMask);
        unsigned int luNormalCR = 0;
        __vcmpgtfpR(vNormalError, XMVectorReplicate(KF_CONTACT_SPY_NORMALISE_TOLERANCE), &luNormalCR);
        CGS_ASSERT(!XMComparisonAllTrue(luNormalCR), "Normalise failed for hinged body part normal");
        CGS_ASSERT(rw::math::vpu::IsValid(lPointVelocity), "rw::math::IsValid( lContactPointVelocity )");
        CGS_ASSERT(rw::math::vpu::IsValid(lNormal),        "rw::math::IsValid( lNormal )");
        CGS_ASSERT(rw::math::vpu::IsValid(lEvent.mNormalStress), "rw::math::IsValid( lNormalStress )");
        CGS_ASSERT(rw::math::vpu::IsValid(lContactPoint),  "rw::math::IsValid( lContactPoint )");

        // ---- append (asm 0x8260C0C4: AddEvent(contactSpyData + 0x151E0, &record)) ----
        // ⚠️ BY NAME, NOT BY THE CONSOLE OFFSET. +0x151E0 is mHingedPartContactQueue's seat on the
        // 32-bit console; on this host every widened pointer above it moves that seat, so the raw
        // offset would land inside a neighbouring queue -- the same x64-widening ghost that cost
        // this subsystem the GlassState +15920 queue write and the PhysicalWheel +0x9C frozen bit.
        lpContactSpyData->AddContact(lEvent);

        // ---------------------------------------------------------------------------------------
        // [DIAG] NOT IN THE X360 BINARY. BRN_DEFORM_TRACE=1 only. Read-only.
        //
        // VOLUME IS BOUNDED BY CONSTRUCTION, which matters here more than usual: this runs once per
        // still-joined part per frame, so an unbounded row would be ~50 x 60 x 240 = 720k lines and
        // would starve the harness the way the rivals assert storm does. So: the first
        // KU_SPY_DETAIL_ROWS appends print in full, and after that only a rolling summary every
        // KU_SPY_SUMMARY_EVERY appends.
        //
        // THE THREE GATE COUNTERS ARE THE POINT. "appended 0" alone cannot distinguish (a) the
        // function is never called, (b) no joined part ever takes a collision, (c) collisions
        // happen but every magnitude is under 1e-4. calls/gate1/gate2/appended separates all four
        // states, and the row prints even when every counter is zero, so an unarmed probe is
        // distinguishable from an armed one that saw nothing. DELETE-WHEN banked.
        ++gxSpyAppended;
    }

    // =============================================================================================
    // AddToSim @0x8260AD38 (310) -- RECONSTRUCTED 2026-08-27 (detach-2 wave). THE GATE IS GONE.
    //
    // WHAT THE GATE THAT STOOD HERE SAID, AND WHY IT WAS THE HEADLINE BLOCKER: "NONE OF THAT IS
    // RECONSTRUCTED. The InAddRigidBody event layout, the fat-box inertia and the sim-side consumer
    // are all absent, so a detached part is NEVER SIMULATED on this build: it does not fall, tumble
    // or bounce." Two of those three claims were STALE and the third was a name search failing:
    //   * the event layout is fully gated in CgsPhysicsSimulationIO_Events.h (InAddRigidBody stride
    //     192 + NewRigidBody's six offsets, X360-attested off ProcessAddRigidBodyQueue @0x828A2708);
    //   * the sim-side consumer is BODIED AND LIVE -- ProcessAddRigidBodyQueue drains it and
    //     PhysicsSimulationModule::AddActiveBodiesToOutputQueue @0x828A6CC8 echoes every ACTIVE
    //     body back as an OutUpdateRigidBody;
    //   * the fat-box inertia was COMMITTED THE WHOLE TIME at vendor/renderware/physics/
    //     FatBoxInertia.cpp -- it simply had no declaration in any header and was not in the bat,
    //     so no caller could reach it. [[unnamed-sub-bodies-and-env-faults]].
    // Nothing here needed reconstructing from scratch; it needed a producer written against parts
    // that already existed.
    //
    // ---- THE RECORD, OFFSET BY OFFSET (record base == var_130 == the pointer handed to AddEvent) -
    // Every console offset below is matched to the member a committed static_assert already pins,
    // so none of this is an offset cast. (NewRigidBody sits at InAddRigidBody+0x10 and Inertia at
    // NewRigidBody+0x60, so Inertia+0x18 == record+0x88 and so on.)
    //   +0x00 mID                              `ld 0x1D0(this)` @0x8260AD80 -> `std` @0x8260ADA4
    //   +0x10..+0x40 mRigidBody.mTransform     lvx128 this+0/+0x10/+0x20/+0x30 -> four stvx128
    //   +0x50 mRigidBody.mVelocity             `stvx128 v127` (v1 == lInitialLinearVelocity)
    //   +0x60 mRigidBody.mAngularVelocity      `stvx128 v126` (v2 == lInitialAngularVelocity)
    //   +0x70 mInertia.mInvTens                `stvx128 v11`  @0x8260AF04
    //   +0x80 mInertia.mInvMass                `stfs` @0x8260AE18   = 1.0f / kfPartMass
    //   +0x84 mInertia.mSpherical              `stfs` (the 1/min(x,y,z) SetInverseInertia tail)
    //   +0x88 mInertia.mMaxVelocity            `stfs` @0x8260AE0C   = kfPartMaxLinearVelocity
    //   +0x8C mInertia.mMaxOmega               `stfs` @0x8260AE00   = kfPartMaxAngularVelocity
    //   +0x90 mInertia.mLinearDrag             `stfs` @0x8260ADF4   = kfPartLinearDrag
    //   +0x94 mInertia.mAngularDrag            `stfs` @0x8260ADE8   = kfPartAngularDrag
    //   +0xA0 mRigidBody.mbSpy                 `li r10,1 ; stb`     -- TRUE (props store 0 here)
    //   +0xB0 meState                          `li r10,4 ; stw`     == rw::physics::ACTIVE_BODY
    //
    // THE MAX-VELOCITY PAIR IS **UNCROSSED** HERE, and that is worth recording because the
    // PropManager pair is not. PropManager_wQ2_04.cpp carries a measured, deliberately-unresolved
    // cross-wiring (KF_PROP_MAX_ANGULAR_VEL -> +0x18, the LINEAR clamp). This site stores
    // kfPartMaxLinearVelocity into +0x88 (mMaxVelocity, the linear clamp) and
    // kfPartMaxAngularVelocity into +0x8C (mMaxOmega). IT DOES NOT SETTLE THE PROP QUESTION and
    // is not used to: both part constants are 30.0, so this site cannot discriminate the two VALUES.
    // What it does corroborate is the OFFSET -> MEMBER map (+0x18 linear, +0x1C angular), which is
    // the half of the prop puzzle that was already twice-attested. Left as a datum, not a verdict.
    //
    // ---- THE TRANSFORM IS **READ**, NOT WRITTEN, BY THE CONSOLE ------------------------------
    // MEASURED AND FLAGGED. The console loads the four transform rows from `this+0..0x30` -- the
    // embedded body's own pose -- and never stores a transform; the only stores it makes back into
    // the part are `stvx128 v127, this+0x40` (mLinearVelocity) and `stvx128 v126, this+0x50`
    // (mAngularVelocity). That is because the console's Prepare @0x82626700 DOES pose the body: it
    // writes all four rows of this+0..0x30 twice (0x82626924..0x82626938 and again at
    // 0x82626964..0x82626978, around CalcBoundingBox), from the graphics-transform x vehicle-frame
    // compose. THE PREVIOUS WAVE'S BANNER SAID "PhysicalBodyPart::Prepare never gives the
    // embedded body a pose" -- that is true of THIS TREE'S Prepare, which models the compose as
    // `mRwBody.SetTransform(lBBoxOrientation)` with the caller now passing identity, and it is FALSE
    // of the console. Corrected there too.
    // ✅ RETIRED 2026-09-05 (hinge-geometry wave): Prepare's compose IS reconstructed, so the
    // compensating `mRwBody.SetTransform(lVehicleTransform)` this body used to open with is DELETED
    // and the pose is READ exactly as the console reads it. The panel now enters the sim at its own
    // centre of mass on the bodywork instead of at the car's origin, which also puts its collision
    // box where the panel is. lVehicleTransform is retained as the console's argument (it is on the
    // ABI, and TestJointForBreaking/RemoveJointAndAddToSim pass the part's own pose through it) but
    // this body does not consume it -- exactly as the asm does not.
    //
    // ---- THE INERTIA CHAIN -------------------------------------------------------------------
    //   extents = CalculateAABBExtents()                       (bodied, this file)
    //   ComputeFatBoxInertia(extents.x/.y/.z, margin=flt_82001CC0=0.0, &lInertia)
    //   lInertia = lInertia * kfPartMass * splat(kfPartInertiaMultiplier) + KV_PART_INERTIA_FLOOR
    //   -- THE vmaddfp OPERAND ORDER IS DECODED, NOT ASSUMED. IDA prints the raw field order
    //      (vD, vA, vB, vC) and the operation is vD = vA*vC + vB; the word at 0x8260AEE0 is
    //      0x100C6AAE -> vD=v0 vA=v12(fatBox*mass) vB=v13(the floor) vC=v10(splat(multiplier)).
    //      CALIBRATION CONTROL: the same decoder on 0x8260FCB0 (0x118A62EE) inside
    //      HandleContactWithLeanProp yields vA=v10 vB=v12 vC=v11 == `v*m + F*dt`, which is exactly
    //      what this tree's committed ExternalPhysicsBody::GetLinearMomentum banner says that site
    //      computes. Method calibrated against a result the tree already holds.
    //   inverseInertia = per-axis 1.0f/lInertia  ; Inertia::SetInverseInertia(inverseInertia)
    //   mRwBody.SetInverseInertia(diag(inverseInertia))        (the three this+0x70/0x80/0x90 rows)
    // The "Bad inertia: " / " Bounding box half dimensions: " assert (BrnPhysicalBodyPart.cpp:548)
    // is a NON-GATING tripwire and fires when NO lane of |inertia| exceeds stru_8208F620 lane 0
    // (== 1.1920929e-07, FLT_EPSILON, byte-read from the image) -- i.e. it catches a DEGENERATE
    // inertia, not a large one. CR6 bit 2 ("none true") is the bit the asm tests.
    // =============================================================================================
    void PhysicalBodyPart::AddToSim(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                    const Matrix44Affine& lVehicleTransform,
                                    Vector3 lInitialLinearVelocity, Vector3 lInitialAngularVelocity)
    {
        // The console never stores a transform here -- Prepare (and thereafter UpdateJoint / the sim)
        // owns the pose. The argument stays on the signature because the console's does.
        (void)lVehicleTransform;

        CgsPhysics::PhysicsSimulationIO::InAddRigidBody lAddBodyEvent;

        // +0x00. `ld r10, 0x1D0(r30)` -- the part's packed BurnoutBodyPartID IS its RigidBodyId.
        lAddBodyEvent.mID = mRigidBodyId.GetBaseRigidBodyID();

        // +0x10..+0x40 -- the four rows the console lvx128's from this+0/0x10/0x20/0x30.
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mTransform = mRwBody.GetTransform();

        // +0x50 / +0x60 -- the two velocity arguments, straight through (v127 = v1, v126 = v2).
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mVelocity        = lInitialLinearVelocity;
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mAngularVelocity = lInitialAngularVelocity;

        // +0x80/+0x88/+0x8C/+0x90/+0x94 -- the five scalar tuning fields.
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mInertia.SetInverseMass(1.0f / kfPartMass);
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mInertia.SetMaxLinearVelocity(kfPartMaxLinearVelocity);
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mInertia.SetMaxAngularVelocity(kfPartMaxAngularVelocity);
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mInertia.SetLinearDrag(kfPartLinearDrag);
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mInertia.SetAngularDrag(kfPartAngularDrag);

        // +0xA0 `stb 1` -- TRUE here (the prop producers store 0). The sim's spy flag.
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mbSpy = true;
        // +0xB0 `stw 4`.
        lAddBodyEvent.meState = rw::physics::ACTIVE_BODY;

        // ---- the fat-box inertia --------------------------------------------------------------
        // The console seeds the out-vector with (1,1,1,0) before the call (three `stfs f31` of the
        // 1.0 it already holds plus a `stw 0`); ComputeFatBoxInertia overwrites all four lanes, so
        // the seed is dead. Reproduced because it is a real store, not because it is load-bearing.
        Vector3 lInertia(1.0f, 1.0f, 1.0f);
        const Vector3 lAABBHalfExtents = CalculateAABBExtents();
        rw::physics::ComputeFatBoxInertia(lAABBHalfExtents.mV.x, lAABBHalfExtents.mV.y,
                                         lAABBHalfExtents.mV.z, KF_PART_FAT_BOX_MARGIN, lInertia);
        const __vector4 vMassScaled = __vmulfp(lInertia.mV, XMVectorReplicate(kfPartMass));
        lInertia.mV = __vmaddfp(vMassScaled, XMVectorReplicate(kfPartInertiaMultiplier),
                                KV_PART_INERTIA_FLOOR.mV);
        const __vector4 vOnes = __vspltisw(-1);
        const __vector4 vSign = __vslw(vOnes, vOnes);
        const __vector4 vAbs = __vandc(lInertia.mV, vSign);
        const __vector4 vChecked = __vrlimi(vAbs, vAbs, 1, 1);
        unsigned int luInertiaCR = 0;
        __vcmpgtfpR(vChecked, XMVectorReplicate(KF_INERTIA_DEGENERATE_EPSILON), &luInertiaCR);
        CGS_ASSERT_AT(XMComparisonAnyTrue(luInertiaCR), "Bad inertia: ", CGS_ARTIST_BRNPHYSICALBODYPART_FILE, 548);

        const f32 lfX = 1.0f / lInertia.mV.x;
        const f32 lfY = 1.0f / lInertia.mV.y;
        const f32 lfZ = 1.0f / lInertia.mV.z;
        CGS_ALIGN(16) static const u32 kauInversePermute[4] = { 0x00010203u, 0x14151617u, 0x00010203u, 0x00010203u };
        const __vector4 vXY = __vperm(XMVectorReplicate(lfX), XMVectorReplicate(lfY), __lvx(kauInversePermute, 0));
        const Vector3 lInverseInertia(__vrlimi(vXY, XMVectorReplicate(lfZ), 2, 0));

        // +0x70 mInvTens and +0x84 mSpherical == 1/min(x,y,z) -- Inertia::SetInverseInertia exactly.
        lAddBodyEvent.mRigidBody.GetObjectPointer()->mInertia.SetInverseInertia(lInverseInertia);

        // this+0x70/+0x80/+0x90 -- the body's own LOCAL inverse-inertia tensor, built as the
        // diagonal of the same reciprocal vector (gIVector/(0,1,0,0)/(0,0,1,0) each vrlimi128'd
        // with one lane of v11). mWorldInverseInertia (+0xA0) is deliberately NOT rebuilt --
        // the asm makes no store there. See ExternalPhysicsBody::SetInverseInertia's banner.
        {
            Matrix33 lLocalInverseInertia;
            lLocalInverseInertia.xAxis.mV = __vrlimi(XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f), lInverseInertia.mV, 8, 0);
            lLocalInverseInertia.yAxis.mV = __vrlimi(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), lInverseInertia.mV, 4, 0);
            lLocalInverseInertia.zAxis.mV = __vrlimi(XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f), lInverseInertia.mV, 2, 0);
            mRwBody.SetInverseInertia(&lLocalInverseInertia);
        }

        // this+0x40 / this+0x50 -- the two velocity stores the asm makes back into the part.
        mRwBody.SetLinearVelocity(lInitialLinearVelocity);
        mRwBody.SetAngularVelocity(lInitialAngularVelocity);

        // 0x8260AF3C `bl CgsPhysics::PhysicsSimulationIO::InputBuffer::GetAddRigidBodyQueue` then
        // `bl BaseEventQueue<InAddRigidBody>::AddEvent @0x825A3000`.
        lpSimInput->GetAddRigidBodyQueue()->AddEvent(lAddBodyEvent);

        // [DIAG] NOT IN THE X360 BINARY. The win-condition witness for this wave, at the site and
        // after the event is built, printing the values that decide whether the part can move at
        // all: a non-ACTIVE state or a zero/NaN inverse mass means it is in the sim and inert.
    }

    void PhysicalBodyPart::PostVehicleUpdate()
    {
        // ARTIST 0x825BA91C..0x825BA9D4: transform the part by the owner's
        // previous-to-current transform delta, then clear both contact accumulators.
        const Matrix44Affine lDelta = mpDeformableObject->GetVehiclePhysics()->GetTransformDelta();
        const Matrix44Affine lTransform = mRwBody.GetTransform() * lDelta;
        mWorldPenetrationPlusCollisionMagnitude.SetZero();
        mAverageCollisionPointPlusNumCollisions.SetZero();
        mRwBody.SetTransform(lTransform);
        static u32 luTraceCount = 0;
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
