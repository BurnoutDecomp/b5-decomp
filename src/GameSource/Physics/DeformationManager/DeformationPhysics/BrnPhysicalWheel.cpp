#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.h"

#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"   // InSceneUpdateInterface::SetVolumeInstanceTransform (pulls in CgsSceneManager::EntityId)
#include "vendor/renderware/collision/CylinderVolume.hpp"   // rw::collision::CylinderVolume (AddToScene's volume)
#include "rw/rwcore_structs.h"                              // rw::Resource (the Initialize slot record)
#include "GameShared/GameClasses/Geometric/Primitives/CgsCylinder.h"   // CgsGeometric::Cylinder (GetCylinder out-param)
#include "rw/physics/rigidbody.h"                           // rw::physics::ACTIVE_BODY (AddForCollision's body state)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"    // InputBuffer::GetAddRigidBodyQueue (AddToSim)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"   // InAddRigidBody / NewRigidBody (AddToSim)
#include "rw/physics/inertia.h"                                             // rw::physics::Inertia setters (AddToSim)
#include "rw/math/vpu/matrix44affine_operation.h"                          // TransformVector

// ============================================================================
// BrnPhysics::Deformation::PhysicalWheel -- per-frame body for the lean detached-wheel
// sibling of PhysicalBodyPart. Reconstructed store-for-store from the X360 ARTIST asm:
//
//   SetRigidBodyTransform @ 0x825E81C0  -- force the cached render transform from a rigid-body
//                                          transform (rotating the COM offset back out of the
//                                          translation) and republish it to the scene.
//   Update                @ 0x826156A0  -- consume one post-physics OutUpdateRigidBody event:
//                                          cache the linear velocity + frozen flag, then either
//                                          remove-from-scene (just-frozen) or push the new
//                                          rigid-body transform + add-to-scene (still live).
//
// X360 LAYOUT NOTE (offset authority): the X360 image uses 32-bit pointers, so the asm indexes
// the wheel's members by raw byte offset. They map onto the frozen-header members as:
//   +0   mRenderTransform   (Matrix44Affine, 64 bytes: xAxis@0, yAxis@16, zAxis@32, wAxis@48)
//   +64  mComOffset         (Vector3)
//   +80  mBoundingBoxDimensions (Vector3)
//   +96  mLinearVelocity    (Vector3)
//   +112 mWheelBodyId       (BurnoutWheelBodyID: muEntityWord@112 u32, muSubA@116 u16, muSubB@118 u16)
//   +120 mfHalfHeight       +124 mfRadius
//   +128 mbFrozen           +129 mbAddedToScene
//
// The OutUpdateRigidBody event passed to Update is owned by an un-homed sim-output TU (it is only
// forward-declared in the frozen header). The asm therefore touches it through raw byte offsets;
// they are reproduced here via pointer arithmetic, which is store-for-store faithful to the X360
// control flow (same branches, same strides, same field reads). The event byte offsets the asm
// uses (proven by this function's loads):
//   +32   the rigid-body translation row (-> render wAxis source)
//   +48   the new linear velocity (-> mLinearVelocity)
//   +80   the rigid-body basis xAxis row
//   +96   the rigid-body basis yAxis row
//   +112  the rigid-body basis zAxis row
//   +156  the flag byte; bit 1 (mask 0x2) == "wheel is now frozen / settled"
//
// MODELLED-vs-asm: in SetRigidBodyTransform the asm forms the COM-rotated translation with a
// scrambled-looking vmulfp128/vmaddfp triple (Hex-Rays leaves the FMA operand order noisy); the
// real operation is the standard 3-axis weighted sum xAxis*com.x + yAxis*com.y + zAxis*com.z
// (the COM offset rotated into world space by the transform's basis), subtracted from the
// translation row. It is written here in that readable form.
//
// SCENE-PUBLISH ARG: the asm calls SetVolumeInstanceTransform(*(this+112), *(this+116), this) --
// the same de-inlining the sibling PhysicalBodyPart::SetRigidBodyTransform shows as
// SetVolumeInstanceTransform(HIDWORD(v11), v11, v16). The committed interface signature
// SetVolumeInstanceTransform(CgsSceneManager::EntityId, const Matrix44Affine&) pins the meaning:
// arg1 is the entity word (the high dword, this+112 == mWheelBodyId.muEntityWord); the second
// Hex-Rays operand (*(this+116), the id's low dword) is the 64-bit-register-pair decoding
// artifact; the transform ref is &mRenderTransform (this+0). No header grow needed here -- the
// interface declaration was already added by the PhysicalBodyPart slice.
//
// Callers (X360 xref): Update <- DetachedWheelManager::UpdatePostPhysics;
//                      SetRigidBodyTransform <- PhysicalWheel::Update.
// ============================================================================

namespace BrnPhysics
{
namespace Deformation
{
    // ----- maCylinderInitialiseBuffer (DWARF BrnPhysicalWheel.h:202, `extern char[96]`) -----------
    //
    // ⭐ RE-DESCRIBED 2026-08-27 (detached-part collision wave). The banner that stood here called
    // this "the wheel's cylinder-initialisation scratch buffer ... shared by the lifecycle/geometry
    // methods (Construct / GetCylinder)". It is not scratch and neither of those touches it: it is
    // X360 0x82FB7C90, and it is the memory block PhysicalWheel::AddToScene @0x8260C540 -- its ONLY
    // referrer in the entire export set -- placement-news one rw::collision::CylinderVolume into.
    //
    // SIZE 96, MEASURED: the X360 lays three of these volume-initialise statics end to end with an
    // exact 96-byte stride (0x82FB7C30 the body-part box / 0x82FB7C90 THIS ONE / 0x82FB7CF0
    // VehicleManager's box), and the CylinderVolume record's own static_asserts put its last member
    // muFlags at +0x5C. See BrnPhysicalBodyPart_Remove.cpp's twin banner for the full three-way
    // reading and for why the 128 that appears in this chain is the CONSUMER's over-read
    // (AddDynamicVolume block-copies a fixed 128-byte volume image out of whatever pointer it is
    // handed) and not the constructed object's size. Do NOT widen the array; the neighbour those
    // extra 32 bytes land in is modelled explicitly instead.
    //
    // ⚠️ ALIGNMENT: `alignas(16)` matches the console's .data placement and does not change sizeof
    // (96 is already a multiple of 16), so no offset, stride or layout anywhere moves.
    namespace
    {
        struct CylinderInitialiseStorage
        {
            CGS_ALIGN(16) char maCylinderInitialiseBuffer[96];  // DWARF BrnPhysicalWheel.h:202
            char maConsoleNeighbourTail[32];                  // NOT a source member -- see above
        };
        CylinderInitialiseStorage gCylinderInitialiseStorage = {};

        // ---- AddToScene's literal inputs (X360-attested; the body-part twin's are identical
        //      except for the cache-slot base and the entity radius) --------------------------------
        const u8  KU8_WHEEL_VOLUME_TYPE_FLAG        = 4u;   // li r6, 4  @0x8260C5C0
        const u32 KU_WHEEL_SCENE_ENTITY_TYPE_FLAG   = 4u;   // li r5, 4  @0x8260C64C
        const s32 KI_CULLING_GROUP_DETACHED_WHEEL   = 9;    // li r8, 9  @0x8260C68C / li r5,9 @0x8260C75C
        const f32 KF_WHEEL_CACHE_SPHERE_PADDING     = 1.0f; // flt_82001C98, byte-verified elsewhere

        // The VOLUME key both PhysicalWheel::AddToScene (@0x8260C604..0x8260C62C) and
        // RemoveFromScene (@0x825E8274..0x825E82A0) build from the wheel handle's entity word is the
        // DWARF member PhysicalWheel::GetVolumeId (BrnPhysicalWheel.h:342..:347), which both call.
    }

    // ----- (the OutUpdateRigidBody byte-offset table that used to sit here was RETIRED 2026-09-02:
    //        Update reads the homed CgsPhysics event by name; see its banner for the console offsets
    //        and the x64 ghost the table hid.) --------------------------------------------------

    // X360 @ 0x825E81C0. Force the cached render transform from a rigid-body transform and, if the
    // wheel is currently in the scene, republish it.
    //
    // The basis rows copy straight across (rigid-body == render orientation). The translation is the
    // rigid-body translation with the wheel's centre-of-mass offset rotated back out of it:
    //     mRenderTransform.wAxis = lTransform.wAxis
    //                            - ( lTransform.xAxis*mComOffset.x
    //                              + lTransform.yAxis*mComOffset.y
    //                              + lTransform.zAxis*mComOffset.z )
    // which re-expresses the COM-centred physics origin as the mesh origin the renderer wants.
    void PhysicalWheel::SetRigidBodyTransform(Matrix44Affine::InParam lTransform,
                                              CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        mRenderTransform = lTransform;
        mRenderTransform.Pos() -= rw::math::vpu::TransformVector(mComOffset, lTransform);

        if ( mbAddedToScene )
        {
            lpSceneInterface->SetVolumeInstanceTransform(GetVolumeInstanceId(), mRenderTransform);
        }
    }

    // X360 @ 0x826156A0. Apply one post-physics rigid-body update event.
    //
    // Caches the event's frozen flag + linear velocity, then forks on the frozen bit:
    //   frozen  : if the wheel is in the scene, remove it (it has settled, sim is done).
    //   live    : reassemble the rigid-body transform from the event's basis/translation rows,
    //             push it through SetRigidBodyTransform, and add the wheel to the scene if it is
    //             not in it yet.
    // ⛔⛔ CORRECTED 2026-09-02 (deform close-out wave) -- an x64-WIDENING GHOST, measured. The
    // console reads the frozen bit as `lwz r11, 0x9C(event) ; extrwi r11, r11, 1, 30` @0x826156B4
    // == bit 1 (FROZEN_BODY) of the RigidBody's mState, which the CONSOLE packs into mIsplt.w at
    // RigidBody+0x8C (event+0x9C). This body used to dereference that console byte offset on the
    // PC event -- but the PC rw::physics::RigidBody PROMOTES mState to its own member after the
    // eleven registers (rigidbody.h:292), so event+0x9C on the PC is mIsplt.w == unused padding
    // == 0, and mbFrozen could never become true. MEASURED (run wheelw_r3, the first wheel ever
    // to detach on this build): the wheel rolled 12 m and settled at (3166.17, -3.96, -2015.12),
    // the sim put its body to sleep, DoDetachedWheelWorldContactGeneration (which skips on
    // IsFrozen, like the console) kept generating wheel-vs-world pairs for a sleeping body, and
    // PhysicsSimulationModule::ProcessAddContactQueue's "Rigid Body A: " both-asleep tripwire
    // (CgsPhysicsSimulationModule.cpp:1302) fired 839,983 times in one run and starved the
    // harness. Same shape as PhysicalBodyPart::Update, which already reads the state BY NAME.
    // Every field is read by name now; the event is the CgsPhysics OutUpdateRigidBody the header declares.
    void PhysicalWheel::Update(const CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody* lpUpdateEvent,
                               CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        // 0x826156B4  lwz 0x9C(event) ; extrwi 1,30 ; stb 0x80(this)  -- FROZEN_BODY (bit 1) of mState.
        mbFrozen = (lpUpdateEvent->mRigidBody.GetState() & rw::physics::FROZEN_BODY) != 0;

        // 0x826156D4  lvx128 v0, event, 0x30 ; stvx128 this+0x60  -- the body's linear velocity (mVel).
        mLinearVelocity = lpUpdateEvent->mRigidBody.GetLinearVelocity();

        if ( !mbFrozen )
        {
            // 0x826156F8..0x82615724: the basis rows (event+0x50/+0x60/+0x70 == mRi/mUp/mAt) and
            // the translation (event+0x20 == mCom) staged on the stack -- RigidBody::GetTransform.
            SetRigidBodyTransform(lpUpdateEvent->mRigidBody.GetTransform(), lpSceneInterface);

            // if ( !mbAddedToScene ) add the wheel's volume instance to the scene.
            if ( !mbAddedToScene )
            {
                AddToScene(lpSceneInterface);
            }
        }
        else
        {
            // Just settled: drop it out of the scene if it is currently in it.
            if ( mbAddedToScene )
            {
                RemoveFromScene(lpSceneInterface);
            }
        }
    }

    // =============================================================================================
    // RemoveFromScene @ 0x825E8258 (43 instructions) -- ⭐ LANDED 2026-08-27, replacing the
    // log-once gate. The exact twin of PhysicalBodyPart::RemoveFromScene @0x825E7818, with the
    // wheel's own +0x7B cache-slot base. Every id comes from the ONE `ld r29, 0x70(r30)`:
    //   RemoveForCollision  (r4 = r29, the WHOLE 64-bit handle)
    //   RemoveVolumeInstance(r4 = r29, the WHOLE 64-bit handle)
    //   RemoveVolume        (r4 = r27, the repacked volume word)
    //   RemoveEntity        (r4 = r28, the `srdi`-extracted entity word; r5 = 0)
    //   mRemoveFromCacheQueue.AddEvent{ slot = (handle & 0xFF) + 0x7B }   (scene + 0xC77E0)
    //   mbAddedToScene = 0
    // ⚠️ CALL ORDER DIFFERS from the body part's (the wheel removes the entity LAST, the part
    // FIRST) -- transcribed as the asm has it, not made uniform.
    // =============================================================================================
    void PhysicalWheel::RemoveFromScene(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInput)
    {
        const CgsSceneManager::VolumeInstanceId lVolumeInstanceID = GetVolumeInstanceId();   // h:317
        const CgsSceneManager::VolumeId lVolumeId = GetVolumeId();                           // h:318

        lpSceneInput->RemoveForCollision(lVolumeInstanceID);                       // mr r4, r29
        lpSceneInput->RemoveVolumeInstance(lVolumeInstanceID);                     // mr r4, r29
        lpSceneInput->RemoveVolume(lVolumeId);                                     // mr r4, r27
        lpSceneInput->RemoveEntity(lVolumeInstanceID.GetEntityId(), 0u);           // mr r4, r28 ; li r5,0

        CgsSceneManager::TriangleCacheManagerIO::InEventRemoveFromCache lRemoveEvent;
        lRemoveEvent.miCacheSlot = GetTriangleCacheSlot();
        lpSceneInput->mRemoveFromCacheQueue.AddEvent(lRemoveEvent);

        mbAddedToScene = false;   // stb 0 -> wheel+0x81
    }

    // =============================================================================================
    // AddToScene @ 0x8260C540 (157 instructions) -- THE DETACHED WHEEL'S SCENE REGISTRATION.
    // ⭐ LANDED 2026-08-27 (detached-part collision wave), replacing the log-once gate. Structurally
    // identical to the body-part twin @0x8260A938 -- same six posts, same order, same culling group
    // 9, same ACTIVE_BODY / E_DO_NOT_ADD_TO_CACHE_MANAGER pair, same zero collision padding -- with
    // four wheel-specific differences, all measured:
    //
    //   * the volume is a CYLINDER, not a box:
    //       CylinderVolume::Initialize(slot, f1 = mfRadius (+0x7C), f2 = mfHalfHeight (+0x78),
    //                                  f3 = 0.0f)                                    @0x8260C59C
    //   * only frame rows 0 and 2 are overwritten afterwards, to { 0,0,-1,0 } and { 1,0,0,0 }
    //     (rows 1 and 3 keep Initialize's +Y basis and zero centre)                  @0x8260C5EC..FC
    //   * AddEntity's bounding radius is mfHalfHeight + mfRadius (`fadds f1, f0, f13`, NOT a
    //     rodata constant -- the body part uses the flt_82098EF4 literal instead)    @0x8260C650
    //   * the triangle-cache slot base is 0x7B (123), and the cache sphere radius is the wheel's
    //     RAW mfRadius + 1.0 (the body part uses GetSphereRadius())                  @0x8260C77C
    //
    // The volume instance and the scene entity are both keyed off the SAME `ld r11, 0x70(r31)`
    // wheel handle, and the AddVolumeInstance transform argument is `mr r6, r31` -- the wheel
    // pointer itself, i.e. &mRenderTransform, which is the class's first member.
    //
    // =============================================================================================
    void PhysicalWheel::AddToScene(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInput)
    {
        // The static buffer goes in resource word 0, which CylinderVolume::Initialize reads.
        rw::Resource lResource;
        lResource.m_baseResources[0] = gCylinderInitialiseStorage.maCylinderInitialiseBuffer;

        rw::collision::CylinderVolume* lpCylinder = rw::collision::CylinderVolume::Initialize(lResource, mfRadius, mfHalfHeight, 0.0f);

        // The cylinder's axis is its Z, the wheel's is X. Rows 1 and 3 keep the initialised values.
        Matrix44Affine* lpVolTrans = &lpCylinder->mTransform;
        lpVolTrans->xAxis = Vector3(0.0f, 0.0f, -1.0f);
        lpVolTrans->zAxis = Vector3(1.0f, 0.0f, 0.0f);

        CgsSceneManager::VolumeId lVolumeId = GetVolumeId();
        lpSceneInput->AddDynamicVolume(lVolumeId, lpCylinder, KU8_WHEEL_VOLUME_TYPE_FLAG);

        CgsSceneManager::VolumeInstanceId lVolumeInstanceID = GetVolumeInstanceId();
        lpSceneInput->AddEntity(lVolumeInstanceID.GetEntityId(), KU_WHEEL_SCENE_ENTITY_TYPE_FLAG,
                                mRenderTransform.wAxis, mfHalfHeight + mfRadius);
        lpSceneInput->AddVolumeInstance(lVolumeInstanceID, lVolumeId, mRenderTransform);
        lpSceneInput->AddForCollision(lVolumeInstanceID,
            static_cast<CgsSceneManager::SceneManagerIO::InEventAddForCollision::CullingGroup>(KI_CULLING_GROUP_DETACHED_WHEEL),
            rw::physics::ACTIVE_BODY, Vector3(0.0f, 0.0f, 0.0f), CgsSceneManager::SceneManagerIO::E_DO_NOT_ADD_TO_CACHE_MANAGER);
        lpSceneInput->SetVolumeInstanceCullingGroup(lVolumeInstanceID, KI_CULLING_GROUP_DETACHED_WHEEL);
        lpSceneInput->AddCachedObject(GetTriangleCacheSlot(), mfRadius + KF_WHEEL_CACHE_SPHERE_PADDING);

        mbAddedToScene = true;
    }

    // ==============================================================================================
    // GetCylinder -- BrnPhysicalWheel.h:191, DECLARED here since 2026-08-06 and BODYLESS until now.
    //
    // ⭐ 2026-08-27 (detach-3 wave). There is NO standalone X360 symbol for this: the console folds
    // it into its one caller, DeformableObject::DoDetachedWheelWorldContactGeneration @0x82609878,
    // where the expansion is unmistakable (0x826099xx, the block between the TriangleList validation
    // and the AddPrimitive(Cylinder*) call):
    //     lvx128 v13, r0,  wheel        ; row 0 of mRenderTransform
    //     lvx128 v12, wheel+0x10        ; row 1
    //     lvx128 v10, wheel+0x20        ; row 2
    //     lvx128 v11, wheel+0x30        ; row 3 (translation)
    //     vspltisw v0,-1 ; vslw v0,v0,v0 ; vxor v0, v10, v0     ; row 2 NEGATED (the 0x80000000 splat)
    //     stvx128 v0  -> cyl+0x00       ; -row2
    //     stvx128 v12 -> cyl+0x10       ;  row1
    //     stvx128 v13 -> cyl+0x20       ;  row0
    //     stvx128 v11 -> cyl+0x30       ;  row3
    //     lfs/stfs wheel+0x7C -> cyl+0x40 ; mfRadius
    //     lfs/stfs wheel+0x78 -> cyl+0x44 ; mfHalfHeight
    // So the collision cylinder's local frame is the wheel's render frame turned a quarter turn
    // about Y -- basis (-at, up, right) -- which puts the cylinder's own axis (its X row) along the
    // wheel's SPIN axis. That is the same quarter-turn AddToScene bakes into the shared
    // CylinderVolume's frame rows 0 and 2 above; the two agree, which is the cross-check that this
    // de-inlining is the real GetCylinder and not a local scratch build.
    //
    // ⚠️ mfLength takes mfHalfHeight VERBATIM -- the console does not double it. Not "corrected":
    // the tyre is as wide as the console makes it, and inventing a 2x here would be exactly the
    // "our code is better than the console's" defect this project treats as a bug report.
    // ==============================================================================================
    void PhysicalWheel::GetCylinder(CgsGeometric::Cylinder& lCylinderOut) const
    {
        Matrix44Affine lCylinderTransform;
        // The vxor sign-flip is a full 16-byte lane operation on the console -- all four lanes,
        // w included -- so it is spelled that way here rather than as a Vector3 negate.
        const __vector4 vAllBits = __vspltisw(-1);
        lCylinderTransform.xAxis = __vxor(mRenderTransform.zAxis.mV, __vslw(vAllBits, vAllBits));
        lCylinderTransform.yAxis   =  mRenderTransform.yAxis;     // row 1 <- render row 1
        lCylinderTransform.zAxis   =  mRenderTransform.xAxis;     // row 2 <- render row 0
        lCylinderTransform.wAxis   =  mRenderTransform.wAxis;     // row 3 <- render row 3

        lCylinderOut.Set(lCylinderTransform, mfRadius, mfHalfHeight);
    }

    // ==============================================================================================
    // Prepare (DWARF BrnPhysicalWheel.h:132 / .cpp) -- no standalone X360 emission: the console
    // inlines it into DetachedWheelManager::DetachWheel @0x8260E8FC..0x8260E930, seven stores on
    // the 144-byte record:
    //   std   r7,  0x70(wheel)      mWheelBodyId       (the packed id Set just built)
    //   stvx128 x4 0x00..0x30       mRenderTransform   (the four rows off the lRenderTransform ptr)
    //   stfs  f30, 0x78(wheel)      mfHalfHeight       (f30 == f1 == lfHalfHeight)
    //   stfs  f29, 0x7C(wheel)      mfRadius           (f29 == f2 == lfRadius)
    //   stb   0,   0x80 / 0x81      mbFrozen / mbAddedToScene
    //   stvx128 zero, 0x60(wheel)   mLinearVelocity
    // mComOffset (+0x40) and mBoundingBoxDimensions (+0x50) are NOT written here.
    // ==============================================================================================
    void PhysicalWheel::Prepare(BurnoutWheelBodyID lWheelBodyId, f32 lfRadius, f32 lfHalfHeight,
                                Matrix44Affine::InParam lRenderTransform)
    {
        mWheelBodyId     = lWheelBodyId;
        mRenderTransform = lRenderTransform;
        mfHalfHeight     = lfHalfHeight;
        mfRadius         = lfRadius;
        mbFrozen         = false;
        mbAddedToScene   = false;
        mLinearVelocity = __vspltisw(0);
    }

    // ==============================================================================================
    // File-scope constants of BrnPhysicalWheel.cpp (DWARF :116-:119, names verbatim). All four are
    // .bss dyn-init splats on the X360 (unk_82FB9610 / unk_82FB9640 / unk_82FB9510 / unk_82FB9710
    // read 0 in the image BY DEFINITION); their thunks are export holes, lifted from the raw image:
    //   0x82C5DDF0  lfs flt_82004A20 -> unk_82FB9610   0x41200000 = 10.0        kvfMass
    //   0x82C5DE18  lfs flt_82094724 -> unk_82FB9640   0x3DAAAAAB = 1/12        kvfOneOverTwelve
    //   0x82C5DE40  lfs flt_8208F834 -> unk_82FB9510   0x3E800000 = 0.25        kvfOneOverFour
    //   0x82C5DE68  lfs flt_82020A90 -> unk_82FB9710   0x3F7AE148 = 0.98        kvfInnerRadiusProportion
    // ==============================================================================================
    static const VecFloat kvfMass                  (10.0f);                              // :116
    static const VecFloat kvfOneOverTwelve         (0.0833333358f); // :117
    static const VecFloat kvfOneOverFour           (0.25f);                              // :118
    static const VecFloat kvfInnerRadiusProportion (0.98f);                              // :119

    // ==============================================================================================
    // AddToSim @ 0x8260C7B8 (156 insns) -- bodied 2026-09-02 (deform close-out wave). Register the
    // detached wheel as a free rigid body: a HOLLOW cylinder (tube) about the car's x axis, inner
    // radius = kvfInnerRadiusProportion * mfRadius. X360, store for store (event at r1+0x90):
    //   lvfOuterRadiusSquared = r*r                     (lfs 0x7C ; fmuls)
    //   lvfInnerRadius        = kvfInnerRadiusProportion * splat(r)      (vmulfp128 v11)
    //   lvfInnerRadiusSquared + outer: vmaddfp v10 = v11*v11 + v8(r*r)   (radii sum, "A")
    //   lvfHeightSquared      = (2*hh) * (2*hh)          (vcfsx(2) twice, vmulfp128)
    //   axial      I_x  = (0.5 * kvfMass) * A                            (v12)
    //   transverse I_yz = (kvfOneOverTwelve*kvfMass)*h^2 + (kvfOneOverFour*kvfMass)*A   (v13)
    //     == the tube formulas 1/2 m (r1^2+r2^2) and 1/12 m (3(r1^2+r2^2) + h^2)
    //   +0x70 inverse inertia = (1/I_x, 1/I_yz, 1/I_yz, 0)   (vrefp + two Newton steps per lane,
    //     assembled by vrlimi128 8 / 4 / 2 into the {r,0,0,0} scratch -> exact reciprocals here)
    //   +0x84 spherical = 1 / min(the three inverse lanes)   (two fcmpu/fmr picks, fdivs 1.0/min)
    //     -- Inertia::SetInverseInertia maintains exactly that (see inertia.h), so one call
    //   +0x00 mID        = mWheelBodyId (ld 0x70)
    //   +0x10..+0x40     = mRenderTransform (lvx128 this+0/0x10/0x20/0x30) -- NOT the matrix
    //                      argument: lVehicleTransform is never read by the body (dead param)
    //   +0x50 / +0x60    = v1 / v2 (the two velocity args)
    //   +0x80 inv mass   = flt_82004014 = 0.1     (mass 10 == kvfMass)
    //   +0x88 / +0x8C    = flt_82092BC4 = 60.0 max linear, flt_82004A20 = 10.0 max angular
    //   +0x90 / +0x94    = flt_82013F90 = 0.001 linear + angular drag
    //   +0xA0 spy        = 1 ; +0xB0 state = 4 (ACTIVE_BODY)
    //   GetAddRigidBodyQueue(simIn)->AddEvent(&event)   (0x8260CA0C / 0x8260CA14)
    // ==============================================================================================
    void PhysicalWheel::AddToSim(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput, Matrix44Affine::InParam lVehicleTransform,
                                 Vector3::InParam lInitialLinearVelocity, Vector3::InParam lInitialAngularVelocity)
    {
        CgsPhysics::PhysicsSimulationIO::InAddRigidBody lAddRigidBodyEvent;

        // A tube about its own axis: the inner radius is a fixed proportion of the outer one.
        VecFloat lvfHeightSquared      = (rw::math::vpu::GetVecFloat_Two() * mfHalfHeight) * (rw::math::vpu::GetVecFloat_Two() * mfHalfHeight);
        VecFloat lvfOuterRadiusSquared = mfRadius * mfRadius;
        VecFloat lvfInnerRadius        = kvfInnerRadiusProportion * mfRadius;
        VecFloat lvfInnerRadiusSquared = lvfInnerRadius * lvfInnerRadius;
        VecFloat lvfRadiusTerm         = lvfInnerRadiusSquared + lvfOuterRadiusSquared;

        lAddRigidBodyEvent.mID     = mWheelBodyId.GetBaseRigidBodyID();
        lAddRigidBodyEvent.meState = rw::physics::ACTIVE_BODY;
        CgsPhysics::NewRigidBody* lpRigidBody = lAddRigidBodyEvent.mRigidBody.GetObjectPointer();

        Vector3 lCylInert;
        lCylInert.GetX() = rw::math::vpu::GetVecFloat_One() / (rw::math::vpu::GetVecFloat_Half() * kvfMass * lvfRadiusTerm);
        lCylInert.GetY() = rw::math::vpu::GetVecFloat_One() / (kvfOneOverTwelve * kvfMass * lvfHeightSquared + kvfOneOverFour * kvfMass * lvfRadiusTerm);
        lCylInert.GetZ() = rw::math::vpu::GetVecFloat_One() / (kvfOneOverTwelve * kvfMass * lvfHeightSquared + kvfOneOverFour * kvfMass * lvfRadiusTerm);

        // The vehicle's transform is not read: the wheel starts from its own render transform (0x8260C8B4..0x8260C9CC).
        lpRigidBody->mTransform       = mRenderTransform;
        lpRigidBody->mAngularVelocity = lInitialAngularVelocity;
        lpRigidBody->mVelocity        = lInitialLinearVelocity;
        lpRigidBody->mbSpy            = true;
        lpRigidBody->mInertia.SetAngularDrag(0.001f);          // 0x82013F90
        lpRigidBody->mInertia.SetLinearDrag(0.001f /* 0x82013F90 */);
        lpRigidBody->mInertia.SetMaxAngularVelocity(10.0f);    // 0x82004A20
        lpRigidBody->mInertia.SetMaxLinearVelocity(60.0f);     // 0x82092BC4
        lpRigidBody->mInertia.SetInverseInertia(lCylInert);
        lpRigidBody->mInertia.SetInverseMass(0.1f);            // 0x82004014

        lpSimInput->GetAddRigidBodyQueue()->AddEvent(lAddRigidBodyEvent);
    }

}
}
