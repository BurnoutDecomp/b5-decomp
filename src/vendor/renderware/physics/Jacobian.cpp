#include "vendor/renderware/physics/Jacobian.hpp"
#include "rw/physics/simulation.h"
#include "rw/physics/contact.h"                     // Contact + the ContactJacobian overlay
#include "vendor/renderware/physics/JacobianMath.hpp"
#include "vendor/renderware/physics/Joint.hpp"
#include "vendor/renderware/physics/Drive.hpp"

// ===========================================================================
// rw::physics jacobian bucket -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   Jacobian_RQD::Create      @ 0x82BC0FA8
//   DriveJacobian::GetMatIBT  @ 0x82BC1128
//
// Both are pure scalar (Create is fmuls/fadds/fsubs, GetMatIBT is lfs/stfs plus three
// 16-byte stores), so both transcribe store-for-store as portable float maths.
// ===========================================================================

namespace rw
{
namespace physics
{

// ---------------------------------------------------------------------------
// Jacobian_RQD::Create @ 0x82BC0FA8
//
// Each of the 16 output stores is one sum of four products, in the asm's store order and operand order. Inputs:
//   lpA (r4): a0..a3 = lfs 0/4/8/0xC(r4)      -- qA'
//   lpB (r5): b0..b3 = lfs 0/4/8/0xC(r5)      -- qB'
// Output mData[i] is the store at byte offset 4*i.
//
// ⚠️ +0x2C and +0x38 are NEAR-MIRRORS: the same four products with the opposite sign on the
// (b*a) pair. X360 emits two separate subtractions in opposite order (0x82BC1024
// `fsubs f22,f29,f1` vs 0x82BC10B4 `fsubs f29,f1,f29`). Do not copy one line to the other.
//
// ⚠️ BurnoutPR's `return a3` is a Hex-Rays artefact (a3 was live in eax). X360 never
// reassigns r3, so the function returns the destination.
// ---------------------------------------------------------------------------
Jacobian_RQD* Jacobian_RQD::Create(const rw::math::vpu::Quaternion* lpA,
                                   const rw::math::vpu::Quaternion* lpB)
{
    const f32 a0 = lpA->mV.v[0], a1 = lpA->mV.v[1], a2 = lpA->mV.v[2], a3 = lpA->mV.v[3];
    const f32 b0 = lpB->mV.v[0], b1 = lpB->mV.v[1], b2 = lpB->mV.v[2], b3 = lpB->mV.v[3];

    mData[2] = b0 * a2 + b2 * a0 - b1 * a3 - b3 * a1;
    mData[3] = b0 * a3 - b3 * a0 + b1 * a2 - b2 * a1;
    mData[0] = b0 * a0 + b3 * a3 - b1 * a1 - b2 * a2;
    mData[4] = b1 * a0 + b0 * a1 - b2 * a3 - b3 * a2;
    mData[5] = b1 * a1 + b3 * a3 - b2 * a2 - b0 * a0;
    mData[7] = b1 * a3 - b3 * a1 + b2 * a0 - b0 * a2;
    mData[8] = b3 * a1 + b1 * a3 + b0 * a2 + b2 * a0;
    mData[10] = b2 * a2 + b3 * a3 - b0 * a0 - b1 * a1;
    mData[11] = b2 * a3 - b3 * a2 + b0 * a1 - b1 * a0;
    mData[12] = b3 * a0 - b0 * a3 + b1 * a2 - b2 * a1;
    mData[13] = b3 * a1 - b1 * a3 + b2 * a0 - b0 * a2;
    mData[1] = b3 * a2 + b2 * a3 + b1 * a0 + b0 * a1;
    mData[6] = b2 * a1 + b1 * a2 + b3 * a0 + b0 * a3;
    mData[9] = b2 * a1 + b1 * a2 - b0 * a3 - b3 * a0;
    mData[14] = b3 * a2 - b2 * a3 + b0 * a1 - b1 * a0;
    mData[15] = b2 * a2 + b1 * a1 + b0 * a0 + b3 * a3;

    return this;
}

// ---------------------------------------------------------------------------
// DriveJacobian::GetMatIBT @ 0x82BC1128   (38 instructions, all read this wave)
//
// Gathers the nine MatIBT scalar lanes into a 3x3 matrix held as three 16-byte rows:
//     MatIBT[i][j] = *(jac + 0xDC + i*0x40 + j*0x10)
// i.e. row i reads +0xDC/+0xEC/+0xFC, then +0x11C/+0x12C/+0x13C, then +0x15C/+0x16C/+0x17C
// -- which are the `.w` lanes of record rows {13,14,15}, {17,18,19}, {21,22,23}.
//
// The destination's w lane is explicitly zeroed (`li r11,0` plus three `stw`) BEFORE the
// three `stvx128`, so the rows go out as (x, y, z, 0).
// ---------------------------------------------------------------------------
rw::math::vpu::Matrix33* DriveJacobian::GetMatIBT(rw::math::vpu::Matrix33* lpDst,
                                                  const Jacobian* lpJac)
{
    // The three rows are constructor arguments, so the last is built first (0x82BC1128 reads +0x15C first).
    *lpDst = rw::math::vpu::Matrix33(
        rw::math::vpu::Vector3(lpJac->mRows[13].mV.v[3], lpJac->mRows[14].mV.v[3], lpJac->mRows[15].mV.v[3]),
        rw::math::vpu::Vector3(lpJac->mRows[17].mV.v[3], lpJac->mRows[18].mV.v[3], lpJac->mRows[19].mV.v[3]),
        rw::math::vpu::Vector3(lpJac->mRows[21].mV.v[3], lpJac->mRows[22].mV.v[3], lpJac->mRows[23].mV.v[3]));
    return lpDst;
}

// The contact batch and the four pipelines follow this file's functions in ARTIST (Jacobian_RQD::Create 0x82BC0FA8, GetMatIBT
// 0x82BC1128, Anubis 0x82BC11C0, ContactBatchBuild 0x82BC14C0, Horus 0x82BC1A20, Isis 0x82BC2218, Osiris 0x82BC2680), away
// from Simulation's own run (0x82BC5158..0x82BC6C7C): SimulationUpdate reloads r3 after the call (0x82BC6B74), as for a
// function of another object. No dump names the file they came from.
using namespace jacobian_detail;

namespace
{
    inline rw::math::vpu::Vector4* ReactionRows(u32 luAddress)
    {
        return reinterpret_cast<rw::math::vpu::Vector4*>(luAddress);
    }

    // The permute controls and vector constants of the solvers, one run of the image: 0x82181670 / 0x82181680 rotate the
    // first three lanes (zxy, yzx), 0x82181760 gathers {a.w, b.w, c.w, c.w} after a merge of a and b, 0x82181660 selects
    // the first three lanes.
    const CGS_ALIGN(16) u32 KAU_SELECT_XYZ[4]  = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0x00000000u};   // 0x82181660
    const CGS_ALIGN(16) u32 KAU_PERMUTE_ZXY[4] = {0x08090A0Bu, 0x00010203u, 0x04050607u, 0x0C0D0E0Fu};   // 0x82181670
    const CGS_ALIGN(16) u32 KAU_PERMUTE_YZX[4] = {0x04050607u, 0x08090A0Bu, 0x00010203u, 0x0C0D0E0Fu};   // 0x82181680
    const CGS_ALIGN(16) u32 KAU_GATHER_W[4]    = {0x08090A0Bu, 0x0C0D0E0Fu, 0x1C1D1E1Fu, 0x1C1D1E1Fu};   // 0x82181760

    // ---------------------------------------------------------------------------------
    // One CONTACT record, one iteration -- the per-record body of Anubis_Pipeline
    // @0x82BC11C0 (and Horus's contact segment 0x82BC1B48..0x82BC1D58, fused copy).
    // Lane-verified against the X360 asm; algorithm cross-read on XB1 sub_1409ADBF0.
    // ---------------------------------------------------------------------------------
    inline __vector4 ContactMotion(__vector4 linear, __vector4 angular, __vector4 radius)
    {
        const __vector4 first = __vmaddfp(__vpermwi(angular, 0x63), __vpermwi(radius, 0x87), linear);
        return __vnmsubfp(__vpermwi(angular, 0x87), __vpermwi(radius, 0x63), first);
    }

    inline void SolveContactRecord(rw::physics::ContactJacobian& lrJ, void* lpRFStack)
    {
        rw::math::vpu::Vector4* const lpA = ReactionRows(lrJ.mBodyA);
        rw::math::vpu::Vector4* const lpB = ReactionRows(lrJ.mBodyB);
        // ARTIST 0x82BC1294..1418. Four-lane controls retain the positional
        // update in W and carry the packed metadata exactly as the loads do.
        static const CGS_ALIGN(16) u32 kJ[4] = {0x00010203,0x04050607,0x08090A0B,0x00010203};
        static const CGS_ALIGN(16) u32 kX[4] = {0x00010203,0x00010203,0x00010203,0x10111213};
        static const CGS_ALIGN(16) u32 kY[4] = {0x04050607,0x04050607,0x04050607,0x14151617};
        static const CGS_ALIGN(16) u32 kZ[4] = {0x08090A0B,0x08090A0B,0x08090A0B,0x18191A1B};
        static const CGS_ALIGN(16) u32 kFriction[4] = {0x10111213,0x00010203,0x00010203,0x10111213};
        static const CGS_ALIGN(16) u32 kCorner[4] = {0x7F7FFFFF,0,0,0x7F7FFFFF};
        const __vector4 zero = __vspltisw(0);
        const __vector4 ra = __lvx(&lrJ.mRA, 0), rb = __lvx(&lrJ.mRB, 0);
        const __vector4 a0 = lpA[0].mV, a1 = lpA[1].mV, a2 = lpA[2].mV, a3 = lpA[3].mV;
        const __vector4 b0 = lpB[0].mV, b1 = lpB[1].mV, b2 = lpB[2].mV, b3 = lpB[3].mV;
        const __vector4 pos = __vsubfp(ContactMotion(b1,b3,rb), ContactMotion(a1,a3,ra));
        const __vector4 vel = __vsubfp(ContactMotion(b0,b2,rb), ContactMotion(a0,a2,ra));
        const __vector4 total = __vaddfp(vel, pos);
        const __vector4 lambda = __lvx(&lrJ.mLambda, 0);
        const __vector4 jx = __lvx(&lrJ.mJx, 0), jy = __lvx(&lrJ.mJy, 0), jz = __lvx(&lrJ.mJz, 0);
        const __vector4 jc = __lvx(kJ, 0);
        __vector4 raw = __vaddfp(lambda, __lvx(&lrJ.mBias, 0));
        raw = __vmaddfp(__vperm(jx,jx,jc), __vperm(total,pos,__lvx(kX,0)), raw);
        raw = __vmaddfp(__vperm(jy,jy,jc), __vperm(total,pos,__lvx(kY,0)), raw);
        raw = __vmaddfp(__vperm(jz,jz,jc), __vperm(total,pos,__lvx(kZ,0)), raw);
        const __vector4 center = __vperm(lambda,zero,__lvx(kFriction,0));
        const __vector4 mus = __vspltw(jy,3), mud = __vspltw(jz,3);
        const __vector4 corner = __lvx(kCorner,0);
        const __vector4 minStatic = __vnmsubfp(mus,center,zero);
        const __vector4 maxStatic = __vmaddfp(mus,center,corner);
        const __vector4 minDynamic = __vnmsubfp(mud,center,zero);
        const __vector4 maxDynamic = __vmaddfp(mud,center,corner);
        const __vector4 lower = __vsel(minDynamic,raw,__vcmpgefp(raw,minStatic));
        const __vector4 next = __vsel(maxDynamic,lower,__vcmpgefp(maxStatic,raw));
        const __vector4 delta = __vsubfp(next,lambda);
        __stvx(next, &lrJ.mLambda, 0);

        // 0x82BC141C..14AC: all eight RF rows are full-lane stores.
        const __vector4 dx = __vspltw(delta,0), dy = __vspltw(delta,1);
        const __vector4 dz = __vspltw(delta,2), dp = __vspltw(delta,3);
        const __vector4 n = __lvx(&lrJ.mRi,0), up = __lvx(&lrJ.mUp,0), at = __lvx(&lrJ.mAt,0);
        const __vector4 tnA = __lvx(&lrJ.mTnA,0), tnB = __lvx(&lrJ.mTnB,0);
        const __vector4 tuA = __lvx(&lrJ.mTupA,0), tuB = __lvx(&lrJ.mTupB,0);
        const __vector4 taA = __lvx(&lrJ.mTatA,0), taB = __lvx(&lrJ.mTatB,0);
        __vector4 world = __vmaddfp(n,dx,zero);
        world = __vmaddfp(up,dy,world);
        world = __vmaddfp(at,dz,world);
        const __vector4 worldPos = __vmaddfp(n,dp,zero);
        __vector4 angA = __vmaddfp(tnA,dx,a2);
        angA = __vmaddfp(tuA,dy,angA);
        angA = __vmaddfp(taA,dz,angA);
        __vector4 angB = __vnmsubfp(tnB,dx,b2);
        angB = __vnmsubfp(tuB,dy,angB);
        angB = __vnmsubfp(taB,dz,angB);
        lpA[3].mV = __vmaddfp(tnA,dp,a3);
        lpB[3].mV = __vnmsubfp(tnB,dp,b3);
        lpB[2].mV = angB;
        lpA[2].mV = angA;
        lpB[1].mV = __vnmsubfp(worldPos,__vspltw(tnB,3),b1);
        lpB[0].mV = __vnmsubfp(world,__vspltw(tnB,3),b0);
        lpA[1].mV = __vmaddfp(worldPos,__vspltw(tnA,3),a1);
        lpA[0].mV = __vmaddfp(world,__vspltw(tnA,3),a0);
    }

    // The record solvers are force-inlined: ARTIST has no copy of them, although this library is built for size and each
    // body stands in two pipelines (0x82BC26DC / 0x82BC1D88 and 0x82BC227C / 0x82BC1FD8).
    //
    // The impulse deltas of a joint or drive record onto the two bodies' blocks (rows 12..23 have the same meaning in
    // both builders):
    //     A0 += invmA * (row12*dL.x + row16*dL.y + row20*dL.z)      (invm in 16.w / 20.w)
    //     B0 -= invmB * (the same world impulse)
    //     A2 += row13*dL.x + row17*dL.y + row21*dL.z                (I_A^-1.(rA x L_i))
    //         + row14*dA.x + row18*dA.y + row22*dA.z                (I_A^-1.axis_i)
    //     B2 -= row15*dL.x + row19*dL.y + row23*dL.z                (I_B^-1.(rB x L_i))
    //         + {13.w,14.w,15.w}*dA.x + {17..19.w}*dA.y + {21..23.w}*dA.z
    // ARTIST 0x82BC281C..0x82BC2938 touches the next record first.
    __forceinline void ApplyJacobianDeltas(rw::physics::Jacobian* lpJ,
                                           rw::math::vpu::Vector4* lpA, rw::math::vpu::Vector4* lpB,
                                           __vector4 lA0, __vector4 lB0, __vector4 lA2, __vector4 lB2,
                                           __vector4 lDLin, __vector4 lDAng, __vector4 lZero, __vector4 lGather)
    {
        __dcbt(0x180, lpJ);
        __dcbt(0x200, lpJ);
        __dcbt(0x280, lpJ);

        const __vector4 lRow12 = __lvx(lpJ, 0xC0), lRow13 = __lvx(lpJ, 0xD0), lRow14 = __lvx(lpJ, 0xE0), lRow15 = __lvx(lpJ, 0xF0);
        const __vector4 lRow16 = __lvx(lpJ, 0x100), lRow17 = __lvx(lpJ, 0x110), lRow18 = __lvx(lpJ, 0x120), lRow19 = __lvx(lpJ, 0x130);
        const __vector4 lRow20 = __lvx(lpJ, 0x140), lRow21 = __lvx(lpJ, 0x150), lRow22 = __lvx(lpJ, 0x160), lRow23 = __lvx(lpJ, 0x170);
        const __vector4 lLinX = __vspltw(lDLin, 0), lLinY = __vspltw(lDLin, 1), lLinZ = __vspltw(lDLin, 2);
        const __vector4 lAngX = __vspltw(lDAng, 0), lAngY = __vspltw(lDAng, 1), lAngZ = __vspltw(lDAng, 2);

        __vector4 lWorld = __vmaddfp(lRow12, lLinX, lZero);
        lWorld = __vmaddfp(lRow16, lLinY, lWorld);
        lWorld = __vmaddfp(lRow20, lLinZ, lWorld);
        __stvx(__vmaddfp(lWorld, __vspltw(lRow16, 3), lA0), &lpA[0], 0);
        __stvx(__vnmsubfp(lWorld, __vspltw(lRow20, 3), lB0), &lpB[0], 0);

        __vector4 lLinA = __vmaddfp(lRow13, lLinX, lA2);
        lLinA = __vmaddfp(lRow17, lLinY, lLinA);
        lLinA = __vmaddfp(lRow21, lLinZ, lLinA);
        __vector4 lAngA = __vmaddfp(lRow14, lAngX, lZero);
        lAngA = __vmaddfp(lRow18, lAngY, lAngA);
        lAngA = __vmaddfp(lRow22, lAngZ, lAngA);
        __stvx(__vaddfp(lLinA, lAngA), &lpA[2], 0);

        __vector4 lLinB = __vnmsubfp(lRow15, lLinX, lB2);
        lLinB = __vnmsubfp(lRow19, lLinY, lLinB);
        lLinB = __vnmsubfp(lRow23, lLinZ, lLinB);
        __vector4 lAngB = __vnmsubfp(__vperm(__vmrglw(lRow13, lRow14), lRow15, lGather), lAngX, lZero);
        lAngB = __vnmsubfp(__vperm(__vmrglw(lRow17, lRow18), lRow19, lGather), lAngY, lAngB);
        lAngB = __vnmsubfp(__vperm(__vmrglw(lRow21, lRow22), lRow23, lGather), lAngZ, lAngB);
        __stvx(__vaddfp(lLinB, lAngB), &lpB[2], 0);
    }

    // ---------------------------------------------------------------------------------
    // One JOINT jacobian, one iteration -- the per-record body of Osiris_Pipeline
    // @0x82BC2680 (and Horus's joint segment 0x82BC1D88..0x82BC1FAC).
    //
    // THE PROJECTION IS A BOX-SHRINK, NOT A CLAMP:  new = max(x+lo,0) + min(x+hi,0)
    // (0x82BC27D8..0x82BC2814). With the limit windows JointJacobian::Build packs, that one
    // formula covers every joint type: FREE rows have (lo,hi) = (-FLT_MAX,+FLT_MAX) and the
    // impulse is driven to 0; LOCKED rows have lo == hi == the error and become equality
    // constraints; CONE's one-sided lo gives a unilateral row. The new row is read from the
    // bodies' velocity impulses (rows 0 and 2 of the two reaction-force blocks), relative
    // velocity B minus A, through the pre-divided rows 4..9.
    // ---------------------------------------------------------------------------------
    __forceinline void SolveJointRecord(rw::physics::Jacobian* lpJ, __vector4 lZXY, __vector4 lYZX, __vector4 lGather)
    {
        const __vector4 lZero = __vspltisw(0);
        rw::math::vpu::Vector4* const lpA = ReactionRows(lpJ->mRows[0].mV.u[3]);
        rw::math::vpu::Vector4* const lpB = ReactionRows(lpJ->mRows[1].mV.u[3]);
        __dcbt(0, lpA);
        __dcbt(0, lpB);

        const __vector4 lRA = __lvx(lpJ, 0x0), lRB = __lvx(lpJ, 0x10);
        const __vector4 lA0 = __lvx(&lpA[0], 0), lB0 = __lvx(&lpB[0], 0);
        const __vector4 lA2 = __lvx(&lpA[2], 0), lB2 = __lvx(&lpB[2], 0);
        __vector4 lVelA = __vmaddfp(__vperm(lA2, lA2, lYZX), __vperm(lRA, lRA, lZXY), lA0);
        __vector4 lVelB = __vmaddfp(__vperm(lB2, lB2, lYZX), __vperm(lRB, lRB, lZXY), lB0);
        lVelA = __vnmsubfp(__vperm(lA2, lA2, lZXY), __vperm(lRA, lRA, lYZX), lVelA);
        lVelB = __vnmsubfp(__vperm(lB2, lB2, lZXY), __vperm(lRB, lRB, lYZX), lVelB);
        const __vector4 lVel = __vsubfp(lVelB, lVelA);
        const __vector4 lOmega = __vsubfp(lB2, lA2);

        const __vector4 lRow4 = __lvx(lpJ, 0x40), lRow5 = __lvx(lpJ, 0x50), lRow6 = __lvx(lpJ, 0x60), lRow7 = __lvx(lpJ, 0x70);
        const __vector4 lRow8 = __lvx(lpJ, 0x80), lRow9 = __lvx(lpJ, 0x90), lRow10 = __lvx(lpJ, 0xA0), lRow11 = __lvx(lpJ, 0xB0);
        const __vector4 lOldLin = __lvx(&lpJ->mRows[2], 0), lOldAng = __lvx(&lpJ->mRows[3], 0);
        __vector4 lLin = __vmaddfp(lRow4, __vspltw(lVel, 0), lOldLin);
        lLin = __vmaddfp(lRow6, __vspltw(lVel, 1), lLin);
        lLin = __vmaddfp(lRow8, __vspltw(lVel, 2), lLin);
        __vector4 lAng = __vmaddfp(lRow5, __vspltw(lOmega, 0), lOldAng);
        lAng = __vmaddfp(lRow7, __vspltw(lOmega, 1), lAng);
        lAng = __vmaddfp(lRow9, __vspltw(lOmega, 2), lAng);

        const __vector4 lAngLo = __vperm(__vmrglw(lRow6, lRow7), lRow10, lGather);
        const __vector4 lAngHi = __vperm(__vmrglw(lRow8, lRow9), lRow11, lGather);
        lLin = __vaddfp(__vmaxfp(__vaddfp(lRow10, lLin), lZero), __vminfp(__vaddfp(lRow11, lLin), lZero));
        lAng = __vaddfp(__vmaxfp(__vaddfp(lAngLo, lAng), lZero), __vminfp(__vaddfp(lAngHi, lAng), lZero));
        __stvx(lLin, &lpJ->mRows[2], 0);
        __stvx(lAng, &lpJ->mRows[3], 0);

        ApplyJacobianDeltas(lpJ, lpA, lpB, lA0, lB0, lA2, lB2, __vsubfp(lLin, lOldLin), __vsubfp(lAng, lOldAng), lZero, lGather);
    }

    // ---------------------------------------------------------------------------------
    // One DRIVE jacobian, one iteration -- the per-record body of Isis_Pipeline
    // @0x82BC2218 (and Horus's drive segment 0x82BC1FD8..0x82BC2208).
    //
    // The drive is a leaky-accumulator servo:  new = clamp((L + J.v)*gain + bias, +/-clamp)
    // with gain = the builder's acceleration gain (row 2.w linear / row 3.w angular --
    // 1.0 for NO/HARD drives, <1 for SOFT), bias = the pre-divided impulse rows 10/11, and
    // the symmetric clamp triples {6C,7C,AC} / {8C,9C,BC} = mStrength*h^2. The stores
    // preserve w (0x82BC23C0 / 0x82BC23C4 after a select): the gains live there.
    // ---------------------------------------------------------------------------------
    __forceinline void SolveDriveRecord(rw::physics::Jacobian* lpJ, __vector4 lZXY, __vector4 lYZX, __vector4 lGather, __vector4 lSelectXYZ)
    {
        const __vector4 lZero = __vspltisw(0);
        rw::math::vpu::Vector4* const lpA = ReactionRows(lpJ->mRows[0].mV.u[3]);
        rw::math::vpu::Vector4* const lpB = ReactionRows(lpJ->mRows[1].mV.u[3]);
        __dcbt(0, lpA);
        __dcbt(0, lpB);

        const __vector4 lRA = __lvx(lpJ, 0x0), lRB = __lvx(lpJ, 0x10);
        const __vector4 lA0 = __lvx(&lpA[0], 0), lB0 = __lvx(&lpB[0], 0);
        const __vector4 lA2 = __lvx(&lpA[2], 0), lB2 = __lvx(&lpB[2], 0);
        __vector4 lVelA = __vmaddfp(__vperm(lA2, lA2, lYZX), __vperm(lRA, lRA, lZXY), lA0);
        __vector4 lVelB = __vmaddfp(__vperm(lB2, lB2, lYZX), __vperm(lRB, lRB, lZXY), lB0);
        lVelA = __vnmsubfp(__vperm(lA2, lA2, lZXY), __vperm(lRA, lRA, lYZX), lVelA);
        lVelB = __vnmsubfp(__vperm(lB2, lB2, lZXY), __vperm(lRB, lRB, lYZX), lVelB);
        const __vector4 lVel = __vsubfp(lVelB, lVelA);
        const __vector4 lOmega = __vsubfp(lB2, lA2);

        const __vector4 lRow4 = __lvx(lpJ, 0x40), lRow5 = __lvx(lpJ, 0x50), lRow6 = __lvx(lpJ, 0x60), lRow7 = __lvx(lpJ, 0x70);
        const __vector4 lRow8 = __lvx(lpJ, 0x80), lRow9 = __lvx(lpJ, 0x90), lRow10 = __lvx(lpJ, 0xA0), lRow11 = __lvx(lpJ, 0xB0);
        const __vector4 lOldLin = __lvx(&lpJ->mRows[2], 0), lOldAng = __lvx(&lpJ->mRows[3], 0);
        __vector4 lLin = __vmaddfp(lRow4, __vspltw(lVel, 0), lOldLin);
        lLin = __vmaddfp(lRow6, __vspltw(lVel, 1), lLin);
        lLin = __vmaddfp(lRow8, __vspltw(lVel, 2), lLin);
        __vector4 lAng = __vmaddfp(lRow5, __vspltw(lOmega, 0), lOldAng);
        lAng = __vmaddfp(lRow7, __vspltw(lOmega, 1), lAng);
        lAng = __vmaddfp(lRow9, __vspltw(lOmega, 2), lAng);
        lLin = __vmaddfp(lLin, __vspltw(lOldLin, 3), lRow10);
        lAng = __vmaddfp(lAng, __vspltw(lOldAng, 3), lRow11);

        const __vector4 lLinMax = __vperm(__vmrglw(lRow6, lRow7), lRow10, lGather);
        const __vector4 lAngMax = __vperm(__vmrglw(lRow8, lRow9), lRow11, lGather);
        lLin = __vmaxfp(__vminfp(lLin, lLinMax), __vsubfp(lZero, lLinMax));
        lAng = __vmaxfp(__vminfp(lAng, lAngMax), __vsubfp(lZero, lAngMax));
        // The deltas use the computed w lane; the stores keep the gain.
        __stvx(__vsel(lOldLin, lLin, lSelectXYZ), &lpJ->mRows[2], 0);
        __stvx(__vsel(lOldAng, lAng, lSelectXYZ), &lpJ->mRows[3], 0);

        ApplyJacobianDeltas(lpJ, lpA, lpB, lA0, lB0, lA2, lB2, __vsubfp(lLin, lOldLin), __vsubfp(lAng, lOldAng), lZero, lGather);
    }
} // anonymous namespace

// -------------------------------------------------------------------------------------
// Simulation::ContactBatchBuild @ 0x82BC14C0   (343 instructions, branchless VMX)
//
// Rewrite every drain-time Contact into the in-place ContactJacobian overlay (contact.h's
// slot map, verified against this function's store cover). Reads ONLY the record -- the
// drain snapshot rows carry everything, which is what the snapshot region exists for (XB1
// re-reads the LIVE bodies instead; same-tick values, divergence noted, X360 followed).
//
// ⚠️ THE CONSOLE'S EFFECTIVE-MASS RECIPROCAL IS A SINGLE UNREFINED `vrefp` (@0x82BC1970) --
// ~12-bit; the native transcription retains that estimate.
//
// THE RESTITUTION GATE (four cases, verified on BOTH oracles -- XB1's branch tree
// @0x1409AEC5D..0x1409AECAD == X360's vsel chain @0x82BC19EC..0x82BC1A04): with
// e = the normal-lane error, P = dot(n, posB-posA), bounce = -res*ts*dot(n, vel):
//     e <= bounce                 -> subtract nothing
//     e > bounce, P >= 0          -> e -= bounce
//     e > bounce, P < 0, bounce<0 -> e -= (P + bounce)
//     e > bounce, P < 0, bounce>=0-> subtract nothing
// (X360 compares the recip-scaled values -- same order, positive scale; equivalent.)
// -------------------------------------------------------------------------------------
void Simulation::ContactBatchBuild()
{
    // ARTIST 0x82BC14C0..1A14. The controls are the native big-endian
    // words at 0x82181650..16EF; the register transcription retains every
    // full-row load/store, packed W lane, active mask and unrefined vrefp.
    static const CGS_ALIGN(16) u32 kControl[10][4] = {
        {0xFFFFFFFFu, 0x00000000u, 0x00000000u, 0x00000000u},
        {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0x00000000u},
        {0x08090A0Bu, 0x00010203u, 0x04050607u, 0x0C0D0E0Fu},
        {0x04050607u, 0x08090A0Bu, 0x00010203u, 0x0C0D0E0Fu},
        {0x00010203u, 0x04050607u, 0x08090A0Bu, 0x00010203u},
        {0x08090A0Bu, 0x18191A1Bu, 0x10111213u, 0x0C0D0E0Fu},
        {0x04050607u, 0x14151617u, 0x18191A1Bu, 0x0C0D0E0Fu},
        {0x08090A0Bu, 0x0C0D0E0Fu, 0x14151617u, 0x10111213u},
        {0x00010203u, 0x04050607u, 0x18191A1Bu, 0x10111213u},
        {0x00010203u, 0x04050607u, 0x10111213u, 0x14151617u}
    };
    const __vector4 time = __vspltw(__lvlx(&m_TimeStep, 0), 0);
    Contact* lpC = static_cast<Contact*>(m_CJ_Stack);
    for (u32 i = 0; i < m_CT_Count; ++i, ++lpC)
    {
        Contact& lrC = *lpC;
        __vector4 v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31, v49, v50, v51, v52, v53, v54, v55, v56, v57, v58, v59, v60, v61, v62, v63;
        __vector4 stack_100, stack_110, stack_120, stack_50, stack_60, stack_70, stack_80, stack_90, stack_A0, stack_B0, stack_C0, stack_D0, stack_E0, stack_F0;
        v0 = __vspltisw(0); v18 = __vspltisw(4); v56 = __vspltisw(8);
        v55 = time; v54 = __vmulfp(time, time);
        v57 = __lvx(kControl[0], 0); v13 = __lvx(kControl[1], 0);
        v6 = __lvx(kControl[2], 0); v7 = __lvx(kControl[3], 0);
        v1 = __lvx(kControl[5], 0);
        stack_100 = __lvx(kControl[6], 0); stack_110 = __lvx(kControl[7], 0);
        stack_F0 = __lvx(kControl[8], 0); stack_120 = __lvx(kControl[9], 0);
        v29 = __lvx(&lrC.mPosA, 0); // 82BC1584
        v9 = __lvx(&lrC.mIspltA, 0); // 82BC158C
        v26 = __vspltw(v9, 3); // 82BC1594
        v20 = v9; // 82BC159C
        stack_90 = v1; // 82BC15A8
        v30 = __lvx(&lrC.mComB, 0); // 82BC15AC
        v28 = __lvx(&lrC.mPosB, 0); // 82BC15B4
        v31 = __lvx(&lrC.mComA, 0); // 82BC15BC
        v4 = __vsubfp(v28, v30); // 82BC15C0
        v5 = __vsubfp(v29, v31); // 82BC15C4
        v8 = __lvx(&lrC.mIspltB, 0); // 82BC15C8
        v11 = __lvx(&lrC.mRi, 0); // 82BC15CC
        v25 = __vspltw(v8, 3); // 82BC15D0
        v24 = __vsel(v29, v11, v13); // 82BC15D4
        v10 = __lvx(&lrC.mUp, 0); // 82BC15D8
        v23 = __vsel(v28, v10, v13); // 82BC15DC
        v19 = v8; // 82BC15E4
        v15 = __vor(v26, v25); // 82BC15EC
        v12 = __lvx(&lrC.mAt, 0); // 82BC15F0
        v26 = __vand(v26, v18); // 82BC15F4
        __stvx(v24, &lrC.mComB, 0); // 82BC15F8
        v25 = __vand(v25, v18); // 82BC15FC
        __stvx(v23, &lrC.mIspltA, 0); // 82BC1604
        v27 = __lvx(&lrC.mVel, 0); // 82BC160C
        v24 = __vcmpequw(v26, v18); // 82BC1614
        v8 = __vsel(v30, v4, v13); // 82BC161C
        v17 = __vperm(v12, v12, v6); // 82BC1620
        v9 = __vsel(v31, v5, v13); // 82BC1624
        v31 = __vperm(v5, v5, v7); // 82BC1628
        v23 = __vcmpequw(v25, v18); // 82BC162C
        v63 = __lvx(&lrC.mForceB, 0); // 82BC1630
        v22 = __vsel(v27, v12, v13); // 82BC1634
        v3 = __lvx(&lrC.mTorqueA, 0); // 82BC1638
        __stvx(v8, &lrC.mPosB, 0); // 82BC163C
        v30 = __vsel(v0, v20, v24); // 82BC1640
        __stvx(v9, &lrC.mPosA, 0); // 82BC1644
        v9 = __lvx(&lrC.mIfullA, 0); // 82BC164C
        v26 = __vsel(v0, v19, v23); // 82BC1650
        v8 = __lvx(&lrC.mIfullB, 0); // 82BC1654
        v9 = __vsel(v0, v9, v24); // 82BC1658
        v8 = __vsel(v0, v8, v23); // 82BC165C
        __stvx(v22, &lrC.mForceB, 0); // 82BC1660
        v2 = __lvx(&lrC.mTorqueB, 0); // 82BC1664
        v14 = __vperm(v3, v3, v6); // 82BC1668
        v25 = __vperm(v10, v10, v6); // 82BC166C
        stack_70 = v6; // 82BC1674
        v22 = __vperm(v9, v30, v1); // 82BC1678
        v21 = __vperm(v8, v26, v1); // 82BC167C
        v1 = stack_100; // 82BC1680
        v20 = __vperm(v9, v30, v1); // 82BC1688
        v30 = __vperm(v4, v4, v7); // 82BC168C
        v62 = __vperm(v2, v2, v6); // 82BC1690
        v5 = __vperm(v5, v5, v6); // 82BC1694
        v4 = __vperm(v4, v4, v6); // 82BC1698
        v1 = stack_100; // 82BC169C
        v19 = __vperm(v8, v26, v1); // 82BC16A4
        v26 = __vperm(v11, v11, v6); // 82BC16A8
        v53 = __vperm(v11, v11, v7); // 82BC16AC
        v6 = __lvx(&lrC.mForceA, 0); // 82BC16B0
        v14 = __vnmsubfp(v31, v14, v6); // 82BC16B4
        v61 = v30; // 82BC16B8
        v16 = __vmaddfp(v31, v26, v0); // 82BC16BC
        v60 = v25; // 82BC16C0
        stack_50 = v18; // 82BC16C8
        v58 = v17; // 82BC16CC
        stack_B0 = v15; // 82BC16D4
        v59 = v17; // 82BC16D8
        stack_D0 = v12; // 82BC16E0
        v63 = __vnmsubfp(v61, v62, v63); // 82BC16E4
        v62 = v26; // 82BC16E8
        v61 = v25; // 82BC16EC
        v60 = __vmaddfp(v30, v60, v0); // 82BC16F0
        v58 = __vmaddfp(v30, v58, v0); // 82BC16F4
        v17 = __vor(v55, v55); // 82BC16F8
        v59 = __vmaddfp(v31, v59, v0); // 82BC16FC
        v26 = __vperm(v10, v10, v7); // 82BC1700
        v62 = __vmaddfp(v30, v62, v0); // 82BC1704
        v30 = __vor(v53, v53); // 82BC1708
        v61 = __vmaddfp(v31, v61, v0); // 82BC170C
        v53 = v4; // 82BC1710
        v31 = __vsubfp(v28, v29); // 82BC1714
        v52 = v5; // 82BC1718
        v17 = __vmaddfp(v27, v17, v0); // 82BC171C
        v27 = v26; // 82BC1720
        v28 = v30; // 82BC1724
        v30 = __vnmsubfp(v5, v30, v16); // 82BC1728
        v51 = v4; // 82BC172C
        v25 = __vperm(v12, v12, v7); // 82BC1730
        v50 = v5; // 82BC1734
        v3 = __vperm(v3, v3, v7); // 82BC1738
        v49 = v4; // 82BC173C
        v16 = v25; // 82BC1740
        v3 = __vmaddfp(v5, v3, v14); // 82BC1744
        v29 = __vor(v62, v62); // 82BC1748
        v62 = v25; // 82BC174C
        v25 = __vor(v58, v58); // 82BC1750
        stack_60 = v31; // 82BC1758
        stack_A0 = v13; // 82BC1760
        v29 = __vnmsubfp(v53, v28, v29); // 82BC1764
        v28 = __vor(v61, v61); // 82BC1768
        v6 = __vspltw(v30, 1); // 82BC176C
        stack_E0 = v8; // 82BC1774
        v25 = __vnmsubfp(v49, v62, v25); // 82BC1778
        v1 = __vspltw(v30, 2); // 82BC177C
        stack_C0 = v9; // 82BC1784
        v28 = __vnmsubfp(v52, v27, v28); // 82BC1788
        v27 = __vor(v60, v60); // 82BC178C
        stack_80 = v17; // 82BC1794
        v27 = __vnmsubfp(v51, v26, v27); // 82BC1798
        v26 = __vor(v59, v59); // 82BC179C
        v26 = __vnmsubfp(v50, v16, v26); // 82BC17A0
        v16 = __vspltw(v30, 0); // 82BC17A4
        v18 = __vspltw(v29, 0); // 82BC17A8
        v15 = __vspltw(v29, 1); // 82BC17AC
        v31 = __vspltw(v25, 0); // 82BC17B0
        v16 = __vmaddfp(v9, v16, v0); // 82BC17B4
        v13 = __vspltw(v28, 1); // 82BC17B8
        v18 = __vmaddfp(v8, v18, v0); // 82BC17BC
        v17 = __vspltw(v25, 1); // 82BC17C0
        v12 = __vspltw(v29, 2); // 82BC17C4
        v31 = __vmaddfp(v8, v31, v0); // 82BC17C8
        v16 = __vmaddfp(v20, v6, v16); // 82BC17CC
        v6 = __vmaddfp(v19, v15, v18); // 82BC17D0
        v18 = __vspltw(v27, 0); // 82BC17D4
        v15 = __vspltw(v26, 0); // 82BC17D8
        v18 = __vmaddfp(v8, v18, v0); // 82BC17DC
        v8 = __vspltw(v27, 1); // 82BC17E0
        v15 = __vmaddfp(v9, v15, v0); // 82BC17E4
        v16 = __vmaddfp(v22, v1, v16); // 82BC17E8
        v1 = __vspltw(v28, 0); // 82BC17EC
        v5 = __vmaddfp(v21, v12, v6); // 82BC17F0
        v1 = __vmaddfp(v9, v1, v0); // 82BC17F4
        v9 = __vspltw(v26, 1); // 82BC17F8
        v8 = __vmaddfp(v19, v8, v18); // 82BC17FC
        v18 = __vspltw(v25, 2); // 82BC1800
        v9 = __vmaddfp(v20, v9, v15); // 82BC1804
        v13 = __vmaddfp(v20, v13, v1); // 82BC1808
        v20 = __vspltw(v28, 2); // 82BC180C
        v1 = __vmaddfp(v19, v17, v31); // 82BC1810
        v19 = __vspltw(v27, 2); // 82BC1814
        v31 = __vspltw(v26, 2); // 82BC1818
        v2 = __vperm(v2, v2, v7); // 82BC181C
        v20 = __vmaddfp(v22, v20, v13); // 82BC1820
        v30 = __vmaddfp(v30, v16, v0); // 82BC1824
        v3 = __vsel(v0, v3, v24); // 82BC1828
        v22 = __vmaddfp(v22, v31, v9); // 82BC182C
        v13 = stack_A0; // 82BC1834
        v19 = __vmaddfp(v21, v19, v8); // 82BC1838
        v8 = stack_E0; // 82BC1840
        v63 = __vmaddfp(v4, v2, v63); // 82BC1844
        v31 = stack_60; // 82BC184C
        v21 = __vmaddfp(v21, v18, v1); // 82BC1850
        v9 = stack_C0; // 82BC1858
        v12 = stack_D0; // 82BC1860
        v17 = stack_80; // 82BC1868
        v28 = __vmaddfp(v28, v20, v0); // 82BC186C
        __stvx(v20, &lrC.mIspltB, 0); // 82BC1870
        v29 = __vmaddfp(v29, v5, v30); // 82BC1874
        v5 = __vsel(v8, v5, v13); // 82BC1878
        v30 = __vmaddfp(v26, v22, v0); // 82BC187C
        v26 = __vsel(v9, v16, v13); // 82BC1880
        __stvx(v19, &lrC.mForceA, 0); // 82BC1884
        v4 = __vor(v63, v63); // 82BC188C
        v9 = __vspltw(v9, 3); // 82BC1890
        __stvx(v5, &lrC.mIfullB, 0); // 82BC1894
        v8 = __vspltw(v8, 3); // 82BC1898
        __stvx(v26, &lrC.mIfullA, 0); // 82BC189C
        __stvx(v22, &lrC.mTorqueA, 0); // 82BC18A0
        v2 = __vsel(v0, v4, v23); // 82BC18A4
        v5 = stack_120; // 82BC18A8
        v4 = __vmrghw(v11, v10); // 82BC18B0
        __stvx(v21, &lrC.mTorqueB, 0); // 82BC18B4
        v2 = __vsubfp(v2, v3); // 82BC18B8
        v3 = __vspltw(v11, 3); // 82BC18BC
        v28 = __vmaddfp(v27, v19, v28); // 82BC18C0
        v27 = v0; // 82BC18C4
        v6 = stack_110; // 82BC18C8
        v5 = __vperm(v4, v12, v5); // 82BC18D0
        v4 = __vperm(v4, v12, v6); // 82BC18D4
        v3 = __vnmsubfp(v17, v3, v0); // 82BC18D8
        v11 = __vmrglw(v11, v10); // 82BC18DC
        v6 = stack_120; // 82BC18E0
        v27 = __vmaddfp(v2, v54, v27); // 82BC18E8
        v2 = __vmaddfp(v25, v21, v30); // 82BC18EC
        v30 = __vaddfp(v31, v27); // 82BC18F0
        v27 = __vmrghw(v29, v28); // 82BC18F4
        v29 = __vmrglw(v29, v28); // 82BC18F8
        v26 = __vperm(v27, v2, v6); // 82BC18FC
        v6 = stack_110; // 82BC1900
        v28 = __vaddfp(v26, v9); // 82BC1908
        v9 = __vperm(v27, v2, v6); // 82BC190C
        v27 = __vspltw(v3, 0); // 82BC1910
        v6 = stack_F0; // 82BC1914
        v2 = __vperm(v29, v2, v6); // 82BC191C
        v30 = __vaddfp(v17, v30); // 82BC1920
        v29 = __vspltw(v31, 0); // 82BC1924
        v8 = __vaddfp(v9, v8); // 82BC1928
        v26 = __vspltw(v3, 1); // 82BC192C
        v3 = __vspltw(v3, 2); // 82BC1930
        v6 = stack_F0; // 82BC1934
        v29 = __vmaddfp(v5, v29, v0); // 82BC1938
        v9 = __vperm(v11, v12, v6); // 82BC193C
        v2 = __vaddfp(v2, v28); // 82BC1940
        v28 = __vmaddfp(v5, v27, v0); // 82BC1944
        v27 = __vspltw(v31, 1); // 82BC1948
        v31 = __vspltw(v31, 2); // 82BC194C
        v11 = __vspltw(v30, 0); // 82BC1950
        v25 = __vspltw(v30, 1); // 82BC1954
        v30 = __vspltw(v30, 2); // 82BC1958
        v11 = __vmaddfp(v5, v11, v0); // 82BC195C
        v8 = __vaddfp(v2, v8); // 82BC1960
        v2 = __vmaddfp(v4, v27, v29); // 82BC1964
        v29 = __vmaddfp(v4, v26, v28); // 82BC1968
        v28 = __vmaddfp(v4, v25, v11); // 82BC196C
        v11 = __vrefp(v8); // 82BC1970
        v8 = __vmaddfp(v9, v31, v2); // 82BC1974
        v2 = __vmaddfp(v9, v3, v29); // 82BC1978
        v15 = stack_B0; // 82BC1980
        v31 = __vmaddfp(v9, v30, v28); // 82BC1984
        v1 = stack_90; // 82BC198C
        v3 = __vmaddfp(v8, v11, v0); // 82BC1990
        v6 = stack_70; // 82BC1998
        v5 = __vmaddfp(v5, v11, v0); // 82BC199C
        v18 = stack_50; // 82BC19A4
        v4 = __vmaddfp(v4, v11, v0); // 82BC19A8
        __stvx(v0, &lrC.mVel, 0); // 82BC19B4
        v8 = __vmaddfp(v2, v11, v0); // 82BC19B8
        v2 = __vmaddfp(v31, v11, v0); // 82BC19BC
        v28 = __vcmpgefp(v3, v0); // 82BC19C0
        v11 = __vmaddfp(v9, v11, v0); // 82BC19C4
        v10 = __vsel(v10, v4, v13); // 82BC19C8
        __stvx(v10, &lrC.mUp, 0); // 82BC19CC
        v30 = __vaddfp(v3, v8); // 82BC19D0
        v27 = v8; // 82BC19D4
        v31 = __vcmpgefp(v8, v0); // 82BC19D8
        v3 = __vspltw(v3, 0); // 82BC19DC
        v8 = __vcmpgefp(v8, v2); // 82BC19E0
        v12 = __vsel(v12, v11, v13); // 82BC19E4
        __stvx(v12, &lrC.mAt, 0); // 82BC19E8
        v31 = __vsel(v30, v0, v31); // 82BC19EC
        v31 = __vsel(v31, v27, v28); // 82BC19F0
        v9 = __vsel(v31, v0, v8); // 82BC19F4
        v8 = __vand(v56, v15); // 82BC19F8
        v9 = __vand(v9, v57); // 82BC19FC
        v8 = __vsel(v8, v5, v13); // 82BC1A00
        v9 = __vsubfp(v2, v9); // 82BC1A04
        __stvx(v8, &lrC.mRi, 0); // 82BC1A08
        v12 = __vsel(v3, v9, v13); // 82BC1A0C
        __stvx(v12, &lrC.mComA, 0); // 82BC1A10
    }
}

// -------------------------------------------------------------------------------------
// The four solver pipelines. Each is m_MaxIteration sweeps of dense per-record iteration;
// Horus @0x82BC1A20 is EXACTLY the other three's per-record bodies fused into one
// iteration loop (contacts 0x82BC1B48..0x82BC1D58, joints 0x82BC1D88..0x82BC1FAC, drives
// 0x82BC1FD8..0x82BC2208 -- segment signatures verified against the standalones), so all
// four share the per-record solvers above; the console compiler inlined the same bodies.
// Contact records walk at sizeof(Contact) (console 0x100); jacobians at JacobianStride()
// (console 0x180).
// -------------------------------------------------------------------------------------
void Simulation::Anubis_Pipeline()                      // @ 0x82BC11C0  (contacts only)
{
    for (u32 luIt = m_MaxIteration; luIt != 0u; --luIt)             // +0xAC
    {
        ContactJacobian* lpJ = static_cast<ContactJacobian*>(m_CJ_Stack);
        for (u32 luI = m_CT_Count; luI != 0u; --luI, ++lpJ)         // +0x64
            SolveContactRecord(*lpJ, m_RF_Stack);
    }
}

void Simulation::Osiris_Pipeline()                      // @ 0x82BC2680  (joints only)
{
    u32       luIteration = m_MaxIteration;                         // +0xAC
    const u32 luCount     = m_JT_Count;                             // +0x6C
    const __vector4 lZXY = __lvx(KAU_PERMUTE_ZXY, 0), lYZX = __lvx(KAU_PERMUTE_YZX, 0), lGather = __lvx(KAU_GATHER_W, 0);
    while (luIteration != 0u)
    {
        --luIteration;
        Jacobian* lpJ = static_cast<Jacobian*>(m_JJ_Stack);         // +0x14
        __dcbt(0x000, lpJ);
        __dcbt(0x080, lpJ);
        __dcbt(0x100, lpJ);
        for (u32 luI = luCount; luI != 0u; --luI, ++lpJ)
            SolveJointRecord(lpJ, lZXY, lYZX, lGather);
    }
}

void Simulation::Isis_Pipeline()                        // @ 0x82BC2218  (drives only)
{
    u32       luIteration = m_MaxIteration;                         // +0xAC
    const u32 luCount     = m_DR_Count;                             // +0x74
    const __vector4 lZXY = __lvx(KAU_PERMUTE_ZXY, 0), lYZX = __lvx(KAU_PERMUTE_YZX, 0), lGather = __lvx(KAU_GATHER_W, 0);
    const __vector4 lSelectXYZ = __lvx(KAU_SELECT_XYZ, 0);
    while (luIteration != 0u)
    {
        --luIteration;
        Jacobian* lpJ = static_cast<Jacobian*>(m_DJ_Stack);         // +0x18
        __dcbt(0x000, lpJ);
        __dcbt(0x080, lpJ);
        __dcbt(0x100, lpJ);
        for (u32 luI = luCount; luI != 0u; --luI, ++lpJ)
            SolveDriveRecord(lpJ, lZXY, lYZX, lGather, lSelectXYZ);
    }
}

void Simulation::Horus_Pipeline()                       // @ 0x82BC1A20  (any mix)
{
    const __vector4 lZXY = __lvx(KAU_PERMUTE_ZXY, 0), lYZX = __lvx(KAU_PERMUTE_YZX, 0), lGather = __lvx(KAU_GATHER_W, 0);
    const __vector4 lSelectXYZ = __lvx(KAU_SELECT_XYZ, 0);
    for (u32 luIt = m_MaxIteration; luIt != 0u; --luIt)
    {
        ContactJacobian* lpC = static_cast<ContactJacobian*>(m_CJ_Stack);
        for (u32 luI = m_CT_Count; luI != 0u; --luI, ++lpC)
            SolveContactRecord(*lpC, m_RF_Stack);

        Jacobian* lpJ = static_cast<Jacobian*>(m_JJ_Stack);
        for (u32 luI = m_JT_Count; luI != 0u; --luI, ++lpJ)
            SolveJointRecord(lpJ, lZXY, lYZX, lGather);

        Jacobian* lpD = static_cast<Jacobian*>(m_DJ_Stack);
        for (u32 luI = m_DR_Count; luI != 0u; --luI, ++lpD)
            SolveDriveRecord(lpD, lZXY, lYZX, lGather, lSelectXYZ);
    }
}

} // namespace physics
} // namespace rw
