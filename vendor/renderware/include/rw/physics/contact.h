#pragma once

// =====================================================================================
// rw::physics::Contact -- one narrow-phase contact record in the simulation's contact
// scratch array (Simulation::m_CJ_Stack); 256 native bytes. Filled by
// CgsPhysics::PhysicsSimulationModule::ProcessAddContactQueue
// (which inlines GenerateFromCollision) and consumed IN PLACE by Simulation::
// ContactBatchBuild @0x82BC14C0, which rewrites the rows into the ContactJacobian overlay
// (bottom of this file) that Anubis/Horus iterate and SpyContactJacobians reads.
//
// EATech RenderWare physics. DWARF: DecFIGS SDKs/EATech/include/cmn/rw/physics/contact.h
// (struct :74, members :216..:239, methods :85..:207). The X360 asm is authoritative for
// behaviour and offsets (drain @0x828A3458; batch @0x82BC14C0).
//
// Native ARTIST contact records occupy 256 bytes. The drain carries the body
// pointers in the position rows at +0x0C/+0x1C. ContactBatchBuild snapshots
// those pointers, replaces the position w lanes with pool indices, and moves
// the pointers to the Jacobian normal/up w lanes at +0x7C/+0xAC.
// Named unions retain both phase-specific meanings without a host pointer tail.
//
// ⭐ THE SNAPSHOT REGION (+0x60..+0xF0) is the DWARF's `Vector4U_32 mPad[10]` (:239), spelled
// here with the lane names its only writer and only reader witness:
//   writer (drain @0x828A3458): ten full 16-byte `lvx/stvx` row copies of the two bodies'
//     mCom/mIfull/mIsplt/mForce/mTorque registers -- each console w lane carries the body's
//     packed scalar (mId/mInvm/mState/mKine/mCool, see rigidbody.h's promotion table);
//   reader (ContactBatchBuild): rA/rB from mPos-mCom, the ACTIVE test from the mIsplt row's
//     w lane (`vspltw ..,3` + `vand 4` + `vcmpequw` on +0xA0/+0xB0), the mint from mCom.w.
// A plain Vector4 mPad[10] on the PC would lose those scalars with no diagnostic (the PC
// RigidBody keeps them as named members, not w lanes) -- the silent-drop-stub shape. Named
// lanes carry them instead.
//
// DWARF methods NOT reconstructed here (recorded so nobody re-derives the list): ctor/dtor,
// GetResourceDescriptor (:93), GetBodyA/GetBodyB(Simulation*) (:105/:109 -- the accessor pair
// that proves mBodyA/mBodyB are pool-relative indices), and most of the Get/Set accessor family (:113..:189).
// ARTIST's drain expands the 5-arg form (:196) and
// then calls SetFriction, SetTag and SetRestitution through its own record pointer. Declaring the rest without bodies would
// be decls no TU defines; they land with witnesses or not at all.
// =====================================================================================

#include "types.hpp"                 // u32 / s32 / f32
#include "rw/math/vpu/types.h"       // rw::math::vpu::Vector3 (the 16-byte lane register)
#include "rw/physics/rigidbody.h"    // rw::physics::RigidBody, BodyState


#include <cstddef>                   // offsetof (the layout pins)

namespace rw
{
namespace physics
{

// DWARF class-key is `struct` (contact.h:74). Members public for the same reason Jacobian.hpp's
// are: the offsetof pins below must name them, and the SDK's own friend surface (Simulation,
// via ContactBatchBuild) covers every access the subsystem makes anyway.
struct CGS_ALIGN(16) Contact
{
    // The DWARF spells the vector members `RigidBody::Vector3U_32` -- typedef
    // Vector3Template<float>, the PACKED 12-byte triple (rigidbody.h:35), NOT the 16-byte
    // vpu lane register. The 4-byte scalar after each triple completes the 16-byte row.
    typedef rw::math::fpu::Vector3Template<f32> Vector3U_32;

    // ---- the six jacobian-input rows, DWARF names/order (:216..:238) ---------------------
    Vector3U_32 mPosA;      // +0x00  :216  contact point on body A (world)
    union { s32 mBodyA; RigidBody* mpBodyA; }; // +0x0C pointer; index after batch
    Vector3U_32 mPosB;      // +0x10  :220  contact point on body B (world)
    union { s32 mBodyB; RigidBody* mpBodyB; }; // +0x1C drain pointer / batch index
    Vector3U_32 mRi;        // +0x20  :224  the contact normal (frame row 0)
    f32         mRes;       // +0x2C  :226  restitution
    Vector3U_32 mUp;        // +0x30  :228  cross(T, n) * rsqrt  (frame row 1)
    f32         mMus;       // +0x3C  :230  static friction
    Vector3U_32 mAt;        // +0x40  :232  T * rsqrt            (frame row 2)
    f32         mMud;       // +0x4C  :234  dynamic friction
    Vector3U_32 mVel;       // +0x50  :236  point-relative velocity (B - A)
    u32         mTag;       // +0x5C  :238  the drain stores its LOOP INDEX here (the event's
                            //              muTag is never read -- verified, no `l.. 0x4C(r8)`)

    // ---- the body snapshot -- DWARF `Vector4U_32 mPad[10]` (:239), lanes named per the
    // witnessed writer/reader (see banner) ------------------------------------------------
    Vector3U_32 mComA;      // +0x60  bodyA mCom.xyz     (console row copy of body +0x10)
    u32         mIdA;       // +0x6C  bodyA mId          (console mCom.w -- the mint source)
    Vector3U_32 mComB;      // +0x70  bodyB mCom.xyz
    u32         mIdB;       // +0x7C  bodyB mId
    Vector3U_32 mIfullA;    // +0x80  bodyA mIfull.xyz   (console row copy of body +0x70)
    f32         mInvmA;     // +0x8C  bodyA mInvm        (console mIfull.w)
    Vector3U_32 mIfullB;    // +0x90  bodyB mIfull.xyz
    f32         mInvmB;     // +0x9C  bodyB mInvm
    Vector3U_32 mIspltA;    // +0xA0  bodyA mIsplt.xyz   (console row copy of body +0x80)
    u32         mStateA;    // +0xAC  bodyA mState       (console mIsplt.w -- the batch's
                            //                            `& ACTIVE_BODY` test reads THIS lane)
    Vector3U_32 mIspltB;    // +0xB0  bodyB mIsplt.xyz
    u32         mStateB;    // +0xBC  bodyB mState
    Vector3U_32 mForceA;    // +0xC0  bodyA mForce.xyz   (console row copy of body +0x90)
    f32         mKineA;     // +0xCC  bodyA mKine        (console mForce.w)
    Vector3U_32 mForceB;    // +0xD0  bodyB mForce.xyz
    f32         mKineB;     // +0xDC  bodyB mKine
    Vector3U_32 mTorqueA;   // +0xE0  bodyA mTorque.xyz  (console row copy of body +0xA0)
    u32         mCoolA;     // +0xEC  bodyA mCool        (console mTorque.w)
    Vector3U_32 mTorqueB;   // +0xF0  bodyB mTorque.xyz
    u32         mCoolB;     // +0xFC  bodyB mCool

    const f32& GetStaticFriction() const  { return mMus; }   // contactmethods.h:267
    const f32& GetDynamicFriction() const { return mMud; }   // contactmethods.h:292
    const f32& GetRestitution() const     { return mRes; }   // contactmethods.h:317
    u32 GetTag() const             { return mTag; }   // contactmethods.h:143
    void SetFriction(const f32 s, const f32 d) { mMus = s; mMud = d; }   // contactmethods.h:564
    void SetRestitution(const f32 r)           { mRes = r; }             // contactmethods.h:594
    void SetTag(const u32 tag)                 { mTag = tag; }           // contactmethods.h:406
    // DWARF contactmethods.h:662, the 9-argument form: locals, names and order are the DWARF's (contactmethods.h:670..738); c1 is the
    // Y Z X rotation, c2 the Z X Y one. __forceinline: ARTIST expands it in ProcessAddContactQueue (0x828A3708..0x828A3990) and
    // holds no copy.
    __forceinline void GenerateFromCollision(RigidBody* ba, RigidBody* bb, const rw::math::vpu::Vector3& posa,
                                             const rw::math::vpu::Vector3& posb, const rw::math::vpu::Vector3& normal,
                                             const f32 staticFriction, const f32 dynamicFriction, const f32 restitution, const u32 tag)
    {
        // reinterpret_cast: DWARF contactmethods.h:670 `vector_union * contact`, the record as its rows (ARTIST 0x828A37B8 stvx)
        __vector4* contact = reinterpret_cast<__vector4*>(this);

        __dcbz128(0, contact);
        __dcbz128(128, contact);

        const __vector4* rbody_a = reinterpret_cast<const __vector4*>(ba);
        const __vector4* rbody_b = reinterpret_cast<const __vector4*>(bb);
        __vector4 dst_posa = __lvx(&posa, 0);
        __vector4 dst_posb = __lvx(&posb, 0);
        __vector4 dst_c_ri = __lvx(&normal, 0);
        __vector4 rba_cpos = __vsubfp(dst_posa, rbody_a[1]);
        __vector4 rbb_cpos = __vsubfp(dst_posb, rbody_b[1]);
        __vector4 src_omga = rbody_a[3];
        __vector4 src_omgb = rbody_b[3];
        __vector4 vec_zero = __vspltisb(0);
        __vector4 bd_filtr = __vspltisw(4);
        __vector4 flag_rba = __vcmpequw(__vand(__vspltw(rbody_a[8], 3), bd_filtr), bd_filtr);

        // The points carry the body pointers in their last words (0x828A3764, 0x828A3784).
        dst_posa.u[3] = reinterpret_cast<u32>(ba);
        dst_posb.u[3] = reinterpret_cast<u32>(bb);
        contact[0] = dst_posa;
        contact[1] = dst_posb;

        __vector4 cposa_c1 = __vperm(rba_cpos, rba_cpos, __lvx(Swizzle_YZXW, 0));
        __vector4 cposb_c1 = __vperm(rbb_cpos, rbb_cpos, __lvx(Swizzle_YZXW, 0));
        __vector4 cnorm_c2 = __vperm(dst_c_ri, dst_c_ri, __lvx(Swizzle_ZXYW, 0));
        __vector4 comga_c2 = __vperm(src_omga, src_omga, __lvx(Swizzle_ZXYW, 0));
        __vector4 comgb_c2 = __vperm(src_omgb, src_omgb, __lvx(Swizzle_ZXYW, 0));
        __vector4 dst_at_a = __vnmsubfp(cposa_c1, cnorm_c2, vec_zero);
        __vector4 dst_at_b = __vnmsubfp(cposb_c1, cnorm_c2, vec_zero);
        __vector4 ct_dsp_a = __vnmsubfp(cposa_c1, comga_c2, rbody_a[2]);
        __vector4 ct_dsp_b = __vnmsubfp(cposb_c1, comgb_c2, rbody_b[2]);
        __vector4 cposa_c2 = __vperm(rba_cpos, rba_cpos, __lvx(Swizzle_ZXYW, 0));
        __vector4 cposb_c2 = __vperm(rbb_cpos, rbb_cpos, __lvx(Swizzle_ZXYW, 0));
        __vector4 cnorm_c1 = __vperm(dst_c_ri, dst_c_ri, __lvx(Swizzle_YZXW, 0));
        __vector4 comga_c1 = __vperm(src_omga, src_omga, __lvx(Swizzle_YZXW, 0));
        __vector4 comgb_c1 = __vperm(src_omgb, src_omgb, __lvx(Swizzle_YZXW, 0));
        dst_at_a = __vmaddfp(cposa_c2, cnorm_c1, dst_at_a);
        dst_at_b = __vmaddfp(cposb_c2, cnorm_c1, dst_at_b);
        ct_dsp_a = __vmaddfp(cposa_c2, comga_c1, ct_dsp_a);
        ct_dsp_b = __vmaddfp(cposb_c2, comgb_c1, ct_dsp_b);

        // The squared length runs through the three splats, each into the next (PS3 vmaddfp v0, v6, v7; ARTIST 0x828A3844..0x828A387C).
        // Three candidates for the second tangent: the arm of an active body crossed with the normal, or an axis made square to it.
        __vector4 dst_at_3 = __vsel(dst_at_b, dst_at_a, flag_rba);
        __vector4 ctx_dspl = __vsubfp(ct_dsp_b, ct_dsp_a);
        __vector4 splat_nx = __vspltw(dst_at_3, 0);
        __vector4 dst_ri_x = __vspltw(dst_c_ri, 0);
        __vector4 dst_ri_z = __vspltw(dst_c_ri, 2);
        splat_nx = __vmaddfp(splat_nx, splat_nx, vec_zero);
        __vector4 splat_ny = __vspltw(dst_at_3, 1);
        __vector4 splat_nz = __vspltw(dst_at_3, 2);
        __vector4 dot_c_ri = __vnmsubfp(dst_ri_x, dst_ri_x, __lvx(OneHalf, 0));
        splat_ny = __vmaddfp(splat_ny, splat_ny, splat_nx);
        __vector4 nrm_at_3 = __vmaddfp(splat_nz, splat_nz, splat_ny);
        __vector4 tmp_at_1 = __vnmsubfp(dst_c_ri, dst_ri_z, __lvx(Identity_R2, 0));
        __vector4 dst_at_2 = __vnmsubfp(dst_c_ri, dst_ri_x, __lvx(Identity_R0, 0));
        __vector4 dst_at_1 = __vxor(tmp_at_1, __lvx(NegativeZero, 0));
        __vector4 nrm_at_1 = __vspltw(tmp_at_1, 2);
        __vector4 nrm_at_2 = __vspltw(dst_at_2, 0);
        __vector4 flag_nrm = __vcmpgefp(dot_c_ri, __lvx(NegativeZero, 0));
        __vector4 test_nrm = __vcmpgefp(nrm_at_3, __lvx(Tolerance_Normal, 0));
        __vector4 dst_c_at = __vsel(__vsel(dst_at_1, dst_at_2, flag_nrm), dst_at_3, test_nrm);
        __vector4 nrm_c_at = __vsel(__vsel(nrm_at_1, nrm_at_2, flag_nrm), nrm_at_3, test_nrm);

        __vector4 estimate = __vrsqrtefp(nrm_c_at);
        __vector4 cross_a1 = __vperm(dst_c_at, dst_c_at, __lvx(Swizzle_YZXW, 0));
        __vector4 cross_a2 = __vperm(dst_c_at, dst_c_at, __lvx(Swizzle_ZXYW, 0));
        __vector4 dst_c_up = __vnmsubfp(cross_a2, cnorm_c1, __vmaddfp(cross_a1, cnorm_c2, vec_zero));
        dst_c_at = __vmaddfp(dst_c_at, estimate, vec_zero);
        dst_c_up = __vmaddfp(dst_c_up, estimate, vec_zero);

        contact[2] = __vsel(contact[2], dst_c_ri, __lvx(Select_1110, 0));
        contact[3] = __vsel(contact[3], dst_c_up, __lvx(Select_1110, 0));
        contact[4] = __vsel(contact[4], dst_c_at, __lvx(Select_1110, 0));
        contact[5] = __vsel(contact[5], ctx_dspl, __lvx(Select_1110, 0));
        contact[2].v[3] = restitution;
        contact[3].v[3] = staticFriction;
        contact[4].v[3] = dynamicFriction;
        contact[5].u[3] = tag;

        contact[6]  = rbody_a[1];    // mCom
        contact[7]  = rbody_b[1];
        contact[8]  = rbody_a[7];    // mIfull
        contact[9]  = rbody_b[7];
        contact[10] = rbody_a[8];    // mIsplt
        contact[11] = rbody_b[8];
        contact[12] = rbody_a[9];    // mForce
        contact[13] = rbody_b[9];
        contact[14] = rbody_a[10];   // mTorque
        contact[15] = rbody_b[10];
    }

    // DWARF contactmethods.h:900, the 5-argument form: it hands the record's own friction, restitution and tag on, so they outlive
    // the clear (PS3 contactmethods.h:909 and :146; ARTIST reads them at 0x828A3708..0x828A3718, before the dcbz128).
    __forceinline void GenerateFromCollision(RigidBody* ba, RigidBody* bb, const rw::math::vpu::Vector3& posa,
                                             const rw::math::vpu::Vector3& posb, const rw::math::vpu::Vector3& normal)
    {
        GenerateFromCollision(ba, bb, posa, posb, normal, GetStaticFriction(), GetDynamicFriction(), GetRestitution(), GetTag());
    }

};

// ---- the layout pins -- console offsets, X360-attested at the cited stores ----------------
CGS_STATIC_ASSERT((offsetof(Contact, mPosA)    == 0x00), "mPosA @+0x00    (drain stvx event row)");
CGS_STATIC_ASSERT((offsetof(Contact, mBodyA)   == 0x0C), "mBodyA @+0x0C   (batch vsel w-lane mint)");
CGS_STATIC_ASSERT((offsetof(Contact, mPosB)    == 0x10), "mPosB @+0x10");
CGS_STATIC_ASSERT((offsetof(Contact, mBodyB)   == 0x1C), "mBodyB @+0x1C");
CGS_STATIC_ASSERT((offsetof(Contact, mRi)      == 0x20), "mRi @+0x20      (the normal)");
CGS_STATIC_ASSERT((offsetof(Contact, mRes)     == 0x2C), "mRes @+0x2C     (drain stfs e+0x48)");
CGS_STATIC_ASSERT((offsetof(Contact, mUp)      == 0x30), "mUp @+0x30");
CGS_STATIC_ASSERT((offsetof(Contact, mMus)     == 0x3C), "mMus @+0x3C     (drain stfs e+0x40)");
CGS_STATIC_ASSERT((offsetof(Contact, mAt)      == 0x40), "mAt @+0x40");
CGS_STATIC_ASSERT((offsetof(Contact, mMud)     == 0x4C), "mMud @+0x4C     (drain stfs e+0x44)");
CGS_STATIC_ASSERT((offsetof(Contact, mVel)     == 0x50), "mVel @+0x50");
CGS_STATIC_ASSERT((offsetof(Contact, mTag)     == 0x5C), "mTag @+0x5C     (drain stw loop index)");
CGS_STATIC_ASSERT((offsetof(Contact, mComA)    == 0x60), "snapshot comA @+0x60   (body +0x10 row)");
CGS_STATIC_ASSERT((offsetof(Contact, mIdA)     == 0x6C), "snapshot idA @+0x6C    (console mCom.w)");
CGS_STATIC_ASSERT((offsetof(Contact, mComB)    == 0x70), "snapshot comB @+0x70");
CGS_STATIC_ASSERT((offsetof(Contact, mIdB)     == 0x7C), "snapshot idB @+0x7C");
CGS_STATIC_ASSERT((offsetof(Contact, mIfullA)  == 0x80), "snapshot IfullA @+0x80 (body +0x70 row)");
CGS_STATIC_ASSERT((offsetof(Contact, mInvmA)   == 0x8C), "snapshot invmA @+0x8C  (console mIfull.w)");
CGS_STATIC_ASSERT((offsetof(Contact, mIfullB)  == 0x90), "snapshot IfullB @+0x90");
CGS_STATIC_ASSERT((offsetof(Contact, mInvmB)   == 0x9C), "snapshot invmB @+0x9C");
CGS_STATIC_ASSERT((offsetof(Contact, mIspltA)  == 0xA0), "snapshot IspltA @+0xA0 (body +0x80 row)");
CGS_STATIC_ASSERT((offsetof(Contact, mStateA)  == 0xAC), "snapshot stateA @+0xAC (the batch's ACTIVE-test lane)");
CGS_STATIC_ASSERT((offsetof(Contact, mIspltB)  == 0xB0), "snapshot IspltB @+0xB0");
CGS_STATIC_ASSERT((offsetof(Contact, mStateB)  == 0xBC), "snapshot stateB @+0xBC");
CGS_STATIC_ASSERT((offsetof(Contact, mForceA)  == 0xC0), "snapshot forceA @+0xC0 (body +0x90 row)");
CGS_STATIC_ASSERT((offsetof(Contact, mKineA)   == 0xCC), "snapshot kineA @+0xCC  (console mForce.w)");
CGS_STATIC_ASSERT((offsetof(Contact, mForceB)  == 0xD0), "snapshot forceB @+0xD0");
CGS_STATIC_ASSERT((offsetof(Contact, mKineB)   == 0xDC), "snapshot kineB @+0xDC");
CGS_STATIC_ASSERT((offsetof(Contact, mTorqueA) == 0xE0), "snapshot torqueA @+0xE0 (body +0xA0 row)");
CGS_STATIC_ASSERT((offsetof(Contact, mCoolA)   == 0xEC), "snapshot coolA @+0xEC  (console mTorque.w)");
CGS_STATIC_ASSERT((offsetof(Contact, mTorqueB) == 0xF0), "snapshot torqueB @+0xF0");
CGS_STATIC_ASSERT((offsetof(Contact, mCoolB)   == 0xFC), "snapshot coolB @+0xFC");
CGS_STATIC_ASSERT((offsetof(Contact, mpBodyA) == 0x0C && offsetof(Contact, mpBodyB) == 0x1C),
                  "ARTIST drain pointer lanes");
CGS_STATIC_ASSERT((sizeof(Contact) == 0x100), "ARTIST contact stride");

// =====================================================================================
// rw::physics::ContactJacobian -- THE SAME 256 BYTES AFTER ContactBatchBuild @0x82BC14C0
// HAS REWRITTEN THEM IN PLACE. The console reuses the storage with entirely different row
// meanings; this overlay names the post-batch lanes so Anubis/Horus and SpyContactJacobians
// can access them BY NAME. ContactBatchBuild reads every drain field it needs into locals,
// then writes every member below (write-cover verified against the X360 store map).
//
// SLOT MAP -- every offset X360-attested (batch stores; Anubis @0x82BC11C0 loads; spy
// @0x82BC4138 loads). XB1's slots DIFFER (its up row is +0x80 where X360's is +0xA0, etc.)
// and none are imported:
//   +0x00 {rA.xyz,  mBodyA = snapshot mIdA (vsel mint)}      +0x10 {rB.xyz, mBodyB}
//   +0x20 {Jx.xyz,  mFlags = (stateA|stateB) & SPY_BODY}     Jx/Jy/Jz = the x/y/z
//   +0x30 {Jy.xyz,  mMus (drain +0x3C, PRESERVED)}           components of the n/up/at
//   +0x40 {Jz.xyz,  mMud (drain +0x4C, PRESERVED)}           triple, each lane pre-divided
//                                                            by its effective mass
//   +0x50 {mLambda.xyz, mLambdaPos}  impulse accumulators, ZEROED by the batch; lanes =
//                                    {normal, tangent1, tangent2, positional-normal}
//   +0x60 {mBias.xyz, mBiasPos}      pre-divided bias impulses; w = penetration/dn
//   +0x70 {n.xyz,   RigidBody* A}                         the contact frame rows
//   +0x80 {TnA.xyz, mInvmA (0 unless A ACTIVE)}              T** = I^-1.(r x frame-row),
//   +0x90 {TnB.xyz, mInvmB}                                  zero rows for non-ACTIVE
//   +0xA0 {up.xyz,  RigidBody* B}                         bodies (the console's
//   +0xB0 {TupA.xyz, dead}                                   branchless vsel masking; XB1
//   +0xC0 {TupB.xyz, dead}                                   branches and SWAPS instead --
//   +0xD0 {at.xyz,  mTag (drain +0x5C, preserved)}           same fixed point)
//   +0xE0 {TatA.xyz, dead}
//   +0xF0 {TatB.xyz, dead}
// =====================================================================================
struct CGS_ALIGN(16) ContactJacobian
{
    typedef Contact::Vector3U_32 Vector3U_32;

    Vector3U_32 mRA;        // +0x00  posA - comA
    s32         mBodyA;     // +0x0C  reaction-force block index (= drain mIdA)
    Vector3U_32 mRB;        // +0x10
    s32         mBodyB;     // +0x1C
    Vector3U_32 mJx;        // +0x20  {n.x/dn, up.x/dup, at.x/dat}
    u32         mFlags;     // +0x2C  (stateA|stateB) & SPY_BODY -- the spy's gate
    Vector3U_32 mJy;        // +0x30  {n.y/dn, up.y/dup, at.y/dat}
    f32         mMus;       // +0x3C  static friction, preserved from the drain record
    Vector3U_32 mJz;        // +0x40
    f32         mMud;       // +0x4C  dynamic friction, preserved
    Vector3U_32 mLambda;    // +0x50  {normal, tangent1, tangent2} accumulated impulses
    f32         mLambdaPos; // +0x5C  positional (split) normal impulse accumulator
    Vector3U_32 mBias;      // +0x60  pre-divided bias impulses (restitution folded into .x)
    f32         mBiasPos;   // +0x6C  penetration / dn
    Vector3U_32 mRi;        // +0x70  the contact normal
    union { f32 mDeadA; RigidBody* mpBodyA; }; // +0x7C relocated body A
    Vector3U_32 mTnA;       // +0x80  I_A^-1 . (rA x n)
    f32         mInvmA;     // +0x8C  bodyA inverse mass (0 unless ACTIVE)
    Vector3U_32 mTnB;       // +0x90
    f32         mInvmB;     // +0x9C
    Vector3U_32 mUp;        // +0xA0  frame row 1
    union { f32 mDeadB; RigidBody* mpBodyB; }; // +0xAC relocated body B
    Vector3U_32 mTupA;      // +0xB0  I_A^-1 . (rA x up)
    f32         mDead0;     // +0xBC
    Vector3U_32 mTupB;      // +0xC0
    f32         mDead1;     // +0xCC
    Vector3U_32 mAt;        // +0xD0  frame row 2
    u32         mTag;       // +0xDC  preserved drain mTag (the spy emits it)
    Vector3U_32 mTatA;      // +0xE0  I_A^-1 . (rA x at)
    f32         mDead2;     // +0xEC
    Vector3U_32 mTatB;      // +0xF0
    f32         mDead3;     // +0xFC
};

CGS_STATIC_ASSERT((offsetof(ContactJacobian, mpBodyA) == 0x7C &&
                   offsetof(ContactJacobian, mpBodyB) == 0xAC), "ARTIST Jacobian pointer lanes");
CGS_STATIC_ASSERT((sizeof(ContactJacobian) == sizeof(Contact)),
              "the batch rewrites the record IN PLACE -- the overlay must cover it exactly");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mBodyA)   == 0x0C), "post-batch idA @+0x0C");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mFlags)   == 0x2C), "flags @+0x2C (spy `lwz 0x2C` + `& 8`)");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mMus)     == 0x3C), "mus preserved @+0x3C (Anubis vspltw)");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mMud)     == 0x4C), "mud preserved @+0x4C");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mLambda)  == 0x50), "L accumulator row @+0x50");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mBias)    == 0x60), "bias row @+0x60");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mRi)      == 0x70), "normal @+0x70 (spy row 0)");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mInvmA)   == 0x8C), "invmA @+0x8C (spy midpoint weight)");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mInvmB)   == 0x9C), "invmB @+0x9C");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mAt)      == 0xD0), "at @+0xD0 (spy row 2)");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mTag)     == 0xDC), "tag @+0xDC (spy emit +0x68)");
CGS_STATIC_ASSERT((offsetof(ContactJacobian, mpBodyA) == offsetof(Contact, mpBodyA) + 0x70),
                  "ARTIST batch relocates body A from position to normal w lane");


} // namespace physics
} // namespace rw

#include "rw/physics/simulation.h"   // rw::physics::Simulation (GetFreeContact)
