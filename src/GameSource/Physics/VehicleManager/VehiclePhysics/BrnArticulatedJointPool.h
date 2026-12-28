#pragma once

// ============================================================================
// BrnPhysics::Vehicle::ArticulatedJointPool
//   GameSource/Physics/VehicleManager/VehiclePhysics/BrnArticulatedJointPool.h
//   (DWARF home BrnArticulatedJointPool.h:69; members :145-153)
//
// The fixed pool of 10 articulation joints (cab<->trailer) plus its two use/broken bit-masks
// and the four swing/twist limit parameters. Reconstructed from BURNOUT_X360_ARTIST.XEX +
// the DecFIGS DWARF.
//
// ============================================================================
// WHY THIS HEADER EXISTS (2026-08-03, task #113). Until this wave the class was declared
// INSIDE BrnArticulatedJointPool.cpp, so it had no home a second TU could include -- and
// BrnPhysicalTrafficManager.h therefore carried its OWN
//     struct ArticulatedJointPool { int Construct(); void SendCreateRemoveJointEvents(const void*,
//                                   ArticulatedJointCreateBuffer*); u8 mOpaque[832]; };
// at namespace scope in BrnPhysics::Vehicle, and embedded THAT by value.
//
// THAT FORK WAS ALREADY LINKING SILENTLY, WHICH IS THE HAZARD RATHER THAN THE GOOD NEWS.
// The previous wave measured `ArticulatedJointPool::Construct` as RESOLVED when
// BrnPhysicalTrafficManager.cpp was trial-mounted -- resolved against the real class's body in
// BrnArticulatedJointPool.cpp, while the call site was the 832-byte opaque slice. The mangled
// name `?Construct@ArticulatedJointPool@Vehicle@BrnPhysics@@QEAA?A?@Z` encodes neither the
// class-key (the slice said `struct`, the .cpp said `class`) nor the member layout, so the two
// definitions were ONE symbol to the linker. It compiled, it linked, and any body that touched a
// member would have written host-laid-out fields into console-strided storage.
// Identical to the TrafficPhysics trap retired in `1d114be6` / `7843135d`.
//
// THE DE-FORK IS LAYOUT-NEUTRAL, MEASURED NOT ASSUMED. Every member is pointer-free:
//     10 * sizeof(ArticulatedJoint)==80  +  2 * BitArray<10>==8  +  4 * f32  ==  800 + 16 + 16 == 832
// on BOTH targets -- exactly the 832 the retired opaque asserted and exactly the span
// PhysicalTrafficManager::Construct @0x82636CA8 pins (`ArticulatedJointPool::Construct(this+103616)`
// then `stfsx` at this+104448; 104448-103616 == 832). So unlike the TrafficPhysics fold, this one
// moves NOTHING in PhysicalTrafficManager's own layout.
//
// `Construct` IS NARROWED int -> void HERE, and that is part of the de-fork, not a tidy-up.
// The DWARF (BrnArticulatedJointPool.h:73) declares `void Construct()`. The console @0x82600938
// ends `blr` with r3 still holding whatever the last ArticulatedJoint::Construct left there (its
// own `this`), which is why Hex-Rays types it `int` -- a return value NOBODY reads (its sole
// caller, PhysicalTrafficManager::Construct, discards it). The `int` in the retired .cpp
// declaration existed only to agree with the fork's `int Construct();`, because MSVC folds the
// return type into the mangled name. With the fork gone there is nothing left to agree with, and
// the DWARF shape wins. This is the exact mistake that made the ArticulatedJoint fork
// UNSATISFIABLE one wave earlier (`int Construct()` vs DWARF `void`), caught here before it could
// repeat.
// ============================================================================
//
// FLAG -- INCOMPLETE BY DESIGN, AND HERE IS THE FULL SCORE so the next wave does not re-hunt it.
// The image has NINE out-of-line ArticulatedJointPool bodies (headless IDA 9.3 function list):
//     0x825C29C8  IsJointInUse                       372 bytes   BODIED
//     0x825C2B40  GetJoint                           248 bytes   BODIED
//     0x82600938  Construct                          144 bytes   BODIED
//     0x826013C0  SendCreateRemoveJointEvents       1464 bytes   BODIED (this wave)
//     0x825D7DD8  ConstructArticulatedJoint         1132 bytes   BODIED (2026-10-11)
//     0x825D8248  RemoveJoint                        580 bytes   BODIED (2026-09-24, G34-D3)
//     0x825D8490  GetIndexOfOtherHalf                304 bytes   BODIED (wave G12, folded partfile)
//     0x826009C8  CreateJoint                       1632 bytes   bodied 2026-10-11 (export HOLE;
//                                                                absent from progress/identity.json)
//                 RemoveBrokenJointsFromSimulation   920 bytes   BODIED
// The class declares NO virtuals (the DWARF lists none and the console never seats a vptr).
// ConstructArticulatedJoint builds the ARTIST world/local frames and original limits;
// CreateJoint queues that payload through the existing typed IO buffer.
// The DWARF also lists Destruct/Prepare/Release/FlagJointToBeRemoved/GetJointId/GetFirstJointIndex, none of which has an X360 symbol
// (all inlined or absent); per the "gate each DWARF declaration on X360 attestation" rule they are
// NOT declared here.

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "BrnCommonTypes.h" // Matrix44Affine / Vector3
#include "rw/math/fpu/scalar_operation.h"   // DegToRad
#include "GameShared/GameClasses/Containers/CgsBitArray.h"     // CgsContainers::BitArray<N>
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnArticulatedJoint.h"  // the REAL ArticulatedJoint

namespace CgsPhysics { class RigidBodyId; namespace PhysicsSimulationIO { class InAddJoint; } }

namespace BrnPhysics
{
namespace Vehicle
{
    class PhysicalTrafficManagerDebugComponent;
    // Forward decls: SendCreateRemoveJointEvents only takes pointers to these two, and pulling
    // either header in here would drag the whole physics-IO event vocabulary into every TU that
    // embeds the pool (BrnPhysicalTrafficManager.h is one). Their real homes are
    // SharedIO/BrnVehicleOutputInterface.h and BrnPhysicalTrafficManagerIO.h, and the pool's own
    // TU includes both.
    struct VehicleOutputRequestInterface;
    class  ArticulatedJointCreateBuffer;

    // DWARF BrnArticulatedJointPool.h:42: the share of the joint's own limit at which it breaks. ARTIST holds the word in every unit
    // that includes this header (0x82014830, 0x820BA758, 0x820C40F0, 0x8208F9C8).
    const f32 KF_JOINT_ANGLE_BREAK_EXTENT = 0.8f;
    // PLACEHOLDER, not original code. ARTIST keeps this constant at 0x82014830 (and 0x82035208, 0x8205AA80, 0x8206F550,
    // 0x8208C5D0, 0x8208F9C8, 0x820BA758, 0x820C40F0, 0x820C9030, 0x820CA534, 0x820CDB78, 0x820F7884) although nothing in it reads
    // it through this header; a function of this header must have named it, and no build shows which. This one only keeps the word
    // in place and is never called. DWARF declares GetSwingBreakAngleRadians (:128) and GetTwistBreakAngleRadians (:132), the
    // likely readers; no build has a compiled copy, so they have no body here.
    inline f32 PlaceholderReader_KF_JOINT_ANGLE_BREAK_EXTENT() { return KF_JOINT_ANGLE_BREAK_EXTENT; }

    // DWARF BrnArticulatedJointPool.h:69. `struct` matches the DWARF's class-key.
    struct ArticulatedJointPool
    {
        static const s32 KI_NUM_JOINTS = 10;   // maJoints capacity
        static const u32 KU_NUM_JOINTS = 10u;  // BitArray<10> NUMBITS

        typedef CgsContainers::BitArray<KU_NUM_JOINTS> ArticulatedJointBitArray;  // DWARF :57

        void              Construct();                                // @0x82600938 (DWARF :73)
        // @0x826009C8 (ARTIST export hole; DWARF BrnArticulatedJointPool.h:92).
        s32               CreateJoint(ArticulatedJointCreateBuffer* lpJointWorkingBuffer,
                                      CgsPhysics::RigidBodyId lCabRigidBodyId,
                                      CgsPhysics::RigidBodyId lTrailerRigidBodyId,
                                      const Matrix44Affine& lrCabWorldTransform,
                                      const Matrix44Affine& lrTrailerWorldTransform,
                                      Vector3 lArticulationPointWorldSpace);
        ArticulatedJoint* GetJoint(s32 liJointIndex);                 // @0x825C2B40 (DWARF :136)
        bool              IsJointInUse(s32 liJointIndex) const;       // @0x825C29C8 (DWARF :119)

        // Given one half of an articulated pair, the TRAFFIC INDEX of the other half. Bodied in
        // the sibling partfile BrnArticulatedJointPool_wG12_OtherHalf.cpp. FLAG: liArticulatedType
        // is the caller's PhysicalTrafficVehicle::EArticulatedVehicleType taken as s32 -- that
        // type is declared in BrnPhysicalTrafficManager.h, which includes THIS header, so naming
        // the enum here would close an include cycle.
        s32               GetIndexOfOtherHalf(s32 liJointIndex, s32 liArticulatedType);

        // @0x825D8248 (DWARF :98). Flag joint liJointIndex for removal in this frame's working
        // buffer, carrying its packed id, and free its pool slot. The one caller is
        // PhysicalTrafficManager::RemoveTrafficVehicle's articulated arm (0x8261CFBC).
        void RemoveJoint(ArticulatedJointCreateBuffer* lpJointWorkingBuffer, s32 liJointIndex);

        // . Remove every joint flagged broken this frame (RemoveJoint each, ascending),
        // then clear the broken set. Called by PhysicalTrafficManager::ProcessCreateEvents.
        void RemoveBrokenJointsFromSimulation(ArticulatedJointCreateBuffer* lpJointWorkingBuffer);

        // @0x826013C0 (DWARF :104). Drain one frame's batched joint create/remove requests out of
        // the working buffer and onto the simulation request interface.
        void SendCreateRemoveJointEvents(VehicleOutputRequestInterface* lpRequestInterface,
                                         const ArticulatedJointCreateBuffer* lpJointWorkingBuffer);

        // @0x825D7DD8 (ARTIST body saved in the traffic-batch evidence packet; DWARF :168).
        // The X360 assembles the frame and limit block inline before FlagJointToBeCreated.
        void ConstructArticulatedJoint(CgsPhysics::PhysicsSimulationIO::InAddJoint* lpOutAddJointEvent,
                                       ArticulatedJointId lJointId,
                                       CgsPhysics::RigidBodyId lCabRigidBodyId,
                                       CgsPhysics::RigidBodyId lTrailerRigidBodyId,
                                       const Matrix44Affine& lrCabWorldTransform,
                                       const Matrix44Affine& lrTrailerWorldTransform,
                                       Vector3 lWorldSpaceJointPos);

        // DWARF :128 / :132. Declared only: no build holds a compiled copy or a caller, so what they return is not known.
        VecFloat GetSwingBreakAngleRadians() const;
        VecFloat GetTwistBreakAngleRadians() const;

        // Never called; bodied in BrnArticulatedJointPool.cpp (a MOUNTED TU) and nothing but
        // static_asserts. Static so it can see the private block through offsetof.
        static void _AssertLayout();

    private:
        friend class PhysicalTrafficManagerDebugComponent;

        ArticulatedJoint         maJoints[KI_NUM_JOINTS];   // @0   (stride 80)  DWARF :145
        ArticulatedJointBitArray mUsedJoints;               // @800               DWARF :146
        ArticulatedJointBitArray mJointsBrokenThisFrame;    // @808               DWARF :147
        f32                      mfSwingAngleDegrees;       // @816               DWARF :150
        f32                      mfMaxSwingVelocityDegrees; // @820               DWARF :151
        f32                      mfTwistAngleDegrees;       // @824               DWARF :152
        f32                      mfMaxTwistVelocityDegrees; // @828               DWARF :153
    };
}
}

#ifndef CGS_ARTIST_BRNARTICULATEDJOINTPOOL_H_FILE
#define CGS_ARTIST_BRNARTICULATEDJOINTPOOL_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\VehiclePhysics/BrnArticulatedJointPool.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Vehicle {
// GetJoint @ 0x825C2B40 : bounds-/in-use-asserted accessor; returns &maJoints[liJointIndex]
// (the tail slwi/add/slwi computes this + liJointIndex*80). Both asserts are non-gating tripwires.
inline ArticulatedJoint* ArticulatedJointPool::GetJoint(s32 liJointIndex)
{
    // Streamed: 0x82093A44 "Invalid joint index: " << liJointIndex (ARTIST 0x825C2B6C..0x825C2BD4, li r5,0xBC).
    CGS_ASSERT_STREAM_AT(liJointIndex >= 0 && liJointIndex < KI_NUM_JOINTS, "Invalid joint index: " << liJointIndex, CGS_ARTIST_BRNARTICULATEDJOINTPOOL_H_FILE, 188);
    CGS_ASSERT_AT(IsJointInUse(liJointIndex), "IsJointInUse( liJointIndex )", CGS_ARTIST_BRNARTICULATEDJOINTPOOL_H_FILE, 189);
    return &maJoints[liJointIndex];
}

// IsJointInUse @ 0x825C29C8 (const) : reads the u64 mUsedJoints word at +800 and bit-tests
// (1 << (index & 63)). Two bounds asserts precede it (signed [0,10) 'Invalid joint index: ';
// inlined CgsBitArray bound 'invalid index : ') -- both non-gating.
inline bool ArticulatedJointPool::IsJointInUse(s32 liJointIndex) const
{
    CGS_ASSERT_STREAM_AT(liJointIndex >= 0 && liJointIndex < KI_NUM_JOINTS, "Invalid joint index: " << liJointIndex, CGS_ARTIST_BRNARTICULATEDJOINTPOOL_H_FILE, 179);
    return mUsedJoints.IsBitSet(static_cast<u32>(liJointIndex));
}
}}
