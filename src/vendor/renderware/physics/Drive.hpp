#pragma once

#include "types.hpp"                                 // u32
#include "rw/physics/rigidbody.h"                    // rw::physics::RigidBody
#include "vendor/renderware/physics/DriveFrames.hpp"
#include "vendor/renderware/physics/DriveDynamics.hpp"

// ===========================================================================
// rw::physics::Drive -- one entry of the simulation's circular drive list. Layout-identical
// to rw::physics::Joint (see Joint.hpp for the platform-split and parent/child notes, which
// apply here word for word); only the two payload pointers differ.
//
// PROVENANCE
//   NAMES / TYPES / ORDER : DecFIGS DWARF drive.h:224..234.
//   ATTESTED ON X360      : DriveJacobian::Build @0x82BC5590 -- `lwz r27,0(r26)` m_skel,
//     `lwz r28,4(r26)` m_crtl, `lwz r30,0x10(r26)` m_bodyA, `lwz r29,0x14(r26)` m_bodyB,
//     `lwz r3,0x1C(r26)` m_spy; Simulation::DriveBatchBuild @0x82BC6AB8 walks m_right at +0x08
//     and reads both bodies' state through `lwz r11,0x8C(r11)` with NO base add -- which is
//     what proves the four `int32_t` slots hold raw pointers on this platform.
// ===========================================================================

namespace rw
{
namespace physics
{
    struct DriveJacobian;
    class Simulation;

    class Drive
    {
    public:
        DriveFrames*   GetFrames() const   { return m_skel; }
        DriveDynamics* GetDynamics() const { return m_crtl; }
        RigidBody*     GetChild() const    { return m_bodyA; }   // [INFERRED] -- see Joint.hpp
        RigidBody*     GetParent() const   { return m_bodyB; }   // [INFERRED]
        u32            GetTag() const      { return m_tag; }
        u32            GetSpy() const      { return m_spy; }

        // DWARF drive.h:106 / :111 (AddressFromOffset(Simulation *, int32_t), OffsetFromAddress), `m_right` / `m_left`
        // :226 / :227 are int32_t, the address itself on this target (see Joint.hpp; ARTIST RemoveDrive 0x82BC2B20..0x82BC2B54).
        // DWARF drive.h:101, header-inline: the PS3 expands {80, 16} into Simulation::GetResourceDescriptor (0xE65144..0xE65150).
        static ResourceDescriptor GetResourceDescriptor() { return ResourceDescriptor(sizeof(Drive), 16u); }
        static Drive* AddressFromOffset(Simulation* /*lpStasis*/, s32 liOffset)
        { return reinterpret_cast<Drive*>(liOffset); }
        // reinterpret_cast: DWARF drive.h:158 int32_t OffsetFromAddress() const is the object's own address on this target;
        // ARTIST 0x82BC2B20..0x82BC2B50 stores the address word (stw r4,0x2c(r10)) with a 32-bit zero-extend (slwi r10,r4,0) for the chained store.
        s32            OffsetFromAddress() const
        { return reinterpret_cast<s32>(this); }

        Drive*         GetRight() const    { return AddressFromOffset(0, m_right); }
        Drive*         GetLeft() const     { return AddressFromOffset(0, m_left); }
        void           SetRight(Drive* lpDrive) { m_right = lpDrive->OffsetFromAddress(); }
        void           SetLeft(Drive* lpDrive)  { m_left  = lpDrive->OffsetFromAddress(); }

        // DWARF drive.h:107 `void Move(Drive *)`: the splice of RigidBody::Move / Joint::Move.
        void Move(Drive* lpSource)
        {
            AddressFromOffset(0, m_right)->m_left = m_left;
            AddressFromOffset(0, m_left)->m_right = m_right;
            m_right = lpSource->OffsetFromAddress();
            m_left  = lpSource->GetLeft()->OffsetFromAddress();
            lpSource->m_left = lpSource->GetLeft()->m_right = OffsetFromAddress();
        }

        // Both writes are X360-attested inside PhysicsSimulationModule::ProcessAddDriveQueue,
        // immediately after Simulation::AddDrive returns: `stw r30, 0x18(r3)` (the DriveData
        // slot index, mirroring RigidBody::SetTag's role) and `stw r10, 0x1C(r3)` at
        // 0x828A4EA8/0x828A4EAC. ProcessSetDriveSpyQueue @0x8289FF7C writes m_spy the same way.
        // [INFERRED NAMES] -- the console inlines both, exactly as it inlines
        // RigidBodyData::SetRigidBody; the spelling is taken from RigidBody's attested pair.
        //
        // ⚠️ SetSpy HERE IS A WHOLE-WORD STORE, unlike RigidBody::SetSpy. m_spy is its own u32
        // slot, so the console emits a plain `stw`; RigidBody's flag shares a word with its
        // state and therefore compiles to `ori 8` / `clrlwi ...,29`. Copying that shape into
        // this class would clobber three unrelated bits.
        // DWARF drive.h:112 `void Initialize(RigidBody *, RigidBody *, DriveFrames *, DriveDynamics *)`; ARTIST's AddDrive
        // 0x82BC3E28 expands it (stw r6,0 / r7,4 / r4,0x14 / r5,0x10 / r8,0x1C).
        void Initialize(RigidBody* lpParent, RigidBody* lpChild, DriveFrames* lpFrames, DriveDynamics* lpDynamics)
        {
            m_skel  = lpFrames;
            m_crtl  = lpDynamics;
            m_bodyB = lpParent;
            m_bodyA = lpChild;
            m_spy   = 0u;
        }

        void SetTag(u32 luTag)   { m_tag = luTag; }                     // +0x18
        void SetSpy(bool lbSpy)  { m_spy = static_cast<u32>(lbSpy); }   // +0x1C

    private:
        friend struct DriveJacobian;
        friend class Simulation;

        DriveFrames*   m_skel;     // :224  +0x00
        DriveDynamics* m_crtl;     // :225  +0x04
        s32            m_right;    // :226  +0x08
        s32            m_left;     // :227  +0x0C
        RigidBody*     m_bodyA;    // :228  +0x10
        RigidBody*     m_bodyB;    // :229  +0x14
        u32            m_tag;      // :230  +0x18
        u32            m_spy;      // :231  +0x1C  RwBool
        // DWARF drive.h:233 / :234 add `int m_offset` and `u32 m_pad[8]` (PS3 SPU addressing) after m_spy: the X360 record ends there.
        // ARTIST strides the drive array by 0x20 (Simulation::GetResourceDescriptor 0x82BC5090, Initialize 0x82BC53F0..0x82BC5410).
    };
    CGS_STATIC_ASSERT((sizeof(Drive) == 0x20), "ARTIST drive record stride");
}
}
