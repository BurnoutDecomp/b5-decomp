#pragma once

// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool.h
//
// BrnPhysics::Deformation::PhysicalBodyPartPool -- the fixed-capacity pool of detached
// deformable body parts. It owns a flat array of 50 PhysicalBodyPart slots plus a 50-bit
// "used" set, hands out free slots (CreatePart) and returns them (RemovePart), and drives
// the whole collection each frame: pushing post-physics rigid-body updates out to the
// scene (UpdatePart), trickling one bounding-box recompute per frame (UpdateABoundingBox),
// adding pending parts to the scene (AddPartsToScene), writing transforms into RenderWare
// (UpdateRWBodies), resolving the still-joined parts' contacts (UpdateJoinedParts), and
// emitting the detached-part render/position events (OutputEvents).
//
// This is a LAYOUT-FIRST FROZEN HEADER: full DWARF member layout + every method
// declaration, NO function bodies (other agents author BrnPhysicalBodyPartPool.cpp).
// Member order/types and the method set are DWARF-authoritative
// (references/DecFIGS/dwarfdump/.../DeformationPhysics/BrnPhysicalBodyPartPool.h, the
// PhysicalBodyPartPool struct @ BrnPhysicalBodyPartPool.h:58). Each member carries its line.
//
// The pool owns PhysicalBodyPart (and the sibling PhysicalWheel pool lives alongside this
// family), so this header MAY include BrnPhysicalBodyPart.h / BrnPhysicalWheel.h (all three
// are authored together). X360 ARTIST.XEX (big-endian) layout; members pinned BY NAME +
// SEQUENCE. GROW additively.
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"           // s32, u8, u16, u32, f32
#include "BrnCommonTypes.h"    // Vector3, Matrix44Affine, VecFloat, EntityId, RigidBodyId
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.h"  // PhysicalBodyPart (array element, BY VALUE)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.h"     // PhysicalWheel (sibling detached-wheel type)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                                 // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"              // the ONE PotentialContact record (80 bytes) -- see the alias below

// ---- forward declarations (cross-TU types referenced only by pointer/reference) ----
namespace CgsSceneManager
{
namespace SceneManagerIO
{
    struct InSceneUpdateInterface;   // scene add/remove interface (RemovePart)
}
}

namespace CgsPhysics
{
namespace PhysicsSimulationIO
{
    class OutUpdateRigidBody;   // the per-frame rigid-body update event UpdatePart takes (CgsPhysicsSimulationModuleIO.h:356; `class` on X360, see CgsPhysicsSimulationIO_Events.h)
    struct InputBuffer;   // ⚠ class-key fixed 2026-08-06 (struct per CgsPhysicsSimulationModuleIO.h:43)               // sim-input buffer (CreatePart/RemovePart/UpdateRWBodies)
}
}

// The REAL contact-spy aggregate UpdateJoinedParts forwards per-part (see BrnPhysicalBodyPart.h).
namespace BrnPhysics { namespace ContactSpy { struct ContactSpyData; } }

namespace BrnPhysics
{
namespace Deformation
{
    // DWARF BrnPhysicalBodyPartPool.h:34: a plain `float32_t` namespace-scope variable (no `extern` in the dump: internal
    // linkage, defined in the header). ARTIST has ONE object, at 0x82FB7E14 (.bss), read by UpdateRWBodies and registered by the
    // debug component (0x82623B70): both sit in BrnPhysicsUnity2, which is why a header static is a single shared variable.
    static f32 KF_PART_EXTRA_GRAVITY = 0.0f;

    // ⛔⛔ 2026-09-05 (hinge-geometry wave): THE MINIMAL FORK THAT STOOD HERE IS RETIRED, AND IT
    // WAS AN OUT-OF-BOUNDS WRITE-SITE SELECTOR THE MOMENT THE HINGE PATH WOKE UP.
    // It was a 48-byte stand-in -- `{u64 muVolumeInstanceIdA; u32 muVolumeInstanceIdB;
    // s32 muPartIndex; u8 maOpaque[28];}` -- whose own banner said "field offsets are SEMANTIC,
    // not byte-exact ... deferred to whichever TU eventually homes the full PotentialContact".
    // That TU LANDED (GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h), and
    // meanwhile the fork's `muPartIndex` sat at byte +12 while the console reads the destination
    // slot at byte +64. Byte +12 of the real record is a float lane of mPointOnA, so
    // `maParts[liPartIndex]` was subscripted with a float bit pattern: an ACCESS VIOLATION on the
    // first frame a hinged panel ever generated a contact (measured, run jgeo_A1 --
    // PhysicalBodyPart::AddContact under UpdateJoinedParts, reading 0x00007FF8'9ABE59E0).
    // The record type is settled by the console's own copy loop: UpdateJoinedParts' car arm at
    // 0x8260D734..0x8260D74C copies `li r9, 0xA` == TEN DOUBLEWORDS == 80 bytes, which is
    // sizeof(CgsSceneManager::SceneManagerIO::PotentialContact) exactly, and then reads +0x30
    // (muVolumeInstanceIdA), +0x40 (muPolyTagA, bounded against 50) and +0x20 (mNormal) out of
    // the copy. The fork's stride of 48 also mis-addressed every element after the first.
    // ⇒ the deformation-side name is now an ALIAS of the one real record. Do not re-fork it.
    typedef CgsSceneManager::SceneManagerIO::PotentialContact PotentialContact;
}

namespace PhysicsModuleIO
{
    struct PotentialContactInterface;   // BrnPhysicsModuleIO_PotentialContactInterface.h
}

namespace Deformation
{
    // Already forward-declared by BrnPhysicalBodyPart.h (re-stated here for local clarity):
    struct IKBodyPart;                // static IK rig spec (CreatePart arg). Owned by BrnIKBodyPart.h.
    class DeformableObject;          // owning deformable model (CreatePart arg). Owned by BrnDeformableObject.h.

    // ⭐ THE FORK IS RETIRED 2026-09-06 (contact-spy wave). This was a PHANTOM
    // Deformation::ContactSpyData sharing only a name with the real
    // BrnPhysics::ContactSpy::ContactSpyData; see the full note in BrnPhysicalBodyPart.h.
    // The real type is forward-declared above the namespace.

    // The two deformation output sinks OutputEvents fills (detached-part render events +
    // current-position events). Homed under DeformationManager/SharedIO. FLAG: forward-declared
    // (referenced by pointer only).
    class DeformationOutputInterface;
    // ⚠️ class-key matters to the MSVC mangling: the real type is a STRUCT
    // (BrnDeformationOutputInterface.h) -- a `class` fwd here made OutputEvents' definition and
    // its callers mangle to two different symbols (found by the link, 2026-08-24).
    struct DeformationOutputInterfaceForEntityModules;

    class PhysicalBodyPartPool
    {
    public:
        // Pool capacity -- 50 detached parts (the BitArray<50u> width and the maParts extent;
        // the X360 asserts liPartIndex < KU_MAX_DETACHED_PARTS == 50).
        static const u32 KU_MAX_DETACHED_PARTS = 50;

        // ----- lifecycle -----------------------------------------------------------------

        // BrnPhysicalBodyPartPool.h:62. Construct every part slot and clear the used-set.
        void Construct();

        // ----- slot allocation -----------------------------------------------------------

        // BrnPhysicalBodyPartPool.h:76. Allocate + prepare a free part slot for a newly detached
        // body part (binds its deformable model, IK spec, ids, transforms, and seed velocities),
        // registering it with the sim. Returns the part, or null if the pool is full.
        PhysicalBodyPart* CreatePart(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                     u16 lu16IKPartIndex, const DeformableObject* lpDeformableObject,
                                     RigidBodyId lRigidBodyId, CgsSceneManager::EntityId lGlobalVehicleId, s32 liMeshIndex,
                                     const IKBodyPart* lpIKPart, Matrix44Affine::InParam lGraphicsTransform,
                                     Matrix44Affine::InParam lVehicleTransform, Vector3 lLinearVelocity,
                                     Vector3 lAngularVelocity);

        // BrnPhysicalBodyPartPool.h:82. Release the part in slot lu8Index back to the pool,
        // tearing down its sim/scene presence.
        void RemovePart(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInput,
                        u8 lu8Index);

        // ----- queries / accessors -------------------------------------------------------

        // BrnPhysicalBodyPartPool.h:85. The number of slots (pool capacity).
        s32 GetSize();

        // BrnPhysicalBodyPartPool.h:89 / :93. The part in a given slot (const + mutable).
        const PhysicalBodyPart* GetPart(s16 li16Index) const;
        PhysicalBodyPart*       GetPart(s16 li16Index);

        // ⭐ ADDED 2026-09-23 (crash parity G24-D2). A slot BY NAME with none of GetPart's
        // tripwires (range / mUsedParts.IsBitSet): the console's one unconditional reach into a
        // pool slot from outside is ProcessAddDeformationModelEvents' raw row store (0x82644DDC),
        // which lands on slot 0 whether or not that slot is in use. Header-only, no storage.
        PhysicalBodyPart& GetPartSlot(s16 li16Index) { return maParts[li16Index]; }

        // ----- per-frame drivers ---------------------------------------------------------

        // BrnPhysicalBodyPartPool.h:98. Apply one post-physics rigid-body update event to the
        // matching part, republishing its transform to the scene.
        // (DWARF arg2 type: OutputBuffer::SceneInputInterface* == InSceneUpdateInterface*.)
        void UpdatePart(const CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody* lpUpdateEvent,
                        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // BrnPhysicalBodyPartPool.h:102. Recompute ONE used part's bounding box this frame,
        // round-robining via miLastUpdatedBoundingBox to amortise the cost.
        // ⚠️ 2026-09-07: this said "recompute + REPUBLISH" and there is no republish -- the body
        // (@0x8260CC88, and DecFIGS PS3 @0x7517A8) never reads lpSceneInterface on any path, and
        // the PhysicalBodyPart::UpdateBoundingBox it calls takes only `this`. See the .cpp banner.
        void UpdateABoundingBox(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // BrnPhysicalBodyPartPool.h:106. Add any parts pending scene insertion to the scene.
        void AddPartsToScene(CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // BrnPhysicalBodyPartPool.h:111. Write every used part's transform into RenderWare.
        void UpdateRWBodies(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput, VecFloat lvfTimeStep);

        // BrnPhysicalBodyPartPool.h:117. Resolve the still-joined parts: pull the per-part
        // potential contacts from the contact interface, accumulate them (PhysicalBodyPart::
        // AddContact), integrate each active joint, and forward to the contact spy.
        void UpdateJoinedParts(const PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface,
                               BrnPhysics::ContactSpy::ContactSpyData* lpContactSpyData, VecFloat lvfTimeStep);

        // BrnPhysicalBodyPartPool.h:120. Whether the given slot index is currently in use.
        bool IsPartIndexUsed(s32 liIndex);

        // ⭐ ADDED 2026-08-27 (detached-part collision wave). The live part COUNT, i.e. the pool
        // byte at console +0x60EC that CreatePart increments and RemovePart decrements
        // (BrnPhysicalBodyPartPool_Remove.cpp:35 already names that offset). It is the LOOP BOUND
        // DetachedPartManager::UpdateTriangleCache @0x8260E1F8 walks to -- `lbz r11, 0x60EC(r25)`
        // at 0x8260E23C and 0x8260E39C -- and that manager's `this` IS this pool (mPartPool is the
        // manager's one member, at +0), so the console reads the byte inline with no accessor.
        // A public documented accessor over the same byte, following this subsystem's established
        // GetContactVolumeInstanceId / GetHandlingBodyIdHighByte precedent: no friendship, no raw
        // offsets, no layout change (statics and inlines add no storage).
        u8 GetNumDetachedParts() const { return mu8NumDetachedParts; }

        // BrnPhysicalBodyPartPool.h:126. Emit the detached-part render + current-position events
        // for every used part into the two deformation output interfaces.
        void OutputEvents(DeformationOutputInterfaceForEntityModules* lpOutputForEntityModules,
                          DeformationOutputInterface* lpOutput) const;

    private:
        // ----- members (DWARF-authoritative order + types) -------------------------------

        PhysicalBodyPart                     maParts[KU_MAX_DETACHED_PARTS]; // BrnPhysicalBodyPartPool.h:132 -- the 50 part slots
        CgsContainers::BitArray<KU_MAX_DETACHED_PARTS> mUsedParts;           // BrnPhysicalBodyPartPool.h:133 -- which slots are in use
        s32                                  miLastUpdatedBoundingBox;       // BrnPhysicalBodyPartPool.h:134 -- bbox round-robin cursor
        u8                                   mu8NumDetachedParts;            // BrnPhysicalBodyPartPool.h:135 -- count of live parts
    };
}
}

#ifndef CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE
#define CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnPhysicalBodyPartPool.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Deformation {
    inline const PhysicalBodyPart* PhysicalBodyPartPool::GetPart(s16 li16Index) const
    {
        const u32 luIndex = static_cast<u32>(li16Index);
        CGS_ASSERT_AT(static_cast<s32>(li16Index) < static_cast<s32>(KU_MAX_DETACHED_PARTS),
                      "liPartIndex < (int32_t)KU_MAX_DETACHED_PARTS", CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE, 176);
        CGS_ASSERT_AT(mUsedParts.IsBitSet(luIndex), "mUsedParts.IsBitSet( liPartIndex )", CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE, 177);
        return &maParts[luIndex];
    }
}}


namespace BrnPhysics { namespace Deformation {
    inline PhysicalBodyPart* PhysicalBodyPartPool::GetPart(s16 li16Index)
    {
        CGS_ASSERT_STREAM_AT(li16Index < static_cast<s32>(KU_MAX_DETACHED_PARTS),
                             "Part index out of range: " << li16Index << "\n",
                             CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE, 162);
        const u32 luIndex = static_cast<u32>(li16Index);
        CGS_ASSERT_AT(mUsedParts.IsBitSet(luIndex), "mUsedParts.IsBitSet( liPartIndex )", CGS_ARTIST_BRNPHYSICALBODYPARTPOOL_H_FILE, 163);
        return &maParts[luIndex];
    }
}}
