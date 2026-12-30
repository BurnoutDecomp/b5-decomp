#pragma once

// =====================================================================================
// rw::physics::Simulation -- the EATech RenderWare rigid-body physics simulation object.
// It owns the per-frame constraint solver: intrusive free/static/frozen/active lists of
// rigid bodies, joints and drives, plus the three jacobian scratch buffers carved out of
// the SimulationWorkspace. SimulationUpdate() drives one solver tick (contact/joint/drive
// batch build -> a solver pipeline -> the integrator -> optional jacobian "spy" dumps).
//
// EATech RenderWare physics. Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm
// is authoritative for WHAT EXISTS and for the offsets.
//
// ⚠️⚠️ CORRECTION 2026-08-04 -- THE COMMENT THAT USED TO STAND HERE SAID "No DecFIGS DWARF exists
//      for this TU." **THAT WAS FALSE AND IT COST THREE WAVES.** Twenty real DWARF headers sit in
//      references/DecFIGS/dwarfdump/SDKs/EATech/include/cmn/rw/physics/, simulation.h and
//      rigidbody.h among them. Every member name below is now the DWARF's own
//      (simulation.h:638..695) instead of a guess, and the same false claim in
//      rw/physics/pairset.h:9 is corrected there.
//
// ⭐ WHAT THE DWARF CHANGED, AND WHY IT IS NOT A COSMETIC RENAME. Seventeen members were
//    misnamed, and three of the errors were live semantic bugs:
//      * The three jacobian array pointers were ROTATED. +0x10 is the CONTACT array
//        (ContactBatchBuild @0x82BC14D4 pairs `lwz r9,0x64` with `lwz r11,0x10`), +0x14 the
//        JOINT array (JointBatchBuild @0x82BC6A5C), +0x18 the DRIVE array (DriveBatchBuild
//        @0x82BC6AE4, and Isis_Pipeline @0x82BC2230 pairs `lwz r30,0x74` with `lwz r3,0x18`).
//      * +0xA4 and +0xAC were swapped: +0xA4 is m_CoolDown (the SLEEP-COUNTER CEILING that
//        DynamicUpdate clamps mCool to at 0x82BC2F50), +0xAC is m_MaxIteration. The old names
//        put "max iterations" on the field the integrator uses as a frame count.
//      * The three "*Overflow" counters are the SPY counters m_CS_Count / m_JS_Count /
//        m_DS_Count.
//    ⭐ INDEPENDENT CROSS-CHECK that the DWARF names land on the right offsets: SetWorkspace's
//    body below was transcribed from the asm long before the DWARF was consulted. It stores
//    ws+0 at +0x14, ws+384*a2 at +0x18 and ws+384*a2+384*a3 at +0x10, and routes a2->+0x80,
//    a3->+0x84, a4->+0x7C. Under the DWARF names that reads exactly
//    `SetWorkspace(ws, maxJoints, maxDrives, maxContacts)` with the three buffers laid out
//    joint, drive, contact in that order -- self-consistent. Under the old names it is nonsense.
//
// LAYOUT: every member is accessed BY NAME -- the X360 byte offset in the trailing comment is
// decode documentation only; the PC/x64 layout naturally differs (8-byte pointers), which is
// fine because nothing here relies on byte offsets (semantic parity, not byte matching).
// =====================================================================================

#include "types.hpp"                 // u32 / f32
#include "rw/rwcore_structs.h"       // rw::BaseResourceDescriptors<5>
#include "rw/math/vpu/types.h"       // rw::math::vpu::Vector3
#include "rw/physics/rigidbody.h"    // rw::physics::RigidBody, BodyState

namespace rw
{
namespace physics
{

// ⚠️ These MUST match the class-key Joint.hpp / Drive.hpp use (`class`). MSVC mangles a
// reference by the FIRST declaration the TU sees, so a `struct` here and a `class` there
// produces two different mangled names for the same function and an LNK2019 that names a
// symbol which looks identical in the log.
class Joint;
class Drive;
struct Contact;   // contact.h -- class-key `struct` there; must match here (same MSVC
                  // mangling rule as the Joint/Drive note above)

// simulation.h:202 (DWARF). The committed header's guess ("bit0 joints, bit1 drives,
// bit2 contacts") was right; these are the real names.
enum SpyingFlag
{
    SPY_NOTHING  = 0,
    SPY_JOINTS   = 1,
    SPY_DRIVES   = 2,
    SPY_CONTACTS = 4
};

// =====================================================================================
// The 48-byte record SpyJointJacobians @0x82BC24F8 emits, IN PLACE, over the HEAD of
// m_JJ_Stack (the emit cursor starts at the array base and advances 0x30 per spied joint,
// strictly behind the 0x180-stride read cursor -- same invariant on the host, where
// sizeof(Jacobian) > 48). Consumed by CgsPhysics::PhysicsSimulationModule::
// AddJointSpiesToOutputQueue @0x828A58E0, which loads +0x00/+0x10, scales both rows by
// (m_TimeStep * 59.999996f) and pushes them into OutJointSpy events, and chases +0x20 to
// the Joint for its slot index (m_tag). Both ends access it BY NAME on the host, so the
// pointer widening moves muTag from console +0x24 to +0x28 harmlessly (per-frame scratch,
// never serialised -- the Jacobian::mpNode precedent, not the serialised-slot rule).
// =====================================================================================
struct JointJacobianSpy
{
    rw::math::vpu::Vector4 mForce;    // console +0x00  trilinear of rows 12/16/20, * 1/ts^2
    rw::math::vpu::Vector4 mTorque;   // console +0x10  MatIBT + rows 14/18/22 trilinear, * 1/ts^2
    Joint*                 mpJoint;   // console +0x20  the jacobian's mpNode
    u32                    muTag;     // console +0x24  Joint::m_tag (the JointData slot index)
};

// =====================================================================================
// The DRIVE spy record SpyDriveJacobians @0x82BC3010 emits, IN PLACE, over the HEAD of
// m_DJ_Stack (same emit-behind-read invariant as the joint spy; console stride 0x30, host
// larger because the node pointer widens). Consumed by CgsPhysics::PhysicsSimulationModule::
// AddDriveSpiesToOutputQueue @0x828A5A50 (game-side, not yet reconstructed) BY NAME.
// The two scalars are the drive's separation measures, recomputed by the spy from the live
// bodies exactly the way DriveJacobian::Build's prologue computes its inputs:
//     mSeparation    = |(comB + R_B.parentPos) - (comA + R_A.childPos)|   (0 when exact --
//                       the console's vcmpeqfp-guarded vrsqrtefp + 2xNR)
//     mAngSeparation = fabs(1 - dot4(qA x skel.mQuatA, qB x skel.mQuatB))
// =====================================================================================
struct DriveJacobianSpy
{
    rw::math::vpu::Vector4 mForce;          // console +0x00  rows 12/16/20 . mRows[2], * 1/ts^2
    rw::math::vpu::Vector4 mTorque;         // console +0x10  MatIBT + rows 14/18/22 . mRows[3], * 1/ts^2
    f32                    mSeparation;     // console +0x20  linear anchor separation length
    f32                    mAngSeparation;  // console +0x24  fabs(1 - dot4(qA', qB'))
    Drive*                 mpDrive;         // console +0x28  the jacobian's mpNode
    u32                    muTag;           // console +0x2C  Drive::m_tag (host +0x30 -- the
                                            //   pointer widening moves it; per-frame scratch,
                                            //   never serialised: the JointJacobianSpy rule)
};

// =====================================================================================
// The CONTACT spy record SpyContactJacobians @0x82BC4138 emits, IN PLACE, over the HEAD of
// m_CJ_Stack (console stride 0x70; host stride sizeof -- both strictly behind the
// sizeof(Contact) read cursor). Consumed by CgsPhysics::PhysicsSimulationModule::
// AddContactSpiesToOutputQueue @0x828A5BC0 (game-side, not yet reconstructed) BY NAME.
// Emitted only for records with (mFlags & SPY_BODY) AND a positive accumulated normal
// impulse. mPoint is the inverse-mass-weighted world contact point, rebuilt by chasing the
// record's body pointers: (invmA*(comA + rA) + invmB*(comB + rB)) / (invmA + invmB) --
// a static side has invm 0 (the batch's masking), so the point collapses to the dynamic
// body's, exactly the console's arithmetic.
// ⚠️ The console's emitted row w lanes carry the batch's parked 4-byte pointers/tag as
// float-typed junk; on the host the pointers are the named members and the w lanes are 0.
// =====================================================================================
struct ContactJacobianSpy
{
    rw::math::vpu::Vector4 mRi;       // console +0x00  the contact normal row
    rw::math::vpu::Vector4 mUp;       // console +0x10  frame row 1
    rw::math::vpu::Vector4 mAt;       // console +0x20  frame row 2
    rw::math::vpu::Vector4 mPoint;    // console +0x30  mass-weighted world contact point
    rw::math::vpu::Vector4 mForceN;   // console +0x40  n * lambda_normal / ts^2
    rw::math::vpu::Vector4 mForceT;   // console +0x50  (up*lambda_t1 + at*lambda_t2) / ts^2
    RigidBody*             mpBodyA;   // console +0x60  (4-byte there; widened here)
    RigidBody*             mpBodyB;   // console +0x64
    u32                    muTag;     // console +0x68  the drain's loop-index tag

    u32 GetTag() const { return muTag; }   // contactspymethods.h:143
};

class Simulation
{
public:
    // ARTIST joint and drive solver-record stride; both builders use 0x180.
    static const u32 KU_JACOBIAN_STRIDE = 0x180u;

    // -------------------------------------------------------------------------------------
    // GetResourceDescriptor @ 0x82BC5090 -- build-time sizer for the simulation's own block.
    // STATIC (r3 is the output descriptor, not a `this`). Fills a 5-entry serialised resource
    // descriptor whose entry[0] sizes the single 64-byte-aligned block the simulation needs:
    //     entry[0] = { m_size = 240*luCountA + 32*(luCountB + luCountC + 32), m_alignment = 64 }
    //     entry[1..4] = { m_size = 0, m_alignment = 1 }
    // -------------------------------------------------------------------------------------
    static ResourceDescriptor GetResourceDescriptor(u32 luMaxBodies, u32 luMaxJoints, u32 luMaxDrives);

    // SetWorkspace @ 0x82BC54D8 -- carve the three jacobian scratch buffers out of the
    // pre-allocated workspace bump region and reset the per-frame counters. Returns true.
    // Argument names are the DWARF's order as recovered by the cross-check in the banner.
    // DWARF simulation.h:282 returns RwBool, an unsigned 32-bit integer.
    u32 SetWorkspace(void* lpWorkspace, u32 luMaxJoints, u32 luMaxDrives, u32 luMaxContacts);

    // SimulationUpdate @ 0x82BC6B40 -- run one solver tick for the given time step. No-ops
    // (returns false) when no bodies are active. Builds the contact/joint/drive jacobian
    // batches, dispatches the matching solver pipeline, integrates, then dumps any enabled
    // jacobian spies. Returns true when a step ran.
    // ⭐ 2026-08-06: home again in Simulation.cpp -- the quarantine TU that held it while the
    // eight solver stages were unreconstructed is deleted; all eleven stages are bodied.
    bool SimulationUpdate(f32 lfTimeStep);

    // -------------------------------------------------------------------------------------
    // Solver stages driven by SimulationUpdate. ⭐⭐ ALL ELEVEN ARE BODIED as of 2026-08-06
    // (the pipelines wave): the batch, the four pipelines and the two remaining spies landed
    // together with the Contact 256->272 pointer-tail widening (contact.h), off the X360 asm
    // with the XB1 twins as ALGORITHM oracles (Anubis/Osiris/Isis/Horus/batch/spies =
    // sub_1409ADBF0/B5E80/B53E0/B3CD0/AE210/1409B7390/1409B7640; every committed offset is
    // X360's -- XB1's record slots DIFFER and none were imported).
    // SimulationUpdate therefore moved home to Simulation.cpp and its quarantine TU
    // (Simulation_SimulationUpdate.cpp) is DELETED.
    // ⚠️ Nothing in the game calls SimulationUpdate yet (PhysicsSimulationModule::Update
    // @0x828A74D0 is still unbodied), so /OPT:REF strips this whole cluster from the exe --
    // mounting it is closure enforcement, not bring-up.
    // -------------------------------------------------------------------------------------
    void BatchIntegrator();       // @ 0x82BC2FC8  BODIED
    void JointBatchBuild();       // @ 0x82BC6A30  BODIED
    void DriveBatchBuild();       // @ 0x82BC6AB8  BODIED

    // Rewrites each drain-time Contact into the in-place ContactJacobian overlay
    // (contact.h): the vsel id mint, the pre-divided J columns, bias with the four-case
    // restitution gate, the I^-1(r x frame) rows -- zero-masked for non-ACTIVE bodies (the
    // console's branchless vsel; XB1 branches and even SWAPS the pair when A is static --
    // same fixed point, divergence documented at the body).
    void ContactBatchBuild();     // @ 0x82BC14C0  BODIED 2026-08-06

    // The four dense constraint-iteration pipelines; the selector in SimulationUpdate picks
    // by which batches are non-empty. Horus is EXACTLY the other three's per-record bodies
    // fused into one m_MaxIteration loop (verified segment-by-segment), so all four share
    // the per-record solvers in Simulation.cpp.
    void Anubis_Pipeline();       // @ 0x82BC11C0  BODIED  (contacts only)
    // ⚠️ Osiris is ABSENT FROM .ida-exports (no 0x82BC2680.json) -- body recovered headless
    // off the .i64: range 0x82BC2680..0x82BC294C, sole xref SimulationUpdate @0x82BC6BE8.
    void Osiris_Pipeline();       // @ 0x82BC2680  BODIED  (joints only)
    void Isis_Pipeline();         // @ 0x82BC2218  BODIED  (drives only)
    void Horus_Pipeline();        // @ 0x82BC1A20  BODIED  (any mix)

    void SpyJointJacobians();     // @ 0x82BC24F8  BODIED (2026-08-05)
    void SpyDriveJacobians();     // @ 0x82BC3010  BODIED 2026-08-06 -- the quaternion block
                                  //   is Build's prologue re-run: qA' = qA x skel.mQuatA,
                                  //   qB' = qB x skel.mQuatB; emits |anchorB - anchorA| and
                                  //   fabs(1 - dot4(qA', qB')) -- see DriveJacobianSpy below
    void SpyContactJacobians();   // @ 0x82BC4138  BODIED 2026-08-06 -- landed WITH the batch
                                  //   (one record contract): chases the Contact tail
                                  //   pointers to rebuild world points as mCom + r

    // -------------------------------------------------------------------------------------
    // Rigid-body list membership. All three are the same shape: unlink from the current list,
    // append at the tail of a new circular one, rewrite the state word, move one body between
    // two counters. BODIED (Simulation.cpp) -- the "console RigidBody node offsets have no
    // faithful home" note that used to block them is retired; mRight/mLeft/mState are real
    // named members of RigidBody now.
    // -------------------------------------------------------------------------------------
    void ActivateRigidBody(RigidBody* lpBody);   // @ 0x82BC29E8  BODIED
    void FreezeRigidBody(RigidBody* lpBody);     // @ 0x82BC2A58  BODIED
    void RemoveRigidBody(RigidBody* lpBody);     // @ 0x82BC2950  BODIED

    // GetFreeContact (DWARF simulation.h:475) -- bump-allocate the next 256-byte contact
    // record out of m_CJ_Stack, NULL when m_CT_Count reaches m_CT_Max. The console inlines it
    // into ProcessAddContactQueue @0x828A36B0 (`cmplw 0x64 vs 0x7C` / `slwi count,8` / `stw
    // count+1,0x64`); defined inline in contact.h, where Contact is complete. The DWARF's
    // GetFreeContactBatch (:479) / GetContact (:483) siblings have no witnessed body and are
    // not declared.
    Contact* GetFreeContact();

    // -------------------------------------------------------------------------------------
    // AddRigidBody @ 0x82BC3318 (669 instructions) -- **BODIED 2026-08-04 (task #140)**,
    // together with its only caller, CgsPhysics::PhysicsSimulationModule::
    // ProcessAddRigidBodyQueue @0x828A2708, so it is not an orphan. Task #138 decoded it and
    // deliberately did not write it, on the grounds that it had no caller anywhere in the
    // tree and a wrong lane would have been invisible; that condition no longer holds.
    //
    // SIGNATURE is DWARF-exact (DecFIGS simulation.h:308) and matches the asm: r3=this,
    // r4=&frame, r5=Inertia*, r6=BodyState.
    //
    // WHY 669 INSTRUCTIONS FOR ~120 OF LOGIC: three near-identical paths chosen by leState,
    // each with QuaternionFromMatrix33 and InertiaUpdate inlined into it. The DWARF names
    // the pieces the compiler is inlining (rigidbody.h :365 SetStatic, :369 SetDynamic,
    // :373 SetState, :387 InertiaUpdate, :391 ResetForces), which is why the body below
    // reads as six short steps rather than a 669-line transcription.
    //
    //   per-path table -- the three differ in FIVE VALUES ONLY:
    //       leState        ACTIVE(4) fallthrough  FROZEN(2) @0x82BC36CC  STATIC(1) @0x82BC3A28
    //       mState  +0x8C  4                      2                      1
    //       mCool   +0xAC  0                      m_CoolDown (+0xA4)     m_CoolDown (+0xA4)
    //       mInertia+0x5C  lpInertia (r5)         lpInertia (r5)         NULL   <-- ⚠️ ignores r5
    //       anchor         m_ActiveRB_Anchor+0x28 m_FrozenRB_Anchor+0x24 m_StaticRB_Anchor+0x20
    //       count          ++m_ActiveRB_Count     ++m_FrozenRB_Count     ++m_StaticRB_Count
    //                        (+0x48)                (+0x44)                (+0x40)
    //   Verified store by store this wave: `li r10,4`/`stw 0x8C` + `li r31,0`/`stw 0xAC` +
    //   `lwz r10,0x28(r3)` (ACTIVE); `li r10,2` + `lwz r10,0xA4(r3)` + `lwz r10,0x24(r3)`
    //   (FROZEN); `li r28,1` + `lwz r10,0xA4(r3)` + `lwz r10,0x20(r3)` + `stw r29(=0),0x5C`
    //   (STATIC -- the inertia argument really is dropped on this path).
    //
    // ⚠️⚠️ CORRECTION 2026-08-04 (#140) TO THE NOTE THAT USED TO STAND HERE. It read
    // "`vrlimi128 vD,vS,1,0` = take xyz from vS, keep w of vD". THE MECHANISM IS INVERTED.
    // The VMX128 mask is four bits, one per word, bit0 == word3, so mask==1 selects THE W
    // LANE ONLY: vD.w = vS.w, and vD.xyz is what was already in vD. PROOF from this very
    // function: `vmr v13,v1(=0)` ; `lvx128 v12,r0,&mVel` ; `vrlimi128 v13,v12,1,0` ;
    // `stvx128 v13,r0,&mVel`. Under the old reading that stores {mVel.xyz, 0} -- zeroing
    // mVel.w, which on the console is **mRight, the intrusive list `next` pointer**. Under
    // the correct reading it stores {0,0,0,mVel.w}: "zero the vector, keep the packed
    // scalar". The old note's CONCLUSION (w lanes are preserved) was right; a future wave
    // applying its stated mechanism literally would corrupt the body lists.
    //
    // The four constants the entry block materialises are quaternion/inertia scratch, not
    // state: `vspltisw v7,1` + `vcfsx v0,v7,1` == 0.5f and `vcfsx v7,v7,0` == 1.0f.
    // -------------------------------------------------------------------------------------
    RigidBody* AddRigidBody(const rw::math::vpu::Matrix44Affine& lrFrame,
                            Inertia* lpInertia, BodyState leState);   // @ 0x82BC3318
    Joint* AddJoint(RigidBody* lpA, RigidBody* lpB, void* lpFrames, void* lpLimits);   // @ 0x82BC3D90
    Drive* AddDrive(RigidBody* lpA, RigidBody* lpB, void* lpFrames, void* lpDynamics);  // @ 0x82BC3E28
    void   RemoveJoint(Joint* lpJoint);          // @ 0x82BC2AC8
    void   RemoveDrive(Drive* lpDrive);          // @ 0x82BC2B20

    // -------------------------------------------------------------------------------------
    // Initialize @ 0x82BC5158 (224 instructions) -- carve the whole node graph out of the
    // single block the allocator handed back for GetResourceDescriptor's size, and thread
    // the three free lists. BODIED.
    //
    // ⚠️ THE COMMITTED DECLARATION THAT USED TO STAND HERE, `Simulation* Initialize(void**)`,
    // WAS WRONG TWICE: it is STATIC (r3 is the Resource block array, not a `this` -- the
    // object being initialised is `memory[0]`), and it takes the three counts. The DWARF
    // spells it `Simulation* Initialize(const Resource&, uint32_t, uint32_t, uint32_t)`
    // (simulation.h:277); the X360 reads the counts out of r4/r5/r6.
    // -------------------------------------------------------------------------------------
    // DWARF simulation.h:277 takes the allocation by `const Resource&`; ARTIST's caller (AllocateMemoryAndInitialiseRW
    // 0x828A2338) passes the address of its `lSimulationHeap` local (`addi r3,r1,0xc0`).
    static Simulation* Initialize(const Resource& lrMemory, u32 luMaxBodies, u32 luMaxJoints, u32 luMaxDrives);

    // -------------------------------------------------------------------------------------
    // ⭐ ADDITIVE GROW 2026-08-06 (the game-side closure/spy wave): the DWARF spy/list
    // accessors (simulation.h:463..:495, :294, :286, :503), each witnessed as a console
    // inline inside the CgsPhysics::PhysicsSimulationModule functions that land with them:
    //   * GetContactSpy @0x828A4F.. (AddContactSpiesToOutputQueue): guard on m_CS_Count
    //     (`lwz 0x68`), then m_CJ_Stack + 112*i (host: the spy emit-cursor stride ==
    //     sizeof(ContactJacobianSpy), matching SpyContactJacobians' own emit walk);
    //   * GetJointSpy @0x828A5A94 (AddJointSpiesToOutputQueue): guard on m_JS_Count
    //     (`lwz 0x70`), then m_JJ_Stack + 48*i;
    //   * GetDriveSpy @0x828A5D64 (AddDriveSpiesToOutputQueue): ⚠️ guard on m_DR_COUNT
    //     (`lwz 0x74`), NOT the spy count -- the asymmetry is the console's, kept;
    //   * HackResetSpyCountHack (:294): PhysicsSimulationModule::Update @0x828A7608 zeroes
    //     +0x68/+0x78/+0x70 before SimulationUpdate -- the three spy counters;
    //   * ResetContactStack (:286): the same Update @0x828A76A0 zeroes +0x64/+0x68 after
    //     the spy drains -- the contact stack's count + spy count;
    //   * GetActiveBodyAnchor (:503): QuerySimulationToSetFlags @0x828A0470 reads +0x28 and
    //     ring-walks GetRight() until back at the anchor.
    // NULL-when-empty on the three GetXxxSpy accessors is the console's own shape (each
    // inline materialises 0 when its guard count is zero) -- kept, though every caller is
    // count-bounded and never dereferences the NULL.
    // ⚠️ DWARF NAMING NOTE: the DWARF types these rw::physics::ContactSpy / JointSpy /
    // DriveSpy (SDKs/.../contactspy.h, jointspy.h, drivespy.h -- fields mFrame/mNimp/mFric/
    // mBodyA/mBodyB/mTag, mLstress/mAstress/...). The committed spy records above landed as
    // ContactJacobianSpy/JointJacobianSpy/DriveJacobianSpy one wave earlier; the rename is
    // deliberately NOT folded into this wave (the pairset.h no-rename precedent) -- recorded
    // here so the divergence is a decision, not an oversight.
    // -------------------------------------------------------------------------------------
    u32 GetContactSpyCount() const { return m_CS_Count; }   // :463
    u32 GetJointSpyCount() const   { return m_JS_Count; }   // :467
    u32 GetDriveSpyCount() const   { return m_DS_Count; }   // :471

    // [DIAG] NOT IN THE X360 BINARY -- 2026-09-07 props lane (b5-decomp#2): the two read-outs below serve a host-only
    // contact-jacobian dump. The hook pointer SimulationUpdate used to call between the pipelines and BatchIntegrator is gone:
    // ARTIST's SimulationUpdate (0x82BC6B40) has no such call.
    u32         GetContactCountForDiag() const { return m_CT_Count; }
    const void* GetContactStackForDiag() const { return m_CJ_Stack; }

    ContactJacobianSpy* GetContactSpy(u32 luIndex) const    // :487 (DWARF: ContactSpy*)
    {
        return m_CS_Count ? reinterpret_cast<ContactJacobianSpy*>(m_CJ_Stack) + luIndex : 0;
    }
    JointJacobianSpy* GetJointSpy(u32 luIndex) const        // :491 (DWARF: JointSpy*)
    {
        return m_JS_Count ? reinterpret_cast<JointJacobianSpy*>(m_JJ_Stack) + luIndex : 0;
    }
    DriveJacobianSpy* GetDriveSpy(u32 luIndex) const        // :495 (DWARF: DriveSpy*)
    {
        return m_DR_Count ? reinterpret_cast<DriveJacobianSpy*>(m_DJ_Stack) + luIndex : 0;
    }

    // :294 -- the DWARF's own name. Zero the three spy counters (Update's pre-step stores).
    void HackResetSpyCountHack() { m_CS_Count = 0; m_DS_Count = 0; m_JS_Count = 0; }

    // :286 -- reset the per-frame contact stack: jacobian count + spy count (Update's
    // post-drain stores).
    void ResetContactStack() { m_CT_Count = 0; m_CS_Count = 0; }

    // :503 -- the active-list ring anchor (the list is circular; iteration is
    // `for (b = anchor->GetRight(); b != anchor; b = b->GetRight())`).
    const RigidBody* GetActiveBodyAnchor() const { return m_ActiveRB_Anchor; }

    // DWARF accessors (simulation.h:351..371 / :548). All inlined away on the console.
    f32                           GetTimeStep() const       { return m_TimeStep; }
    rw::math::vpu::Vector3 GetGravity() const               { return m_Gravity; }
    u32                           GetCoolDown() const       { return m_CoolDown; }
    f32                           GetFreezingEnergy() const { return m_MinEnergy; }
    u32                           GetMaxIteration() const   { return m_MaxIteration; }
    SpyingFlag                    GetSpyingMode() const     { return m_SpyFlag; }
    void*                         GetReactionForces() const { return m_RF_Stack; }
    u32                           GetMaxRigidBody() const   { return m_RF_Max; }
    u32                           GetFreeBodyCount() const  { return m_FreeRB_Count; }
    u32                           GetActiveBodyCount() const { return m_ActiveRB_Count; }
    u32                           GetFreeJointCount() const { return m_FreeJT_Count; }
    // :447 -- added 2026-08-06 (witness: AddJointSpiesToOutputQueue's sanity compare,
    // `lwz 0x50(sim)` vs the spy count).
    u32                           GetActiveJointCount() const { return m_ActiveJT_Count; }
    u32                           GetFreeDriveCount() const { return m_FreeDR_Count; }

    // DWARF mutators (simulation.h:383..399). All inlined away on the console -- they are
    // the individual stores CgsPhysics::PhysicsSimulationModule::AllocateMemoryAndInitialiseRW
    // makes into +0x90 / +0xA4 / +0xA8 / +0xAC / +0xB0 right after Initialize returns.
    void SetGravity(const rw::math::vpu::Vector3& lrGravity) { m_Gravity = lrGravity; }
    void SetCoolDown(u32 luCoolDown)                         { m_CoolDown = luCoolDown; }
    void SetFreezingEnergy(f32 lfEnergy)                     { m_MinEnergy = lfEnergy; }
    void SetMaxIteration(u32 luIterations)                   { m_MaxIteration = luIterations; }
    void SetSpyingMode(SpyingFlag leFlag)                    { m_SpyFlag = leFlag; }

private:
    // Node pool bases (simulation.h:638..640).
    RigidBody* m_RB_Stack;           // X360 +0x00
    Joint*     m_JT_Stack;           // X360 +0x04
    Drive*     m_DR_Stack;           // X360 +0x08

    // The reaction-force block array: 64 bytes per body, indexed by RigidBody::mId.
    // (:643. The old name here was `mpBodyPoses`; the block is four impulse/delta
    // accumulators that DynamicUpdate consumes and zeroes every tick, not a pose.)
    void*      m_RF_Stack;           // X360 +0x0C

    // The three jacobian scratch arrays (:646..648). ⚠️ CORRECTION 2026-08-05: the stride
    // note that stood here ("KU_JACOBIAN_STRIDE apart") is true of the JOINT and DRIVE arrays
    // only. m_CJ_Stack is an array of rw::physics::Contact records -- console stride 256
    // (`slwi 8` in GetFreeContact, `addi r11,r11,0x100` in the batch/pipelines); HOST stride
    // sizeof(Contact) == 272 since the spy pointer tail landed (contact.h, 2026-08-06), and
    // the workspace sizer uses sizeof(Contact) for the same reason it uses JacobianStride().
    void*      m_CJ_Stack;           // X360 +0x10  contacts (host stride sizeof(Contact))
    void*      m_JJ_Stack;           // X360 +0x14  joints
    void*      m_DJ_Stack;           // X360 +0x18  drives

    // Circular intrusive list anchors (:651..658).
    RigidBody* m_FreeRB_Anchor;      // X360 +0x1C
    RigidBody* m_StaticRB_Anchor;    // X360 +0x20
    RigidBody* m_FrozenRB_Anchor;    // X360 +0x24
    RigidBody* m_ActiveRB_Anchor;    // X360 +0x28
    Joint*     m_FreeJT_Anchor;      // X360 +0x2C
    Joint*     m_ActiveJT_Anchor;    // X360 +0x30
    Drive*     m_FreeDR_Anchor;      // X360 +0x34
    Drive*     m_ActiveDR_Anchor;    // X360 +0x38

    // Membership counts (:661..668).
    u32        m_FreeRB_Count;       // X360 +0x3C
    u32        m_StaticRB_Count;     // X360 +0x40
    u32        m_FrozenRB_Count;     // X360 +0x44
    u32        m_ActiveRB_Count;     // X360 +0x48   <- what SimulationUpdate gates on
    u32        m_FreeJT_Count;       // X360 +0x4C
    u32        m_ActiveJT_Count;     // X360 +0x50
    u32        m_FreeDR_Count;       // X360 +0x54
    u32        m_ActiveDR_Count;     // X360 +0x58

    // Per-frame solver counters (:669..680). The `*S_Count` trio are the SPY counters.
    u32        m_JT_Stride;          // X360 +0x5C  (= KU_JACOBIAN_STRIDE)
    u32        m_DR_Stride;          // X360 +0x60  (= KU_JACOBIAN_STRIDE)
    u32        m_CT_Count;           // X360 +0x64  contact jacobians built this frame
    u32        m_CS_Count;           // X360 +0x68  contact spies
    u32        m_JT_Count;           // X360 +0x6C  joint jacobians built this frame
    u32        m_JS_Count;           // X360 +0x70  joint spies
    u32        m_DR_Count;           // X360 +0x74  drive jacobians built this frame
    u32        m_DS_Count;           // X360 +0x78  drive spies
    u32        m_CT_Max;             // X360 +0x7C
    u32        m_JT_Max;             // X360 +0x80
    u32        m_DR_Max;             // X360 +0x84
    u32        m_RF_Max;             // X360 +0x88  reaction-force block capacity

    // Solver parameters (:683..690). The console pads +0x8C so the vector lands 16-aligned.
    rw::math::vpu::Vector3 m_Gravity;   // X360 +0x90
    f32        m_TimeStep;           // X360 +0xA0  set by SimulationUpdate
    u32        m_CoolDown;           // X360 +0xA4  the sleep-counter CEILING
    f32        m_MinEnergy;          // X360 +0xA8  the freezing-energy threshold
    u32        m_MaxIteration;       // X360 +0xAC
    SpyingFlag m_SpyFlag;            // X360 +0xB0

    u32        m_selectedStages;     // X360 +0xB4  (:694)
    // The DWARF's m_DMApad (:695) pads the PS3 object for its SPU transfers. ARTIST's object ends here: GetResourceDescriptor
    // sizes it as 192 (0x82BC5114) and Initialize places the reaction forces 192 rounded up behind it (0x82BC5204).
};
CGS_STATIC_ASSERT(sizeof(Simulation) == 0xC0, "ARTIST Simulation size");

} // namespace physics
} // namespace rw

#include "rw/physics/contact.h"

namespace rw
{
namespace physics
{
// -------------------------------------------------------------------------------------------
// Simulation::GetFreeContact (DWARF simulation.h:475) -- bump-allocate the next contact record
// out of m_CJ_Stack, NULL when the frame's budget (m_CT_Max) is spent. Declared in
// simulation.h; defined here because it needs Contact complete. Transcribed from the inline
// in ProcessAddContactQueue @0x828A36B0..0x828A36EC:
//     if (m_CT_Count == m_CT_Max) return NULL;            // `cmplw 0x64 vs 0x7C`
//     lpContact = m_CJ_Stack + (m_CT_Count << 8);         // native sizeof(Contact) == 256
//     ++m_CT_Count;                                       // `stw r8, 0x64`
// -------------------------------------------------------------------------------------------
inline Contact* Simulation::GetFreeContact()
{
    if (m_CT_Count == m_CT_Max)
    {
        return NULL;
    }
    Contact* contactStack = static_cast<Contact*>(m_CJ_Stack);
    return contactStack + m_CT_Count++;
}
}
}
