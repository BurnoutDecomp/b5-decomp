#pragma once

// ============================================================================
// GameSource/Physics/DeformationManager/BrnDeformationManager.h
//
// BrnPhysics::Deformation::DeformationManager -- the per-frame deformation
// ORCHESTRATOR. It is the singleton-ish manager (one per PhysicsModule) that owns
// every deformable car model and drives the whole deformation/detachment system:
//
//   * It owns a fixed pool of up to 28 DeformableObject models (mpaModels), the
//     shared DeformationState output (mStateOutput), the detached-PART manager
//     (mDetachedPartManager) and the detached-WHEEL manager (mDetachedWheelManager),
//     plus the per-car id / index lookup tables (maGlobalEntityIDs[28],
//     ma8RaceCarToModelIndex[8], ma8TrafficToModelIndex[20],
//     ma8GlobalTrafficToModelIndex[600]) and a private RNG (mRandom).
//   * Each sim step it processes the deformation event queues (add/remove/deactivate/
//     validate/reset models), reads potential contacts into the per-car sensors,
//     runs the sensor displacement + per-model update, then the post-physics pass
//     (penetration solve, joint spies, detached-part/wheel updates) and finally
//     outputs the deformation state to the entity modules.
//   * It also fixes up vehicle-vs-vehicle / part / wheel contacts, generates the
//     body-part + detached-wheel world contacts, builds the deformation primitive
//     pairs, and answers per-car spatial queries (swept spheres, deformed bbox).
//
// This is a LAYOUT-FIRST FROZEN HEADER: full DWARF member layout + every method
// declaration, NO function bodies (other agents author BrnDeformationManager.cpp).
// Member order/types and the method set are DWARF-authoritative
// (references/DecFIGS/dwarfdump/.../DeformationManager/BrnDeformationManager.h, the
// DeformationManager struct @ BrnDeformationManager.h:73). Each member carries its
// DWARF line. The X360 function set is reconciled against the merged dossier
// (scratchpad/wave5/dos_manager.txt: Construct @0x82621510, Destruct @0x82603F78,
// OutputData @0x826225D8, CreateDetachedWheelContactEvent @0x825B95B0, ...).
//
// X360 ARTIST.XEX (big-endian) layout; pointers are 32-bit there, members pinned
// BY NAME + SEQUENCE here. The console build is 32-bit; this PC build is x64, so
// embedded pointer-bearing sub-objects (the two managers, DeformationState) widen
// and the absolute byte offsets do NOT all reproduce on the host -- every access is
// BY MEMBER NAME, so the host size is not load-bearing for the per-TU gate. GROW
// additively.
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"           // s32, s8, u8, u16, u32, f32
#include "BrnCommonTypes.h"    // Vector3, Matrix44Affine, VecFloat, EntityId
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"   // first: ARTIST runs its constants before KVF_PROJECTSPHERE_RADIUS_PADDING (0x82CD1518..0x82CD151C)
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"   // rw::math::vpl::VecSelect
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"     // CompGreaterThan / Sgn / IsZero
#include "rw/math/vpu/vector3_operation.h"                                       // Select(MaskScalar), Normalize
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameSource/World/BrnEntityTypes.h"                     // BrnWorld::E_ENTITYTYPE_RACECAR / _TRAFFIC_VEHICLE
// ⛔⛔ THE RIGID-BODY HANDLE HERE IS EIGHT BYTES, AND UNTIL 2026-08-04 THIS HEADER MADE IT FOUR
// (task #141). BrnCommonTypes.h declared a GLOBAL-namespace stand-in `struct RigidBodyId
// { u32 muValue; }`, and the three uses below were UNQUALIFIED, so inside
// `namespace BrnPhysics::Deformation` they all bound to that 4-byte stand-in instead of the real
// 8-byte `CgsPhysics::RigidBodyId`.
//
// ⭐⭐⭐ THE REST OF THE FORK IS CLOSED TOO, AS OF 2026-08-11 (handle-widening wave), AND THE
// QUESTION THIS BANNER POSED IS ANSWERED. It used to say: "ONLY THESE THREE ARE FIXED. THE NAME IS
// STILL USED FOR A DIFFERENT, 32-BIT HANDLE ELSEWHERE IN THIS SUBSYSTEM ... the committed bodies in
// BrnDeformationManager.cpp do genuinely 32-BIT arithmetic on them -- `.muValue >> 24` for the
// owner type, `(... >> 10) & 0x3FFF` for the index ... that bit layout CONTRADICTS CgsRigidBody.h's
// documented packing. So the handling-body handle may legitimately be a different 32-bit id, or
// those bodies may be wrong ... ⚠️ Deciding it needs the X360 asm for AddDeformationModel
// @0x825A95E0's caller and the Process*Events drains."
//
// THOSE EXACT FUNCTIONS WERE READ, AND THE ANSWER IS: **the handle is 64-bit and the bodies were
// right.** There is no second 32-bit handle. The apparent contradiction was that all three
// extractions run on the HIGH DWORD, taken FIRST -- `srdi r11,r11,32` at 0x825E9218 in the
// producer (AddRaceCarDeformationModel) and at 0x82644940 in the consumer
// (ProcessAddDeformationModelEvents), and only then `srwi 24` / `extrwi 14,8`. The arithmetic was
// never wrong; only the width was short, and a 4-byte seat kept the index and silently discarded
// the owning entity. All five `mHandlingBodyID` fields in BrnDeformationEvents.h are now the real
// type, and this file's ten consumer sites are re-spelled through GetEntityIDOwner() /
// GetEntityId().GetEntityIndex() -- **the same bits**, in one place each, instead of `.muValue`.
// ⭐ The full eight-witness evidence table (array strides, argument loads, both stack event
// records, the AddEvent element-copy head, the consumer's `ld`/`ld`/`lwz` triple, DeformableObject
// ::Prepare's `std`+`stw` pair, and ProcessCollisionEvents' `extldi`) lives in **BrnCommonTypes.h**,
// beside the typedef. Read it there rather than re-deriving.
// mWorldRigidBodyId was fixed on 2026-08-04 because its width was settled INDEPENDENTLY by console
// adjacency (below) and because nothing read or wrote it yet, so that change was inert.
// ⭐ THE CONSOLE ADJACENCY IS DECISIVE -- and it closes with ZERO padding only on 8 bytes:
//     mModelsAdded      @ +75904  (BrnDeformationDebugComponent.cpp:736)  BitArray<28> = 8B
//     maGlobalEntityIDs @ +75912  = 75904 + 8                             28 * 4 = 112B
//     mWorldRigidBodyId @ +76024  = 75912 + 112                           <-- 8 bytes
//     mpaModels         @ +76032  = 76024 + 8   ** THE ATTESTED OFFSET ** (Contacts.cpp:13,
//                                                DebugComponent.cpp:737)
//   At 4 bytes the chain lands mpaModels on +76028 and misses its attested seat by four.
//   The DWARF agrees independently: it spells this member's type `RigidBodyId` at
//   BrnDeformationManager.h:364 with the SAME spelling it uses at BrnPhysicsModule.h:83, and
//   that one is already proven 8 bytes by a hard `stdx` plus a committed static_assert
//   (BrnPhysicsModule_layout_check.cpp). There is only one real `CgsPhysics::RigidBodyId` -- the
//   BrnCommonTypes.h struct is a reconstruction stand-in, not a game type.
// ⚠️ WHY IT MATTERED: the handle packs the owning EntityId in the HIGH 32 bits and the body
// index in the LOW 32 (CgsRigidBody.h:3-5), so a 4-byte seat keeps the index and discards the
// owning EntityId with no diagnostic. It was latent only because SetWorldBodyId /
// FindModelIndexByPartID are still
// declaration-only -- nothing writes the member yet.
// ⭐ THE GATE THAT WOULD HAVE CAUGHT IT DID NOT EXIST. It does now, and it is in
// **BrnDeformationManager_Construct.cpp** (DeformationManager::_AssertLayout) -- NOT in
// BrnDeformationManager.cpp, which is UNMOUNTED and where a gate is never compiled. That mistake
// was made and caught by a tamper test on 2026-08-04; see the banner over the gate.
#include "GameShared/GameClasses/Physics/CgsRigidBody.h"   // the REAL CgsPhysics::RigidBodyId (8B)

// ---- homed sub-objects embedded BY VALUE (full layout required) --------------------
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"                  // DeformationState (mStateOutput)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedPartManager.h"      // DetachedPartManager (mDetachedPartManager)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedWheelManager.h"     // DetachedWheelManager (mDetachedWheelManager)
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                                             // CgsNumeric::Random (mRandom)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                                        // CgsContainers::BitArray<28> (mModelsAdded)

// ---- homed types referenced by pointer/value in the public API ---------------------
#include "GameSource/Physics/ContactSpies/BrnContactId.h"   // BrnPhysics::BrnPhysics::ContactId (ReadPotentialContact arg)

// ADDITIVE GROW (flagged by the mgr-contacts body group): the per-frame contact spine needs the
// real IO-buffer-stack + per-update scene-input-buffer APIs (SolvePenetration's CreateIOBuffer/
// DestroyIOBuffer; UpdateTriangleCache's GetSceneUpdateInterface). The two placeholders below
// (lines ~157/158) were bare local forward-decls -- they are now ALIASED to the real homed types so
// the method signatures resolve to them. No layout change (the manager only ever takes these by
// pointer). FLAG: minimal additive include + alias, strictly required for the contact spine to gate.
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"                                         // CgsModule::IOBufferStack
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsInputBufferUpdate.h"                      // CgsSceneManager::SceneManagerIO::InputBuffer_Update
#include "GameShared/GameClasses/Core/CgsAssert.h"                                                 // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"                                        // the streamed FindModelIndexByEntityID assert

// This header's path as ARTIST's copies of its inline functions assert it (string 0x8208C7E0).
#define CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/BrnDeformationManager.h"

// ---- forward declarations (cross-subsystem types referenced only by pointer/ref) ---
// Spelled with the qualified namespace their real home uses (proven by the sibling
// BrnDeformableObject.h / BrnPhysicalBodyPart.h). Where the DWARF spells a NESTED type
// (e.g. OutputBuffer::SceneInputInterface), the comment records the DWARF spelling and the
// signature uses the underlying forward-declared type.
namespace rw { class IResourceAllocator; }   // Prepare's allocator arg (DWARF rw::IResourceAllocator*)

namespace CgsGeometric
{
    struct Box;         // GetDeformedBBox out-param (DWARF CgsGeometric::Box*). ⭐ 2026-08-14 (walls
                        // leg 4): `class` -> `struct` -- the provisional home (CgsPrimitivePairList
                        // Builder.h) and BrnDeformableObject.h both say `struct`; the `class` here
                        // made GetDeformedBBox mangle PEAV vs the PEAU definition (the shadowing-
                        // redeclaration/mangle-fork shape; the _Contacts.cpp trial link found it).
    struct Sphere;      // GetSpheresForCar element (DWARF Sphere)
    struct SweptSphere; // GetSweptSpheresForCar element (DWARF SweptSphere)
}

// ⚠⚠ CLASS-KEY FIXED 2026-08-27 (detach-3 wave): `struct` per CgsSimpleDataStreamProducer.h:39 --
// `class` here mangled every signature carrying it as ?AV instead of ?AU.
namespace CgsMemory { struct SimpleDataStreamProducer; class LinearMalloc; }

namespace CgsSceneManager
{
    struct VolumeInstanceId;   // == VolumeInstanceId (contact fix-up / pair-build args)
    namespace SceneManagerIO
    {
        struct InSceneUpdateInterface;   // == OutputBuffer::SceneInputInterface (DWARF)
        class PotentialContact;         // CgsSceneManager contact record (ReadPotentialContact / fix-up args)
        struct InAddPotentialContact;    // SetupPartContact out-param (DWARF InAddPotentialContact&)
        struct TriangleCacheInterface;   // the real home of the world-contact-gen tri-cache arg (see :277)
    }
    namespace CgsCollision { struct CollisionGenerator; }   // the real home of the contact-gen arg (see :277)
}

namespace CgsPhysics
{
    // ⚠ CLASS-KEYS FIXED 2026-08-06 (big-five #2): both are `struct` in the authoritative
    // CgsPhysicsSimulationModuleIO.h (:43/:321); `class` here silently mangled every
    // cross-TU signature carrying them (?AV vs ?AU) -- found by an LNK2019 pair.
    namespace PhysicsSimulationIO { struct InputBuffer; struct OutputBuffer; }   // sim IO buffers
    // ⭐⭐ 2026-08-27 (detach-3 wave): `class CollisionGenerator;` DELETED from this namespace, and
    // from BrnDeformableObject.h with it. It named no type that exists or could exist; the real one
    // is CgsSceneManager::CgsCollision::CollisionGenerator, forward-declared above. Left as a
    // deliberate absence so a future re-introduction is an error, not a silent second fork.
}

namespace BrnPhysics
{
// The triangle-cache / contact-gen list the world-contact-generation methods feed. Owned by
// the physics contact-gen TU; referenced by pointer only. FLAG: forward-declared (home not
// in-tree). Same spelling as BrnDeformableObject.h.
class ContactGenList;

// The deformation manager's debug component type. Its full home (BrnDeformationDebugComponent.h)
// is NOT in-tree yet; the manager touches it only by pointer/ref + a static instance, so a
// forward declaration suffices. FLAG: forward-declared.
namespace Deformation { class DeformationDebugComponent; }

// ⭐ ADDED 2026-08-09 (conductor wave): the REAL contact-spy data block's namespace
// (UpdatePostPhysics' re-typed param 3). Class key struct, matching BrnContactSpyData.h:60.
namespace ContactSpy { struct ContactSpyData; }

namespace PhysicsModuleIO
{
    // The per-frame potential-contact source the bridge/solve/contact-gen methods read the
    // hinged-body-part / detached-wheel contact queues from. AUTHORITATIVE home:
    // BrnPhysicsModuleIO_PotentialContactInterface.h. Referenced by pointer only here.
    // ⚠ CLASS-KEY FIXED 2026-08-06 (big-five #2 wave): this was `class ...;` -- a silent
    // mangling fork (MSVC encodes struct/class in ?AU/?AV) against the authoritative `struct`
    // that every OTHER forward declaration in the tree already uses. Same defect class as the
    // TrafficPhysics fork documented in BrnPhysicalTrafficManager.h.
    struct PotentialContactInterface;

    // ⭐ ADDED 2026-08-06 (big-five #2): the Bridge* pair's corrected arg-2 type. Class key
    // `class`, matching BrnPhysicsModuleIO.h:147.
    class InputBuffer;
    // ⭐ ADDED 2026-08-09 (conductor wave): Update/UpdatePostPhysics' corrected module-output
    // param type. Class key `class`, matching BrnPhysicsModuleIO.h:50.
    class OutputBuffer;
}

namespace GameState { namespace GameStateModuleIO {
    // DWARF Update arg type BrnGameState::GameStateModuleIO::EGameModeType. It is a PLAIN
    // (unscoped, no fixed underlying type) enum in BrnGameStateSharedIO.h and is therefore NOT
    // forward-declarable, and that header is heavy -- so, exactly as BrnDeformableObject.h does
    // for the same arg, Update takes it as a plain s32 here (FLAG); the body TU casts to the
    // real enum. (This nested-namespace block is left intentionally empty -- documentation only.)
} }

namespace Deformation
{
    // ---- DWARF BrnDeformationManager.h namespace-scope constants (:57-58, :752) ----------------
    // KF_PART_DYNAMIC_FRICTION / KF_PART_STATIC_FRICTION are plain float32_t in the DWARF (:57/:58,
    // not const: ARTIST holds them in writable .data 0x82F2A140/0x82F2A144) and
    // KVF_PROJECTSPHERE_RADIUS_PADDING a const VecFloat (:752, ARTIST 0x82C5B7E0); each unit
    // has its own copy (DeformationDebugComponent::OnActivate forms one address from the other, 0x82623BA0 / 0x82623BA4).
    static f32            KF_PART_DYNAMIC_FRICTION = 0.30000001f;   // DWARF :57, 0x82F2A140
    static f32            KF_PART_STATIC_FRICTION  = 0.30000001f;   // DWARF :58, 0x82F2A144
    const VecFloat        KVF_PROJECTSPHERE_RADIUS_PADDING(0.05f);  // DWARF :752, 0x820047C8

    // Pool capacity -- up to 28 deformable models (the BitArray<28> width, maGlobalEntityIDs[28],
    // and the KU_MAX_DEFORMATION_MODELS the OutputData / sensor loops assert against). This is the
    // same constant DeformationState pins (BrnDeformationState.h KU_MAX_DEFORMATION_MODELS == 28).
    // Capacities of the index tables (8 race cars, 20 traffic, 601 global-traffic) are pinned by
    // the Construct memset loops (dossier Construct @0x82621510: 8 / 20 / 600+1 bytes).

    // Already homed elsewhere; referenced here by pointer/ref only:
    //   * DeformableObject -- the per-car deformable model (BrnDeformableObject.h)
    //   * PhysicalBodyPart / PhysicalWheel -- the part/wheel records (via the managers' includes)
    //   * DeformationInputInterface / DeformationOutputInterface(ForEntityModules) -- the deformation
    //     IO interfaces (SharedIO; declared by the managers' includes / forward-declared below)
    class DeformableObject;
    class DeformationInputInterface;            // ProcessEvents / PostSceneUpdate input interface (SharedIO)
    class DeformationOutputInterface;           // OutputData / OutputSensorState sink (SharedIO)
    struct DeformationOutputInterfaceForEntityModules; // OutputData entity-module sink (SharedIO; STRUCT -- the class-key is load-bearing for the MSVC mangling)

    // Contact-spy debug sink (UpdatePostPhysics forwards it). Owned by the contact-spy TU.
    // FLAG: forward-declared. (Also declared by BrnPhysicalBodyPartPool.h.)
    // ⚠ 2026-08-09: this Deformation-namespace fwd is a silent FORK of the real
    // ContactSpy::ContactSpyData -- UpdatePostPhysics is re-typed onto the real one below
    // (PS3 mangle `PNS_10ContactSpy14ContactSpyDataE`); this local decl stays only for the
    // other legacy pointer uses until their own conformance pass.
    struct ContactSpyData;

    // The shared penetration solver the post-physics pass runs. Owned by BrnPenetrationSolver.h.
    // FLAG: forward-declared (touched by pointer only).
    struct PenetrationSolver;

    // ---- DWARF arg/record types touched by pointer only (homes not in-tree). FLAG: each is a
    //      forward-declared cross-TU type. -------------------------------------------------------
    // ⛔ FORK RETIRED 2026-08-06 (bridge de-facade wave). Three LOCAL forward declarations
    // stood here for the CreateDetached*ContactEvent arg types:
    //     struct PhysicalCarPartContact;  struct OutContactSpy;  struct PotentialContact;
    // Declared in namespace BrnPhysics::Deformation, they were DIFFERENT TYPES from the real
    // records the caller (PhysicsModule::StoreContact @0x825A5DB0) builds and passes --
    // BrnPhysics::ContactSpy::PhysicalCarPartContact, CgsPhysics::PhysicsSimulationIO::
    // OutContactSpy and CgsSceneManager::SceneManagerIO::PotentialContact -- so the two decls
    // below mangled to symbols no caller could ever reference (the silent-ODR-fork shape).
    // Worse, `PotentialContact` bound to BrnPhysicalBodyPartPool.h's REAL
    // Deformation::PotentialContact (the hinged-joint record, a deliberately distinct type,
    // included above). All three arg types are now homed in-tree, so the decls below spell
    // them fully qualified, like the Fixup* pair always did.
}
}
// Pointer-only forward declarations of the REAL records (class keys match their homes).
namespace CgsPhysics { namespace PhysicsSimulationIO { class OutContactSpy; } }
namespace BrnPhysics { namespace ContactSpy { class PhysicalCarPartContact; } }
namespace CgsSceneManager { namespace SceneManagerIO { class PotentialContact; } }
namespace CgsSceneManager { namespace CgsCollision { struct PrimitivePairListBuilder; } }

namespace BrnPhysics
{
namespace Deformation
{
    // ⚠ DE-FORKED 2026-08-06 (big-five #2 wave): this was a bare LOCAL forward declaration
    // (`struct PrimitivePairListBuilder;` in BrnPhysics::Deformation) -- a namespace fork of the
    // real CgsSceneManager::CgsCollision::PrimitivePairListBuilder the PS3 DecFIGS mangles pin
    // for all three Add*Pair methods (@0x760100/@0x75B050/@0x760E6C:
    // ...PNS2_12CgsCollision24PrimitivePairListBuilderE). ALIASED to the real homed type, the
    // IOBufferStack precedent directly below.
    typedef CgsSceneManager::CgsCollision::PrimitivePairListBuilder PrimitivePairListBuilder;

    // SolvePenetration / UpdatePostPhysics scratch stack. ALIASED to the real homed CgsModule type
    // (was a bare local forward-decl) so CreateIOBuffer<>/DestroyIOBuffer<> resolve. FLAG: additive.
    typedef CgsModule::IOBufferStack IOBufferStack;
    // The original UpdateTriangleCache parameter is the scene update input buffer.
    // Its write-lock accessor is used by both detached-object cache updates.
    typedef CgsSceneManager::SceneManagerIO::InputBuffer_Update InputBuffer_Update;
    // ⭐⭐ 2026-08-27 (detach-3 wave): was `struct VehicleInTriangleCacheInterface;` -- a declare-only
    // fork with NO definition anywhere in the tree, so DoBodyPartWorldContactGeneration /
    // DoDetachedWheelWorldContactGeneration mangled to symbols no TU could define. ALIASED to the
    // real homed type, which is what BrnVehicleInputInterface.h:33 already typedefs the DWARF's
    // nested VehicleInputInterface::InTriangleCacheInterface to, and what the one caller
    // (VehicleManager::StartPartContactGeneration) already carries. FLAG: additive.
    typedef CgsSceneManager::SceneManagerIO::TriangleCacheInterface VehicleInTriangleCacheInterface;

    // ========================================================================
    // BrnPhysics::Deformation::DeformationManager
    // ========================================================================
    struct DeformationManager
    {
        // The deformation debug component reads the private model pool directly: ARTIST
        // DeformationDebugComponent::OnSelectedRigChange 0x825DF408 tests mModelsAdded with the
        // inlined BitArray<28u>::IsBitSet (CgsBitArray.h:203's streamed assert, 0x825DF434..0x825DF4D8)
        // and takes &mpaModels[miSelectedRig] (0x825DF518..0x825DF534); DWARF's call list for the
        // callback names IsBitSet itself, and declares no accessor on the manager. Same friendship
        // DeformableObject grants the component.
        friend class DeformationDebugComponent;

    public:

        // ====================================================================
        // Public API (DWARF :80-383). DECLARE-ONLY -- bodies are owned by the
        // DeformationManager TU (BrnDeformationManager.cpp). Signatures from the DWARF;
        // X360 Hex-Rays drops unused args, so the DWARF prototype is authoritative.
        // ====================================================================

        // ----- lifecycle (DWARF :80-93) --------------------------------------------------

        // :80 (dossier Construct @0x82621510). Construct every part slot + the debug component,
        // seed mRandom, clear the model/index tables, and register the ~24 CPU perf monitors.
        void Construct();

        // :85 (dossier Prepare @ BrnDeformationManager.cpp:154). Per-level prepare; allocates the
        // deformable-model pool (mpaModels) through the resource allocator.
        bool Prepare(rw::IResourceAllocator* lpAllocator);

        // :89 (dossier Release @ BrnDeformationManager.cpp:199). Per-level release.
        bool Release();

        // :93 (dossier Destruct @0x82603F78). Tear the manager + its collision generator down.
        void Destruct();

        // ----- per-frame spine (DWARF :100-152) ------------------------------------------

        // :100. Pre-physics scene update: process the deformation event queues (add/remove/
        // deactivate/validate models) and push new models into the scene.
        void PostSceneUpdate(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                             DeformationInputInterface* lpInputInterface,
                             CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // :104. Roll every live model's sensor displacements forward by the time step.
        void UpdateSensorDisplacements(VecFloat lvfTimeStep);

        // :114. The main per-step deformation update: per-model Update (sensors, IK, detachment),
        // then the detached part/wheel managers. FLAG: the last arg's DWARF type is
        // BrnGameState::GameStateModuleIO::EGameModeType (a plain enum, not forward-declarable);
        // taken as s32 here, body casts.
        // ⭐ PARAMS 3/4 CORRECTED 2026-08-09 (conductor wave): they were committed as
        // "lpPrevSimInput/lpPrevSimOutput" typed on the SIM buffers; the PS3 DecFIGS mangle
        // (0x765DB0) and the X360 call site (PhysicsModule::Update @0x825B10BC passes the
        // MODULE IO buffers a4/a5) both type them PhysicsModuleIO::{InputBuffer const*,
        // OutputBuffer*}. Declared-only -- no body existed to migrate.
        void Update(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                    CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimOutput,
                    const PhysicsModuleIO::InputBuffer* lpInputBuffer,
                    PhysicsModuleIO::OutputBuffer* lpOutputBuffer,
                    PhysicsModuleIO::PotentialContactInterface* lpContacts, VecFloat lvfTimeStep,
                    s32 leGameMode);

        // :120 (dossier ReadUpdatedBodies @ BrnDeformationManager.cpp:1116). Read the physics
        // output's updated-rigid-body queue back into the matching models / detached bodies.
        // (DWARF arg2 type: OutputBuffer::SceneInputInterface* == InSceneUpdateInterface*.)
        void ReadUpdatedBodies(const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpUpdatedBodies,
                               CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // :127 (dossier ReadPotentialContact @ BrnDeformationManager.cpp:1867). Route one
        // potential vehicle-vs-vehicle contact into the two cars' sensors (resets their cooldown).
        void ReadPotentialContact(const CgsSceneManager::SceneManagerIO::PotentialContact& lrPotentialContact,
                                  BrnPhysics::ContactId lContactId,
                                  CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput);

        // :134. Route one potential vehicle-vs-WORLD contact into the owning car's sensor.
        void ReadPotentialVehicleWorldContact(const CgsSceneManager::SceneManagerIO::PotentialContact& lrPotentialContact,
                                              BrnPhysics::ContactId lContactId,
                                              CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput);

        // ⭐ ADDED 2026-08-06 (big-five #2, contact-generation wave). PhysicsModule::
        // BridgeContactsToSimulation @0x825A99E8 calls the embedded part pool's / detached-wheel
        // manager's OWN out-of-line IsPartIndexUsed/GetPart/IsSlotUsed/GetWheel with the embedded
        // objects' addresses as `this` (module+362384 == mDetachedPartManager(.mPartPool),
        // module+387200 == mDetachedWheelManager) -- an access private members cannot express
        // from PhysicsModule. Exposed as named accessors; FLAG: the accessor NAMES are inferred
        // (no DWARF accessor is dumped for either member) -- the console evidence is the direct
        // embedded-object call itself.
        DetachedPartManager&  GetDetachedPartManager()  { return mDetachedPartManager; }
        DetachedWheelManager& GetDetachedWheelManager() { return mDetachedWheelManager; }

        // :142. Post-physics pass: add contacts to the penetration solver, solve penetrations,
        // read transforms back, update models + the detached managers, process the joint spies.
        // ⭐ PARAM 2 CORRECTED 2026-08-09 (conductor wave): committed as a second SIM output
        // ("lpPrevSimOutput"); the PS3 mangle (0x767800) and the X360 call site
        // (@0x825B1FF0 passes the module output buffer a5) type it
        // PhysicsModuleIO::OutputBuffer*. Declared-only -- no body existed to migrate.
        // (Param 3 is the CONTACT-SPY data block -- ContactSpy::ContactSpyData per the PS3
        //  mangle `PNS_10ContactSpy14ContactSpyDataE`; the bare `ContactSpyData` here used
        //  to bind to this namespace's own same-named forward declaration, a silent fork.)
        void UpdatePostPhysics(const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimOutput,
                               PhysicsModuleIO::OutputBuffer* lpOutputBuffer,
                               ContactSpy::ContactSpyData* lpContactSpyData, IOBufferStack* lpIOBufferStack,
                               const PhysicsModuleIO::PotentialContactInterface* lpContacts);

        // :147 (dossier OutputData @0x826225D8). Output every live model's deformation/skinned/
        // locator state into the two output interfaces (asserts model index < 28).
        void OutputData(DeformationOutputInterfaceForEntityModules* lpOutputForEntityModules,
                        DeformationOutputInterface* lpOutput);

        // :152. Reset every model's deformation back to undeformed.
        void ResetDeformation(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                              CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // ----- ids / contact events (DWARF :156-171) -------------------------------------

        // :156. Set the world (static environment) rigid-body id used for vehicle-vs-world contacts.
        // ⚠️ QUALIFIED DELIBERATELY -- unqualified, this bound to the 4-byte BrnCommonTypes.h
        // stand-in and truncated the caller's handle. See the header note at the top.
        void SetWorldBodyId(CgsPhysics::RigidBodyId lWorldRigidBodyId)
        {
            mWorldRigidBodyId = lWorldRigidBodyId;
        }

        // :164 (X360 @0x825DD628). Build a detached-PART contact event from a spy + potential
        // contact. Arg types fully qualified 2026-08-06 -- see the fork-retirement note above.
        void CreateDetachedPartContactEvent(BrnPhysics::ContactSpy::PhysicalCarPartContact* lpOutPhysicalCarPartContact,
                                            const CgsPhysics::PhysicsSimulationIO::OutContactSpy* lpInContact,
                                            const CgsSceneManager::SceneManagerIO::PotentialContact* lpInPotentialContact);

        // :171 (dossier CreateDetachedWheelContactEvent @0x825B95B0). Build a detached-WHEEL
        // contact event (asserts both ids' owners are a detached racecar/traffic wheel).
        void CreateDetachedWheelContactEvent(BrnPhysics::ContactSpy::PhysicalCarPartContact* lpOutPhysicalCarPartContact,
                                             const CgsPhysics::PhysicsSimulationIO::OutContactSpy* lpInContact,
                                             const CgsSceneManager::SceneManagerIO::PotentialContact* lpInPotentialContact);

        // ----- per-car spatial queries (DWARF :176-195) ----------------------------------

        // :176. The continuous (swept) collision spheres for the car with entity id lEntityId.
        // Returns the count and writes the array pointer.
        s32 GetSweptSpheresForCar(CgsSceneManager::EntityId lEntityId, const CgsGeometric::SweptSphere** lppSpheresOut);

        // :182. The discrete collision spheres for the car with entity id lEntityId.
        s32 GetSpheresForCar(CgsSceneManager::EntityId lEntityId, const CgsGeometric::Sphere** lppSpheresOut);

        // :187. The deformed bounding box for the car with entity id lEntityId. const.
        void GetDeformedBBox(CgsSceneManager::EntityId lEntityId, CgsGeometric::Box* lpBoxOut) const;

        // :191. Whether the car with entity id lEntityId is currently using swept-sphere tests.
        bool IsUsingSweptSpheres(CgsSceneManager::EntityId lEntityId);

        // :195. Whether the car with entity id lEntityId is frozen. const.
        bool IsFrozen(CgsSceneManager::EntityId lEntityId) const;

        // ----- world contact generation / pair building (DWARF :203-242) -----------------

        // :203. Generate the body-part-vs-world contacts for all live models. const. FLAG: arg1's
        // DWARF type is the nested VehicleInputInterface::InTriangleCacheInterface; modelled here
        // as the standalone forward-declared VehicleInTriangleCacheInterface, and CollisionGenerator
        // / LinearMalloc are the qualified CgsSceneManager::CgsCollision:: / CgsMemory:: homes.
        void DoBodyPartWorldContactGeneration(const VehicleInTriangleCacheInterface* lpTriCache,
                                              ContactGenList* lpGenList,
                                              CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
                                              CgsMemory::SimpleDataStreamProducer* lpProducer,
                                              CgsMemory::LinearMalloc* lpAlloc) const;

        // :209. Add the race-car body-part collision pair for (entity, volume-instance) to the builder.
        void AddRaceCarBodyPartPair(CgsSceneManager::EntityId lEntityId, CgsSceneManager::VolumeInstanceId lVolumeInstanceId,
                                    PrimitivePairListBuilder* lpBuilder);

        // :215. Add the hinged-body-part pairs between two entities to the builder.
        void AddHingedBodyPartPairs(CgsSceneManager::EntityId lEntityIdA, CgsSceneManager::EntityId lEntityIdB,
                                    PrimitivePairListBuilder* lpBuilder);

        // :221. Add the race-car detached-wheel collision pair for (entity, volume-instance).
        void AddRaceCarWheelPair(CgsSceneManager::EntityId lEntityId, CgsSceneManager::VolumeInstanceId lVolumeInstanceId,
                                 PrimitivePairListBuilder* lpBuilder);

        // :228. Bridge the body-part-vs-car potential contacts back into the simulation.
        // ⚠ ARG-2 TYPE CORRECTED 2026-08-06 (big-five #2 wave): the PS3 DecFIGS mangle
        // (@0x6F728C ...PKNS_15PhysicsModuleIO11InputBufferE...) pins arg 2 as the PHYSICS
        // MODULE IO input buffer (BrnPhysics::PhysicsModuleIO::InputBuffer), not a second sim
        // input buffer -- exactly what the caller BridgeContactsToSimulation passes.
        // ⚠ FLAG: body still a TRAP STUB (348 X360 asm lines -- named, not landed, this wave).
        void BridgeBodyPartCarContactsToSimulation(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                   const BrnPhysics::PhysicsModuleIO::InputBuffer* lpInputBuffer,
                                                   PhysicsModuleIO::PotentialContactInterface* lpContacts);

        // :234. Bridge the detached-wheel-vs-car potential contacts back into the simulation.
        // Same arg-2 correction as :228 (PS3 mangle @0x741E28); same TRAP-STUB FLAG (392 asm).
        void BridgeDetachedWheelCarContactsToSimulation(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                        const BrnPhysics::PhysicsModuleIO::InputBuffer* lpInputBuffer,
                                                        PhysicsModuleIO::PotentialContactInterface* lpContacts);

        // :242. Generate the detached-wheel-vs-world contacts. const. (Same FLAG as :203.)
        void DoDetachedWheelWorldContactGeneration(const VehicleInTriangleCacheInterface* lpTriCache,
                                                   ContactGenList* lpGenList,
                                                   CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
                                                   CgsMemory::SimpleDataStreamProducer* lpProducer,
                                                   CgsMemory::LinearMalloc* lpAlloc) const;

        // ----- contact set-up / triangle cache (DWARF :247-258) --------------------------

        // :247. Set up a deformation part contact from a potential contact, filling the add-contact event.
        void SetupPartContact(const CgsSceneManager::SceneManagerIO::PotentialContact& lrPotentialContact,
                              CgsSceneManager::SceneManagerIO::InAddPotentialContact& lrAddContact);

        // :252 (dossier UpdateTriangleCache @ BrnDeformationManager.cpp:2075). Update the scene
        // triangle cache for every live model + detached part/wheel.
        void UpdateTriangleCache(InputBuffer_Update* lpSimInputUpdate);

        // :258. Add the body-part-vs-world collision results into the potential-contact queue.
        void AddBodyPartWorldResultsToContactQueue(const ContactGenList* lpGenList,
                                                   CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
                                                   PhysicsModuleIO::PotentialContactInterface* lpContacts);

        // ----- reset events / contact fix-up (DWARF :264-305) ----------------------------

        // :264. Process a single per-car reset-deformation event.
        void ProcessResetDeformationModelEvent(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                               CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
                                               CgsSceneManager::EntityId lEntityId);

        // :270. Consume pending debug-reset requests on live deformation models.
        void ProcessDebugResetDeformationModels(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // :278/:285/:292. Fix up a vehicle-vs-vehicle contact (by interpolation / against boxes /
        // the dispatcher) so the contact point/normal respect the deformed geometry.
        void FixUpVehicleContactByInterpolation(CgsSceneManager::SceneManagerIO::PotentialContact& lrContact,
                                                CgsSceneManager::VolumeInstanceId lVolumeInstanceIdA,
                                                CgsSceneManager::VolumeInstanceId lVolumeInstanceIdB);
        void FixUpVehicleContactWithBoxes(CgsSceneManager::SceneManagerIO::PotentialContact& lrContact,
                                          CgsSceneManager::VolumeInstanceId lVolumeInstanceIdA,
                                          CgsSceneManager::VolumeInstanceId lVolumeInstanceIdB);
        void FixUpVehicleContact(CgsSceneManager::SceneManagerIO::PotentialContact& lrContact,
                                 CgsSceneManager::VolumeInstanceId lVolumeInstanceIdA,
                                 CgsSceneManager::VolumeInstanceId lVolumeInstanceIdB);

        // :297. Record which race-car entity is the player (drives player-priority handling).
        inline void SetPlayerRaceCarEntityId(CgsSceneManager::EntityId lPlayerRaceCarEntityId);

        // :301 / :305. Fix up a body-part / detached-wheel vehicle contact in place. Returns true
        // iff the contact was adjusted/kept.
        bool FixupBodyPartVehicleContact(CgsSceneManager::SceneManagerIO::PotentialContact* lpContact);
        bool FixupWheelVehicleContact(CgsSceneManager::SceneManagerIO::PotentialContact* lpContact);

        // ----- debug / part-pool accessors (DWARF :309-383) ------------------------------

        // :309. The (instance) debug component pointer.
        DeformationDebugComponent* GetDebugComponent();

        // :317. DEBUG: verify every live model's part indices are consistent.
        void VerifyPartIndices();

        // :323. Clear the stored contacts on the model owning entity id lEntityId.
        void ClearModelStoredContacts(CgsSceneManager::EntityId lEntityId);

        // :327 / :332. Whether the detached-part / detached-wheel slot at liIndex is in use.
        bool IsPartUsed(s32 liPartIndex) { return mDetachedPartManager.IsPartIndexUsed(liPartIndex); }
        bool IsWheelUsed(s32 liWheelIndex) { return mDetachedWheelManager.IsSlotUsed(static_cast<u16>(liWheelIndex)); }

        // :337 / :342. The detached body-part / wheel record at liIndex (const).
        const PhysicalBodyPart* GetPhysicalPart(s32 liPartIndex) { return mDetachedPartManager.GetPartFromIndex(static_cast<u16>(liPartIndex)); }
        const PhysicalWheel*    GetPhysicalWheel(s32 liWheelIndex) { return mDetachedWheelManager.GetWheel(static_cast<u16>(liWheelIndex)); }

        // :347. The player car's deformable model (null if the player has none). DWARF spelling
        // truncates to "GetPlaye"; the full method is GetPlayerCarModel.
        DeformableObject* GetPlayerCarModel();

        // :350. Whether the player's deformation model is currently active.
        bool IsPlayerDeformationModelActive();

        // :383. The static debug component (the file-scope mDebugComponent below) by reference.
        static DeformationDebugComponent& GetDebugComponentStatic();

        // The model-slot accessor VehicleManager / PhysicalTrafficManager call from OUTSIDE this class
        // (ContactGeneration, CrashState, TrafficEvents). Not a DWARF member: declared-only here (the
        // DeformableObject layout is deliberately NOT pulled into this header -- see the forward
        // declaration above); its one-line body lives in BrnDeformationDebugComponent.cpp where the full
        // type is in scope. &mpaModels[liIndex] from the pool base.
        DeformableObject* GetDeformableObject(s32 liIndex);

    private:
        // ⭐ NOT A GAME FUNCTION. Never called; bodied in the MOUNTED BrnDeformationManager.cpp
        // and nothing but static_asserts. Static so it can see the private tail below.
        // This class had NO layout gate of any kind until 2026-08-04 (task #141), which is how a
        // 4-byte mWorldRigidBodyId sat in an 8-byte seat unnoticed. ⚠️ It gates by ADJACENCY
        // (prev + sizeof(prev)) against the console offsets, NOT by a total sizeof -- a total
        // would be absorbed by padding on this pointer-bearing, over-aligned class.
        static void _AssertLayout();

        // ====================================================================
        // Private helpers (DWARF :413-497). DECLARE-ONLY -- bodies owned by the
        // DeformationManager TU.
        // ====================================================================

        // :413. Dispatch the deformation event queues for this scene update.
        void ProcessEvents(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                           DeformationInputInterface* lpInputInterface,
                           CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);

        // :421 / :428 / :435 / :439. The per-event-type processors.
        void ProcessAddDeformationModelEvents(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                              const DeformationInputInterface* lpInputInterface,
                                              CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);
        void ProcessRemoveDeformationModelEvents(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                 const DeformationInputInterface* lpInputInterface,
                                                 CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);
        void ProcessDeactivateDeformationModelEvents(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                                     const DeformationInputInterface* lpInputInterface,
                                                     CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface);
        void ProcessValidateDeformationModelEvents(const DeformationInputInterface* lpInputInterface);

        // :443 / :447 / :451. Model-index lookups (by local entity id / global entity id / part body id).
        // ⭐ FindModelIndexByEntityID is DEFINED INLINE below the class as of 2026-08-06
        // (FixUpVehicleContacts wave): the X360 out-of-line copy @0x8259BBD0 bakes THIS HEADER's
        // path into its asserts (BrnDeformationManager.h:695/:701/:710), proving the definition
        // text lives here; the PS3 DecFIGS build both inlines it into the FixUp* family and keeps
        // an out-of-line copy @0x7AF16C with the same header-cited asserts.
        // ⭐ ACCESS WIDENED 2026-08-06 (big-five #2): FindModelIndexByEntityID moved to a public
        // stanza -- VehicleManager::StartVehicleContactGeneration @0x8262B0xx calls the
        // out-of-line copy @0x8259BBD0 from OUTSIDE this class (register-truth bl), which a
        // private member cannot express.
    public:
        s32 FindModelIndexByEntityID(CgsSceneManager::EntityId lEntityId) const;

        // ADDED 2026-09-03 (aiwave lane P2b): the READ twin. VehicleManager::AddPlayerStuckInCollision-
        // LineTests @0x825E9B28 tests this seat from OUTSIDE the class (`lwzx r11, r25, 0x12908 ;
        // cmpwi r11, -1` @0x825E9CB8..0x825E9CC4, r25 == lpDeformationManager, 0x12908 == 76040 ==
        // miPlayerModelIndex, DWARF :367) before it asks GetPlayerCarModel for the model.
        // Header-only, no out-of-line symbol.
        s32 GetPlayerModelIndex() const { return miPlayerModelIndex; }
    private:
        s32 FindModelIndexByGlobalEntityID(CgsSceneManager::EntityId lGlobalEntityId);
        s32 FindModelIndexByPartID(CgsPhysics::RigidBodyId lPartBodyId);   // ⚠️ qualified -- see header note

        // :454. Output every live model's sensor state into the output interface.
        void OutputSensorState(DeformationOutputInterface* lpOutput);

        // :462. Project a sphere contact point onto a box (deformation contact fix-up helper). const.
        // ⭐ SIGNATURE CORRECTED 2026-08-06 (FixUpVehicleContacts wave): the PS3 DecFIGS mangled
        // name (_ZNK...27ProjectSphereContactOntoBoxERKN12CgsGeometric6SphereEN2rw4math3vpu7Vector3ES9_
        // NS8_14Matrix44AffineEPS9_, out-of-line @0x7A5118) pins the argument list as
        // (const CgsGeometric::Sphere&, Vector3, Vector3, Matrix44Affine, Vector3*) const -- the
        // old "SphereArg taken as Vector3" FLAG guess is RETIRED. Parameter names per the body's
        // own baked asserts ("lWorldSphere" / "lNormal" / "lContactPoint",
        // BrnDeformationManager.h:771/:810 -- i.e. the definition text lives in this header on
        // console; here it is bodied in the FixUp slice TU, an inlining-neutral placement).
        // Returns the projected contact point; *lpNormalOut receives the box-face normal.
        Vector3 ProjectSphereContactOntoBox(const CgsGeometric::Sphere& lWorldSphere, Vector3 lNormal,
                                            Vector3 lContactPoint, Matrix44Affine::InParam lBoxTransform,
                                            Vector3* lpNormalOut) const;

        // :467 (dossier SolvePenetration). Run the penetration solver over the accumulated contacts.
        void SolvePenetration(IOBufferStack* lpIOBufferStack,
                              const PhysicsModuleIO::PotentialContactInterface* lpContacts);

        // :472. Add the articulated-joint contacts into the penetration solver.
        void AddArticulatedJointContacts(PenetrationSolver* lpSolver,
                                         const PhysicsModuleIO::PotentialContactInterface* lpContacts);

        // :481. Interpolate a contact point + normal across a deformable model's sensor-sphere
        // chain. Parameter names per the PS3 DecFIGS debug info (@0x73C1F4); *lpInOutNormal is
        // seeded by the caller and rewritten (world space) whether or not the interpolation
        // succeeds. Returns true iff a neighbour tangent interpolation was performed.
        bool GetInterpolatedContactPointAndNormal(DeformableObject* lpModel, s32 liSensorIndex,
                                                  Vector3 lWorldPosIn, Vector3 lOtherSensorPos,
                                                  Vector3* lpOutWorldPos, Vector3* lpInOutNormal);

        // :490. The external tangent line between two (height-flattened) spheres through a side
        // point: *lpResultA / *lpResultB get the tangent points on lSphereAIn / lSphereBIn,
        // *lpOutNormal the tangent direction. Names per the PS3 DecFIGS debug info (@0x73B150).
        void CalculateTangentPoints(CgsGeometric::Sphere lSphereAIn, CgsGeometric::Sphere lSphereBIn,
                                    Vector3 lPointOnSide, Vector3* lpResultA, Vector3* lpResultB,
                                    Vector3* lpOutNormal);

        // :497 (dossier ProjectLineOntoPlane @ BrnDeformationManager.cpp:1430). Project a line onto
        // a plane (returns the intersection point).
        Vector3 ProjectLineOntoPlane(Vector3 lPointOnLine, Vector3 lLineDir,
                                     Vector3 lPointOnPlane, Vector3 lPlaneNormal);

        // ====================================================================
        // FULL DWARF MEMBER SEQUENCE (BrnDeformationManager.h:358-405). Members BY NAME +
        // SEQUENCE. Construct (dossier @0x82621510) corroborates the leading members:
        //   mRandom seeded at this+32/+40 (0x3F8000001AD0891B = the default seed); the part pool
        //   constructed via a 50-iter loop at this+48112; the index tables memset at this+76044
        //   (8), +76052 (20), +76072 (600); the ~24 perf monitors registered at this+76676..+76736.
        // ====================================================================

        CgsNumeric::Random   mRandom;                 // :358 private RNG (seeded in Construct)
        DeformationState     mStateOutput;            // :359 the shared deformation-state output (BY VALUE)
        DetachedPartManager  mDetachedPartManager;    // :360 the detached-PART manager (BY VALUE)
        DetachedWheelManager mDetachedWheelManager;   // :361 the detached-WHEEL manager (BY VALUE)
        CgsContainers::BitArray<28u> mModelsAdded;    // :362 which model slots are live
        CgsSceneManager::EntityId             maGlobalEntityIDs[28];   // :363 global scene-entity id per model slot
        CgsPhysics::RigidBodyId mWorldRigidBodyId;    // :364 the static-world rigid-body id (SetWorldBodyId)
                                                      //      X360 +76024, EIGHT bytes -- see the header note
        DeformableObject*    mpaModels;               // :365 the allocated pool of deformable models (Prepare)
        s32                  miNumUsedModels;         // :366 live model count
        s32                  miPlayerModelIndex;      // :367 player car's model slot (-1 if none)
        s8                   ma8RaceCarToModelIndex[8];          // :370 race-car index  -> model slot
        s8                   ma8TrafficToModelIndex[20];         // :371 traffic index   -> model slot
        // :374 global-traffic index -> model slot. 600 entries on ARTIST (the PS3 DWARF's 601 is
        // version drift): Construct clears exactly 0x258 bytes from +0x12928 (0x826217EC) and
        // miLastBodyToHaveIKUpdate sits at +0x12B80 with the perf monitors from +0x12B84
        // (PostSceneUpdate 0x82644F5C) -- a 601-byte table would push both by 4.
        s8                   ma8GlobalTrafficToModelIndex[600];
        s32                  miLastBodyToHaveIKUpdate;           // :376 round-robin IK-update cursor

        // :385. FLAG: the DWARF lists mDebugComponent here as an `extern ...
        // DeformationDebugComponent` -- i.e. it is a FILE-SCOPE STATIC, not a per-instance member
        // (Construct's asm constructs it at the fixed address off_82F2A440, NOT at a `this`-relative
        // offset). It is therefore modelled as a STATIC data member so it keeps its DWARF position
        // in the sequence WITHOUT perturbing the instance layout (the perf-mon ints below follow at
        // their console this-relative offsets +76676.. exactly). Defined once by the manager TU.
        static DeformationDebugComponent mDebugComponent;       // :385 (file-scope static)

        // The ~24 CPU performance-monitor handles (perf-mon ids returned by PerfMonCpu::AddMonitor;
        // Construct @0x82621510 registers them in this exact order at this+76676..+76736).
        s32 miTotalDeformationPerfMon;                                   // :389
        s32 miPostSceneUpdatePerfMon;                                    // :390
        s32 miUpdateSensorDisplPerfMon;                                  // :391
        s32 miUpdatePerfMon;                                             // :392
        s32 miUpdatePostPhysicsPerfMon;                                  // :393
        s32 miPostPhysicsUpdateAddContactsToPenSolverPerfMon;            // :394
        s32 miPostPhysicsUpdateSolvePenetrationPerfMon;                  // :395
        s32 miPostPhysicsUpdateReadTransformsFromPenSolverPerfMon;       // :396
        s32 miPostPhysicsUpdateModelsPerfMon;                            // :397
        s32 miPostPhysicsUpdateDetachedPartsManPerfMon;                  // :398
        s32 miPostPhysicsProcessJointSpiesPerfMon;                       // :399
        s32 miUpdateIkAndDetachingPerfMon;                               // :400
        s32 miFixUpRaceCarTrafficContact;                                // :401
        s32 miUpdateModelsPerfMon;                                       // :403
        s32 miUpdateDetachedPartsPerfMon;                                // :404
        s32 miUpdateSkinnedJointsPerfMon;                                // :405
    };

    // ==========================================================================================
    // FindModelIndexByEntityID -- header-inline definition (see the in-class banner). Byte truth:
    // the X360 out-of-line copy @0x8259BBD0, whose asserts cite THIS header (:695/:701/:710).
    // Dispatch on the LOCAL entity id's owner byte: RACECAR -> ma8RaceCarToModelIndex, TRAFFIC ->
    // ma8TrafficToModelIndex; any other owner streams "Bad entityID finding car: 0x%X" (lowered
    // to CGS_ASSERT with the static prefix per the standing rule) and falls through to the
    // traffic table, exactly as the console control flow does.
    // ==========================================================================================
    // PS3 lines :654 / :656 / :658; ARTIST expands it twice in PhysicsModule::PostSceneUpdate (0x825ABFA0..0x825AC014).
    inline void DeformationManager::SetPlayerRaceCarEntityId(CgsSceneManager::EntityId lPlayerRaceCarEntityId)
    {
        miPlayerModelIndex = -1;
        if (lPlayerRaceCarEntityId != CgsSceneManager::K_INVALID_ENTITY_ID)
        {
            miPlayerModelIndex = FindModelIndexByEntityID(lPlayerRaceCarEntityId);
        }
    }

    inline s32 DeformationManager::FindModelIndexByEntityID(CgsSceneManager::EntityId lEntityId) const
    {
        // 0x8259BBEC..0x8259BC7C: one streamed assert for any owner but RACECAR (1) / TRAFFIC (2),
        // "Bad entityID finding car: " << id << "\n" (strings 0x8208C7C4, 0x82001CC4).
        // DWARF (the _compile/BrnPhysicsUnity dump) lists only lStrStream (:694),
        // lu16RaceCarIndex (:699) and lu16TrafficIndex (:708): the owner is read through the
        // EntityId each time, and ARTIST re-tests it after the assert (0x8259BC80).
        CGS_ASSERT_STREAM_AT(lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ||
                             lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                             "Bad entityID finding car: " << static_cast<u32>(lEntityId) << "\n",
                             CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 695);
        if (lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
        {
            const u16 lu16RaceCarIndex = lEntityId.GetEntityIndex();
            CGS_ASSERT_AT(lu16RaceCarIndex < Vehicle::ku8MaxNumRaceCars, "lu16RaceCarIndex < Vehicle::ku8MaxNumRaceCars",
                          CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 701);
            return ma8RaceCarToModelIndex[lu16RaceCarIndex];
        }
        else
        {
            const u16 lu16TrafficIndex = lEntityId.GetEntityIndex();
            CGS_ASSERT_AT(lu16TrafficIndex < 0x14u,
                          "lu16TrafficIndex < Vehicle::ku8TotalMaxNumPhysicalTraffic",
                          CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 710);
            return ma8TrafficToModelIndex[lu16TrafficIndex];
        }
    }

    // ==========================================================================================
    // ProjectSphereContactOntoBox -- header-inline: the asserts cite THIS header (:771 / :810) and ARTIST expands it twice in
    // FixUpVehicleContact (0x825DCDB0..0x825DD0A8) and in FixUpVehicleContactWithBoxes. Slides the contact point along lNormal
    // until it lies on the sphere's surface as measured along the box axis nearest to the normal; the normal out is the sum of
    // the box axes whose face the moved point lies on. __forceinline: ARTIST expands all four calls and holds no copy.
    // ==========================================================================================
    __forceinline Vector3 DeformationManager::ProjectSphereContactOntoBox(const CgsGeometric::Sphere& lWorldSphere, Vector3 lNormal,
                                                                   Vector3 lContactPoint, Matrix44Affine::InParam lBoxTransform,
                                                                   Vector3* lpNormalOut) const
    {
        // DWARF :762..:765.
        Vector3Plus lXAxisPlusNormalDotX;
        Vector3Plus lYAxisPlusNormalDotY;
        Vector3Plus lZAxisPlusNormalDotZ;
        Vector3 lPositionOut;
        lXAxisPlusNormalDotX.SetZero();
        lYAxisPlusNormalDotY.SetZero();
        lZAxisPlusNormalDotZ.SetZero();

        CGS_ASSERT_AT(rw::math::vpu::Dot(lNormal, lContactPoint - lWorldSphere.GetPosition()) > rw::math::vpu::GetVecFloat_Zero(),
                      "RwMathVPU::Dot( lNormal, lContactPoint - lWorldSphere.GetPosition() ) > RwMathVPU::GetVecFloat_Zero()",
                      CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 771);

        lXAxisPlusNormalDotX.SetVector3(lBoxTransform.XAxis());
        lYAxisPlusNormalDotY.SetVector3(lBoxTransform.YAxis());
        lZAxisPlusNormalDotZ.SetVector3(lBoxTransform.ZAxis());
        lXAxisPlusNormalDotX.SetPlus(rw::math::vpu::Dot(lBoxTransform.XAxis(), lNormal));
        lYAxisPlusNormalDotY.SetPlus(rw::math::vpu::Dot(lBoxTransform.YAxis(), lNormal));
        lZAxisPlusNormalDotZ.SetPlus(rw::math::vpu::Dot(lBoxTransform.ZAxis(), lNormal));

        // The axis nearest to the normal, its dot in the plus lane (DWARF :781 / :796 / :801).
        Vector3Plus lDirectionToResolvePlusDot = lXAxisPlusNormalDotX;
        rw::math::vpu::MaskScalar lCompYGreaterThan = rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lYAxisPlusNormalDotY.GetPlus()),
                                                                                     rw::math::vpu::Abs(lDirectionToResolvePlusDot.GetPlus()));
        lDirectionToResolvePlusDot = Vector3Plus(rw::math::vpl::VecSelect(lDirectionToResolvePlusDot.mV, lYAxisPlusNormalDotY.mV, lCompYGreaterThan.mV));
        rw::math::vpu::MaskScalar lCompZGreaterThan = rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lZAxisPlusNormalDotZ.GetPlus()),
                                                                                     rw::math::vpu::Abs(lDirectionToResolvePlusDot.GetPlus()));
        lDirectionToResolvePlusDot = Vector3Plus(rw::math::vpl::VecSelect(lDirectionToResolvePlusDot.mV, lZAxisPlusNormalDotZ.mV, lCompZGreaterThan.mV));

        // DWARF :806..:808.
        VecFloat lvfCurrentDistInAxis;
        VecFloat lvfDistanceToMove;
        Vector3 lNewContactPoint;
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(lDirectionToResolvePlusDot.GetPlus()),
                      "!RwMathVPU::IsZero( lDirectionToResolvePlusDot.GetPlus() )", CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 810);
        lvfCurrentDistInAxis = rw::math::vpu::Abs(rw::math::vpu::Dot(lContactPoint - lWorldSphere.GetPosition(), lDirectionToResolvePlusDot.GetVector3()));
        lvfDistanceToMove = rw::math::vpu::Abs((lWorldSphere.GetRadius() - lvfCurrentDistInAxis) / lDirectionToResolvePlusDot.GetPlus());
        lNewContactPoint = lContactPoint + lNormal * lvfDistanceToMove;

        // DWARF :818..:821.
        Vector3 lNewJoin = lNewContactPoint - lWorldSphere.GetPosition();
        Vector3 lNewNormal;
        VecFloat lvfNewDistanceInAxis;
        VecFloat lvfAcceptFaceNormalRadius = lWorldSphere.GetRadius() - KVF_PROJECTSPHERE_RADIUS_PADDING;
        lNewNormal.SetZero();

        lvfNewDistanceInAxis = rw::math::vpu::Dot(lNewJoin, lBoxTransform.XAxis());
        lNewNormal += rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lvfNewDistanceInAxis), lvfAcceptFaceNormalRadius),
                                            lBoxTransform.XAxis() * rw::math::vpu::Sgn(lvfNewDistanceInAxis), rw::math::vpu::GetVector3_Zero());
        lvfNewDistanceInAxis = rw::math::vpu::Dot(lNewJoin, lBoxTransform.YAxis());
        lNewNormal += rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lvfNewDistanceInAxis), lvfAcceptFaceNormalRadius),
                                            lBoxTransform.YAxis() * rw::math::vpu::Sgn(lvfNewDistanceInAxis), rw::math::vpu::GetVector3_Zero());
        lvfNewDistanceInAxis = rw::math::vpu::Dot(lNewJoin, lBoxTransform.ZAxis());
        lNewNormal += rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lvfNewDistanceInAxis), lvfAcceptFaceNormalRadius),
                                            lBoxTransform.ZAxis() * rw::math::vpu::Sgn(lvfNewDistanceInAxis), rw::math::vpu::GetVector3_Zero());

        *lpNormalOut = rw::math::vpu::Normalize(lNewNormal);
        return lNewContactPoint;
    }

    // ==========================================================================================
    // FindModelIndexByGlobalEntityID -- header-inline like its sibling above: its asserts cite THIS header
    // (:730 owner, :736 race-car index, :745 global traffic index; ARTIST 0x825B45B0, strings 0x82090BF0 /
    // 0x8208C794 / 0x82090BB4) and DWARF lists the member under BrnDeformationManager.h with locals
    // lu16RaceCarIndex (:734) and lu16TrafficGlobalIndex (:743). The owner is read through the EntityId each
    // time: ARTIST re-tests it after the assert (0x825B45FC `cmplwi r30,1 ; bne`).
    // ==========================================================================================
    inline s32 DeformationManager::FindModelIndexByGlobalEntityID(CgsSceneManager::EntityId lID)
    {
        CGS_ASSERT_AT(lID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ||
                      lID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                      "lID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                      "lID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE",
                      CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 730);
        if (lID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
        {
            const u16 lu16RaceCarIndex = lID.GetEntityIndex();
            CGS_ASSERT_AT(lu16RaceCarIndex < Vehicle::ku8MaxNumRaceCars, "lu16RaceCarIndex < Vehicle::ku8MaxNumRaceCars",
                          CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 736);
            return ma8RaceCarToModelIndex[lu16RaceCarIndex];
        }

        const u16 lu16TrafficGlobalIndex = lID.GetEntityIndex();
        CGS_ASSERT_AT(lu16TrafficGlobalIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC, "lu16TrafficGlobalIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC",
                      CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 745);
        return ma8GlobalTrafficToModelIndex[lu16TrafficGlobalIndex];
    }

    // ==========================================================================================
    // The per-car queries -- header-inline like the lookups above: the asserts
    // cite THIS header (:530 / :540 / :560) and DWARF's callers inline them from its lines :511..:561.
    // ARTIST emits them with the VehicleManager code that calls them (0x825C2260 / 0x825C22D0 /
    // 0x825C2338).
    // ==========================================================================================
    // The (non-swept) world-space collision spheres for the car with entity id lEntityId. A missing
    // model returns -1 without an assert and leaves the out pointer untouched (0x825C2284).
    inline s32 DeformationManager::GetSpheresForCar(CgsSceneManager::EntityId lEntityId,
                                                    const CgsGeometric::Sphere** lppSpheresOut)
    {
        const s32 liIndex = FindModelIndexByEntityID(lEntityId);
        // Found case first: ARTIST 0x825C2284 branches the miss to a trailing `li r3,-1`.
        if (liIndex >= 0)
        {
            return mpaModels[liIndex].GetWorldSpaceSpheres(lppSpheresOut);
        }
        return -1;
    }

    // The continuous (swept) collision spheres for the car with entity id lEntityId.
    inline s32 DeformationManager::GetSweptSpheresForCar(CgsSceneManager::EntityId lEntityId,
                                                         const CgsGeometric::SweptSphere** lppSpheresOut)
    {
        const s32 liIndex = FindModelIndexByEntityID(lEntityId);
        CGS_ASSERT_AT(liIndex != -1,
            "liIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 530 /* ARTIST 0x825C22FC */);
        return mpaModels[liIndex].GetSweptSpheres(lppSpheresOut);
    }

    // Whether the car with entity id lEntityId is frozen (assert :560, inlined at 0x8262BBF8..0x8262BC48).
    inline bool DeformationManager::IsFrozen(CgsSceneManager::EntityId lEntityId) const
    {
        const s32 liIndex = FindModelIndexByEntityID(lEntityId);
        CGS_ASSERT_AT(liIndex != -1,
            "liIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 560);
        return mpaModels[liIndex].GetVehiclePhysics()->IsFrozen();
    }

    // Whether the car with entity id lEntityId currently runs continuous (swept-sphere) collision.
    inline bool DeformationManager::IsUsingSweptSpheres(CgsSceneManager::EntityId lEntityId)
    {
        const s32 liIndex = FindModelIndexByEntityID(lEntityId);
        CGS_ASSERT_AT(liIndex != -1,
            "liIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 540 /* ARTIST 0x825C2368 */);
        return mpaModels[liIndex].IsUsingSweptSpheres();
    }
}
}

// ==========================================================================================
// DeformationManager::ClearModelStoredContacts -- header-inline: DWARF lists the member under
// BrnDeformationManager.h:323 with local liModelIndex at :876 and ARTIST bakes its
// `liModelIndex != -1` tripwire at :878 into every caller (ClearSnappedNetworkTrafficContacts
// 0x825F37F0, ClearSnappedNetworkCarContacts 0x8261A8D0): the FindModelIndexByEntityID call, the
// assert, then the inline mpaModels[liModelIndex] indexing (lis 1 / ori 0x2900 / mulli 0x6780 /
// lwzx / add) and ClearStoredContacts. DeformableObject must be complete here.
// ==========================================================================================

namespace BrnPhysics
{
namespace Deformation
{
    inline void DeformationManager::ClearModelStoredContacts(CgsSceneManager::EntityId lModelPhysicsId)
    {
        const s32 liModelIndex = FindModelIndexByEntityID(lModelPhysicsId);
        CGS_ASSERT_AT(liModelIndex != -1, "liModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 878);
        mpaModels[liModelIndex].ClearStoredContacts();
    }
}
}


namespace BrnPhysics { namespace Deformation {
    inline DeformableObject* DeformationManager::GetPlayerCarModel()
    {
        // ARTIST 0x825B4514..0x825B4588 streams the message and names this header with line 677 (assert_kind:
        // stream, "..\\..\\..\\GameSource\\Physics/DeformationManager/BrnDeformationManager.h").
        CGS_ASSERT_STREAM_AT(miPlayerModelIndex >= 0,
                             "Trying to access deformable object for player when it isn't active",
                             CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 677);
        return &mpaModels[miPlayerModelIndex];
    }
}}
