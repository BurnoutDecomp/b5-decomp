// =====================================================================================
// rw::physics::Simulation -- definition home for the RenderWare physics simulation object.
// Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is authoritative.
//
// ⚠️ CORRECTION 2026-08-04: the banner that used to stand here said "No LegacySrc reference
// source and no DecFIGS DWARF exist for this TU". That was FALSE -- see the correction block
// in rw/physics/simulation.h. Names below are DWARF-authoritative.
//
// This TU has 22 X360 functions. Reconstructed here:
//     GetResourceDescriptor  @ 0x82BC5090      RemoveJoint/RemoveDrive/AddJoint/AddDrive
//     SetWorkspace           @ 0x82BC54D8      Initialize            @ 0x82BC5158
//     BatchIntegrator        @ 0x82BC2FC8      AddRigidBody          @ 0x82BC3318
//     ActivateRigidBody      @ 0x82BC29E8      SpyJointJacobians     @ 0x82BC24F8
//     FreezeRigidBody        @ 0x82BC2A58      ContactBatchBuild     @ 0x82BC14C0   [08-06]
//     RemoveRigidBody        @ 0x82BC2950      Anubis/Osiris/Isis/Horus pipelines   [08-06]
//     JointBatchBuild        @ 0x82BC6A30      SpyContact/SpyDrive Jacobians        [08-06]
//     DriveBatchBuild        @ 0x82BC6AB8      SimulationUpdate      @ 0x82BC6B40   [08-06]
//
// ⭐ THE BLOCK NOTE THIS FILE USED TO CARRY IS RETIRED. It said the list splice/walk
// functions were blocked because "these read the console RigidBody's intrusive node fields
// (next @+0x2C, prev @+0x3C, state @+0x8C) ... named as the pose-vector FLOAT LANES in the
// committed rw/physics/rigidbody.h, so naming them faithfully would require retyping that
// committed home". That retyping is exactly what happened: mRight / mLeft / mState / mCool
// are real named members now, and the four functions are transcribed instruction for
// instruction below.
//
// ⭐ 2026-08-04 (task #135): Initialize @0x82BC5158 IS NOW BODIED -- it is the function that
// makes every other one above reachable, because it is what CgsPhysics::PhysicsSimulationModule::
// AllocateMemoryAndInitialiseRW assigns to mpSimulation.
//
// ⭐⭐ 2026-08-06 (the pipelines wave): THE "STILL BLOCKED" LIST THAT STOOD HERE IS RETIRED.
// ContactBatchBuild, the four pipelines and the two remaining spies are reconstructed at the
// bottom of this file, SimulationUpdate moved home, and the quarantine TU is deleted. The
// TU's 22 X360 functions are all accounted for. Oracle discipline for the new bodies:
//   [X360] every offset, the loop structure, the branchless vsel masking, the store map --
//          asm read instruction for instruction (Anubis clamp, batch mint/restitution gate
//          and both spies lane-verified; permute tables 0x82181650..0x821817A0 read off the
//          image with x360rd, incl. 0x82181760 = the {a.w,b.w,c.w} gather and 0x821817A0 =
//          {FLT_MAX,0,0,FLT_MAX} = the friction clamp's open corners).
//   [XB1]  sub_1409AE210 (batch, per-record), sub_1409ADBF0/B5E80/B53E0/B3CD0 (pipelines),
//          sub_1409B7390/7640 (spies) -- ALGORITHM oracles; SSE immediates settle every
//          lane. ⛔ Its record slots differ from X360's and none are imported.
// ⚠️ NOTHING CALLS SimulationUpdate YET (PhysicsSimulationModule::Update @0x828A74D0 is
// unbodied), so /OPT:REF strips the whole solver cluster: mounting it enforces link closure
// and buys zero exe bytes. That is the expected outcome, not a failure.
// =====================================================================================

#include "rw/physics/simulation.h"
#include "rw/physics/contact.h"                     // Contact + the ContactJacobian overlay

#include "vendor/renderware/physics/Jacobian.hpp"   // the 384-byte record + JacobianStride()
#include "vendor/renderware/physics/JacobianMath.hpp"
#include "vendor/renderware/physics/Joint.hpp"
#include "vendor/renderware/physics/Drive.hpp"
#include "vendor/renderware/physics/DriveFrames.hpp" // SpyDriveJacobians re-runs Build's prologue
#include "vendor/renderware/physics/JointFrames.hpp" // rw::math::vpu::QuaternionFromMatrix33 (AddRigidBody)

#include <string.h>   // memset -- the `vspltisb v0,0` + four stvx128 block-clear
#include "rw/math/fpu/constants.h"   // rw::math::fpu::MAX_FLOAT -- AddRigidBody's mKine seed (X360 flt_821815B0 = 0x7F7FFFFF)
#include <cmath>      // std::fabs -- SpyDriveJacobians' angular separation

namespace rw
{
namespace physics
{

namespace
{
    // -------------------------------------------------------------------------------------
    // THE ONE BLOCK LAYOUT, shared by GetResourceDescriptor (which sizes it) and Initialize
    // (which carves it). Keeping them in one place is not tidiness: if the sizer and the
    // carver ever disagree by one byte the solver walks off the end of its own allocation
    // with no diagnostic.
    //
    // The console block is, in order (all read off Initialize @0x82BC5158):
    //     [ Simulation ]                     RoundUp(192, alignment)   <- the object itself
    //     [ reaction-force blocks ]          64  * liNumBodies
    //     [ RigidBody array ]                176 * (liNumBodies + 4)   <- +4 list sentinels
    //     [ Joint array ]                    32  * (liNumJoints + 2)   <- +2 list sentinels
    //     [ Drive array ]                    32  * (liNumDrives + 2)   <- +2 list sentinels
    // and 192 + 4*176 + 2*32 + 2*32 == 1024, which is exactly the constant folded into
    // GetResourceDescriptor's `32 * (joints + drives + 32)`, and 64 + 176 == 240 is its
    // per-body term. The two functions agree on the console; they must agree here too.
    //
    // ⚠️⚠️ EVERY ONE OF THOSE FIVE STRIDES WIDENS ON x64 (sizeof(RigidBody) is 240, not 176;
    // sizeof(Joint)/sizeof(Drive) are 96, not 32 -- the DWARF's m_offset/m_pad[8] tail is
    // PS3-only but it is in the committed type, and the six node pointers are 8 bytes each).
    // Carving with the console literals would overlap consecutive bodies and the integrator
    // would read its neighbour's pose. Same class of bug as KU_JACOBIAN_STRIDE. All five
    // come from sizeof() here and the console numbers are decode documentation only.
    // -------------------------------------------------------------------------------------
    const u32 KU_REACTION_FORCE_STRIDE = 64u;   // four impulse/delta accumulators; no pointers,
                                                // so this one really is 64 on both.

    inline u32 RoundUpTo(u32 luValue, u32 luAlignment)
    {
        // X360: `addi r9,r11,0xBF ; addi r10,r11,-1 ; andc r9,r9,r10` with r11 = alignment,
        // i.e. (alignment - 1 + 192) & ~(alignment - 1) == RoundUp(192, alignment).
        return (luValue + luAlignment - 1u) & ~(luAlignment - 1u);
    }

    inline u32 SimulationBlockSize(int liNumBodies, int liNumJoints, int liNumDrives, u32 luAlignment)
    {
        return RoundUpTo(static_cast<u32>(sizeof(Simulation)), luAlignment)
             + KU_REACTION_FORCE_STRIDE      * static_cast<u32>(liNumBodies)
             + static_cast<u32>(sizeof(RigidBody)) * static_cast<u32>(liNumBodies + 4)
             + static_cast<u32>(sizeof(Joint))     * static_cast<u32>(liNumJoints + 2)
             + static_cast<u32>(sizeof(Drive))     * static_cast<u32>(liNumDrives + 2);
    }
}

// -------------------------------------------------------------------------------------
// Simulation::GetResourceDescriptor @ 0x82BC5090
//
// STATIC sizer (r3 = output descriptor). The compiler materialised the 5-entry {0,1}
// descriptor on a stack scratch several times before writing it through the result
// pointer; those scratch fills are dead, so only the observable result fill is modelled
// (same pattern as SimulationWorkspace::GetResourceDescriptor).
//
//   entry[0..4] = { m_size = 0, m_alignment = 1 }
//   r9 = 32 * (a3 + a4 + 32) + 240 * a2                 ; (r5+r6+0x20)<<5 + r4*0xF0
//   entry[0] = { m_size = r9, m_alignment = 64 }        ; std {size,64} qword, big-endian
// -------------------------------------------------------------------------------------
ResourceDescriptor Simulation::GetResourceDescriptor(u32 luMaxBodies, u32 luMaxJoints, u32 luMaxDrives)
{
    // The block is the Simulation, then the reaction-force blocks, the rigid bodies and the joint and drive records. ARTIST 0x82BC5094..0x82BC510C default-constructs four five-lane
    // descriptors on a dead stack slot and the PS3 body (DecFIGS 0xE65034) names their lane 0: {64, 64}, {body, 16},
    // {joint, 16} and {drive, 16}, whose sizes it multiplies by the counts (`+ 4` bodies and `+ 2` joints / drives are the
    // list sentinels). The PS3 body also rounds each run up to its record's alignment; ARTIST's does not: the sum is
    // 240 * bodies + 32 * (joints + drives + 32) (0x82BC5110..0x82BC5124).
    const ResourceDescriptor lReactionForceDescriptor(KU_REACTION_FORCE_STRIDE, 64u);
    const ResourceDescriptor lBodyDescriptor(sizeof(RigidBody), 16u);
    const ResourceDescriptor lJointDescriptor(sizeof(Joint), 16u);
    const ResourceDescriptor lDriveDescriptor(sizeof(Drive), 16u);

    const u32 luSize = BaseResourceDescriptor::SizeAlign(sizeof(Simulation), lReactionForceDescriptor.GetAlignment())
                     + lReactionForceDescriptor.GetSize() * luMaxBodies
                     + lBodyDescriptor.GetSize() * (luMaxBodies + 4u)
                     + lJointDescriptor.GetSize() * (luMaxJoints + 2u)
                     + lDriveDescriptor.GetSize() * (luMaxDrives + 2u);

    // {size, 64}: ARTIST 0x82BC513C..0x82BC514C (the descriptor's lane 0 goes through a stack pair, `ld` / `std`).
    return ResourceDescriptor(luSize, 64u);
}

// -------------------------------------------------------------------------------------
// Simulation::RemoveJoint @ 0x82BC2AC8   (21 instructions, all scalar)
// Simulation::RemoveDrive @ 0x82BC2B20   (21 instructions, all scalar)
//
// The rigid-body MoveToListTail splice, one node type over: unlink from the active list,
// re-insert at the TAIL of the free list, then move one entry between the two counters.
// Joint and Drive share the layout (m_right @+0x08, m_left @+0x0C), so the two bodies are
// instruction-identical apart from the anchor (+0x2C vs +0x34) and the counter pair
// (+0x50/+0x4C vs +0x58/+0x54).
//
// ⚠️ There is NO state word to clear here and no `& 7` switch: unlike a rigid body, a joint
// or a drive is either on the active list or on the free list, so the counter move is
// unconditional. Reproducing RemoveRigidBody's switch would be inventing a branch.
// (The `clrlwi r10,r4,0` before the last store is the 64-bit register file's 32-bit
// zero-extend of a pointer, same artefact as in MoveToListTail; it moves no data.)
// -------------------------------------------------------------------------------------
void Simulation::RemoveJoint(Joint* lpJoint)
{
    lpJoint->Move(m_FreeJT_Anchor);                       // +0x2C

    --m_ActiveJT_Count;                                   // +0x50
    ++m_FreeJT_Count;                                     // +0x4C
}

void Simulation::RemoveDrive(Drive* lpDrive)
{
    lpDrive->Move(m_FreeDR_Anchor);                       // +0x34

    --m_ActiveDR_Count;                                   // +0x58
    ++m_FreeDR_Count;                                     // +0x54
}

// -------------------------------------------------------------------------------------
// Simulation::AddDrive @ 0x82BC3E28   (37 instructions)  -- BODIED 2026-08-04 (task #143).
// Sole in-game caller: PhysicsSimulationModule::ProcessAddDriveQueue @0x828A4E98.
//
// ⭐ THIS IS THE EXACT INVERSE OF RemoveDrive DIRECTLY ABOVE, and that is the control that
// makes it safe to write: RemoveDrive was decoded from the same headless dump in the same
// pass and reproduced the already-committed body instruction-for-instruction, so the splice
// idiom here is not being read for the first time. Pop the head of the free list, unlink it,
// re-insert at the TAIL of the active list, fill the payload, move one entry between the two
// counters.
//
// ⚠️ EXHAUSTION IS A NULL RETURN, NOT AN ASSERT -- `lwz r10,0x54(r11)` / `cmplwi r10,0` /
// `li r3,0`, the same convention AddRigidBody uses for its own pool.
//
// ⚠️ THE TWO BODY ARGUMENTS ARE NOT SYMMETRIC, and the mapping is pinned by BOTH ends rather
// than guessed. The console stores `stw r5,0x10` and `stw r4,0x14`, i.e. arg2 -> m_bodyA and
// arg1 -> m_bodyB. ProcessAddDriveQueue passes the PARENT body in r4 and the CHILD in r5, and
// ProcessRemoveDriveQueue then reads +0x10 as the child and +0x14 as the parent when it calls
// PairSet::UnlinkParts in the same (parent, child) order that ProcessAddDriveQueue passes to
// PairSet::LinkParts. ⭐ That independently CONFIRMS the two [INFERRED] annotations on
// Drive::GetChild()/GetParent() in Drive.hpp -- m_bodyA really is the child.
//
// ⚠️ m_tag (+0x18) is NOT written here. The caller writes it immediately afterwards
// (`stw r30,0x18(r3)` at 0x828A4EA8, the DriveData slot index), along with m_spy. Only the
// `stw r8,0x1C` zeroing of m_spy belongs to this function.
// -------------------------------------------------------------------------------------
Drive* Simulation::AddDrive(RigidBody* lpA, RigidBody* lpB, void* lpFrames, void* lpDynamics)
{
    if (m_FreeDR_Count == 0u)                             // +0x54
        return 0;

    Drive* const lpDrive = m_FreeDR_Anchor->GetRight();   // +0x34, head of the free list

    lpDrive->Move(m_ActiveDR_Anchor);                     // +0x38

    // Drive::Initialize (DWARF drive.h:112): the payload pointers, the parent into +0x14, the child into +0x10, the spy flag 0.
    lpDrive->Initialize(lpA, lpB, static_cast<DriveFrames*>(lpFrames), static_cast<DriveDynamics*>(lpDynamics));

    --m_FreeDR_Count;                                     // +0x54
    ++m_ActiveDR_Count;                                   // +0x58
    return lpDrive;
}

// -------------------------------------------------------------------------------------
// Simulation::AddJoint @ 0x82BC3D90   (37 instructions)  -- BODIED 2026-08-04 (task #144).
// Sole in-game caller: PhysicsSimulationModule::ProcessAddJointQueue @0x828A4960.
//
// ⭐ THE SAME CONTROL THAT MADE AddDrive SAFE APPLIES HERE, one node type over: this is the
// exact inverse of RemoveJoint above, and RemoveJoint was decoded from the same headless dump
// in the same pass and reproduced its already-committed body instruction-for-instruction (all
// 21). So the splice idiom is not being read for the first time. Pop the head of the free list,
// unlink it, re-insert at the TAIL of the active list, fill the payload, move one entry between
// the two counters. AddDrive is this function with +0x34/+0x38/+0x54/+0x58 in place of
// +0x2C/+0x30/+0x4C/+0x50; both are 37 instructions.
//
// ⚠️ EXHAUSTION IS A NULL RETURN, NOT AN ASSERT -- `lwz r10,0x4C(r11)` / `cmplwi r10,0` /
// `li r3,0`, the same convention AddRigidBody and AddDrive use for their own pools.
//
// ⚠️ THE TWO BODY ARGUMENTS ARE NOT SYMMETRIC, and the mapping is pinned by BOTH ends rather
// than guessed. The console stores `stw r5,0x10` and `stw r4,0x14`, i.e. arg2 -> m_bodyA and
// arg1 -> m_bodyB. ProcessAddJointQueue passes the PARENT body in r4 and the CHILD in r5, and
// ProcessRemoveJointQueue then reads +0x10 and +0x14 back out for PairSet::UnlinkParts in the
// same order ProcessAddJointQueue passes to PairSet::LinkParts. ⭐ That independently CONFIRMS
// the two [INFERRED] annotations on Joint::GetChild()/GetParent() in Joint.hpp -- m_bodyA
// really is the child -- by the identical argument the drive wave used for Drive.
//
// ⚠️ m_tag (+0x18) is NOT written here. The caller writes it immediately afterwards
// (`stw r28,0x18(r3)` at 0x828A4974, the JointData slot index) along with m_spy. Only the
// `stw r8,0x1C` zeroing of m_spy belongs to this function.
//
// ⚠️⚠️ THE `void*` PARAMETERS ARE THE CONSOLE'S, AND THEY ARE A FORK DETECTOR SWITCHED OFF.
// They are why CgsPhysics::JointFrames/JointLimits could shadow the real records for as long as
// they did -- a forked pointer converts here implicitly and silently, and neither the compiler
// nor the linker can see it. The forks are retired (task #144); the signature is kept as
// shipped. See [[odr-forks-link-silently]].
// -------------------------------------------------------------------------------------
Joint* Simulation::AddJoint(RigidBody* lpA, RigidBody* lpB, void* lpFrames, void* lpLimits)
{
    if (m_FreeJT_Count == 0u)                             // +0x4C
        return 0;

    Joint* const lpJoint = m_FreeJT_Anchor->GetRight();   // +0x2C, head of the free list

    lpJoint->Move(m_ActiveJT_Anchor);                     // +0x30

    // Joint::Initialize (DWARF joint.h:112): the payload pointers, the parent into +0x14, the child into +0x10, the spy flag 0.
    lpJoint->Initialize(lpA, lpB, static_cast<JointFrames*>(lpFrames), static_cast<JointLimits*>(lpLimits));

    --m_FreeJT_Count;                                     // +0x4C
    ++m_ActiveJT_Count;                                   // +0x50
    return lpJoint;
}

// -------------------------------------------------------------------------------------
// Simulation::Initialize @ 0x82BC5158   (224 instructions)
//
// STATIC. r3 is the Resource block array the allocator filled, NOT a `this`: the object
// being initialised is memory[0], and every list node is carved out of the same block
// behind it. r4/r5/r6 carry the three capacities. Returns the Simulation*.
//
// Instruction-for-instruction, the console does:
//   1. re-run GetResourceDescriptor for the block ALIGNMENT alone (it reads only
//      `lwz r11, var_8C(r1)` == entry[0].m_alignment); the four unrolled {0,1} descriptor
//      fills either side of it are dead stack scratch and are not modelled.
//   2. m_RF_Max = bodies; m_RF_Stack = block + RoundUp(192, alignment).
//   3. zero the reaction-force blocks (`vspltisb v0,0` + four stvx128 per 64-byte block).
//   4. carve rigid bodies, joints, drives; the first FOUR bodies and the first TWO joints
//      and TWO drives are LIST SENTINELS, not usable nodes:
//        rb[0] free anchor, rb[1] static, rb[2] frozen, rb[3] active, rb[4..] the pool;
//        jt[0] free anchor, jt[1] active, jt[2..] the pool; likewise drives.
//   5. thread every pool node onto its free list (circular, through the anchor), and
//      self-link the anchors of the lists that start empty.
//   6. seed the solver parameters.
//
// ⚠️ THE SENTINELS ARE ONLY PARTLY INITIALISED, on purpose. The console writes mRight/mLeft
// on rb[0..3] and jt[0..1]/dr[0..1] and NOTHING else -- no mState, no mStasis, no mId. They
// are never dereferenced as bodies, only as list heads. Zeroing them "to be safe" would be
// inventing stores the console does not make.
//
// ARTIST stores each reaction-force block address in its body's +0x1C slot.
// -------------------------------------------------------------------------------------
Simulation* Simulation::Initialize(const Resource& lrMemory, u32 luMaxBodies, u32 luMaxJoints, u32 luMaxDrives)
{
    // 1. the alignment, straight back out of the sizer (the console calls it for this alone)
    const ResourceDescriptor lSimulationDescriptor = GetResourceDescriptor(luMaxBodies, luMaxJoints, luMaxDrives);

    // The four record descriptors of GetResourceDescriptor again (0x82BC5170..0x82BC51F0); their sizes place the runs.
    const ResourceDescriptor lReactionForceDescriptor(KU_REACTION_FORCE_STRIDE, 64u);
    const ResourceDescriptor lBodyDescriptor(sizeof(RigidBody), 16u);
    const ResourceDescriptor lJointDescriptor(sizeof(Joint), 16u);
    const ResourceDescriptor lDriveDescriptor(sizeof(Drive), 16u);

    // 2. `lwz r3, 0(r29)` -- the object is the head of its own block.
    Simulation* const lpSim = static_cast<Simulation*>(lrMemory.GetMemoryResource());

    char* const lpReactionForces = reinterpret_cast<char*>(lpSim)
        + RoundUpTo(static_cast<u32>(sizeof(Simulation)), lSimulationDescriptor.GetAlignment());
    char* const lpBodies = lpReactionForces + lReactionForceDescriptor.GetSize() * luMaxBodies;
    char* const lpJoints = lpBodies + lBodyDescriptor.GetSize() * (luMaxBodies + 4u);
    char* const lpDrives = lpJoints + lJointDescriptor.GetSize() * (luMaxJoints + 2u);

    // 3. the reaction-force blocks, cleared (four vector rows each, 0x82BC5238..0x82BC526C)
    lpSim->m_RF_Stack = lpReactionForces;                        // +0x0C
    lpSim->m_RF_Max   = luMaxBodies;                             // +0x88
    for (u32 luBlock = 0u; luBlock < luMaxBodies; ++luBlock)
    {
        rw::math::vpu::Vector4* const lpRows =
            reinterpret_cast<rw::math::vpu::Vector4*>(lpReactionForces + luBlock * KU_REACTION_FORCE_STRIDE);
        lpRows[3].mV = __vspltisb(0);
        lpRows[2].mV = __vspltisb(0);
        lpRows[1].mV = __vspltisb(0);
        lpRows[0].mV = __vspltisb(0);
    }

    // ---- rigid bodies -----------------------------------------------------------------
    lpSim->m_FreeRB_Anchor   = reinterpret_cast<RigidBody*>(lpBodies);   // +0x1C
    lpSim->m_StaticRB_Anchor = lpSim->m_FreeRB_Anchor + 1;       // +0x20
    lpSim->m_FrozenRB_Anchor = lpSim->m_StaticRB_Anchor + 1;     // +0x24
    lpSim->m_ActiveRB_Anchor = lpSim->m_FrozenRB_Anchor + 1;     // +0x28
    lpSim->m_RB_Stack        = lpSim->m_ActiveRB_Anchor + 1;     // +0x00
    lpSim->m_FreeRB_Count    = luMaxBodies;                      // +0x3C
    lpSim->m_StaticRB_Count  = 0u;                               // +0x40
    lpSim->m_FrozenRB_Count  = 0u;                               // +0x44
    lpSim->m_ActiveRB_Count  = 0u;                               // +0x48

    // The three lists that start empty are self-linked circles.
    lpSim->m_StaticRB_Anchor->SetRight(lpSim->m_StaticRB_Anchor);
    lpSim->m_StaticRB_Anchor->SetLeft(lpSim->m_StaticRB_Anchor);
    lpSim->m_FrozenRB_Anchor->SetRight(lpSim->m_FrozenRB_Anchor);
    lpSim->m_FrozenRB_Anchor->SetLeft(lpSim->m_FrozenRB_Anchor);
    lpSim->m_ActiveRB_Anchor->SetRight(lpSim->m_ActiveRB_Anchor);
    lpSim->m_ActiveRB_Anchor->SetLeft(lpSim->m_ActiveRB_Anchor);

    if (luMaxBodies != 0u)
    {
        RigidBody* lpNode = lpSim->m_RB_Stack;
        RigidBody* lpPrev = lpSim->m_FreeRB_Anchor;
        u32        luId;

        // `addic. r10,r4,-1 ; beq` -- the walk runs numBodies-1 times, the last node is
        // finished off below (it is the one that closes the circle).
        for (luId = 0u; luId < luMaxBodies - 1u; ++luId)
        {
            lpNode->SetLeft(lpPrev);                             // stw r8, 0x3C(r11)
            lpNode->mId     = reinterpret_cast<u32>(lpReactionForces + luId * KU_REACTION_FORCE_STRIDE);
            lpNode->mState  = FREE_BODY;                         // stw r31,0x8C(r11)
            lpNode->mStasis = lpSim;                             // stw r3, 0x4C(r11)
            lpPrev          = lpNode;
            ++lpNode;                                            // addi r11,r11,0xB0
            lpPrev->SetRight(lpNode);                            // stw r11,0x2C(r8)
        }

        lpNode->mState  = FREE_BODY;
        lpNode->SetLeft(lpPrev);
        lpNode->mStasis = lpSim;
        lpNode->mId     = reinterpret_cast<u32>(lpReactionForces + luId * KU_REACTION_FORCE_STRIDE);
        lpNode->SetRight(lpSim->m_FreeRB_Anchor);

        lpSim->m_FreeRB_Anchor->SetRight(lpSim->m_RB_Stack);
        lpSim->m_FreeRB_Anchor->SetLeft(lpNode);
    }
    else
    {
        lpSim->m_FreeRB_Anchor->SetRight(lpSim->m_FreeRB_Anchor);
        lpSim->m_FreeRB_Anchor->SetLeft(lpSim->m_FreeRB_Anchor);
    }

    // ---- joints -----------------------------------------------------------------------
    lpSim->m_FreeJT_Anchor   = reinterpret_cast<Joint*>(lpJoints);    // +0x2C
    lpSim->m_ActiveJT_Anchor = lpSim->m_FreeJT_Anchor + 1;       // +0x30
    lpSim->m_JT_Stack        = lpSim->m_ActiveJT_Anchor + 1;     // +0x04
    lpSim->m_FreeJT_Count    = luMaxJoints;                      // +0x4C
    lpSim->m_ActiveJT_Count  = 0u;                               // +0x50

    lpSim->m_ActiveJT_Anchor->SetRight(lpSim->m_ActiveJT_Anchor);
    lpSim->m_ActiveJT_Anchor->SetLeft(lpSim->m_ActiveJT_Anchor);

    if (luMaxJoints != 0u)
    {
        Joint* lpNode = lpSim->m_JT_Stack;
        Joint* lpPrev = lpSim->m_FreeJT_Anchor;

        for (u32 luNode = 0u; luNode < luMaxJoints - 1u; ++luNode)
        {
            lpNode->SetLeft(lpPrev);
            lpPrev = lpNode;
            ++lpNode;
            lpPrev->SetRight(lpNode);
        }

        lpNode->SetLeft(lpPrev);
        lpNode->SetRight(lpSim->m_FreeJT_Anchor);

        lpSim->m_FreeJT_Anchor->SetRight(lpSim->m_JT_Stack);
        lpSim->m_FreeJT_Anchor->SetLeft(lpNode);
    }
    else
    {
        lpSim->m_FreeJT_Anchor->SetRight(lpSim->m_FreeJT_Anchor);
        lpSim->m_FreeJT_Anchor->SetLeft(lpSim->m_FreeJT_Anchor);
    }

    // ---- drives (the identical body, one array over) -----------------------------------------------------------------------
    lpSim->m_FreeDR_Anchor   = reinterpret_cast<Drive*>(lpDrives);    // +0x34
    lpSim->m_ActiveDR_Anchor = lpSim->m_FreeDR_Anchor + 1;       // +0x38
    lpSim->m_DR_Stack        = lpSim->m_ActiveDR_Anchor + 1;     // +0x08
    lpSim->m_FreeDR_Count    = luMaxDrives;                      // +0x54
    lpSim->m_ActiveDR_Count  = 0u;                               // +0x58

    lpSim->m_ActiveDR_Anchor->SetRight(lpSim->m_ActiveDR_Anchor);
    lpSim->m_ActiveDR_Anchor->SetLeft(lpSim->m_ActiveDR_Anchor);

    if (luMaxDrives != 0u)
    {
        Drive* lpNode = lpSim->m_DR_Stack;
        Drive* lpPrev = lpSim->m_FreeDR_Anchor;

        for (u32 luNode = 0u; luNode < luMaxDrives - 1u; ++luNode)
        {
            lpNode->SetLeft(lpPrev);
            lpPrev = lpNode;
            ++lpNode;
            lpPrev->SetRight(lpNode);
        }

        lpNode->SetLeft(lpPrev);
        lpNode->SetRight(lpSim->m_FreeDR_Anchor);

        lpSim->m_FreeDR_Anchor->SetRight(lpSim->m_DR_Stack);
        lpSim->m_FreeDR_Anchor->SetLeft(lpNode);
    }
    else
    {
        lpSim->m_FreeDR_Anchor->SetRight(lpSim->m_FreeDR_Anchor);
        lpSim->m_FreeDR_Anchor->SetLeft(lpSim->m_FreeDR_Anchor);
    }

    // ---- solver defaults ---------------------------------------------------------------
    // ⭐ THE GRAVITY DEFAULT IS -600.0f, NOT -9.81f, AND IT WAS READ, NOT INFERRED.
    // flt_8202CF3C was resolved by a headless IDA read of the X360 image: raw C4160000
    // big-endian == -600.0f. (The other two constants in this tail read 0.0f and 1.0f.)
    // The obvious guess -- "-9.81, because BrnPhysics::PhysicsModule::Prepare stage 3 fills
    // its SimulationParams with -9.81" -- is WRONG; that is the GAME's gravity, overwritten
    // through SetGravity two calls later. -600.0f is corroborated independently:
    // BrnGameState::GameStateModule::Construct @0x82380388 is flt_8202CF3C's only other
    // user and Hex-Rays renders it there as `-600.0`.
    lpSim->m_Gravity      = rw::math::vpu::Vector3(0.0f, -600.0f, 0.0f);
    lpSim->m_CoolDown     = 30u;                                         // +0xA4  li r8,0x1E
    lpSim->m_MinEnergy    = 1.0f;                                        // +0xA8  flt_82001C98
    lpSim->m_MaxIteration = 50u;                                         // +0xAC  li r10,0x32
    lpSim->m_SpyFlag      = SPY_NOTHING;                                 // +0xB0

    return lpSim;
}

// -------------------------------------------------------------------------------------
// Simulation::SetWorkspace @ 0x82BC54D8
//
// Carve the three per-frame jacobian buffers out of the pre-allocated workspace bump
// region and reset the counters. (The three dead stack {0,1} descriptor fills the
// compiler emitted before the real stores are not modelled -- they are never read.)
//
// ⭐ THE ARGUMENT ORDER IS RECOVERED, NOT ASSUMED. The stores are ws+0 -> +0x14,
// ws+384*a2 -> +0x18, ws+384*a2+384*a3 -> +0x10, and a2 -> +0x80, a3 -> +0x84, a4 -> +0x7C.
// With the DWARF's names on those offsets (+0x14 m_JJ_Stack, +0x18 m_DJ_Stack,
// +0x10 m_CJ_Stack, +0x80 m_JT_Max, +0x84 m_DR_Max, +0x7C m_CT_Max) that reads as
// (joints, drives, contacts) with the buffers laid out in that same order -- consistent on
// six independent slots at once. The previous naming made the joint buffer the contact one.
// -------------------------------------------------------------------------------------
u32 Simulation::SetWorkspace(void* lpWorkspace, u32 luMaxJoints, u32 luMaxDrives, u32 luMaxContacts)
{
    // ARTIST 0x82BC54DC..0x82BC5534 runs three five-lane ResourceDescriptor default constructions on one dead stack slot and
    // the PS3 body (DecFIGS 0xE65AC8) names their lane-0 values: the joint jacobian block {384, 128}, the drive jacobian
    // block {384, 16} and the contact jacobian block {256, 128}. The two strides below are read back out of the first two.
    const ResourceDescriptor lJointJacobianDescriptor(0x180u, 128u);
    const ResourceDescriptor lDriveJacobianDescriptor(0x180u, 16u);
    const ResourceDescriptor lContactJacobianDescriptor(0x100u, 128u);

    m_JT_Stride = lJointJacobianDescriptor.GetSize();   // +0x5C
    m_DR_Stride = lDriveJacobianDescriptor.GetSize();   // +0x60
    m_JJ_Stack = lpWorkspace;   // +0x14
    m_DJ_Stack = static_cast<char*>(m_JJ_Stack) + lJointJacobianDescriptor.GetSize() * luMaxJoints;   // +0x18
    m_CJ_Stack = static_cast<char*>(m_DJ_Stack) + lDriveJacobianDescriptor.GetSize() * luMaxDrives;   // +0x10
    m_JT_Max = luMaxJoints;     // +0x80
    m_DR_Max = luMaxDrives;     // +0x84
    m_CT_Max = luMaxContacts;   // +0x7C
    m_JT_Count = 0u;   // +0x6C
    m_JS_Count = 0u;   // +0x70
    m_DR_Count = 0u;   // +0x74
    m_DS_Count = 0u;   // +0x78
    m_CT_Count = 0u;   // +0x64
    m_CS_Count = 0u;   // +0x68
    return 1u;
}

// -------------------------------------------------------------------------------------
// Simulation::JointBatchBuild @ 0x82BC6A30   (34 instructions)
// Simulation::DriveBatchBuild @ 0x82BC6AB8   (34 instructions)
//
// Identical bodies against different members. VERIFIED three ways -- X360, BurnoutPR
// (sub_5996AD0 / sub_5992420, byte-identical Simulation offsets), and Xbox One
// (sub_1409B5B50 / sub_1409B30F0, every pointer widened 4 -> 8 and the stride 384 -> 400).
//
// The membership test is `(A->mState | B->mState) & ACTIVE_BODY`: X360 `or r11,r11,r10` then
// `rlwinm. r11,r11,0,29,29`, i.e. a constraint is built if EITHER body is awake. That single
// instruction pair is also what makes ACTIVE_BODY == 4 unarguable.
//
// ⚠️ The spy counter is zeroed BEFORE the built-count (X360 stores +0x70 then +0x6C), and the
// early-out happens after both -- so a frame with no active joints still clears the counters.
// -------------------------------------------------------------------------------------
void Simulation::JointBatchBuild()
{
    m_JS_Count = 0u;                                     // +0x70
    m_JT_Count = 0u;                                     // +0x6C

    if (m_ActiveJT_Count == 0u)                          // +0x50
        return;

    char* const lpArray = static_cast<char*>(m_JJ_Stack);   // +0x14
    const u32   luStride = JacobianStride();
    Joint*      lpNode   = m_ActiveJT_Anchor->GetRight();     // +0x30, then node+0x08

    do
    {
        if (((lpNode->m_bodyA->mState | lpNode->m_bodyB->mState) & ACTIVE_BODY) != 0)
        {
            // the slot is scaled before the count is stored back (mulli before addi, 0x82BC6A8C)
            reinterpret_cast<JointJacobian*>(lpArray + m_JT_Count++ * luStride)->Build(*lpNode, this);
        }
        lpNode = lpNode->GetRight();
    }
    while (lpNode != m_ActiveJT_Anchor);
}

void Simulation::DriveBatchBuild()
{
    m_DS_Count = 0u;                                     // +0x78
    m_DR_Count = 0u;                                     // +0x74

    if (m_ActiveDR_Count == 0u)                          // +0x58
        return;

    char* const lpArray = static_cast<char*>(m_DJ_Stack);   // +0x18
    const u32   luStride = JacobianStride();
    Drive*      lpNode   = m_ActiveDR_Anchor->GetRight();     // +0x38, then node+0x08

    do
    {
        if (((lpNode->m_bodyA->mState | lpNode->m_bodyB->mState) & ACTIVE_BODY) != 0)
        {
            // the slot is scaled before the count is stored back (mulli before addi, 0x82BC6A8C)
            reinterpret_cast<DriveJacobian*>(lpArray + m_DR_Count++ * luStride)->Build(*lpNode, this);
        }
        lpNode = lpNode->GetRight();
    }
    while (lpNode != m_ActiveDR_Anchor);
}

// -------------------------------------------------------------------------------------
// Simulation::BatchIntegrator @ 0x82BC2FC8   (17 instructions, no VMX)
//
// A circular intrusive walk of the ACTIVE body list, calling DynamicUpdate on each:
//     0x82BC2FDC  lwz r11,0x28(r31)      ; m_ActiveRB_Anchor
//     0x82BC2FE0  lwz r3,0x2C(r11)       ; anchor->mRight  -- the first real body
//     0x82BC2FE4  bl  RigidBody::DynamicUpdate
//     0x82BC2FE8  lwz r3,0x2C(r3)        ; <returned body>->mRight
//     0x82BC2FEC  lwz r11,0x28(r31)      ; RE-LOAD the anchor every iteration
//     0x82BC2FF0  cmplw / bne loc_82BC2FE4
//
// Two faithfulness details the asm settles and a paraphrase would lose:
//   * `lwz r3,0x2C(r3)` AFTER the call reads the body through r3: DynamicUpdate is void
//     (DecFIGS rigidbody.h:267) and never reassigns r3, which the compiler only exploits when
//     the callee sits in the same TU (rwphysics is a bulk TU in ARTIST: RigidBody and
//     Simulation functions interleave in 0x82BC0000..0x82BC6000). Ours keeps the body in a
//     saved register until that bulk TU exists.
//   * the anchor is re-loaded from `this` on EVERY iteration, not hoisted. Kept.
//
// It is a DO-WHILE: the list is never empty here because SimulationUpdate has already
// returned early when m_ActiveRB_Count == 0.
// -------------------------------------------------------------------------------------
void Simulation::BatchIntegrator()
{
    RigidBody* lpBody = m_ActiveRB_Anchor->GetRight();
    do
    {
        lpBody->DynamicUpdate();
        lpBody = lpBody->GetRight();
    }
    while (lpBody != m_ActiveRB_Anchor);
}

// The membership editors below expand RigidBody::Move (DWARF rigidbody.h:252; the splice is documented there): unlink
// the body from whatever circular list it is on, then re-insert it immediately BEFORE the target anchor.

// -------------------------------------------------------------------------------------
// Simulation::ActivateRigidBody @ 0x82BC29E8   (28 instructions, all scalar)
//
// `rlwimi r11,r9,2,29,27` with r9 == 1: the mask MB=29/ME=27 wraps, so it covers every bit
// EXCEPT bit 28 (value 8) -- i.e. it writes (1 << 2) and PRESERVES SPY_BODY. That single
// instruction is what proves BodyState is a bitmask with ACTIVE_BODY == 4, and it is why the
// committed { DISABLED = 0, FROZEN = 1, ENABLED = 2 } enum was wrong.
// -------------------------------------------------------------------------------------
void Simulation::ActivateRigidBody(RigidBody* lpBody)
{
    lpBody->Move(m_ActiveRB_Anchor);                                   // +0x28

    lpBody->mState = static_cast<BodyState>(ACTIVE_BODY | (lpBody->mState & SPY_BODY));
    lpBody->mCool  = m_CoolDown - 1u;   // +0xAC <- +0xA4 - 1

    --m_FrozenRB_Count;                 // +0x44
    ++m_ActiveRB_Count;                 // +0x48
}

// -------------------------------------------------------------------------------------
// Simulation::FreezeRigidBody @ 0x82BC2A58   (28 instructions)
// The mirror of Activate, with `rlwimi r11,r9,1,29,27` (FROZEN_BODY == 2) and the sleep
// counter seeded at the FULL cooldown rather than one below it.
// -------------------------------------------------------------------------------------
void Simulation::FreezeRigidBody(RigidBody* lpBody)
{
    lpBody->Move(m_FrozenRB_Anchor);                                   // +0x24

    lpBody->mState = static_cast<BodyState>(FROZEN_BODY | (lpBody->mState & SPY_BODY));
    lpBody->mCool  = m_CoolDown;        // +0xAC <- +0xA4

    --m_ActiveRB_Count;                 // +0x48
    ++m_FrozenRB_Count;                 // +0x44
}

// -------------------------------------------------------------------------------------
// Simulation::RemoveRigidBody @ 0x82BC2950   (38 instructions)
//
// ⭐ THIS FUNCTION SETTLES A DISCREPANCY THE SPINE WAVE COULD ONLY NAME. It decrements
// +0x40 when (state & 7) == 1, +0x44 when == 2, and +0x48 otherwise. The committed count
// names (+0x40 static/disabled, +0x44 frozen, +0x48 active) and the committed enum
// (DISABLED = 0, FROZEN = 1, ENABLED = 2) could not both be right. The answer is that the
// COUNT NAMES WERE RIGHT and the enum was wrong: with the DWARF's bitmask
// (STATIC_BODY = 1, FROZEN_BODY = 2) every arm lands on its own counter.
// -------------------------------------------------------------------------------------
void Simulation::RemoveRigidBody(RigidBody* lpBody)
{
    lpBody->Move(m_FreeRB_Anchor);                                     // +0x1C

    switch (lpBody->mState & STATE_FILTER)          // `clrlwi r11,r11,29`
    {
    case STATIC_BODY: --m_StaticRB_Count; break;    // +0x40
    case FROZEN_BODY: --m_FrozenRB_Count; break;    // +0x44
    default:          --m_ActiveRB_Count; break;    // +0x48
    }

    lpBody->mState = FREE_BODY;         // +0x8C <- 0
    ++m_FreeRB_Count;                   // +0x3C
}

// -------------------------------------------------------------------------------------
// Simulation::AddRigidBody @ 0x82BC3318   (669 instructions)  -- the exact inverse of
// RemoveRigidBody above: pop one node off the free list and splice it onto the static,
// frozen or active list. See simulation.h for the per-path table and the transcription
// notes; every offset quoted here was read off the asm this wave (task #140).
//
// The three console paths are ONE source-level body: the compiler emitted it three times
// because SetStatic/SetDynamic, QuaternionFromMatrix33 and InertiaUpdate are all inlined
// into each arm. Written once here, with the five per-path values selected up front --
// that is what the source has to have looked like for the console to emit what it emits.
// -------------------------------------------------------------------------------------
RigidBody* Simulation::AddRigidBody(const rw::math::vpu::Matrix44Affine& lrFrame,
                                    Inertia* lpInertia, BodyState leState)
{
    // `lwz r11,0x3C(r3)` ; `cmplwi r11,0` ; `li r3,0` -- the free list is the pool, so an
    // exhausted pool is a NULL return, not an assert.
    if (m_FreeRB_Count == 0u)
        return 0;

    --m_FreeRB_Count;                                   // `addi r9,r11,-1` ; `stw r9,0x3C`
    RigidBody* const lpBody = m_FreeRB_Anchor->GetRight();  // `lwz r10,0x1C` ; `lwz r11,0x2C(r10)`

    // ---- the five per-path values (simulation.h's table) --------------------------------
    RigidBody* lpAnchor;
    u32*       lpuCount;
    u32        luCool;
    Inertia*   lpBodyInertia;

    switch (leState)                                    // `cmpwi r6,1` then `cmpwi r6,2`
    {
    case STATIC_BODY:                                   // @0x82BC3A28
        lpAnchor      = m_StaticRB_Anchor;              // +0x20
        lpuCount      = &m_StaticRB_Count;              // +0x40
        luCool        = m_CoolDown;                     // +0xAC <- +0xA4
        lpBodyInertia = 0;                        // ⚠️ `stw r29(=0),0x5C` -- drops lpInertia
        break;

    case FROZEN_BODY:                                   // @0x82BC36CC
        lpAnchor      = m_FrozenRB_Anchor;              // +0x24
        lpuCount      = &m_FrozenRB_Count;              // +0x44
        luCool        = m_CoolDown;                     // +0xAC <- +0xA4
        lpBodyInertia = lpInertia;                      // `stw r5,0x5C`
        break;

    default:                                            // ACTIVE_BODY, the fallthrough arm
        lpAnchor      = m_ActiveRB_Anchor;              // +0x28
        lpuCount      = &m_ActiveRB_Count;              // +0x48
        luCool        = 0u;                             // `li r31,0` ; `stw r31,0xAC`
        lpBodyInertia = lpInertia;                      // `stw r5,0x5C`
        break;
    }

    // ---- 1. unlink from the free list, append at the tail of the chosen list -------------
    // 0x82BC3374..0x82BC33C4 is MoveToListTail store for store.
    lpBody->Move(lpAnchor);

    lpBody->mState   = leState;                         // +0x8C
    lpBody->mCool    = luCool;                          // +0xAC
    lpBody->mInertia = lpBodyInertia;                   // +0x5C

    // ---- 2. the frame, w lanes preserved -------------------------------------------------
    // `lvx128` the CURRENT register, `lvx128` the frame row, `vrlimi128 vFrame,vCur,1,0`
    // (w lane from the current value), store. Each fourth word is a distinct
    // packed member, so retain it while replacing the three vector lanes.
    //     mRi (+0x40) <- r4+0x00     mUp  (+0x50) <- r4+0x10
    //     mAt (+0x60) <- r4+0x20     mCom (+0x10) <- r4+0x30
    __stvx(__vrlimi(lrFrame.xAxis.mV, __lvx(&lpBody->mRi, 0), 1, 0), &lpBody->mRi, 0);
    __stvx(__vrlimi(lrFrame.yAxis.mV, __lvx(&lpBody->mUp, 0), 1, 0), &lpBody->mUp, 0);
    __stvx(__vrlimi(lrFrame.zAxis.mV, __lvx(&lpBody->mAt, 0), 1, 0), &lpBody->mAt, 0);
    __stvx(__vrlimi(lrFrame.wAxis.mV, __lvx(&lpBody->mCom, 0), 1, 0), &lpBody->mCom, 0);

    // ---- 3. the orientation quaternion ----------------------------------------------------
    // 0x82BC33D0..0x82BC35A0. The three `vxor` masks the asm loads (unk_8327F120/F100/F0F0)
    // are gQuatFromMat_{x,y,z}Signs; they read ALL ZERO out of the image only because they
    // sit in a 9,216-byte zero run of the RW `.data` segment (0x8327E000..0x83280400).
    // ⛔ Do NOT byte-recover them and do NOT read the zeros as "no sign flip" -- the routine
    // is already committed from the LegacySrc rwmath source it was compiled from.
    {
        rw::math::vpu::Matrix33 lBasis;
        lBasis.xAxis = lrFrame.xAxis;
        lBasis.yAxis = lrFrame.yAxis;
        lBasis.zAxis = lrFrame.zAxis;
        lpBody->mQuat = rw::math::vpu::QuaternionFromMatrix33(lBasis);   // +0x00
    }

    // ---- 4. the world inverse inertia, gated on the MEMBER, not the argument ---------------
    // `lwz r10,0x5C(r11)` ; `cmplwi r10,0` ; `beq` -- the console re-reads mInertia back out
    // of the body it just stored it into (0x82BC34C0/0x82BC3814/0x82BC3B74, one per path), so
    // the STATIC arm always skips the block even though the block is emitted there.
    if (lpBody->mInertia != 0)
        lpBody->InertiaUpdate(lpBody->mInertia);        // mIfull/+0x70, mIsplt/+0x80, mInvm/+0x7C

    // ---- 5. the common tail ---------------------------------------------------------------
    // 0x82BC3660..0x82BC36B8. mVel/mOmega/mTorque are zeroed .xyz-only; mKine takes
    // flt_821815B0, re-read from the image this wave as 0x7F7FFFFF == FLT_MAX.
    const __vector4 lZero = __vspltisw(0);
    __stvx(__vrlimi(lZero, __lvx(&lpBody->mVel, 0), 1, 0), &lpBody->mVel, 0);
    __stvx(__vrlimi(lZero, __lvx(&lpBody->mOmega, 0), 1, 0), &lpBody->mOmega, 0);
    __stvx(__vrlimi(lZero, __lvx(&lpBody->mTorque, 0), 1, 0), &lpBody->mTorque, 0);
    lpBody->mKine     = rw::math::fpu::MAX_FLOAT;       // +0x9C (rwmath constants.h:43, 0x8200173C = 0x7F7FFFFF)

    // ⚠️⚠️ mForce IS SEEDED WITH GRAVITY, NOT ZEROED. `lwz r10,0x4C(r11)` reads the body's own
    // mStasis and `lvx128 v12,r10,r6(=0x90)` loads m_Gravity through it -- so the source
    // really is `ResetForces(GetSimulation()->GetGravity())` on the body, not `this`. Same
    // object (Initialize threads mStasis when it builds the free list), kept faithful anyway.
    // ⚠️ The DEFAULT gravity in this build is -600.0f (flt_8202CF3C), not -9.81f.
    {
        const rw::math::vpu::Vector3& lrG = lpBody->mStasis->GetGravity();
        __stvx(__vrlimi(lrG.mV, __lvx(&lpBody->mForce, 0), 1, 0), &lpBody->mForce, 0);
    }

    ++(*lpuCount);                                      // `lwz/addi/stw` on +0x40/+0x44/+0x48
    return lpBody;                                      // `mr r3,r11`
}

// -------------------------------------------------------------------------------------
// Simulation::SpyJointJacobians @ 0x82BC24F8   (97 instructions)   [2026-08-05]
//
// Walk the frame's joint jacobians and, for every one whose mSpy flag is set, emit a
// 48-byte JointJacobianSpy record over the HEAD of m_JJ_Stack (emit cursor = array base,
// +0x30 per record; read cursor = 0x180 per record on the console, sizeof(Jacobian) here,
// so the emit can never catch the read on either target).
//
//   force  = (R12*r2.x + R16*r2.y + R20*r2.z) / ts^2                 ; rows +0xC0/0x100/0x140
//   torque = (M0*r3.x + M1*r3.y + M2*r3.z                            ; M = GetMatIBT(jac)
//           +  R14*r3.x + R18*r3.y + R22*r3.z) / ts^2                ; rows +0xE0/0x120/0x160
// where r2/r3 = mRows[2]/mRows[3] (+0x20/+0x30) and 1/ts^2 is the console's vrefp + two
// Newton-Raphson refinements of 1/(m_TimeStep^2).
//
// ⭐ DECODE NOTE that unblocked this body (banked for the seven remaining stages): in this
// IDA listing plain `vmaddfp vD,vA,vB,vC` is the VA-form with the ADDEND PRINTED THIRD
// (vD = vA*vC + vB -- the brief's standing rule), while `vmaddfp128 vD,vA,vB,vC` prints the
// addend FOURTH (vD = vA*vB + vC). Both occur in this one function and each decodes to
// algebra the XB1 oracle (sub_1409B7B80) confirms only under its own rule.
//
// The original stores all four lanes, including the packed pointer and inverse-mass
// words that participate in its vector arithmetic.
//
// -------------------------------------------------------------------------------------
void Simulation::SpyJointJacobians()
{
    // ARTIST 0x82BC2558..2578: squared timestep, reciprocal estimate and
    // two fused Newton refinements. This path does not use a scalar divide.
    const __vector4 lTimeStep = __vspltw(__lvlx(&m_TimeStep, 0), 0);
    const __vector4 lTimeStepSq = __vmulfp(lTimeStep, lTimeStep);
    const __vector4 lOne = __vcfsx(__vspltisw(1), 0);
    __vector4 lRecip = __vrefp(lTimeStepSq);
    lRecip = __vmaddfp(lRecip, __vnmsubfp(lTimeStepSq, lRecip, lOne), lRecip);
    lRecip = __vmaddfp(lRecip, __vnmsubfp(lTimeStepSq, lRecip, lOne), lRecip);
    const __vector4 lInvTsSq = __vmulfp(lRecip, lOne);

    if (m_JT_Count == 0u)                               // +0x6C (`ble` after the recip setup)
        return;

    char*             lpArray = static_cast<char*>(m_JJ_Stack);            // +0x14, read cursor
    JointJacobianSpy* lpOut   = reinterpret_cast<JointJacobianSpy*>(m_JJ_Stack);  // emit cursor

    for (u32 luIndex = 0u; luIndex < m_JT_Count; ++luIndex, lpArray += JacobianStride())
    {
        const Jacobian* lpJac = reinterpret_cast<const Jacobian*>(lpArray);
        if (lpJac->mRows[4].mV.u[3] == 0u)                          // +0x4C
            continue;

        Joint* const lpJoint = reinterpret_cast<Joint*>(lpJac->mRows[12].mV.u[3]);         // +0xCC

        rw::math::vpu::Matrix33 lMat;
        DriveJacobian::GetMatIBT(&lMat, lpJac);         // shared joint/drive sub-layout

        const rw::math::vpu::Vector4& lrR2  = lpJac->mRows[2];    // +0x20
        const rw::math::vpu::Vector4& lrR3  = lpJac->mRows[3];    // +0x30
        const rw::math::vpu::Vector4& lrR12 = lpJac->mRows[12];   // +0xC0
        const rw::math::vpu::Vector4& lrR14 = lpJac->mRows[14];   // +0xE0
        const rw::math::vpu::Vector4& lrR16 = lpJac->mRows[16];   // +0x100
        const rw::math::vpu::Vector4& lrR18 = lpJac->mRows[18];   // +0x120
        const rw::math::vpu::Vector4& lrR20 = lpJac->mRows[20];   // +0x140
        const rw::math::vpu::Vector4& lrR22 = lpJac->mRows[22];   // +0x160

        // ARTIST 0x82BC25C8..2638: round the first products, fuse the
        // remaining terms in each chain, and retain all four stored lanes.
        const __vector4 lR2X = __vspltw(lrR2.mV, 0);
        const __vector4 lR2Y = __vspltw(lrR2.mV, 1);
        const __vector4 lR2Z = __vspltw(lrR2.mV, 2);
        __vector4 lForce = __vmulfp(lrR12.mV, lR2X);
        lForce = __vmaddfp(lrR16.mV, lR2Y, lForce);
        lForce = __vmaddfp(lrR20.mV, lR2Z, lForce);
        lForce = __vmulfp(lForce, lInvTsSq);

        const __vector4 lR3X = __vspltw(lrR3.mV, 0);
        const __vector4 lR3Y = __vspltw(lrR3.mV, 1);
        const __vector4 lR3Z = __vspltw(lrR3.mV, 2);
        __vector4 lMatrixTorque = __vmulfp(lMat.xAxis.mV, lR3X);
        __vector4 lBodyTorque = __vmulfp(lrR14.mV, lR3X);
        lMatrixTorque = __vmaddfp(lMat.yAxis.mV, lR3Y, lMatrixTorque);
        lBodyTorque = __vmaddfp(lrR18.mV, lR3Y, lBodyTorque);
        lMatrixTorque = __vmaddfp(lMat.zAxis.mV, lR3Z, lMatrixTorque);
        lBodyTorque = __vmaddfp(lrR22.mV, lR3Z, lBodyTorque);
        const __vector4 lTorque = __vmulfp(__vaddfp(lBodyTorque, lMatrixTorque), lInvTsSq);

        lpOut->mForce = rw::math::vpu::Vector4(lForce);
        lpOut->mTorque = rw::math::vpu::Vector4(lTorque);
        lpOut->mpJoint = lpJoint;                       // stw     @r30+0x20
        lpOut->muTag   = lpJoint->GetTag();             // `lwz 0x18(r28)` -> stw @r30+0x24
        ++lpOut;                                        // addi r30, r30, 0x30

        ++m_JS_Count;                                   // +0x70
    }
}

// =====================================================================================
// ⭐⭐ THE SOLVER CLUSTER (2026-08-06) -- ContactBatchBuild, the four pipelines, the two
// remaining spies, and SimulationUpdate back home. Shared conventions, stated once:
//
//   * Each reaction-force block has four Vector4 rows: linear velocity impulse,
//     linear position correction, angular velocity impulse, and angular position correction.
//     ARTIST stores the resolved block address in each body's packed mId word and copies
//     that address into the Jacobian. The solver reads those addresses directly.
//   * NO BODY-STATE BRANCHES. X360 solves every pair branchlessly: ContactBatchBuild and
//     the two jacobian builders zero-mask invm and I^-1 for non-ACTIVE bodies, so a static
//     side receives and contributes exactly nothing (its RF block provably stays zero:
//     zeroed at Initialize, only ever incremented by zero-scaled rows, and DynamicUpdate
//     never runs on it). XB1 instead BRANCHES on a flags bit -- and its batch even swaps
//     the pair so the dynamic body is always in seat A -- reaching the same fixed point.
//     The host follows X360.
//   * IDA's classic `vmaddfp vD,vA,vB,vC` means vA*vC + vB; `vnmsubfp`
//     means vB - vA*vC. The C++ intrinsics use their documented argument order.
//   * Effective-mass reciprocals: the console batch uses a SINGLE UNREFINED `vrefp`
//     (~12-bit) on the denominators, and the spies refine `vrefp`/`vrsqrtefp` with two
//     Newton-Raphson steps; XB1 uses exact divides everywhere. Compilation alone is not
//     evidence of numerical or runtime parity.
// =====================================================================================

// Shared native vector and quaternion operations used by the builders and spies.
using namespace jacobian_detail;


// -------------------------------------------------------------------------------------
// Simulation::SpyContactJacobians @ 0x82BC4138   (107 instructions)
//
// Emit a ContactJacobianSpy over the HEAD of m_CJ_Stack for every post-batch record with
// the spy flag AND a positive accumulated normal impulse (gate order is the console's:
// flags first @0x82BC41C4, then `fcmpu` L.x > 0 @0x82BC41DC). The emit cursor advances
// only on emit (console 0x70/record) and can never catch the read cursor.
//
// The world points are rebuilt by chasing the record's body pointers -- [ptr+0x10] is
// RigidBody::mCom on the console (`lvx128 v5,r8,0x10` @0x82BC4260); named member here.
// 1/ts^2 is the console's NR-refined vrefp; 1/(invmA+invmB) is a genuine `fdivs` there too.
// -------------------------------------------------------------------------------------
void Simulation::SpyContactJacobians()
{
    CGS_STATIC_ASSERT((sizeof(ContactJacobianSpy) <= sizeof(Contact)),
                  "the in-place emit must stay behind the read cursor");

    const __vector4 lTime = __vspltw(__lvlx(&m_TimeStep, 0), 0);
    const __vector4 lTimeSq = __vmulfp(lTime, lTime);
    const __vector4 lOne = __vcfsx(__vspltisw(1), 0);
    __vector4 lInvTsSq = __vrefp(lTimeSq);
    lInvTsSq = __vmaddfp(lInvTsSq, __vnmsubfp(lTimeSq, lInvTsSq, lOne), lInvTsSq);
    lInvTsSq = __vmaddfp(lInvTsSq, __vnmsubfp(lTimeSq, lInvTsSq, lOne), lInvTsSq);
    lInvTsSq = __vmulfp(lInvTsSq, lOne);

    const ContactJacobian* lpJ   = static_cast<const ContactJacobian*>(m_CJ_Stack);
    ContactJacobianSpy*    lpOut = static_cast<ContactJacobianSpy*>(m_CJ_Stack);

    for (u32 luI = 0u; luI < m_CT_Count; ++luI, ++lpJ)              // +0x64
    {
        if ((lpJ->mFlags & static_cast<u32>(SPY_BODY)) == 0u)       // `lwz 0x2C` + `& 8`
            continue;
        if (lpJ->mLambda.X() <= 0.0f)                               // fcmpu + ble
            continue;

        const f32 lfWeight = 1.0f / (lpJ->mInvmB + lpJ->mInvmA);    // fdivs, +0x9C + +0x8C
        RigidBody* const lpBodyA = lpJ->mpBodyA;
        RigidBody* const lpBodyB = lpJ->mpBodyB;
        const u32 luTag = lpJ->mTag;
        const __vector4 lN = __lvx(&lpJ->mRi, 0), lUp = __lvx(&lpJ->mUp, 0), lAt = __lvx(&lpJ->mAt, 0);
        const __vector4 lLambda = __lvx(&lpJ->mLambda, 0);
        const __vector4 lPointA = __vaddfp(__lvx(&lpBodyA->mCom, 0), __lvx(&lpJ->mRA, 0));
        const __vector4 lPointB = __vaddfp(__lvx(&lpBodyB->mCom, 0), __lvx(&lpJ->mRB, 0));
        const __vector4 lMassA = __vspltw(__lvlx(&lpJ->mInvmA, 0), 0);
        const __vector4 lMassB = __vspltw(__lvlx(&lpJ->mInvmB, 0), 0);
        const __vector4 lWeight = __vspltw(__lvlx(&lfWeight, 0), 0);
        const __vector4 lPoint = __vmulfp(__vmaddfp(lPointA, lMassA, __vmulfp(lPointB, lMassB)), lWeight);
        const __vector4 lForceN = __vmulfp(__vmulfp(lN, __vspltw(lLambda, 0)), lInvTsSq);
        const __vector4 lForceT = __vmulfp(__vmaddfp(lUp, __vspltw(lLambda, 1),
                                                     __vmulfp(lAt, __vspltw(lLambda, 2))), lInvTsSq);
        lpOut->mRi.mV = lN; lpOut->mUp.mV = lUp; lpOut->mAt.mV = lAt;
        lpOut->mPoint.mV = lPoint; lpOut->mForceN.mV = lForceN; lpOut->mForceT.mV = lForceT;
        lpOut->mpBodyA = lpBodyA;
        lpOut->mpBodyB = lpBodyB;
        lpOut->muTag = luTag;
        ++lpOut;                                        // addi r10, r10, 0x70

        ++m_CS_Count;                                   // +0x68
    }
}

// -------------------------------------------------------------------------------------
// Simulation::SpyDriveJacobians @ 0x82BC3010   (193 instructions)
//
// Emit a DriveJacobianSpy over the HEAD of m_DJ_Stack for every drive jacobian with mSpy
// set. Force/torque are the SpyJointJacobians shape (rows 12/16/20 . mRows[2] and
// MatIBT-gather + rows 14/18/22 . mRows[3], each * 1/ts^2 -- NR-refined vrefp there, exact
// divide here). The held-back "quaternion block" (0x82BC30D0..0x82BC323C) decodes as
// DriveJacobian::Build's OWN prologue re-run against the live bodies:
//     anchorA = comA + R_A . skel.mPosA        anchorB = comB + R_B . skel.mPosB
//     qA'     = bodyA.mQuat (x) skel.mQuatA    qB'     = bodyB.mQuat (x) skel.mQuatB
// emitting |anchorB - anchorA| (vcmpeqfp-guarded vrsqrtefp + 2xNR == jacobian_detail::Sqrt)
// and fabs(1 - dot4(qA', qB')). The Hamilton products are the `vpermwi128 0x63` (yzxw)
// pairs -- QuatMul's exact console shape.
// -------------------------------------------------------------------------------------
void Simulation::SpyDriveJacobians()
{
    const __vector4 lTime = __vspltw(__lvlx(&m_TimeStep, 0), 0);
    const __vector4 lTimeSq = __vmulfp(lTime, lTime), lOne = __vcfsx(__vspltisw(1), 0);
    __vector4 lInvTsSq = __vrefp(lTimeSq);
    lInvTsSq = __vmaddfp(lInvTsSq, __vnmsubfp(lTimeSq, lInvTsSq, lOne), lInvTsSq);
    lInvTsSq = __vmaddfp(lInvTsSq, __vnmsubfp(lTimeSq, lInvTsSq, lOne), lInvTsSq);
    lInvTsSq = __vmulfp(lInvTsSq, lOne);

    char*             lpArray = static_cast<char*>(m_DJ_Stack);     // +0x18, read cursor
    DriveJacobianSpy* lpOut   = static_cast<DriveJacobianSpy*>(m_DJ_Stack);   // emit cursor

    for (u32 luI = 0u; luI < m_DR_Count; ++luI, lpArray += JacobianStride())  // +0x74
    {
        const Jacobian* lpJ = reinterpret_cast<const Jacobian*>(lpArray);
        if (lpJ->mRows[4].mV.u[3] == 0u)                            // `lwz 0x4C` @0x82BC30C4
            continue;

        Drive* const lpDrive = reinterpret_cast<Drive*>(lpJ->mRows[12].mV.u[3]);    // `lwz 0xCC` @0x82BC30D0
        const DriveFrames& lrF = *lpDrive->GetFrames();             // `lwz 0(r29)`
        RigidBody* const lpA = lpDrive->GetChild();                 // `lwz 0x10(r29)`
        RigidBody* const lpB = lpDrive->GetParent();                // `lwz 0x14(r29)`

        // anchor separation (Build block 2's r = axis*component + com, per body)
        const V3 lvPA = lrF.GetChildPosition(), lvPB = lrF.GetParentPosition();
        __vector4 lAnchorA = __vmaddfp(__lvx(&lpA->mRi, 0), __vspltw(lvPA.mV, 0), __lvx(&lpA->mCom, 0));
        lAnchorA = __vmaddfp(__lvx(&lpA->mUp, 0), __vspltw(lvPA.mV, 1), lAnchorA);
        lAnchorA = __vmaddfp(__lvx(&lpA->mAt, 0), __vspltw(lvPA.mV, 2), lAnchorA);
        __vector4 lAnchorB = __vmaddfp(__lvx(&lpB->mRi, 0), __vspltw(lvPB.mV, 0), __lvx(&lpB->mCom, 0));
        lAnchorB = __vmaddfp(__lvx(&lpB->mUp, 0), __vspltw(lvPB.mV, 1), lAnchorB);
        lAnchorB = __vmaddfp(__lvx(&lpB->mAt, 0), __vspltw(lvPB.mV, 2), lAnchorB);
        const __vector4 lSep = __vsubfp(lAnchorB, lAnchorA);
        const f32 lfSep = Sqrt(__vmsum3fp(lSep, lSep).v[0]);

        // orientation separation (Build block 1's two Hamilton products)
        const Quat lqA = QuatMul(lpA->mQuat, lrF.GetChildOrientation());    // skel +0x00
        const Quat lqB = QuatMul(lpB->mQuat, lrF.GetParentOrientation());   // skel +0x20
        const f32  lfDot4 = __vmsum4fp(__lvx(&lqA, 0), __lvx(&lqB, 0)).v[0];
        const f32  lfAngSep = std::fabs(1.0f - lfDot4); // fsubs + fabs @0x82BC3290/0x82BC32A8

        M33 lMat;
        DriveJacobian::GetMatIBT(&lMat, lpJ);           // bl @0x82BC3240

        const __vector4 lLam = lpJ->mRows[2].mV, lAng = lpJ->mRows[3].mV;
        __vector4 lForce = __vmulfp(lpJ->mRows[12].mV, __vspltw(lLam, 0));
        lForce = __vmaddfp(lpJ->mRows[16].mV, __vspltw(lLam, 1), lForce);
        lForce = __vmaddfp(lpJ->mRows[20].mV, __vspltw(lLam, 2), lForce);
        __vector4 lTorqueM = __vmulfp(lMat.xAxis.mV, __vspltw(lAng, 0));
        lTorqueM = __vmaddfp(lMat.yAxis.mV, __vspltw(lAng, 1), lTorqueM);
        lTorqueM = __vmaddfp(lMat.zAxis.mV, __vspltw(lAng, 2), lTorqueM);
        __vector4 lTorqueB = __vmulfp(lpJ->mRows[14].mV, __vspltw(lAng, 0));
        lTorqueB = __vmaddfp(lpJ->mRows[18].mV, __vspltw(lAng, 1), lTorqueB);
        lTorqueB = __vmaddfp(lpJ->mRows[22].mV, __vspltw(lAng, 2), lTorqueB);
        lpOut->mForce.mV = __vmulfp(lForce, lInvTsSq);
        lpOut->mTorque.mV = __vmulfp(__vaddfp(lTorqueB, lTorqueM), lInvTsSq);
        lpOut->mSeparation    = lfSep;                  // stfs +0x20
        lpOut->mAngSeparation = lfAngSep;               // stfs +0x24
        lpOut->mpDrive        = lpDrive;                // stw  +0x28
        lpOut->muTag          = lpDrive->GetTag();      // `lwz 0x18(r29)` -> stw +0x2C
        ++lpOut;                                        // addi r30, r30, 0x30

        ++m_DS_Count;                                   // +0x78
    }
}

// -------------------------------------------------------------------------------------
// Simulation::SimulationUpdate @ 0x82BC6B40   (79 instructions, no VMX) -- HOME AGAIN
// (2026-08-06). This body sat quarantined in Simulation_SimulationUpdate.cpp while the
// eight solver stages above were unreconstructed; that TU is deleted.
//
// One solver tick. Early-out when no bodies are active. Build the three jacobian batches,
// pick the solver pipeline from which batches are non-empty, integrate, then run any
// enabled jacobian spies.
//
// SIGNATURE: the time step arrives in f1 and is stored with `stfs` (0x82BC6B6C) -- a FLOAT,
// not the `double` Hex-Rays prints. The Xbox One build agrees (`vmovss [rcx+0E0h], xmm1`).
//
//   pipeline selector: bit0 = contacts present, bit1 = joints, bit2 = drives
//     1        -> Anubis   (contacts only)
//     2        -> Osiris   (joints only)
//     4        -> Isis     (drives only)
//     3, 5-7   -> Horus    (any MIX)
//   ⚠️ CORRECTION 2026-08-05: an older comment claimed "2, 3 -> Osiris"; the CODE below
//   (`else if (luPipeline < 3u)`) always sent 3 to Horus, and the Xbox One SimulationUpdate
//   (sub_1409B7240) confirms the code: its selector sends only v==2 to Osiris and 3 to
//   Horus. The comment was the bug.
//
// The spy block reads m_SpyFlag once for the gate, then RE-READS it for arms 2 and 3
// (X360 0x82BC6C30 / 0x82BC6C50) -- a spy is allowed to clear its own bit. Reading the
// member each time is faithful to arms 2/3 and harmless for arm 1.
// -------------------------------------------------------------------------------------
bool Simulation::SimulationUpdate(f32 lfTimeStep)
{
    if (m_ActiveRB_Count == 0u)
        return false;

    m_TimeStep = lfTimeStep;                 // stfs f1, +0xA0

    ContactBatchBuild();
    JointBatchBuild();
    DriveBatchBuild();

    u32 luPipeline = 0u;
    if (m_CT_Count != 0u)
        luPipeline |= 1u;
    if (m_JT_Count != 0u)
        luPipeline |= 2u;
    if (m_DR_Count != 0u)
        luPipeline |= 4u;

    switch (luPipeline)
    {
    case 0u:
        break;
    case 1u:
        Anubis_Pipeline();
        break;
    case 2u:
        Osiris_Pipeline();
        break;
    case 4u:
        Isis_Pipeline();
        break;
    default:
        Horus_Pipeline();
        break;
    }

    BatchIntegrator();

    if (m_SpyFlag != SPY_NOTHING)
    {
        if (m_JT_Count != 0u && (static_cast<u32>(m_SpyFlag) & SPY_JOINTS) != 0u)
            SpyJointJacobians();
        if (m_DR_Count != 0u && (static_cast<u32>(m_SpyFlag) & SPY_DRIVES) != 0u)
            SpyDriveJacobians();
        if (m_CT_Count != 0u && (static_cast<u32>(m_SpyFlag) & SPY_CONTACTS) != 0u)
            SpyContactJacobians();
    }

    return true;
}

} // namespace physics
} // namespace rw
