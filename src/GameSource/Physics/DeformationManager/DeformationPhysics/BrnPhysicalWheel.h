#pragma once

// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.h
//
// BrnPhysics::Deformation::PhysicalWheel -- the physics/simulation side of ONE detached
// wheel of a vehicle. It is the small sibling of PhysicalBodyPart: a wheel that has
// popped off the car and is now a free externally-simulated cylinder the deformation
// system keeps in the scene. Unlike a body part it has no joint model (wheels detach
// outright, they do not bend), so PhysicalWheel is a much leaner type -- it caches its
// render transform, its cylinder dimensions (radius + half-height), its linear velocity,
// and its packed wheel id, plus the frozen/in-scene flags.
//
// This is a LAYOUT-FIRST FROZEN HEADER: full DWARF member layout + every method
// declaration, NO function bodies (other agents author BrnPhysicalWheel.cpp). Member
// order/types and the method set are DWARF-authoritative
// (references/DecFIGS/dwarfdump/.../DeformationPhysics/BrnPhysicalWheel.h, the
// PhysicalWheel struct @ BrnPhysicalWheel.h:121). Each member carries its DWARF line.
//
// X360 ARTIST.XEX (big-endian) layout; pointers are 32-bit there, members pinned BY
// NAME + SEQUENCE here. GROW additively.
// ============================================================================

#include "types.hpp"           // u8, u16, s32, f32
#include "GameSource/Physics/BrnTriangleCacheConstants.h"   // KI_DETACHED_WHEEL_CACHE_START_INDEX
#include "BrnCommonTypes.h"    // Vector3, Matrix44Affine, VecFloat, EntityId
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnBurnoutBodyPartID.h" // BurnoutWheelBodyID (embedded BY VALUE)
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"                       // CgsSceneManager::VolumeInstanceId (returned BY VALUE)
#include "GameShared/GameClasses/SceneManager/CgsVolumeId.h"                               // CgsSceneManager::VolumeId (returned BY VALUE)

// ---- forward declarations (cross-TU types referenced only by pointer/reference) ----
// class-key FIXED 2026-08-27 (detach-3): Cylinder is a struct in CgsCylinder.h:44 -- ?AV vs ?AU.
#include "GameShared/GameClasses/Geometric/Primitives/CgsCylinder.h"   // CgsGeometric::Cylinder (GetCylinder)

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    struct InSceneUpdateInterface;   // scene add/remove interface
}
}

namespace CgsPhysics
{
namespace PhysicsSimulationIO
{
    class OutUpdateRigidBody;   // the per-frame rigid-body update event Update consumes (CgsPhysicsSimulationModuleIO.h:356; `class` on X360, see CgsPhysicsSimulationIO_Events.h)
    struct InputBuffer;   // ⚠ class-key fixed 2026-08-06 (struct per CgsPhysicsSimulationModuleIO.h:43)               // sim-input event buffer (Release/AddToSim)
}
}

namespace BrnPhysics
{
namespace Deformation
{
    class PhysicalWheel
    {
    public:
        // ----- lifecycle -----------------------------------------------------------------

        // BrnPhysicalWheel.h:125. Zero/identity-initialise the wheel (cylinder buffer + flags).
        void Construct();

        // BrnPhysicalWheel.h:132. Bind the detached wheel: its packed id, cylinder radius +
        // half-height, and its initial render transform.
        void Prepare(BurnoutWheelBodyID lWheelBodyId, f32 lfRadius, f32 lfHalfHeight,
                     Matrix44Affine::InParam lRenderTransform);

        // BrnPhysicalWheel.h:137. Tear down: remove from the sim + scene.
        void Release(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                     CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInput);

        // ----- transforms ----------------------------------------------------------------

        // BrnPhysicalWheel.h:140. The cached render-space transform (DWARF returns
        // const rw::math::vpu::Matrix44Affine*).
        const Matrix44Affine* GetRenderTransform() const { return &mRenderTransform; }   // (inlined walls leg 4)

        // BrnPhysicalWheel.h:143. The rigid-body transform (DWARF returns
        // const rw::math::vpu::Matrix44Affine&).
        const Matrix44Affine& GetRigidBodyTransform() const;

        // ----- per-frame update ----------------------------------------------------------

        // BrnPhysicalWheel.h:147. Apply a post-physics rigid-body update event, republishing the
        // transform to the scene (and adding/removing from the scene as the frozen flag flips).
        // (DWARF arg2 type: OutputBuffer::SceneInputInterface* == InSceneUpdateInterface*.)
        void Update(const CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody* lpUpdateEvent,
                    CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // BrnPhysicalWheel.h:151. Force the rigid-body transform and republish to the scene.
        void SetRigidBodyTransform(Matrix44Affine::InParam lTransform,
                                   CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // ----- identity ------------------------------------------------------------------

        // BrnPhysicalWheel.h:154. This wheel's scene-entity id (from mWheelBodyId). ARTIST expands it in
        // DetachedWheelManager::RemoveVehicleWheels (0x82629AD0..0x82629AD8: the id's high word).
        CgsSceneManager::EntityId GetEntityId() const { return mWheelBodyId.GetEntityId(); }

        // BrnPhysicalWheel.h:157. The packed wheel-body id.
        BurnoutWheelBodyID GetWheelBodyId() const { return mWheelBodyId; }   // (inlined walls leg 4)

        // ----- scene membership ----------------------------------------------------------

        // BrnPhysicalWheel.h:160. Add the wheel's collision volume instance to the scene.
        void AddToScene(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInput);

        // BrnPhysicalWheel.h:163. Remove it from the scene.
        void RemoveFromScene(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInput);

        // ----- simulation ----------------------------------------------------------------

        // BrnPhysicalWheel.h:169. Register the wheel as a free rigid body in the physics sim,
        // seeding world transform + linear/angular velocity.
        void AddToSim(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput, Matrix44Affine::InParam lTransform,
                      Vector3 lLinearVelocity, Vector3 lAngularVelocity);

        // BrnPhysicalWheel.h:172. The wheel's current linear velocity (mLinearVelocity).
        Vector3 GetLinearVelocity() const { return mLinearVelocity; }   // (inlined walls leg 4: the cached member)

        // ----- scene ids / pool ----------------------------------------------------------

        // BrnPhysicalWheel.h:175. The packed scene volume-instance id of this wheel.
        // ⭐ INLINE 2026-08-06 (bridge de-facade wave): no out-of-line emission exists --
        // DeformationManager::FixupWheelVehicleContact @0x825A0F80 `ld`s the whole 8-byte
        // packed record at wheel+0x70 (mWheelBodyId) as the volume-instance id. The host
        // repacks the three fields in the console's byte order (entity word = high dword).
        CgsSceneManager::VolumeInstanceId GetVolumeInstanceId() const
        {
            CgsSceneManager::VolumeInstanceId lVolumeInstanceId = static_cast<u64>(GetWheelBodyId().GetBaseRigidBodyID());
            return lVolumeInstanceId;
        }

        // BrnPhysicalWheel.h:178. This wheel's slot index inside its pool.
        // INLINE 2026-08-27 (detach-3 wave): declared since 2026-08-06 and BODYLESS, which is an
        // LNK2019 the moment anything calls it -- DoDetachedWheelWorldContactGeneration now does.
        // There is no out-of-line X360 emission: every site reads the handle inline
        // (`ld 0x70(wheel) ; clrlwi r,r,24` at 0x82609A4C and 0x82609A1C -- the LOW byte of the
        // 8-byte packed id, i.e. mWheelBodyId.muSubB's low byte). Identical shape to the committed
        // PhysicalBodyPart::GetPoolIndex, which reads `ld 0x1D0(part) ; clrlwi 24`.
        u8 GetPoolIndex() const { return static_cast<u8>(mWheelBodyId.GetPartPoolIndex()); }

        // BrnPhysicalWheel.h:182. The triangle-cache slot this wheel's collision mesh occupies.
        // INLINE for the same reason; base 123 (`addi r30, r11, 0x7B` @0x8260995C), the SAME base
        // AddToScene stamps into its InEventAddToCache and RemoveFromScene drops. The body-part
        // twin's base is 73 -- the two pools occupy disjoint cache-slot ranges.
        u16 GetTriangleCacheSlot() const
        {
            return KI_DETACHED_WHEEL_CACHE_START_INDEX + GetPoolIndex();
        }

        // ----- queries / geometry --------------------------------------------------------

        // BrnPhysicalWheel.h:186. Whether the wheel is frozen (settled, sim disabled).
        // ⭐ INLINE 2026-08-06 (big-five #2): no out-of-line X360 emission -- the one console
        // consumer (BridgeContactsToSimulation via DetachedWheelManager::GetWheel) reads the
        // byte at wheel+128 directly, i.e. the inlined accessor.
        bool IsFrozen() const { return mbFrozen; }

        // BrnPhysicalWheel.h:191. Write the wheel's world collision cylinder out.
        void GetCylinder(CgsGeometric::Cylinder& lCylinderOut) const
        {
            Matrix44Affine lTransform;
            // One statement (PS3 line :402): the four rows through SetRow, matrix44affine_type_inline.h:349.
            lTransform.Set(-mRenderTransform.GetZ(), mRenderTransform.GetY(), mRenderTransform.GetX(), mRenderTransform.GetW());
            lCylinderOut.Set(lTransform, mfRadius, mfHalfHeight);
        }

        // BrnPhysicalWheel.h:194. Whether the wheel's volume instance is currently in the scene.
        bool IsAddedToScene() const { return mbAddedToScene; }   // (inlined walls leg 4)

        // BrnPhysicalWheel.h:198. The wheel radius (mfRadius).
        f32 GetRadius() const { return mfRadius; }   // (inlined walls leg 4)

    private:
        // BrnPhysicalWheel.h:206 (the unity CU's :342). The packed scene volume id (shared collision volume):
        // DWARF's locals liVehicleIndex / liPartIndex (int8_t, :345 / :346) and liVolumeIndex (int16_t, :347),
        // the same pack as PhysicalBodyPart::GetVolumeId (ARTIST 0x825E8274..0x825E82A0).
        CgsSceneManager::VolumeId GetVolumeId() const
        {
            CgsSceneManager::VolumeId lVolumeId;
            const s8 liVehicleIndex = static_cast<s8>(mWheelBodyId.GetEntityId().GetEntityIndex());   // :345
            const s8 liPartIndex = static_cast<s8>(mWheelBodyId.GetEntityId().GetPartIndex());        // :346
            const s16 liVolumeIndex = static_cast<s16>((liVehicleIndex << 8) | liPartIndex);          // :347
            lVolumeId.Set(mWheelBodyId.GetEntityId().GetOwner(), liVolumeIndex);
            return lVolumeId;
        }

        // ----- members (DWARF-authoritative order + types) -------------------------------
        //
        // NOTE: maCylinderInitialiseBuffer (DWARF BrnPhysicalWheel.h:202, `extern char[96]`) is a
        // file-scope STATIC scratch buffer, NOT an instance member -- omitted here, lives in .cpp.

        Matrix44Affine     mRenderTransform;        // BrnPhysicalWheel.h:208 -- cached render-space transform
        Vector3            mComOffset;              // BrnPhysicalWheel.h:209 -- centre-of-mass offset
        Vector3            mBoundingBoxDimensions;  // BrnPhysicalWheel.h:210 -- bbox extents
        Vector3            mLinearVelocity;         // BrnPhysicalWheel.h:211 -- last linear velocity
        BurnoutWheelBodyID mWheelBodyId;            // BrnPhysicalWheel.h:212 -- packed wheel handle / scene id
        f32                mfHalfHeight;            // BrnPhysicalWheel.h:213 -- cylinder half-height
        f32                mfRadius;                // BrnPhysicalWheel.h:214 -- cylinder radius
        bool               mbFrozen;                // BrnPhysicalWheel.h:215 -- sim frozen / settled
        bool               mbAddedToScene;          // BrnPhysicalWheel.h:216 -- volume instance is in the scene
    };
}
}
