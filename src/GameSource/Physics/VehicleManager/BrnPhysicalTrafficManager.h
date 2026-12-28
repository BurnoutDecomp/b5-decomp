#pragma once

// BrnPhysics::Vehicle::PhysicalTrafficManager - the manager that owns the pool of physical
// traffic vehicles (up to ku8TotalMaxNumPhysicalTraffic == 20) and bridges traffic events
// to/from the physics simulation. This is a minimal OWNING reconstruction of the manager
// class: the member SEQUENCE is taken verbatim from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/.../BrnPhysicalTrafficManager.h), and the 12 functions
// owned by this TU (the accessors, the buffer allocate/bridge, the entity-id helpers and
// ResetAboveGroundTestResults) are defined against these members BY NAME in
// BrnPhysicalTrafficManager.cpp.
//
// POINTER-WIDTH DIVERGENCE (flagged): the X360 build is 32-bit, so its absolute member
// offsets (e.g. mpaTrafficVehicles @ this+103604, mu8GlobalToPhysicalEntityIndexMap @
// this+104688, mUsedTrafficVehicles word base @ this+104552) assume 4-byte pointers. On the
// 64-bit host the void*/pointer members are 8 bytes, so these absolute offsets DO NOT
// reproduce. Per project rule we pin members BY NAME + SEQUENCE and do NOT static_assert
// absolute manager offsets across pointer members. Only pointer-free sub-struct sizes are
// asserted.
//
// The many sibling types this manager embeds/points at (TrafficPhysics, VehicleDriver,
// SimpleVehiclePhysics, the debug component, the IO interfaces) are their own future TUs;
// they are forward-declared or minimally sliced here only as far as this TU's 12 functions
// require, and flagged where a future TU must complete them.
//
// ============================================================================================
// OPEN FINDINGS, 2026-08-03 (the Construct wave). Read before growing this header.
//
// (1) FIXED HERE: the `ArticulatedJointPool` slice below was **720 bytes too small** (112 vs the
//     real 832). PhysicalTrafficManager::Construct @0x82636CA8 proves 832 two ways:
//       ArticulatedJointPool::Construct(this + 131072 - 0x6B40) == this + 103616, and the next
//       member it writes is `stfsx f0, r31, 0x19800` == this + 104448.  104448 - 103616 == 832.
//     And the REAL class (declared inside BrnArticulatedJointPool.cpp) is exactly 832:
//       10 joints * 80 + BitArray<10> 8 + BitArray<10> 8 + 4 floats == 800 + 16 + 16 == 832.
//     With the old 112 the embedded pool overran into mfJointSwingBreakVelocity the moment
//     anything constructed it, and every member from mfJointSwingBreakVelocity onwards was
//     seated 720 bytes early -- including mUsedTrafficVehicles, whose own comment here claims
//     "X360 word base this+104552", an offset the declarations did not produce.
//
// (2) CLOSED 2026-08-03 (task #113). ZERO ODR FORKS LEFT, was four (really five). This header
//     used to define, at namespace scope in BrnPhysics::Vehicle, its own private copies of names
//     that already have real definitions elsewhere in the SAME namespace:
//        PhysicalTrafficManagerDebugComponent  retired
//        VehicleDriver                         retired
//        TrafficPhysics                        retired (task #112)
//        ArticulatedJointPool                  retired (task #113) -- had no header to include; it
//                                              has one now: VehiclePhysics/BrnArticulatedJointPool.h
//        ArticulatedJointCreateBuffer          retired (task #113) -- the FIFTH, which nobody had
//                                              counted: a 16-byte opaque standing in for the
//                                              2032-byte class BrnPhysicalTrafficManagerIO.h owns.
// That one was an ALLOCATION BUG, not a stand-in --
//                                              see the note at its old seat.
// THE STANDING LESSON, now four for four: a local stand-in for a type that has (or should
//     have) a real owner elsewhere is THE recurring defect in this header. When you open it, grep
//     every namespace-scope type it declares against the rest of the tree before adding anything.
//
// THE MEASURED CONSEQUENCE: this TU is MOUNTED as of task #113. The previous wave measured
//     the mount at UNRESOLVED COUNT = 1
//         ?SendCreateRemoveJointEvents@ArticulatedJointPool@Vehicle@BrnPhysics@@QEAAXPEBXPEAU...
//     and read that as "one body away". It was not: that mangled name -- `PEBX` for the request
//     interface, non-const `PEAU` for the buffer -- is the FORK's signature, and the DWARF has
//     `(VehicleOutputRequestInterface*, const ArticulatedJointCreateBuffer*)`. No faithful body
//     could ever have defined the symbol that call site asked for. De-forking first, as the
//     TrafficPhysics wave's note instructed, is what made the body land on the right symbol.
//
// THE OLD NOTE'S REASON FOR LEAVING THE TrafficPhysics FORK ALONE WAS WRONG, TWICE OVER. It
//     said de-forking it "means pulling VehiclePhysics.h in here, which is its own wave" -- pulling
//     VehiclePhysics.h in cost ONE include and broke nothing; and it said the real class is LARGER
//     on the host "(pointer widening -- the same +176 drift this header already tabulates)". It is
//     **SMALLER**: 4960 against the console's 5168, because several embedded sub-types are minimal
//     owning slices (SimpleVehicleAttribs is 20 bytes against 240), and pointer widening does not
//     come close to making that back. The whole-manager drift therefore moved +192 -> **-3968**, in
//     the opposite direction the note predicted. MEASURED, not reasoned.
//
// VehicleDriver is DE-FORKED as of 2026-08-03 (the Construct-blocker wave), and the old
//     note's reasoning was wrong about it: BrnVehicleDriver.h does NOT pull VehiclePhysics.h in
//     (it needs only types.hpp + BrnCommonTypes.h + SharedIO/BrnVehicleDriverControls.h), so that
//     fork was separable from the other two and cost one include. It was also the one fork that
//     BLOCKED WORK: BrnVehicleManager.h includes the real BrnVehicleDriver.h, so this header and
//     that one could not meet, and VehicleManager::Construct @0x8263B7C8 must call both
//     VehicleDriver::Construct and PhysicalTrafficManager::Construct.
//     The gate is real, not a comment: BrnVehicleManager_layout_check.cpp (mounted) now includes
//     THIS header and BrnVehicleManager.h together, so a re-fork fails the build.
//
// (3) STILL OPEN -- the host layout does not reproduce the X360 offsets even where no pointer is
//     involved. Measured host sizes vs the X360 values the asm implies:
//        CgsResource::ResourceHandle       16   vs   8   (VehicleManager's maRaceCar*Handles
//                                                         arrays independently prove 8)
//        Array<EntityId,20>                84   vs  88   (104464 .. 104552)
//        EventQueue<s8,50>                 72   vs  64   (104624 .. 104688)
//        PhysicalTrafficManagerDebugComponent  48 vs 32  (105616 .. 105648)
//     Per project rule this TU is written BY NAME, so the bodies are correct regardless. The old
//     note ended "a PhysicalTrafficManager _AssertLayout() cannot be written until those three are
//     settled" -- that was too pessimistic; see (4). The head of the class IS pointer-free and is
//     now pinned, and the tail is pinned by the DERIVED X360 size below.
//
// (4) THE X360 sizeof(PhysicalTrafficManager) IS 105648, DERIVED TWO INDEPENDENT WAYS
//     This number matters far outside this header: BrnVehicleManager.h
//     carried this class as an opaque span of **103360** bytes (+44768..+148128) and concluded from
//     that span that the real class "overruns by +2480" and so cannot be embedded. THE SPAN WAS
//     WRONG BY 2288 BYTES, and the header's own notes contradicted it -- it simultaneously claimed
//     the span ended at +148128 AND that this class's mu8GlobalToPhysicalEntityIndexMap (X360
//     in-class +104688) folds to VehicleManager +149456 == 44768 + 104688, which is 2128 bytes past
//     the end of the span it had just declared.
//
//     DERIVATION A -- forward from the asm, every link literal in PhysicalTrafficManager::Construct
//     @0x82636CA8 (re-pulled first-hand this wave, 99 instructions):
//        maFullTrafficPhysics   @0      `mulli r11, r29, 0x1430` x20            -> 20*5168 = 103360
//        maTrafficEntityIDs     @103360 `addi r8,r11,0x64F0 ; slwi r9,r8,2 ;
//                                        stwx -1, r9, r31` for i<20             -> 4*(i+25840)
//        mpaTrafficDrivers      @103600 `ori r11,r11,0x194B0 ; stwx 0`          (and 103604/8/12)
//        mArticulatedJointPool  @103616 `addi r3,r3,-0x6B40 ; bl ...Construct`  832 bytes
//        mfJointSwingBreakVel   @104448 `ori r5,r5,0x19800 ; stfsx`             (+4/+8/+0xC bool)
//        mUsedTrafficVehicles   @104552 `addi r6,r6,-0x6798 ; std 0`  -- then EIGHT more `std 0`
//                                        at 104560/68/76/84/104600/08/16: nine 8-byte BitArrays
//                                        spanning 104552..104624 exactly
//        mUnusedPotentialTraffic@104624 `addi r3,r3,-0x6750 ; bl char_50___Construct`  X360 64B
//        mu8GlobalToPhysical... @104688 (104624 + 64; the asm's own `cmplwi 0x258` sizes it 600)
//        mavfLowestPointWorld.. @105296 (105288 -> 16-aligned; 20 * 16 == 320)
//        mDebugComponent        @105616 `addis r29,r31,2 ; addi r29,r29,-0x6370`, then stores at
//                                        +0xC/0x10/0x14/0x18..0x1E -> last byte 0x1E, X360 size 32
//        => 105616 + 32 == 105648, and 105648 % 16 == 0 (this class is 16-aligned: VecFloat).
//
//     DERIVATION B -- backward from VehicleManager, which is an INDEPENDENT closure. The DecFIGS
//     DWARF puts `PotentialContact[128] maNonPhysicalContacts` + `int32_t miNonPhysicalContactCount`
//     between this manager and mDiscardedContacts (BrnVehicleManager.h:847/850/851/854), and
//     mDiscardedContacts is asm-pinned at VehicleManager +160672. sizeof(PotentialContact) is 80
//     (3 x Vector3 + 2 VolumeInstanceId + 2 u32 + 2 u16, 16-aligned -- 80 for either a 4- or an
//     8-byte VolumeInstanceId). So:
//        44768 + S + 128*80 + 4 -> padded to 16 -> 160672   =>   S == 105648, uniquely.
//     S = 105632 leaves a 28-byte hole (impossible, the pad is < 16); S = 105664 overshoots.
//     Two derivations, no shared assumption, same number.
//
//     ⇒ THE MEASURED HOST SIZE IS 101680, SO THE DRIFT IS **-3968** (2026-08-03, the de-fork wave;
//       it was +192 while maFullTrafficPhysics was a byte-pinned `u8[5168]` stand-in). Both numbers
//       measured with `char (*p)[sizeof(T)] = 1;`. BrnVehicleManager.h embeds this class by name at
//       +44768 and adds KU_HOST_DRIFT_AFTER_TRAFFIC_MANAGER to every downstream offsetof assert.
//       Do NOT "absorb" it by shrinking a neighbouring pad: maNonPhysicalContacts is a real DWARF
//       member with a derived size, and shrinking it would be inventing layout.
//
// AND IT IS ACCOUNTED FOR MEMBER BY MEMBER -- it is not a residue. Walking both layouts in
//     parallel (X360 offset -> host offset, running delta in the last column):
//        maFullTrafficPhysics       0      ->      0        0    (TrafficPhysics 4960 vs 5168, x20)
// maTrafficEntityIDs         103360 ->  99200    -4160    MEASURED (compiler offsetof)
//        maTrafficCarModelHandles   103440 ->  99280    -4160
//        mpaTrafficDrivers          103600 ->  99600    -4000    (ResourceHandle 16 vs 8, x20: +160)
//        mArticulatedJointPool      103616 ->  99632    -3984    (four pointers 4 -> 8: +16)
//        mfJointSwingBreakVelocity  104448 -> 100464    -3984    (pool is u8[832] on both)
//        maRecycledTrafficThisFrame 104464 -> 100480    -3984
//        mUsedTrafficVehicles       104552 -> 100568    -3984    (Array 84 vs 88 costs -4, then the
//                                                                 BitArray's 8-alignment gives it back)
//        mUnusedPotentialTrafficQ.  104624 -> 100640    -3984    (nine BitArrays, 8 bytes on both)
//        mu8GlobalToPhysical...     104688 -> 100712    -3976    (EventQueue<s8,50> 72 vs 64: +8)
//        mavfLowestPointWorldSpace  105296 -> 101312    -3984    (X360 needs 8 bytes of 16-align pad
//                                                                 after the 600-byte map; the host,
//                                                                 already 16-aligned, needs none)
//        mDebugComponent            105616 -> 101632    -3984
//        end of class               105648 -> 101680    -3968    (debug component 48 vs 32: +16)
//     The two ENDS of that column are compiler-measured (99200 and 101680); the interior is the
//     previously-measured host column shifted by the array's -4160, which is forced rather than
//     assumed: TrafficPhysics is 16-aligned and 99200 % 16 == 0, so nothing behind the array can
//     re-align. Two of the steps are alignment give-and-take rather than width, which is why the
//     naive width sum (160+16+8+16 = 200) never matched the +192 the old table ended on: it
//     double-counts the Array's -4 and misses the map's -8 of pad.
//
// ONE ASYMMETRY WORTH KNOWING, found by tamper-testing: the 600-vs-601 choice for
//     mu8GlobalToPhysicalEntityIndexMap (asm `cmplwi 0x258` vs the DWARF's 601) does NOT change the
//     X360 size -- 105288 and 105289 both round to the same 105296 -- but it DOES change the host
//     size, because the host map does not start on the same alignment phase as the console's and 601
//     can push the 16-aligned VecFloat array a whole slot out. So the derived X360 constant is
//     robust to that choice and the host drift is not; re-measure the drift if the map is re-sized.
//
// (5) THE CONSTRUCTOR IS DEFINED INLINE IN THIS HEADER. VehicleManager embeds this class BY
//     VALUE, VehicleManager is embedded by value in PhysicsModule, and PhysicsModule's constructor
//     is mounted -- so the implicit constructor chain references this symbol from mounted code.
//     An empty body would leave mpaTrafficDrivers / mpaTrafficVehicles / mpaSimpleVehiclePhysics /
//     mpArticulatedJointCreateBuffer as uninitialised garbage that every later `!= NULL` check
//     reads as "already allocated". Inlining keeps the real initialiser list, gives it exactly one
//     definition, and cannot decay into an empty body later.
// ============================================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                            // EntityId, Vector3, CgsID, ResourceHandle
#include "GameShared/GameClasses/Containers/CgsBitArray.h"             // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/Containers/CgsArray.h"               // Array<T,N>
#include "GameShared/GameClasses/Module/CgsEventQueue.h"              // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"          // CgsModule::IOBufferStack
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h" // CgsResource::ResourceHandle
#include "GameSource/BurnoutConstants.h"                              // EActiveRaceCarIndex
#include "GameSource/World/BrnEntityTypes.h"                          // BrnWorld::E_ENTITYTYPE_* (GetGlobalEntityIDFromPhysicsEntityID's owner test)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameShared/GameClasses/Core/CgsAssert.h"             // CGS_ASSERT_AT (the header-inline Safe lookup)
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (GetPhysicsEntityIDFromGlobalEntityID's streamed assert)
#include "GameShared/GameClasses/Physics/CgsRigidBody.h"       // CgsPhysics::RigidBodyId (GetEntityId)
// The path ARTIST's asserts bake for this header (h:943 / :944 ...): d:\p4\b5_main\...\physics\vehiclemanager\.
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnPhysicalTrafficManager.h"
// TestForNearMissFreakOut takes a PotentialContact BY
// VALUE (DWARF :386, and the X360 splits the 80-byte record across r4..r10 + three stack slots),
// so the complete type is needed here -- the pointer-only forward declaration below no longer
// covers every use.
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"    // KU_ENTITYTYPE_TRAFFIC_VEHICLE
// DE-FORKED 2026-08-03: this header used to declare its own opaque
// `struct PhysicalTrafficManagerDebugComponent { void* mpVTable; u8 mOpaque[60]; };` at namespace
// scope, a second definition of a name that already had a real one. The real class is included.
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManagerDebugComponent.h"
// DE-FORKED 2026-08-03 (second one): `struct VehicleDriver { u8 mOpaque[224]; }` used to be
// declared at namespace scope below. The real struct lives here and is 224 bytes, so the stride
// this header depends on is unchanged -- see the note at the old fork's seat.
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnVehicleDriver.h"
// DE-FORKED 2026-08-03 (third one): `struct TrafficPhysics { void Construct(); u8[5168]; }` used
// to be declared at namespace scope below. The real class -- and, transitively, VehiclePhysics and
// SimpleVehiclePhysics -- is included here. See the note at the old fork's seat for why the mangled
// name made this a correctness item and not a tidiness one.
#include "GameSource/Physics/VehicleManager/VehiclePhysics/TrafficPhysics.h"
// DE-FORKED 2026-08-03 (fourth and fifth, task #113 -- finding (2) is now CLOSED).
//   * `struct ArticulatedJointPool { int Construct(); void SendCreateRemoveJointEvents(const void*,
//      ArticulatedJointCreateBuffer*); u8 mOpaque[832]; }` used to be declared at namespace scope
//     below. The real class had no header at all (it was declared inside
//     VehiclePhysics/BrnArticulatedJointPool.cpp); it has one now and it is included here.
//   * `struct ArticulatedJointCreateBuffer { u8 mOpaque[16]; }` used to be declared below too --
//     and THAT one was never a layout-neutral stand-in: the real class is 2032 bytes.
// See the notes at the two old fork seats for the measured consequences of each.
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnArticulatedJointPool.h"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManagerIO.h"

// UpdateVehiclePhysics-wave collaborator (pointer-only on this surface).
namespace BrnPhysics { namespace Vehicle { struct VehicleManagerOutputInterface; } }

// ProcessTrafficMaintenanceEvents' remaining parameter
// types, pointer use only. CLASS KEYS CHECKED AGAINST THE SINGLE HOME OF EACH BEFORE WRITING
// THEM, per the standing ODR-fork rule -- BrnVehicleInputInterface.h:28 and
// BrnVehicleOutputInterface.h:62 both spell `struct alignas(16)` (the alignment belongs to the
// definition, not the declaration), and BrnDeformationInputInterface.h:20 spells `class`.
namespace BrnPhysics { namespace Vehicle { struct VehicleInputInterface;
                                           struct VehicleOutputInterface; } }
namespace BrnPhysics { namespace Deformation { class DeformationInputInterface; } }

// ValidateTrafficContact collaborators, pointer use only.
// Class key `struct`, matching CgsPotentialContact.h / the TriangleCacheInterface home.
namespace CgsSceneManager { namespace SceneManagerIO { class PotentialContact;
                                                       struct TriangleCacheInterface; } }

// PrepareTriangleCache's parameter, pointer use only.
// Class key `struct`, matching the single home CgsSceneManagerIO.h:31.
namespace CgsSceneManager { namespace SceneManagerIO { struct InputBuffer_Update; } }

// the traction-line pair's collaborators, pointer use only.
// Class keys match their single homes -- CgsCollisionGenerator.h spells CollisionGenerator
// `struct`, CgsSimpleDataStreamProducer.h spells both stream types `struct`.
namespace CgsSceneManager { namespace CgsCollision { struct CollisionGenerator; } }
namespace CgsMemory { struct SimpleDataStreamProducer; struct SimpleDataStreamResultIterator; }

// UpdateTrafficPhysicsPostSimulation only forwards this buffer to the joint-spy pass.
// Class key matches CgsPhysicsSimulationModuleIO.h.
namespace CgsPhysics { namespace PhysicsSimulationIO { struct OutputBuffer; } }

// AddArticulatedJointContacts' only parameter, pointer use only. Class key `struct`, matching the
// single home BrnPhysicsModuleIO_PotentialContactInterface.h:54 (MSVC mangles struct vs class).
namespace BrnPhysics { namespace PhysicsModuleIO { struct PotentialContactInterface; } }

// The physics resource allocator Prepare carves the three traffic pools from. Class key
// `struct` per rwcore_structs.h:168 (MSVC mangles struct vs class).
namespace rw { struct IResourceAllocator; }

// ComputeTrafficVehicleInertia's out-parameter, pointer
// use only. Class key `class` per vendor/renderware/include/rw/physics/inertia.h:55.
namespace rw { namespace physics { class Inertia; } }

namespace BrnPhysics
{
// Forward decl of the streamed deformation model spec (real home
// BrnPhysics::Deformation::StreamedDeformationSpec, BrnStreamedDeformationSpec.h) --
// PhysicalTrafficVehicle::PreparePhysical takes it by pointer and reads its bounding box.
namespace Deformation { struct StreamedDeformationSpec; }
// Forward decl, pointer use only (ClearSnappedNetworkTrafficContacts' parameter). Class key `struct`,
// matching its single home BrnDeformationManager.h.
namespace Deformation { struct DeformationManager; }
namespace Vehicle
{

// X360 debug control storage, defined once in BrnPhysicalTrafficManager.cpp and read by
// PhysicalTrafficVehicle::Update. The debug component binds the same bool cell.
extern bool gbAllowTrafficFreezing;

// BrnPhysicalTrafficManager.cpp:46 (DWARF), defined there: RemoveTrafficVehicle's last argument
// from SendTrafficVehicleRecycledEvents and CheckForTrafficHittingWater.
extern bool KB_DO_NOT_FAIL_IF_RIGID_BODY_NOT_FOUND;

// Forward decls for the PhysicalTrafficVehicle wave-8 method params (real homes elsewhere; only
// pointers/refs are taken here so incomplete types suffice).
// CLASS-KEYS CORRECTED 2026-08-03 with the TrafficPhysics de-fork: including the real
// TrafficPhysics.h drags in VehiclePhysics.h / BrnSimpleVehiclePhysics.h, which declare
// VehicleAttribs and BrnPlayerDriverControls for real. The keys here said `struct VehicleAttribs`
// against the real `class`, and `class BrnPlayerDriverControls` against the real `struct` -- a
// C4099 apiece and, more to the point, a second reading of what those names are.
// CreatePhysicalTrafficEvent and RaceCarPhysics keep their forward declarations (neither header is
// pulled in here; only pointers/refs to them appear).
class CreatePhysicalTrafficEvent;   // spawn event -- SharedIO/BrnVehicleEvents.h
struct CreateAirRamEvent;            // air-ram event -- SharedIO/BrnVehicleEvents.h (ProcessAddAirRamEvent arg)
class  RaceCarPhysics;               // the checking race car -- RaceCarPhysics.h
// The two create/remove drain element types. Only
// EventQueue<T,N>* PARAMETERS name them here, so the incomplete type suffices and
// BrnVehicleEvents.h stays out of this header. Class keys checked against their single home
// (SharedIO/BrnVehicleEvents.h:300 / :409) -- MSVC mangles struct vs class.
class RemoveTrafficEvent;
class CreateArticulatedTrafficEvent;
class UpdateNetworkTrafficEvent;    // network transform event -- SharedIO/BrnVehicleEvents.h
                                     // (UpdateNetworkTrafficVehicle arg)

// SimpleVehiclePhysics: the per-vehicle physics body, pointed at by mpVehicleBody and by
// mpaSimpleVehiclePhysics. This manager only takes/returns SimpleVehiclePhysics*
// (GetVehiclePhysics) and, in ResetAboveGroundTestResults, reaches into its above-ground-test
// sub-objects.
// THE FORWARD DECLARATION HERE WAS `struct SimpleVehiclePhysics;` AGAINST THE REAL `class`
// (BrnSimpleVehiclePhysics.h:99). It is gone: the real header now arrives with TrafficPhysics.h,
// which is strictly better -- ResetAboveGroundTestResults can reach the sub-objects BY NAME through
// a complete type instead of through the incomplete one it was flagged against.

// ku8TotalMaxNumPhysicalTraffic: the pool capacity asserted throughout this TU
// ("liVehicle < ku8TotalMaxNumPhysicalTraffic", upper bound 20).
const u8 KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC = 20;

// ku8MaxNumFullyPhysicalTraffic: the capacity of maFullTrafficPhysics, named by GetFullTrafficPhysics' range assert
// (BrnPhysicalTrafficManager.h:904, ARTIST string 0x82090EE8).
const u8 KU8_MAX_NUM_FULLY_PHYSICAL_TRAFFIC = 20;

// KU8_INVALID_MAP (BrnPhysicalTrafficManager.h:428): the sentinel stored in
// mu8GlobalToPhysicalEntityIndexMap for "no physical traffic vehicle for this global id"
// (the X360 `cmplwi 0x7F` checks in ValidateAndFixUpTrafficTrafficContact).
const u8 KU8_INVALID_MAP = 127;

// KU_NUM_BITS_FOR_ENTITY_NUM: the entity-index field width inside an EntityId
// (CgsEntityId.h:116 assert "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)"). The X360
// packs an EntityId as (entityIndex << 10) | (ownerType << 24); the index field is 14 bits.
const u32 KU_NUM_BITS_FOR_ENTITY_NUM = 14;

// KVF_RESET_ON_WATER_HEIGHT (DWARF BrnPhysicalTrafficManager.h:55, BrnPhysics::Vehicle,
// `const VecFloat`): how far below a traffic car's lowest point its down-ray may hit water and
// still count as "in the water". A dynamic-init VecFloat on the console: unk_82FB92D0 is 0 in the
// image and its one writer is the CRT thunk 0x82C5B808 (`lfs flt_8208F834` == 0x3E800000 == 0.25f ;
// vspltw ; stvx128). Readers: CheckForTrafficHittingWater (0x8261DF64) and the debug
// DrawResetOnWaterHeight (0x825EE1F4).
const VecFloat KVF_RESET_ON_WATER_HEIGHT(0.25f);   // 0x8208F834

// KU_ENTITYTYPE_TRAFFIC_VEHICLE MOVED OUT 2026-08-03 (task #113) to BrnVehicleConstants.h,
// included above. It was defined here AND, identically, at BrnArticulatedJoint.h:42 -- each
// comment describing itself as a mirror of the other. That cost nothing while the two headers
// could not meet; the ArticulatedJointPool de-fork made them meet and it became a hard C2374.
// It is the same defect class as the five type forks in finding (2), one level down.

// ---- Minimal slices of un-homed sibling types this TU touches BY NAME ----------------

// TrafficPhysics: the per-vehicle full-physics block (BrnPhysicalTrafficManager.h:396,
// maFullTrafficPhysics[20]).
//
// DE-FORKED 2026-08-03 (the TrafficPhysics::Construct wave). This slot used to hold a second,
// opaque `struct TrafficPhysics { void Construct(); u8 mOpaque[5168]; };` at namespace scope in
// BrnPhysics::Vehicle -- a redefinition of the class VehiclePhysics/TrafficPhysics.h already owns,
// disagreeing with it on the class-key AND on the bases. The real header is included above.
//
// WHY IT HAD TO GO, and why it was not tidiness: the mangled name
// `?Construct@TrafficPhysics@Vehicle@BrnPhysics@@QEAAXXZ` encodes neither the class-key nor the base
// list, so the slice's `void Construct();` and the real class's `void Construct();` are THE SAME
// SYMBOL. A body written against the real class would have linked against this call site silently,
// with the array strided by the console's 5168 while the real host class is a different size --
// writing mRandom (host +0x1330) into the neighbouring element's storage on every one of the twenty
// iterations. This is exactly the trade BrnVehicleManager.h refused for maRaceCarVehicles when it
// folded that array from a byte-pinned record to the real RaceCarPhysics[8]; the same fold, for the
// same reason, is done here.
//
// WHAT IT COSTS, stated rather than hidden: sizeof(TrafficPhysics) is 4960 on the host against the
// X360's 5168 (the reconstruction carries minimal owning slices for several embedded sub-types --
// SimpleVehicleAttribs is 20 bytes against the console's 240 -- deliberately, per the project rule
// that unrecovered interiors are never faked as padding). So maFullTrafficPhysics[20] is
// 20 * 208 == 4160 bytes shorter here and every member behind it moves DOWN by that much. That is
// carried explicitly in finding (4) below and in BrnVehicleManager.h's
// KU_HOST_DRIFT_AFTER_TRAFFIC_MANAGER, never absorbed into a neighbouring pad.

// VehicleDriver: the AI/driver block, pointed at by mpaTrafficDrivers (stride 224 / 0xE0 from
// GetTrafficDriver).
//
// DE-FORKED 2026-08-03. This slot used to be a second, opaque `struct VehicleDriver
// { u8 mOpaque[224]; }` at namespace scope in BrnPhysics::Vehicle -- a redefinition of the real
// struct that VehiclePhysics/BrnVehicleDriver.h already owns. The real header is included above
// and the stride assert below is what keeps the two readings honest.
//
// CORRECTION to finding (2) in the banner, which said de-forking "means pulling VehiclePhysics.h
// in here, which is its own wave". That is true of TrafficPhysics and ArticulatedJointPool -- both
// really do derive from VehiclePhysics -- but it was NOT true of VehicleDriver: BrnVehicleDriver.h
// stands alone (types.hpp + BrnCommonTypes.h + SharedIO/BrnVehicleDriverControls.h) and pulls no
// physics body in. The three forks were not one problem; this one was separable and is gone.
//
// WHY IT MATTERED: while the fork stood, this header and BrnVehicleManager.h (which includes the
// real BrnVehicleDriver.h for maRaceCarDrivers[8] / mPlayerAiDriver) could not be included in the
// same translation unit -- a hard C2011. VehicleManager::Construct @0x8263B7C8 has to call BOTH
// VehicleDriver::Construct and PhysicalTrafficManager::Construct, so the fork was a compile-level
// blocker on that function, not just a latent tidiness item.
CGS_STATIC_ASSERT((sizeof(VehicleDriver) == 224),
              "VehicleDriver is 224 bytes (0xE0) -- the X360 GetTrafficDriver stride "
              "(*(this+103600) + 224*idx) and VehicleManager::Construct's `addi r25, r25, 0xE0`");

// PhysicalTrafficVehicle: pointed at by mpaTrafficVehicles (stride 64 / 0x40 from the
// GetTrafficVehicle accessors). The member layout below is verbatim from the DecFIGS DWARF
// (BrnPhysicalTrafficVehicle.h) and is what this TU reads BY NAME:
//   IsTrafficVehicleSimple reads mu8PhysicalType (X360 +0x32 == 50)
//   GetVehiclePhysics reads mpVehicleBody         (X360 +0x1C == 28)
// FLAG: the methods of PhysicalTrafficVehicle are its own future TU; only the data layout is
// reproduced here so this manager TU can index it.
struct PhysicalTrafficVehicle
{
    enum EPhysicalTrafficType
    {
        E_PHYSICAL_TRAFFIC_TYPE_FULL  = 0,
        E_PHYSICAL_TRAFFIC_TYPE_SIMPLE = 1,
        E_PHYSICAL_TRAFFIC_TYPE_COUNT = 2,
    };
    enum EArticulatedJointState
    {
        E_ARTICULATE_JOINT_NONE     = 0,
        E_ARTICULATE_JOINT_ATTACHED = 1,
        E_ARTICULATE_JOINT_COUNT    = 2,
    };
    enum EArticulatedVehicleType
    {
        E_ARTICULATE_VEHICLE_NONE    = 0,
        E_ARTICULATE_VEHICLE_CAB     = 1,
        E_ARTICULATE_VEHICLE_TRAILER = 2,
        E_ARTICULATE_VEHICLE_COUNT   = 3,
    };

    // DWARF BrnPhysicalTrafficVehicle.h:196, defined in the header: the range assert names the header's line 506
    // (ARTIST 0x825C0554..0x825C0580 inlines it at the first site of GetArticulationPointLocalSpace and keeps the
    // out-of-line copy 0x825B3358 for the second site).
    EArticulatedVehicleType GetArticulatedVehicleType() const
    {
        CGS_ASSERT_AT(meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT,
                      "meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT",
                      "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h", 506);
        return meArticulatedVehicleType;
    }

    // BrnPhysicalTrafficVehicle.h:108 (DWARF). ARTIST inlines it as the bare `lwz 0x2C`
    // (RecycleTrafficVehicle 0x8262DA98); the PS3 copy's joint-state asserts are not in it.
    s32 GetArticulatedJointIndex() const { return miJointIndex; }
    // DWARF header-inline: ProcessCreateArticulatedTrafficEvents 0x826490DC / 0x82649108 (assert h:565).
    void SetArticulatedJointIndex(s32 liJointIndex)
    {
        CGS_ASSERT_AT(liJointIndex >= -1 && liJointIndex < ArticulatedJointPool::KI_NUM_JOINTS,
                      "liJointIndex >= -1 && liJointIndex < kiMaxArticulatedTrafficVehicles",
                      "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h", 565);
        miJointIndex = liJointIndex;
    }

    // ---- wave-7 methods (bodied in BrnPhysicalTrafficManager.cpp) ----------------------------
    // @0x825C0148: assert fully-physical and return mpVehicleBody as the concrete full-physics body.
    // DWARF header-inline (assert BrnPhysicalTrafficVehicle.h:391): UpdateTrafficPhysics 0x82644598..0x826445DC expands it.
    TrafficPhysics* GetFullTrafficPhysics()
    {
        CGS_ASSERT_AT(IsFullyPhysical(), "IsFullyPhysical()",
                      "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h", 391);
        return reinterpret_cast<TrafficPhysics*>(mpVehicleBody);
    }
    // DWARF BrnPhysicalTrafficVehicle.h:196, defined in BrnPhysicalTrafficVehicle.cpp:286 (bodied in BrnPhysicalTrafficManager.cpp).
    void            UpdatePostSimulation(f32 lfTimeStep);
    // DWARF BrnPhysicalTrafficVehicle.h:191, header-inline (assert h:407): PhysicalTrafficManagerDebugComponent::RenderWorld
    // 0x826367C8 loads that line (li r5, 0x197) where the non-const overload's users load 391.
    const TrafficPhysics* GetFullTrafficPhysics() const
    {
        CGS_ASSERT_AT(IsFullyPhysical(), "IsFullyPhysical()",
                      "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h", 407);
        return reinterpret_cast<const TrafficPhysics*>(mpVehicleBody);
    }
    // DWARF BrnPhysicalTrafficVehicle.cpp:235 (cpp-defined, inlined by the unity into the free-vehicle pick:
    // the assert names the unity-path .cpp, line 237): bind the pooled full-physics body and its pool index.
    void            MakeFullyPhysical(TrafficPhysics* lpFullTrafficPhysics, s32 liTrafficPhysicsPoolIndex);
    // @0x826152E0: forward an air-ram impulse to the full-physics body (only when FULLY physical).
    void            AddAirRam(u32 luFlags, f32 lfFactor, f32 lfDecay,
                              Vector3 lvCustomImpulse, Vector3 lvCustomPosition, f32 lfTimerTillFire);
    // @0x825B33B8, header-inline (its assert names h:382): true iff this is a SIMPLE (non-full-physics) traffic vehicle.
    // SendCreateRemoveTrafficEvents expands it (0x825F226C..0x825F2294).
    // DWARF BrnPhysicalTrafficVehicle.h:168, header-inline: the range assert (h:382) every type test carries.
    EPhysicalTrafficType GetPhysicalTrafficType() const
    {
        const EPhysicalTrafficType leType = static_cast<EPhysicalTrafficType>(mu8PhysicalType);
        CGS_ASSERT_AT(leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT, "leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT",
                      "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h", 382);
        return leType;
    }
    bool            IsSimple() const { return GetPhysicalTrafficType() == E_PHYSICAL_TRAFFIC_TYPE_SIMPLE; }
    // DWARF BrnPhysicalTrafficVehicle.h:172 / :176 / :179 / :183, defined in the class: no ARTIST copies
    // (PhysicalTrafficManager::SetTrafficVehicleNotCrashing 0x825CABDC..0x825CABE4 reads and writes the
    // members in line).
    SimpleVehiclePhysics*       GetPhysics()       { return mpVehicleBody; }
    const SimpleVehiclePhysics* GetPhysics() const { return mpVehicleBody; }
    ETrafficType GetPhysicalTrafficState() const { return mePhysicalTrafficState; }
    void         SetPhysicalTrafficState(ETrafficType leState) { mePhysicalTrafficState = leState; }
    // DWARF BrnPhysicalTrafficVehicle.h:283, no ARTIST copy (header-inline). Its inlined copies
    // range-check the type on h:382 exactly as IsSimple does, then compare it with FULL (0):
    // PreparePhysical 0x826410AC..0x826410DC, GetFullTraffic 0x825C0160..0x825C0188.
    bool IsFullyPhysical() const { return GetPhysicalTrafficType() == E_PHYSICAL_TRAFFIC_TYPE_FULL; }
    // DWARF BrnPhysicalTrafficVehicle.h:287, no ARTIST copy (DoTrafficCarWorldContactGeneration 0x8261BF28 stores +0x34 in line).
    void SetUsingBoxWithWorld(bool lbUsingBoxWithWorld) { mbUsingBoxWithWorld = lbUsingBoxWithWorld; }
    // @0x825B3418: true iff this vehicle has an ATTACHED (non-broken) articulation joint.
    bool            HasNonBrokenJoint() const;
    // @0x825C01B8: latch the active-race-car that "checked" this vehicle (asserts not already checked).
    void            SetCheckOwner(EActiveRaceCarIndex leCheckOwner);
    // has miCheckOwner been set to a valid race-car (!= 0xFF sentinel)?
    bool            HasBeenChecked() const { return miCheckOwner != -1; }
    // DWARF header-inlines: SetTrafficVehicleCrashing expands both (0x82637070; 0x826370F0..0x8263713C with the h:438 assert).
    f32 GetTimeSinceChecked() const { return mfTimeSinceCheckNotify; }   // DWARF BrnPhysicalTrafficVehicle.h:237
    EActiveRaceCarIndex GetCheckOwner() const { return static_cast<EActiveRaceCarIndex>(miCheckOwner); }
    CgsID           GetCgsID() const
    {
        CGS_ASSERT_AT(mCgsID != 0, "mCgsID != kCGSID_NULL",
                      "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h", 438);
        return mCgsID;
    }
    // @0x825C0220 / @0x825C0538: the articulation point in world / local space.
    Vector3         GetArticulationPointWorldSpace() const;
    Vector3         GetArticulationPointLocalSpace() const;

    // ---- wave-8 methods (bodied in BrnPhysicalTrafficManager.cpp) --------------------------------
    // @0x82641058: seed this vehicle's id/state fields from the spawn event; when fully physical,
    // delegate the full-physics body prepare to the TrafficPhysics TU.
    bool PreparePhysical(const CreatePhysicalTrafficEvent* lpEvent, VehicleAttribs* lpAttribs,
                         const Deformation::StreamedDeformationSpec* lpModelData,
                         const Vector3* lpWheelPositions, const f32* lpafWheelRadii);
    // @0x8261E360: latch the checking race car + reset the check-notify timer; when the checker is
    // hard enough and this car is fully physical, arm the full body's crashing state.
    void OnChecked(EActiveRaceCarIndex leOwner, const RaceCarPhysics* lpRaceCarPhysics,
                   Vector3 lContactPointOnTraffic);
    // @0x826411C0: per-frame update -- accumulate the check-notify timer; forward the full-physics
    // per-frame tick to the TrafficPhysics TU.
    void Update(f32 lfSimTimerTimeStep, f32 lfGameTimerTimeStep, const Matrix44Affine* lpCameraMatrix,
                const BrnPlayerDriverControls* lpControls, bool lbImpactTime,
                bool lbDoForceAdditiveAftertouch, bool lbUseSixaxis);
    // @0x825F3B68: mark this vehicle as an articulated cab/trailer + (delegated) compute its
    // articulation point from the deformation model's hitch locator.
    void SetArticulated(const CreatePhysicalTrafficEvent& lrCreateTrafficEvent,
                        EArticulatedVehicleType leVehicleType);

    Vector3                 mArticulationPointLocal;     // +0
    CgsID                   mCgsID;                      // +16 (u64; +12..15 padding)
    f32                     mfTimeSinceCheckNotify;      // +24
    SimpleVehiclePhysics*   mpVehicleBody;               // +28 (X360 4B ptr) -> GetVehiclePhysics
    ETrafficType            mePhysicalTrafficState;      // +32 (DWARF BrnPhysicalTrafficVehicle.h: ETrafficType;
                                                         //  ARTIST compares it signed, cmpwi at 0x825CAC88)
    EArticulatedVehicleType meArticulatedVehicleType;    // +36
    EArticulatedJointState  meArticulatedJointState;     // +40
    s32                     miJointIndex;                // +44
    bool                    mbRammed;                    // +48
    u8                      mu8PhysicsPoolIndex;         // +49
    u8                      mu8PhysicalType;             // +50 -> IsTrafficVehicleSimple
    s8                      miCheckOwner;                // +51
    bool                    mbUsingBoxWithWorld;         // +52
    // pad to the X360 0x40 stride (mOpaque keeps element stride == 64 on the host too, but the
    // pointer member above is 8B on host so the trailing pad just keeps the type non-degenerate)
};

// ArticulatedJointCreateBuffer: the IO buffer pushed onto the input stack by
// AllocateInternalBuffers (CreateIOBuffer<ArticulatedJointCreateBuffer>).
//
// DE-FORKED 2026-08-03 (task #113). This slot used to hold
//     struct ArticulatedJointCreateBuffer { u8 mOpaque[16]; };
// -- a second definition, at namespace scope in BrnPhysics::Vehicle, of a class
// BrnPhysicalTrafficManagerIO.h has owned in full since its own wave. The real header is included
// at the top.
//
// AND THIS ONE WAS NOT A LAYOUT-NEUTRAL STAND-IN, IT WAS AN ALLOCATION BUG WITH A FUSE.
// The real class is IOBuffer(16) + InAddJoint[10](1920) + InRemoveJoint[10](80) + 2*BitArray<10>
// == 2032 bytes. AllocateInternalBuffers below calls
//     lpInputBufferStack->CreateIOBuffer<ArticulatedJointCreateBuffer>(...)
// -- a TEMPLATE, so the type's SIZE and its CLASS-KEY both go into the instantiation. With the
// 16-byte fork in scope that call would have allocated 16 bytes for a 2032-byte IO buffer, and the
// first FlagJointToBeCreated would have written 2 KB past the end of it. (The class-key disagreed
// too: the X360 mangles the real instantiation `??$CreateIOBuffer@VArticulatedJointCreateBuffer@...`
// -- `V` for class -- against the fork's `U` for struct.) The fuse had not lit only because
// this TU has never been mounted; it is mounted as of this wave.

// ArticulatedJointPool: embedded by value (BrnPhysicalTrafficManager.h:406).
//
// DE-FORKED 2026-08-03 (task #113). This slot used to hold an opaque
//     struct ArticulatedJointPool { int Construct(); void SendCreateRemoveJointEvents(const void*,
//                                   ArticulatedJointCreateBuffer*); u8 mOpaque[832]; };
// The real class had NO header -- it was declared inside VehiclePhysics/BrnArticulatedJointPool.cpp
// -- which is exactly why this fork existed. It has a header now (BrnArticulatedJointPool.h) and it
// is included at the top; that header's banner carries the full reasoning.
//
// WHY IT HAD TO GO: the previous wave measured `ArticulatedJointPool::Construct` as RESOLVED when
// this TU was trial-mounted, and read that as progress. It is the hazard. The mangled name encodes
// neither the class-key (`struct` here vs `class` there) nor the member layout, so the slice's
// declaration and the real class's definition were ONE symbol -- the identical silent-link trap the
// TrafficPhysics fork carried until the wave before.
//
// THE FOLD IS LAYOUT-NEUTRAL, MEASURED: the real class is pointer-free (10*80 + 8 + 8 + 4*4)
// and is 832 bytes on the host as well as on the console, so -- unlike the TrafficPhysics fold,
// which moved everything behind it by -4160 -- NOTHING in this class's layout moves. The drift
// table in finding (4) is unchanged by this wave.
//
// ONE SIGNATURE CORRECTION CAME WITH IT, and it is the reason the fork could never have worked:
// `SendCreateRemoveJointEvents` is `(VehicleOutputRequestInterface*, const ArticulatedJointCreateBuffer*)`
// in the DWARF (BrnArticulatedJointPool.h:104). The fork declared it `(const void*,
// ArticulatedJointCreateBuffer*)` -- wrong on both parameters -- so the symbol its call site
// demanded (`...QEAAXPEBXPEAU...`) was one no faithful body could ever define. And `Construct` is
// `void`, not `int`; see the pool header.

// Forward-declared IO/interface dependencies (their own TUs).
// VehicleOutputRequestInterface HAS A REAL HOME as of 2026-08-03 --
// SharedIO/BrnVehicleOutputInterface.h, where its six-queue layout is derived and gated. It is kept
// as a forward declaration HERE (rather than an include) deliberately: this TU only ever passes the
// pointer through, and the real header is ~42 KB of event-queue storage that nothing in this
// translation unit needs the complete type of.
struct VehicleOutputRequestInterface;

// The OWNER. VehicleManager embeds this manager by value at its +44768 and, in two places, reads
// two of its tables with BARE loads -- no accessor, no assert (see the friend declaration below).
class VehicleManager;

// The X360 sizeof(PhysicalTrafficManager), DERIVED (finding (4) in the banner), not measured on
// the host and not guessed. VehicleManager subtracts this from the host sizeof to get the drift it
// carries through the rest of its own layout, so a change to either number is visible there.
const u32 KU_X360_SIZEOF_PHYSICAL_TRAFFIC_MANAGER = 105648u;

// =====================================================================================
// PhysicalTrafficManager
// =====================================================================================
class PhysicalTrafficManager
{
public:
    typedef CgsContainers::Array<CgsSceneManager::EntityId, 20u>            RecycledTrafficIdArray;
    typedef CgsContainers::BitArray<20u>    TotalPhysicalTrafficBitArray;
    typedef CgsContainers::BitArray<20u>    FullyPhysicalTrafficBitArray;
    typedef CgsContainers::BitArray<1u>     SimpleTrafficBitArray;

    // ---- the 12 functions owned by THIS TU ----------------------------------------

    // Accessors into the per-vehicle arrays (X360 0x825B4880 / 0x825B4800 share a body):
    // both the const and non-const GetTrafficVehicle return &mpaTrafficVehicles[idx].
    // DWARF BrnPhysicalTrafficManager.h:260 (const) / :265, no .cpp entry: header-inline. ARTIST's asserts
    // name this header (0x8208C828) at lines 729 / 730 (const, 0x825B482C / 0x825B4850) and 740 / 741
    // (non-const, 0x825B48AC / 0x825B48D0); it keeps out-of-line copies at 0x825B4800 / 0x825B4880 and
    // inlines the 741 assert into its callers (PhysicalTrafficManager::ReadUpdatedBodies 0x825EF86C).
    PhysicalTrafficVehicle*       GetTrafficVehicle(s32 liVehicle)
    {
        CGS_ASSERT_AT(liVehicle >= 0, "liVehicle >= 0", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 740);
        CGS_ASSERT_AT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC, "liVehicle < ku8TotalMaxNumPhysicalTraffic",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 741);
        return &mpaTrafficVehicles[liVehicle];
    }
    const PhysicalTrafficVehicle* GetTrafficVehicle(s32 liVehicle) const
    {
        CGS_ASSERT_AT(liVehicle >= 0, "liVehicle >= 0", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 729);
        CGS_ASSERT_AT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC, "liVehicle < ku8TotalMaxNumPhysicalTraffic",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 730);
        return &mpaTrafficVehicles[liVehicle];
    }
    // DWARF :334, no ARTIST copy.
    const TotalPhysicalTrafficBitArray* GetUsedTrafficVehiclesArray() { return &mUsedTrafficVehicles; }
    // DWARF BrnPhysicalTrafficManager.h:221 (_compile entry, no .cpp definition): header-inline. ARTIST's asserts
    // name this header (0x8208C828) at lines 751 / 752 (0x825B492C / 0x825B4950); the out-of-line copy is 0x825B4900.
    VehicleDriver* GetTrafficDriver(s32 liVehicle)
    {
        CGS_ASSERT_AT(liVehicle >= 0, "liVehicle >= 0", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 751);
        CGS_ASSERT_AT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC, "liVehicle < ku8TotalMaxNumPhysicalTraffic",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 752);
        return &mpaTrafficDrivers[liVehicle];
    }    // DWARF BrnPhysicalTrafficManager.h:275, defined in the class (ARTIST inlines it through the const
    // GetTrafficVehicle 0x825B4800, e.g. SetTrafficVehicleNotCrashing 0x825CAB68..0x825CAB70).
    bool IsTrafficVehicleCrashed(u16 lu16TrafficIndex) const
    {
        return GetTrafficVehicle(lu16TrafficIndex)->GetPhysicalTrafficState() == E_TRAFFIC_TYPE_CRASHING;
    }

    // X360 @0x825EE5A0 (39 insns); home
    // BrnPhysicalTrafficManager.cpp:244 per its own baked assert path. Claims this manager's
    // 20 triangle-cache slots (indices 8..27, i.e. immediately after the 8 race cars) by
    // posting one InEventAddToCache each into the scene input's mAddToCacheQueue.
    // Sole caller: VehicleManager::PrepareTriangleCache @0x82615BA0.
    // `this` IS UNUSED in the console body -- r3 is never read after the prologue. Kept as a
    // non-static member because that is what the console's `bl` with r3 = this + 44768 is.
    bool PrepareTriangleCache(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer_Update);

    // @0x825EE640 (261 insns) -- BODIED 2026-08-11 (lifetime wave). The traffic half of the
    // per-frame cache-position push: per live traffic vehicle, post one
    // InEventUpdateCachedPosition carrying {world position, bounding radius} for cache slot
    // 8 + liVehicle (the 8 race-car slots come first -- together they are the 28 slots
    // TriangleCacheManager reports as used). Sole caller:
    // VehicleManager::UpdateTriangleCache @0x82615C38.
    void UpdateTriangleCache(
        CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer_Update);

    // ---- The TRAFFIC traction-line pair -----------------------------------------------------
    // Bodied in BrnPhysicalTrafficManager_TractionLineTests.cpp; gated together 2026-08-11
    // (lifetime wave) before that. A race car on
    // the ground needs neither, and they are 709 console instructions. KEEP THEM PAIRED: the
    // Add posts one command per live traffic vehicle and the Read consumes exactly that many
    // records off the SHARED result cursor EndVehicleTractionLineTests hands all three harvests
    // in turn. One without the other mis-seats every harvest downstream of it.
    //   0x8261D580 (418) AddTrafficTractionLineTests <-> 0x8262D2B8 (291) ReadTrafficTraction...
    // AddTraffic is also the witness that a stream command carries FIVE line slots, not four:
    // it writes `miNumLines = 5` (0x8261D9F4 `stw r10, 0xA8(r30)`) where both race-car and
    // player-stuck producers write 4.
    s32 AddTrafficTractionLineTests(
        CgsSceneManager::CgsCollision::CollisionGenerator* lpTractionContactGen,
        CgsMemory::SimpleDataStreamProducer* lpStreamProducer,
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpCacheInterface);
    void ReadTrafficTractionLineTestResults(
        CgsMemory::SimpleDataStreamResultIterator* lpResultIterator);

    // @0x825CA8A0 (169 insns). The TRAFFIC arm of
    // VehicleManager::UpdateDrivers' four-way control dispatch -- case 3 of the switch, reached
    // with `add r3, r31, r28` where r28 == 0xAEE0 == 44768 == the manager's own
    // mPhysicalTrafficManager seat, so the `this` really is this class and not the vehicle manager.
    // DWARF-attested verbatim (references/DecFIGS/.../BrnPhysicalTrafficManager.h:158).
    // Bodied in BrnPhysicalTrafficManager_UpdateTrafficDriver.cpp.
    void UpdateTrafficDriver(const BrnTrafficDriverControls* lpControls,
                             CgsContainers::BitArray<8u>& lrUpdatedCars);

    // X360 0x825EF608 (334 insns), bodied in
    // GameSource/Physics/VehicleManager/BrnVehicleManager_ReadUpdatedBodies.cpp alongside its
    // only caller, VehicleManager::ReadUpdatedBodies @0x82619A10 (xrefs_to == that one entry).
    // Despite the name it reads no body state back: the queue feeds a dev duplicate-id assert
    // and nothing else, and the real work is the per-vehicle
    // `mLinearVelocity.y -= KF_GRAVITY*dt ; IntegrateTransform(dt)` over the fully-physical
    // entries of mUsedTrafficVehicles.
    void ReadUpdatedBodies(
        const CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody, 200>* lpUpdatedBodies,
        VecFloat lvfTimeStep);

    // THE MISSING PRODUCER of
    // mUnusedPotentialTrafficQueue. X360 0x825EFB40 (72 insns), DWARF :165 /
    // BrnPhysicalTrafficManager.cpp:2041. Walks mPotentialTrafficVehicles (this+104576) and
    // AddEvents every still-POTENTIAL slot into mUnusedPotentialTrafficQueue (this+104624), which
    // ProcessRemoveEvents @0x8262D0C0 drains on the NEXT frame. A slot whose bit was cleared by
    // SetTrafficVehicleCrashing / Checked / Slammed (or by Remove) is NOT retired -- that is the
    // whole type distinction: a collision proxy that did not turn into a crash is thrown away.
    // xrefs_to is the single entry VehicleManager::ProcessContactSpies @0x82646C98 (its TAIL call,
    // 0x82646E5C, `addis r3,r28,1 ; addi r3,r3,-0x5120` == this + 44768).
    void DisposeOfNonCrashingTraffic();

    // X360 0x825F0308 (481 insns) -- the TRAFFIC
    // half of the per-frame publish, and the tail call of VehicleManager::WriteOutVehicleStats
    // @0x8263FA28 (`addis r3,r18,1 ; addi r3,r3,-0x5120` == this + 44768 == &mPhysicalTrafficManager,
    // r4 = the same VehicleOutputInterface). Its own body walks mUsedTrafficVehicles into the
    // interface's PhysicalTrafficStateQueue, bodied in
    // BrnPhysicalTrafficManager_WriteOutVehicleStats.cpp.
    void WriteOutVehicleStats(Vehicle::VehicleOutputInterface* lpOutputInterface);

    // X360 0x82649768 (246 insns) -- the traffic twin of
    // VehicleManager::ProcessVehicleMaintenanceEvents and its sixth and last call, taking that
    // function's whole argument list verbatim (r3 = &mPhysicalTrafficManager, i.e. the vehicle
    // manager + 44768).
    //
    // THE LIST IS TEN PARAMETERS, NOT SEVEN.
    // DWARF BrnPhysicalTrafficManager.h:143 spells the last three, and the console passes them on
    // the stack -- 0x8264ACC4..0x8264ACF0 stores `r31+0x740` (maRaceCarVehicles), `r31+0x40`
    // (maRaceCarDrivers) and `r31+0x10000-0x5340` == +44224 (mUsedRaceCars) into the outgoing
    // param-save slots at r1+0x54 / +0x5C / +0x64. The callee reads them back at exactly those
    // three offsets (0x82649898 / 0x826498C0 / 0x826498E8) and asserts each non-NULL
    // (BrnPhysicalTrafficManager.cpp:3697/:3698/:3699). Body: BrnVehicleManager_MaintenanceEvents.cpp.
    void ProcessTrafficMaintenanceEvents(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        const VehicleInputInterface* lpInputInterface,
        VehicleOutputRequestInterface* lpOutputInterface,
        VehicleManagerOutputInterface* lpManagerOutputInterface,
        VehicleOutputInterface* lpVehicleOutputInterface,
        BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
        RaceCarPhysics* lpaRaceCarVehicles,
        VehicleDriver* lpaRaceCarDrivers,
        CgsContainers::BitArray<8u>* lpUsedRaceCars);                 // @0x82649768

    // =========================================================================================
    // WAVE T3 ROUND 1, CLUSTER C2 -- the physics-side CREATE / REMOVE drain.
    // Every signature below is the DecFIGS DWARF's (BrnPhysicalTrafficManager.h:266..:369),
    // gated on an X360 ledger/export row. Bodies live in the two sibling slice TUs
    // BrnPhysicalTrafficManager_Create.cpp and _Remove.cpp.
    // The two queue parameters are spelled as the EventQueue template-ids the DWARF's nested
    // VehicleInputInterface typedefs alias, so this header does not have to include the 42 KB
    // BrnVehicleInputInterface.h. Same type, same mangled name.
    // =========================================================================================

    // @0x826495E8 (95; export hole closed by the wave-T3 scout). Six null asserts, then
    // RemoveBrokenJointsFromSimulation + the two create drains. DWARF :318.
    void ProcessCreateEvents(const VehicleInputInterface* lpInputInterface,
                             VehicleManagerOutputInterface* lpManagerOutputInterface,
                             VehicleOutputRequestInterface* lpOutputRequestInterface,
                             BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
                             RaceCarPhysics* lpaRaceCarVehicles,
                             VehicleDriver* lpaRaceCarDrivers,
                             CgsContainers::BitArray<8u>* lpUsedRaceCars);

    // @0x8262D0C0 (125). DWARF :321. Drains the world's remove queue, then the manager's own
    // mUnusedPotentialTrafficQueue, then clears it.
    void ProcessRemoveEvents(const CgsModule::EventQueue<RemoveTrafficEvent, 25>* lpRemoveTrafficQueue,
                             VehicleOutputRequestInterface* lpOutputInterface,
                             BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x825F2088 (990). DWARF :342. Publishes this frame's added/removed/made-simple traffic
    // into the simulation request + deformation queues, then clears the three bitsets.
    void SendCreateRemoveTrafficEvents(VehicleOutputRequestInterface* lpOutputRequestInterface,
                                       BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x82615A38 (53; export hole closed by the wave-T3 scout). DWARF :269. The AllocateInternalBuffers
    // twin: DestroyIOBuffer<ArticulatedJointCreateBuffer> off the INPUT stack.
    void DeallocateInternalBuffers(CgsModule::IOBufferStack* lpInputBufferStack,
                                   CgsModule::IOBufferStack* lpOutputBufferStack);

    // @0x82643FB0 (72) DWARF :124. The crash-side arm of ProcessTrafficMaintenanceEvents.
    // UN-GATED 2026-08-29 -- body in BrnPhysicalTrafficManager_TrafficEvents.cpp, together with
    // the three functions below it that had no definition anywhere in the tree. While it was a
    // gate, nothing in the build read mSetTrafficCrashingEventQueue at all.
    void ProcessTrafficEvents(const VehicleInputInterface* lpInputInterface,
                              VehicleOutputRequestInterface* lpOutputRequestInterface,
                              VehicleManagerOutputInterface* lpManagerOutputInterface,
                              VehicleOutputInterface* lpVehicleOutputInterface,
                              BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x82640E20 (142) DWARF :647. Drain mSetTrafficCrashingEventQueue: map each GLOBAL traffic
    // entity id through mu8GlobalToPhysicalEntityIndexMap and route the hit to
    // SetTrafficVehicleCrashing / SetTrafficVehicleNotCrashing by the event's mbCrashing.
    void ProcessSetTrafficCrashingEvents(const VehicleInputInterface* lpInputInterface,
                                         VehicleOutputRequestInterface* lpOutputRequestInterface,
                                         VehicleManagerOutputInterface* lpManagerOutputInterface,
                                         VehicleOutputInterface* lpVehicleOutputInterface,
                                         BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x8262CED0 (145) DWARF :656. The same drain over mUpdateNetworkTrafficEventQueue.
    void ProcessUpdateNetworkTrafficEvents(const VehicleInputInterface* lpInputInterface,
                                           VehicleOutputRequestInterface* lpOutputRequestInterface,
                                           VehicleManagerOutputInterface* lpManagerOutputInterface,
                                           VehicleOutputInterface* lpVehicleOutputInterface,
                                           BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x8261CBD0 (50) DWARF :662. Hand a network traffic car's authoritative transform to its
    // driver's catch-up interpolation. Bodied 2026-09-23 (G34-D1) in
    // BrnPhysicalTrafficManager_TrafficEvents.cpp; network-only, so the queue that reaches it
    // has no offline producer.
    void UpdateNetworkTrafficVehicle(const UpdateNetworkTrafficEvent* lpEvent,
                                     CgsSceneManager::EntityId lTrafficPhysicsId);

    // @0x8261DDF0 (347). DWARF :369. Still a named one-shot gate (see BrnVehicleManager_
    // MaintenanceEvents.cpp).
    void CheckForTrafficHittingWater(VehicleManagerOutputInterface* lpManagerOutputInterface,
                                     VehicleOutputRequestInterface* lpOutputRequestInterface,
                                     BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // DWARF BrnPhysicalTrafficManager.h:634, header-inline (range assert at h:904); ARTIST keeps no copy
    // (GetFreeTrafficVehicleWithPhysics 0x82637608 inlines it: `mulli 0x1430`). Body after the class.
    TrafficPhysics* GetFullTrafficPhysics(s32 liIndex);

    // @0x8261DC08 (DWARF BrnPhysicalTrafficManager.h:194). Forward a queued air-ram event whose
    // volume id names a GLOBAL traffic entity: assert the owner byte is TRAFFIC_VEHICLE, map the
    // global index through mu8GlobalToPhysicalEntityIndexMap (KU8_INVALID_MAP = no physical
    // vehicle -> drop), and hand the impulse to that PhysicalTrafficVehicle's AddAirRam.
    // bodied in this manager's own TU.
    void ProcessAddAirRamEvent(const CreateAirRamEvent* lpEvent);

    // DWARF BrnPhysicalTrafficManager.h:893 (GetVehiclePhysics, local lu16TrafficIndex :895) and the const
    // IsTrafficVehicleSimple (_compile param lTrafficPhysicsId), no .cpp entries: header-inline. ARTIST's assert
    // names this header (0x8208C828, line 893 at 0x825B4A50) and keeps out-of-line copies at 0x825B4A28 / 0x825B4A98
    // that call GetTrafficVehicle 0x825B4880 / 0x825B4800; IsTrafficVehicleSimple's own assert is
    // PhysicalTrafficVehicle::IsSimple's (BrnPhysicalTrafficVehicle.h:382, 0x825B4ABC).
    SimpleVehiclePhysics* GetVehiclePhysics(CgsSceneManager::EntityId lPhysicsVehicleId)
    {
        CGS_ASSERT_AT(lPhysicsVehicleId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                      "lPhysicsVehicleId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 893);
        const u16 lu16TrafficIndex = lPhysicsVehicleId.GetEntityIndex();
        return GetTrafficVehicle(lu16TrafficIndex)->mpVehicleBody;
    }
    bool IsTrafficVehicleSimple(CgsSceneManager::EntityId lTrafficPhysicsId) const
    {
        return GetTrafficVehicle(lTrafficPhysicsId.GetEntityIndex())->IsSimple();
    }
    // X360 0x825B4980: pack a physics-traffic EntityId from a traffic index.
    // Header-inline (PS3 h:833 / :838, the assert names this header).
    CgsSceneManager::EntityId GetPhysicsEntityId(s32 liTrafficIndex) const
    {
        CGS_ASSERT_AT(liTrafficIndex >= 0 && liTrafficIndex < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC),
                      "liTrafficIndex >= 0 && liTrafficIndex < static_cast<int32_t>( ku8TotalMaxNumPhysicalTraffic )",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 833);

        CgsSceneManager::EntityId lResult;
        lResult = 0;

        const u32 luEntityIndex = static_cast<u32>(liTrafficIndex);
        CGS_ASSERT_AT(luEntityIndex < (1u << 14), "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)",
                      "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h", 116);

        // (index << 10) | (E_ENTITYTYPE_TRAFFIC_VEHICLE << 24)  ==  (index << 10) | 0x02000000.
        lResult = (luEntityIndex << 10) | (KU_ENTITYTYPE_TRAFFIC_VEHICLE << 24);
        return lResult;
    }

    // DWARF BrnPhysicalTrafficManager.h:333, header-inline: the physics entity id in the high word of a body id.
    CgsPhysics::RigidBodyId GetTrafficRigidBodyId(s32 liTrafficIndex) const
    {
        CgsPhysics::RigidBodyId   lRigidBodyId;
        CgsSceneManager::EntityId lEntityId = GetPhysicsEntityId(liTrafficIndex);
        lRigidBodyId.Set(lEntityId, 0, 0);
        return lRigidBodyId;
    }

    // DWARF BrnPhysicalTrafficManager.h:303 `bool GetPhysicsEntityIDFromGlobalEntityID_Safe(EntityId,
    // EntityId*) const`, defined in this header after the class (its asserts name h:943 / :944 on
    // ARTIST), so every caller can inline it: VehicleManager's wrapper (0x825B4DE0) and
    // ValidateTrafficContact (0x825CAD58) carry its body.
    bool GetPhysicsEntityIDFromGlobalEntityID_Safe(CgsSceneManager::EntityId lGlobalEntityId,
                                                   CgsSceneManager::EntityId* lpOutPhysicsEntityId) const;

    // DWARF BrnPhysicalTrafficManager.h:203 `EntityId GetPhysicsEntityIDFromGlobalEntityID(EntityId) const`,
    // defined in this header after the class (h:1022; its streamed assert is h:1030): the lookup
    // VehicleManager::GetPhysicsEntityIDFromGlobalEntityID inlines for its TRAFFIC arm.
    CgsSceneManager::EntityId GetPhysicsEntityIDFromGlobalEntityID(CgsSceneManager::EntityId lGlobalEntityID) const;

    // __forceinline: DWARF homes it here (local lPhysicsEntityId h:999); its one caller, UpdateTrafficDriver, expands it in ARTIST
    // (0x825CA96C..0x825CAA08) and on PS3 (0x711D80..0x711D9C, lines h:944..:947), and neither build keeps a copy.
    __forceinline bool IsTrafficVehiclePhysical(CgsSceneManager::EntityId lTrafficGlobalEntityId) const
    {
        CgsSceneManager::EntityId lPhysicsEntityId;
        return GetPhysicsEntityIDFromGlobalEntityID_Safe(lTrafficGlobalEntityId, &lPhysicsEntityId);
    }

    // DWARF BrnPhysicalTrafficManager.h:562 `EntityId GetGlobalEntityIDFromPhysicsEntityID(EntityId)`, header-inline:
    // VehicleManager::GetGlobalEntityIDFromPhysicsEntityID's TRAFFIC arm.
    CgsSceneManager::EntityId GetGlobalEntityIDFromPhysicsEntityID(CgsSceneManager::EntityId lEntityID);

    // ADDITIVE (G45-D1, crash parity FX-NETCRASH 2026-09-24). X360 0x825F37F0 (220 insns); DWARF
    // BrnPhysicalTrafficManager.h:391 `void ClearSnappedNetworkTrafficContacts(DeformationManager*)`
    // (public). The traffic twin of VehicleManager::ClearSnappedNetworkCarContacts, which tail-calls
    // it on every exit (0x8261AC1C..0x8261AC28: `addis r3,r31,1 ; addi r3,r3,-0x5120` == this +
    // 44768 == mPhysicalTrafficManager). A traffic car whose network catch-up SNAPPED it this frame
    // drops its deformable object's stored contacts. Body: BrnPhysicalTrafficManager_TrafficEvents.cpp.
    void ClearSnappedNetworkTrafficContacts(Deformation::DeformationManager* lpDeformationManager);

    // X360 0x825EEF70 -- the TRAFFIC half of the per-frame external-body publish, and the tail
    // call of VehicleManager::GetUpdatedVehicleBodies @0x82619340 (`addis r3,r20,1 ; addi r3,r3,
    // -0x5120` == this + 44768, r4 = the same 60-slot queue). Walks mUsedTrafficVehicles and
    // AddEvents one InUpdateExternalBody per live slot, addressed to that slot's
    // E_ENTITYTYPE_PROP_COLLISION_TRAFFIC (12) proxy body: mpVehicleBody's transform / linear /
    // angular velocity, three IsValid tripwires (.cpp:1844-1846). DWARF h:162 declares it const.
    // Body: BrnVehicleManager_GetUpdatedVehicleBodies.cpp.
    void GetUpdatedVehicleBodies(
        CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::InUpdateExternalBody, 60>* lpUpdatedBodyQueue) const;

    // X360 0x825C2C38: look up the GLOBAL entity id stored for a traffic-car slot.
    CgsSceneManager::EntityId GetGlobalTrafficEntityId(u16 lu16TrafficCarIndex) const;

    // X360 0x82615958: push the ArticulatedJointCreateBuffer onto the input IO stack.
    void AllocateInternalBuffers(CgsModule::IOBufferStack* lpInputBufferStack,
                                 CgsModule::IOBufferStack* lpOutputBufferStack);

    // X360 0x82615B10: drain the create-buffer into the output request interface.
    void BridgeArticulatedJointRequestsToSim(VehicleOutputRequestInterface* lpOutputRequestInterface);

    // PhysicalTrafficManager (constructor)   @ 0x827E42E8: IMPLICIT. DWARF BrnPhysicalTrafficManager.h:78
    // declares no constructor (only Construct(), h:475, below), so the compiler runs the members' own
    // constructors: the TrafficPhysics[20] array (per-element vtables and the BaseCollisionGenerator
    // vector-constructor-iterators), the queue sentinel (*(this+104544) = -1) and the debug component's
    // vtable (*(this+105616)). ARTIST's body stores nothing else: the pointer, joint-break and
    // articulated-joint fields the tree used to zero here are set by Prepare() / Construct().

    // X360 0x82636CA8 (99 instructions; DWARF BrnPhysicalTrafficManager.h:475 `void Construct()`).
    // One-shot construction: build all 20 full-physics bodies and the joint pool, invalidate the
    // 20 traffic entity ids, null the four pool pointers, seed the joint-break limits, clear the
    // traffic bitsets, construct the unused-potential queue and the debug component.
    // Its ONLY caller in the image is VehicleManager::Construct @0x8263B7C8.
    // @0x8262CA48 (290). DWARF :131 `bool Prepare(rw::LinearResourceAllocator*)`. THE ONLY
    // SEATER of mpaTrafficDrivers / mpaTrafficVehicles / mpaSimpleVehiclePhysics. Body in
    // BrnPhysicalTrafficManager_Prepare.cpp; sole caller VehicleManager::PrepareData @0x82633568.
    // PARAM KEY: the DWARF spells the more-derived LinearResourceAllocator*, but this tree's one
    // caller carries the BASE spelling (VehicleManager::PrepareData in BrnVehicleManager.h) and
    // the body only uses DoAllocate, which is the base's virtual. `struct` is the
    // class-key rwcore_structs.h uses -- MSVC mangles struct vs class.
    bool Prepare(rw::IResourceAllocator* lpPhysicsAllocator);
    bool Release();

    void Destruct()
    {
        mPotentialTrafficVehicles.Destruct();
        mTrafficDeformationModelsActive.Destruct();
        mUnusedPotentialTrafficQueue.Destruct();
        mUsedSimpleVehiclePhysics.Destruct();
        mUsedFullTrafficPhysics.Destruct();
        mUsedTrafficVehicles.Destruct();
        mAddedTrafficVehicles.Destruct();
        mRemovedTrafficVehicles.Destruct();
        mMadeSimpleTrafficVehicles.Destruct();
        mpaSimpleVehiclePhysics = 0;
        mpaTrafficVehicles = 0;
        mpaTrafficDrivers = 0;
    }

    void Construct();

    // Reset every used vehicle's per-frame line-test latches: the four wheels' RoadContact /
    // traction flags and the body-origin down-ray result (SimpleVehiclePhysics::
    // ResetAboveGroundTestResult per body). Runs once per physics frame, before the traction
    // line results are harvested.
    void ResetAboveGroundTestResults();

    // The two per-frame members the manager's conductor calls, both bodied:
    // UpdateTrafficPhysics in BrnPhysicalTrafficManager_UpdateTrafficPhysics.cpp, and
    // PassNearbyCrashingTrafficIdsToRaceCarModule -- the traffic pass-by stage that fills the
    // manager-output interface's FINE crashed-traffic queue -- in
    // BrnPhysicalTrafficManager_wG_CrashingIds.cpp.
    void UpdateTrafficPhysics(f32 lfSimTimeStep, f32 lfGameTimeStep,
                              const Matrix44Affine* lpCameraMatrix,
                              bool lbImpactTime, bool lbUnknownFalse);
    // X360 @0x826371D0; DecFIGS BrnPhysicalTrafficManager.h:191.
    void UpdateTrafficPhysicsPostSimulation(
        const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimModuleOutputBuffer,
        f32 lfTimeStep);
    void PassNearbyCrashingTrafficIdsToRaceCarModule(
        VehicleManagerOutputInterface* lpVehicleManagerOutputInterface, Vector3 lPlayerPosition);

    // X360 0x8259BD10: validate (and fix up) a traffic-vs-traffic potential contact.
    bool ValidateAndFixUpTrafficTrafficContact(CgsSceneManager::SceneManagerIO::PotentialContact* lpContact) const;

    // @0x825CACB8 (PS3 DecFIGS
    // 0x6E5DF8; DWARF h:260). Validate one traffic-vs-world potential contact against the
    // vehicle-input triangle cache. FLAG: DECLARED for VehicleManager::ValidateTrafficContact's
    // closure; body still a TRAP STUB (169 X360 asm lines / 6 callees -- named, not landed,
    // this wave). The tri-cache arg is VehicleInputInterface::InTriangleCacheInterface ==
    // CgsSceneManager::SceneManagerIO::TriangleCacheInterface.
    bool ValidateTrafficContact(CgsSceneManager::SceneManagerIO::PotentialContact* lpContact,
                                const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCacheInterface,
                                f32 lfTimeStep);

    // ---- WAVE T3 ROUND 2, OWNER B -- the race-car-hits-traffic RESPONSE surface ---------------
    // Signatures verbatim from DWARF BrnPhysicalTrafficManager.h:174/:190/:202/:386/:451.
    // Bodies in BrnPhysicalTrafficManager_CrashResponse.cpp. All five are reached from
    // VehicleManager::HandleRaceCarTrafficCarPotentialContact @0x8263FA50.

    // @0x825CAB48 (50) DWARF :179. The exact inverse of the crash latch: only from CRASHING,
    // state = E_TRAFFIC_TYPE_PHYSICAL then body->ClearCrashing() (vtable slot 1). No event, no
    // bit, no deformation. Body in BrnPhysicalTrafficManager_TrafficEvents.cpp.
    void SetTrafficVehicleNotCrashing(CgsSceneManager::EntityId lTrafficPhysicsId);

    // @0x82636E38 (229) DWARF :174. Latch the traffic car into its CRASHING state: state = 1,
    // body->SetCrashing(), drop the potential bit, post the crashed-traffic event + the 32-byte
    // game event. No-ops when the car is already crashing.
    void SetTrafficVehicleCrashing(CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrasherEntityID,
                                   VehicleManagerOutputInterface* lpManagerOutputInterface,
                                   VehicleOutputInterface* lpVehicleOutputInterface,
                                   BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x8262D748 (177) DWARF :190. The CHECKED response: OnChecked (the impulse fold + check
    // owner), state = 2, drop the potential bit, post a TrafficSlammedEvent.
    void SetTrafficVehicleChecked(CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrasherEntityID,
                                  const RaceCarPhysics* lpRaceCarPhysics,
                                  VehicleManagerOutputInterface* lpManagerOutputInterface,
                                  VehicleOutputInterface* lpVehicleOutputInterface,
                                  BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
                                  Vector3 lContactPointOnTraffic);

    // @0x825EFDE8 (188; export HOLE closed by wave T3 r2) DWARF :202. The SLAMMED response:
    // state = 2 only from state 0, drop the potential bit, post a magnitude-scaled
    // TrafficSlammedEvent.
    void SetTrafficVehicleSlammed(CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrasherEntityID,
                                  const SimpleVehiclePhysics* lpRaceCarPhysics,
                                  VehicleManagerOutputInterface* lpManagerOutputInterface,
                                  VehicleOutputInterface* lpVehicleOutputInterface,
                                  BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
                                  Vector3 lContactPointOnTraffic, VecFloat lvfSlamMagnitude);

    // @0x82637A30 (148) DWARF :386. The NEAR MISS: a fast race car that just failed the
    // intersection prediction makes a slow traffic car freak out (and crash).
    void TestForNearMissFreakOut(CgsSceneManager::SceneManagerIO::PotentialContact lContact,
                                 CgsSceneManager::EntityId lTrafficPhysicsEntityID, CgsSceneManager::EntityId lRaceCarPhysicsEntityID,
                                 const RaceCarPhysics* lpRaceCarPhysics,
                                 VehicleManagerOutputInterface* lpManagerOutputInterface,
                                 VehicleOutputInterface* lpVehicleOutputInterface,
                                 BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // @0x825CAC10 (42) DWARF :451. Mint the crashing car's VolumeInstanceId. See the .cpp for
    // why the console's body ENDS there.
    void PhysicallyCrashTrafficCar(u16 lu16TrafficCarIndex,
                                   BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

private:
    // The X360 post-simulation tail calls ResolveArticulatedJoints and then executes the
    // DecFIGS-named ProcessJointSpys pass over lpSimModuleOutputBuffer.
    void ProcessJointSpys(const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimModuleOutputBuffer);
    void ResolveArticulatedJoints();

    // Recovered declaration (header :248), `void AddArticulatedJointContacts(
    // PotentialContactInterface*)` -- non-const, right after GetGlobalTrafficEntityId. The CONTACT
    // half of the hitch, and the near-twin of ResolveArticulatedJoints above: the same walk over
    // mUsedTrafficVehicles for live CAB slots with an unbroken joint, but instead of moving the
    // two bodies it posts ONE PotentialContact per pair into the module's custom contact queues.
    // Called as the tail of VehicleManager::EndPartContactGeneration (the friend below reaches it
    // through the embedded manager). Body beside ResolveArticulatedJoints in the .cpp.
    void AddArticulatedJointContacts(
            BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface);

    // ---- WAVE T3 ROUND 1, CLUSTER C2 -- the private create/remove chain -----------------------
    // Signatures verbatim from DWARF BrnPhysicalTrafficManager.h:291..:330. Bodies in
    // BrnPhysicalTrafficManager_Create.cpp / _Remove.cpp.

    // @0x82647E20 (617) DWARF :324. Validate + drain VehicleInputInterface::mCreateTrafficEventQueue.
    void ProcessCreateNonArticulatedTraffic(
            const CgsModule::EventQueue<CreatePhysicalTrafficEvent, 25>* lpCreateTrafficEvents,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles, VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars);

    // @0x826487C8 (614) DWARF :327. Create the cab/trailer pair and queue its articulated joint.
    void ProcessCreateArticulatedTrafficEvents(
            const CgsModule::EventQueue<CreateArticulatedTrafficEvent, 10>* lpCreateArticulatedTrafficEvents,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles, VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars);

    // @0x82646E70 (656) DWARF :330. Claim a slot, seat the physics, latch the global->physical map.
    s32  CreateTrafficVehicle(const CreatePhysicalTrafficEvent& lrCreateTrafficEvent,
                              VehicleManagerOutputInterface* lpManagerOutputInterface,
                              VehicleOutputRequestInterface* lpOutputRequestInterface,
                              BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
                              RaceCarPhysics* lpaRaceCarVehicles, VehicleDriver* lpaRaceCarDrivers,
                              CgsContainers::BitArray<8u>* lpUsedRaceCars,
                              const TotalPhysicalTrafficBitArray* lpDoNotRecycleBitArray);

    // @0x82637608 (266) DWARF :306. Free slot, or recycle the least interesting one.
    s32  GetFreeTrafficVehicleWithPhysics(VehicleManagerOutputInterface* lpManagerOutputInterface,
                                          VehicleOutputRequestInterface* lpOutputRequestInterface,
                                          BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
                                          RaceCarPhysics* lpaRaceCarVehicles, VehicleDriver* lpaRaceCarDrivers,
                                          CgsContainers::BitArray<8u>* lpUsedRaceCars,
                                          const TotalPhysicalTrafficBitArray* lpDoNotRecycleBitArray);

    // @0x825F1990 (446) DWARF :309 / @0x825F1658 (206) DWARF :303.
    s32  GetLeastInterestingFullyPhysicalVehicle(RaceCarPhysics* lpaRaceCarVehicles,
                                                 VehicleDriver* lpaRaceCarDrivers,
                                                 CgsContainers::BitArray<8u>* lpUsedRaceCars,
                                                 const TotalPhysicalTrafficBitArray* lpDoNotRecycleBitArray);
    f32  GetTrafficInterest(const PhysicalTrafficVehicle* lpTrafficVehicle,
                            RaceCarPhysics* lpaRaceCarVehicles, VehicleDriver* lpaRaceCarDrivers,
                            CgsContainers::BitArray<8u>* lpUsedRaceCars);

    // @0x8262DA10 (112) DWARF :312 / @0x8261CC98 (570) DWARF :291.
    void RecycleTrafficVehicle(s32 liIndexToRecycle,
                               VehicleManagerOutputInterface* lpManagerOutputInterface,
                               VehicleOutputRequestInterface* lpOutputRequestInterface,
                               BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);
    // DWARF BrnPhysicalTrafficManager.h:540; ARTIST inlines both calls into RecycleTrafficVehicle.
    void SendTrafficVehicleRecycledEvents(s32 liIndexToRecycle,
                               VehicleManagerOutputInterface* lpManagerOutputInterface,
                               VehicleOutputRequestInterface* lpOutputRequestInterface,
                               BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);
    void RemoveTrafficVehicle(u8 lu8TrafficEntityNum,
                              VehicleOutputRequestInterface* lpOutputRequestInterface,
                              BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
                              bool lbRemoveFromSimulation);

    // @0x826440D0 (210) DWARF :300 / @0x825CAF60 (201) DWARF :345.
    void PreparePhysicsForNewTrafficVehicle(const CreatePhysicalTrafficEvent& lrCreateTrafficEvent,
                                            s32 liTrafficVehicleIndex);
    void ComputeTrafficVehicleInertia(s32 liTrafficVehicleIndex, rw::physics::Inertia* lpOutInertia);

    // @0x825F00D8 (140) DWARF :297. Crash-side; RemoveTrafficVehicle calls it unconditionally.
    // Bodied in BrnPhysicalTrafficManager_Remove.cpp (2026-09-07); its banner carries the measured
    // finding that nothing in ARTIST ever sets mTrafficDeformationModelsActive.
    void PhysicallyUncrashTrafficCar(u16 lu16TrafficEntityNum,
                                     BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface);

    // VehicleManager owns this object by value and reaches TWO of
    // its tables directly, with bare loads that fire none of the asserts the matching accessors do.
    // Both are asm-proven, and both used to be modelled as SIBLING members of VehicleManager at
    // absolute class offsets that in fact fall INSIDE this object:
    //   * maTrafficEntityIDs -- SetRaceCarCrashing @0x82634C90 on the owner==2 (TRAFFIC) branch:
    //       extrwi r11, r31, 14,8 ; addis r11,r11,1 ; addi r11,r11,-0x6F58 ; slwi r11,r11,2
    //       lwzx r25, r11, r18                       ==  *(u32*)(vehicleManager + 4*idx + 148128)
    //     and 148128 == 44768 + 103360 == &mPhysicalTrafficManager.maTrafficEntityIDs[0]. Note the
    //     plain `lwzx`: the console does NOT go through GetGlobalTrafficEntityId there (that one
    //     fires an index assert AND an mUsedTrafficVehicles.IsBitSet assert), so routing the read
    //     through the accessor would ADD two asserts the X360 never fires at that site.
    //   * mu8GlobalToPhysicalEntityIndexMap -- GetTrafficPhysicsEntityIDFromGlobalEntityID_Safe
    //     @0x825B4DE0 reads vehicleManager + 149456 + idx == 44768 + 104688 + idx.
    // Friendship is the minimum accommodation that lets those two sites read BY NAME; it makes no
    // layout claim and adds no API. (Adding public accessors instead would have invented API that
    // the console does not have, and would have hidden the assert-count difference above.)
    friend class VehicleManager;
    friend class PhysicalTrafficManagerDebugComponent;

    // ---- member SEQUENCE verbatim from the DecFIGS DWARF (offsets are X360/32-bit) --------
    TrafficPhysics                maFullTrafficPhysics[20];                 // :396
    CgsSceneManager::EntityId                      maTrafficEntityIDs[20];                   // :397
    CgsResource::ResourceHandle   maTrafficCarModelHandles[20];             // :398
    VehicleDriver*                mpaTrafficDrivers;                        // :400 (X360 this+103600)
    PhysicalTrafficVehicle*       mpaTrafficVehicles;                       // :401 (X360 this+103604)
    SimpleVehiclePhysics*         mpaSimpleVehiclePhysics;                  // :402 (X360 this+103608)
    ArticulatedJointCreateBuffer* mpArticulatedJointCreateBuffer;          // :405 (X360 this+103612)
    ArticulatedJointPool          mArticulatedJointPool;                    // :406 (X360 this+103616)
    f32                           mfJointSwingBreakVelocity;                // :407
    f32                           mfJointTwistBreakVelocity;                // :408
    f32                           mfJointLinearBreakMph;                    // :409
    bool                          mbAllowArticulatedJointBreaking;          // :410
    RecycledTrafficIdArray        maRecycledTrafficThisFrame;               // :413
    TotalPhysicalTrafficBitArray  mUsedTrafficVehicles;                     // :415 (X360 word base this+104552)
    FullyPhysicalTrafficBitArray  mUsedFullTrafficPhysics;                  // :416
    SimpleTrafficBitArray         mUsedSimpleVehiclePhysics;                // :417
    TotalPhysicalTrafficBitArray  mPotentialTrafficVehicles;                // :419
    TotalPhysicalTrafficBitArray  mTrafficDeformationModelsActive;          // :420
    TotalPhysicalTrafficBitArray  mTestedTrafficVehicles;                   // :421
    TotalPhysicalTrafficBitArray  mAddedTrafficVehicles;                    // :422
    TotalPhysicalTrafficBitArray  mRemovedTrafficVehicles;                  // :423
    TotalPhysicalTrafficBitArray  mMadeSimpleTrafficVehicles;               // :424
    CgsModule::EventQueue<s8, 50> mUnusedPotentialTrafficQueue;             // :425
    // :429 (X360 this+104688). The X360 bound check in ValidateAndFixUpTrafficTrafficContact is
    // `GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)` and the build computes that
    // sizeof as exactly 600 (asm `cmplwi 0x258`). The DecFIGS DWARF spells the element count as
    // 601, but the asm is authoritative, so the map is sized 600 here to keep the `< sizeof(map)`
    // assert evaluating to the same 600 the X360 used.
    u8                            mu8GlobalToPhysicalEntityIndexMap[600];
    VecFloat                      mavfLowestPointWorldSpace[20];            // :432
    PhysicalTrafficManagerDebugComponent mDebugComponent;                   // :435
};

// DWARF BrnPhysicalTrafficManager.h:303, defined in the header (ARTIST's asserts name this file at
// :943 and :944, ARTIST 0x825B4E08..0x825B4E4C in VehicleManager's wrapper 0x825B4DE0 and again in
// ValidateTrafficContact 0x825CAD58). A traffic car with no physical body keeps the 0x7F map slot
// (KU8_INVALID_MAP, h:428) and ends the lookup without an assert; the id is built by EntityId::Set.
// __forceinline on the four conditions of Wheel::GetPosition: DWARF homes it here; the PS3 line table expands it, assert :944 included, in
// HandleTrafficCarTrafficCarPotentialContact (twice) and HandleTrafficCarWorldPotentialContact; ARTIST keeps no copy of it and expands it at
// every caller (also 0x8263ED2C, 0x8263EDDC, 0x8263F204); with plain `inline` this unity keeps a call, even in the wrapper 0x825B4DE0.
__forceinline bool PhysicalTrafficManager::GetPhysicsEntityIDFromGlobalEntityID_Safe(
    CgsSceneManager::EntityId lGlobalEntityId,
    CgsSceneManager::EntityId* lpOutPhysicsEntityId) const
{
    CGS_ASSERT_AT(lpOutPhysicsEntityId != 0, "lpOutPhysicsEntityId != NULL",
                  CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 943);
    CGS_ASSERT_AT(lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap),
                  "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)",
                  CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);

    const u8 lu8PhysicalIndex = mu8GlobalToPhysicalEntityIndexMap[lGlobalEntityId.GetEntityIndex()];
    if (lu8PhysicalIndex != KU8_INVALID_MAP)
    {
        lpOutPhysicsEntityId->Set(KU_ENTITYTYPE_TRAFFIC_VEHICLE, lu8PhysicalIndex, 0);
        return true;
    }
    return false;
}

// DWARF BrnPhysicalTrafficManager.h:203, defined here (h:1022). ARTIST inlines it into
// VehicleManager::GetPhysicsEntityIDFromGlobalEntityID's traffic arm (FixUpVehicleContacts 0x825A61D4..):
// the _Safe lookup's asserts (h:944, CgsEntityId.h:116), then this function's streamed assert at h:1030
// (0x825A6248: the message through the stream's vtable operator<<, the global id through AppendFormat
// "0x%X"). The result starts as K_INVALID_ENTITY_ID (ARTIST loads 0x82F2A07C into the result register
// at 0x825A61C4, before the lookup).
// __forceinline: the PS3 line table expands h:1022 / h:1030 in every caller (0x6AC834, 0x711D1C, 0x7282FC, 0x7A064C), ARTIST expands
// it, message included, in all five functions that carry the message (0x825A5618, 0x825A6010, 0x825A99E8, 0x825CA8A0, 0x82629F20),
// and neither build keeps a copy.
__forceinline CgsSceneManager::EntityId PhysicalTrafficManager::GetPhysicsEntityIDFromGlobalEntityID(
    CgsSceneManager::EntityId lGlobalEntityID) const
{
    CgsSceneManager::EntityId lPhysicsEntityId = CgsSceneManager::K_INVALID_ENTITY_ID;   // :1022
    bool lbFoundId = GetPhysicsEntityIDFromGlobalEntityID_Safe(lGlobalEntityID, &lPhysicsEntityId);   // :1026
    if (!lbFoundId)
    {
        CGS_FAIL_STREAM_AT("Failed to find local physics ID of traffic vehicle with global entity ID: "
                           << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lGlobalEntityID),
                           CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 1030);
    }
    return lPhysicsEntityId;
}

// DWARF BrnPhysicalTrafficManager.h:562, header-inline. ARTIST reads the table at this + 148128 + 4 * index
// inside VehicleManager::GetGlobalEntityIDFromPhysicsEntityID's traffic arm (0x825E9240..0x825E9250). The arm
// carries its own unsigned owner test (`cmplwi 2 ; bne` at 0x825E9238 / 0x82634E24, after the caller's signed switch
// compares): the member returns the id unchanged for any other owner, as the fall-through of the caller's copy does.
inline CgsSceneManager::EntityId PhysicalTrafficManager::GetGlobalEntityIDFromPhysicsEntityID(
    CgsSceneManager::EntityId lEntityID)
{
    if (lEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
    {
        return maTrafficEntityIDs[lEntityID.GetEntityIndex()];
    }
    return lEntityID;
}

// DWARF BrnPhysicalTrafficManager.h:634; the range assert is on h:904 (0x388).
inline TrafficPhysics* PhysicalTrafficManager::GetFullTrafficPhysics(s32 liIndex)
{
    CGS_ASSERT_AT(liIndex >= 0 && liIndex < static_cast<s32>(KU8_MAX_NUM_FULLY_PHYSICAL_TRAFFIC),
                  "liIndex >= 0 && liIndex < static_cast<int32_t>( ku8MaxNumFullyPhysicalTraffic )",
                  CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 904);
    return &maFullTrafficPhysics[liIndex];
}

}   // namespace Vehicle
}   // namespace BrnPhysics

#ifndef CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE
#define CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Vehicle {
inline CgsSceneManager::EntityId PhysicalTrafficManager::GetGlobalTrafficEntityId(u16 lu16TrafficCarIndex) const
{
    // CgsBitArray.h:203 bounds assert ("invalid index : <i> < 20"), built by the inlined
    // StrStream in the X360; the house CGS_ASSERT carries the stringized condition.

    // Header-inline in the original: ARTIST asserts on BrnPhysicalTrafficManager.h:796 (0x825C2D48).
    CGS_ASSERT_AT(mUsedTrafficVehicles.IsBitSet(lu16TrafficCarIndex),
                  "mUsedTrafficVehicles.IsBitSet( lu16TrafficCarIndex )", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 796);

    return maTrafficEntityIDs[lu16TrafficCarIndex];
}

inline void PhysicalTrafficManager::AllocateInternalBuffers(CgsModule::IOBufferStack* lpInputBufferStack,
                                                      CgsModule::IOBufferStack* lpOutputBufferStack)
{
    // The original body is a header inline: its asserts name BrnPhysicalTrafficManager.h:849..856.
    CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL",
        CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 849 /* ARTIST 0x82615988 */);
    CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL",
        CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 850 /* ARTIST 0x826159AC */);
    CGS_ASSERT_AT(mpArticulatedJointCreateBuffer == 0, "mpArticulatedJointCreateBuffer == NULL",
        CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 851 /* ARTIST 0x826159DC */);

    lpInputBufferStack->CreateIOBuffer<ArticulatedJointCreateBuffer>(
        &mpArticulatedJointCreateBuffer, "ArticulatedJointBuffer");

    CGS_ASSERT_AT(mpArticulatedJointCreateBuffer != 0, "mpArticulatedJointCreateBuffer != NULL",
        CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 856 /* ARTIST 0x82615A18 */);
}

inline void PhysicalTrafficManager::BridgeArticulatedJointRequestsToSim(
        VehicleOutputRequestInterface* lpOutputRequestInterface)
{
    CGS_ASSERT_AT(lpOutputRequestInterface != 0,
        "lpOutputRequestInterface != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 880 /* ARTIST 0x82615B3C */);

    CGS_ASSERT_AT(mpArticulatedJointCreateBuffer != 0,
        "mpArticulatedJointCreateBuffer != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 881 /* ARTIST 0x82615B6C */);


    mArticulatedJointPool.SendCreateRemoveJointEvents(lpOutputRequestInterface,
                                                      mpArticulatedJointCreateBuffer);
}

// PhysicalTrafficVehicle::HasNonBrokenJoint (const)   @0x825B3418
//   Range-assert meArticulatedJointState (+0x28); then validate the joint invariants per state:
//   NONE -> miJointIndex (+0x2C) must be the -1 sentinel; ATTACHED -> miJointIndex >= 0 and the
//   articulated vehicle type is CAB or TRAILER; any other state fires the "Invalid joint state"
//   assert. Returns true only for the ATTACHED state. Pure member reads -- no body type needed.
inline bool PhysicalTrafficVehicle::HasNonBrokenJoint() const
{
    // Asserts at BrnPhysicalTrafficVehicle.h lines 515 / 615 / 621 / 622 / 628 (ARTIST li r5 0x203, 0x267,
    // 0x26D, 0x26E, 0x274): a switch on the state (`cmplwi 1; blt; beq`), the invalid state streamed.
    CGS_ASSERT_AT(meArticulatedJointState >= E_ARTICULATE_JOINT_NONE
                      && meArticulatedJointState < E_ARTICULATE_JOINT_COUNT,
                  "meArticulatedJointState >= E_ARTICULATE_JOINT_NONE && meArticulatedJointState < E_ARTICULATE_JOINT_COUNT",
                  CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 515);

    switch (meArticulatedJointState)
    {
        case E_ARTICULATE_JOINT_NONE:
            CGS_ASSERT_AT(miJointIndex == -1, "miJointIndex == -1", CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 615);
            break;
        case E_ARTICULATE_JOINT_ATTACHED:
            CGS_ASSERT_AT(miJointIndex >= 0, "miJointIndex >= 0", CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 621);
            CGS_ASSERT_AT(GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB
                              || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER,
                          "GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER",
                          CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 622);
            break;
        default:
            CGS_FAIL_STREAM_AT("Invalid joint state: " << meArticulatedJointState, CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 628);
            break;
    }

    return meArticulatedJointState == E_ARTICULATE_JOINT_ATTACHED;
}

// PhysicalTrafficVehicle::SetCheckOwner   @0x825C01B8
//   Assert the car has not already been checked (miCheckOwner at +0x33 == 0xFF sentinel) ->
//   '!HasBeenChecked()'; store the owner byte.
inline void PhysicalTrafficVehicle::SetCheckOwner(EActiveRaceCarIndex leCheckOwner)
{
    CGS_ASSERT_AT(!HasBeenChecked(),
        "!HasBeenChecked()",
            CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 458 /* ARTIST 0x825C01E8 */);

    miCheckOwner = static_cast<s8>(leCheckOwner);
}

// PhysicalTrafficVehicle::GetArticulationPointLocalSpace (const)   @0x825C0538
//   DWARF BrnPhysicalTrafficVehicle.h:208, body on the header's lines 554 / 555 (the asserts name that header).
//   The CAB / TRAILER test is two GetArticulatedVehicleType() calls: ARTIST inlines the first (with its range assert,
//   h:506) and calls the out-of-line copy for the second.
inline Vector3 PhysicalTrafficVehicle::GetArticulationPointLocalSpace() const
{
    CGS_ASSERT_AT(GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB
                      || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER,
                  "GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER",
                  CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 554);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mArticulationPointLocal),
                  "RwMathVPU::IsValid( mArticulationPointLocal )", CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 555);
    return mArticulationPointLocal;
}

// PhysicalTrafficVehicle::GetArticulationPointWorldSpace (const)   @0x825C0220
//   Asserts on the header's lines 543 / 544 / 545 (type, local point, the body transform), then transforms
//   mArticulationPointLocal by the body's transform (vmaddfp cascade == TransformPoint). GetPhysics() returns
//   *(this+0x1C)=mpVehicleBody.
inline Vector3 PhysicalTrafficVehicle::GetArticulationPointWorldSpace() const
{
    CGS_ASSERT_AT(GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB
                      || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER,
                  "GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER",
                  CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 543);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mArticulationPointLocal),
                  "RwMathVPU::IsValid( mArticulationPointLocal )", CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 544);

    CGS_ASSERT_AT(rw::math::vpu::IsValid(GetPhysics()->GetTransform()),
                  "RwMathVPU::IsValid( GetPhysics()->GetTransform() )", CGS_ARTIST_BRNPHYSICALTRAFFICVEHICLE_H_FILE, 545);

    return rw::math::vpu::TransformPoint(mArticulationPointLocal, GetPhysics()->GetTransform());
}
}}


namespace BrnPhysics { namespace Vehicle {
    inline void PhysicalTrafficManager::DeallocateInternalBuffers(CgsModule::IOBufferStack* lpInputBufferStack,
                                                           CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        CGS_ASSERT_AT(lpInputBufferStack  != 0, "lpInputBufferStack != NULL",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 865);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 866);
        CGS_ASSERT_AT(mpArticulatedJointCreateBuffer != 0,
                      "mpArticulatedJointCreateBuffer != NULL",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 867);

        lpInputBufferStack->DestroyIOBuffer<ArticulatedJointCreateBuffer>(&mpArticulatedJointCreateBuffer);

        CGS_ASSERT_AT(mpArticulatedJointCreateBuffer == 0,
                      "mpArticulatedJointCreateBuffer == NULL",
                      CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 872);
    }
}}
