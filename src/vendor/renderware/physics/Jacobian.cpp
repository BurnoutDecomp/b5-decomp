#include "vendor/renderware/physics/Jacobian.hpp"
#include "rw/physics/simulation.h"
#include "rw/physics/contact.h"                     // Contact + the ContactJacobian overlay
#include "vendor/renderware/physics/JacobianMath.hpp"
#include "vendor/renderware/physics/Joint.hpp"
#include "vendor/renderware/physics/Drive.hpp"

// The contact batch (0x82BC14C0) and the four solver pipelines (0x82BC11C0, 0x82BC1A20, 0x82BC2218, 0x82BC2680).

namespace rw
{
namespace physics
{

using namespace jacobian_detail;

namespace
{
    inline rw::math::vpu::Vector4* ReactionRows(u32 luAddress)
    {
        return reinterpret_cast<rw::math::vpu::Vector4*>(luAddress);
    }

    // The permute controls and vector constants of the solvers are xenonconstants.h's: this unit holds the whole set, 0x82181650..0x821817CF.

    // ---------------------------------------------------------------------------------
    // One CONTACT record, one iteration -- the per-record body of Anubis_Pipeline
    // @0x82BC11C0 (and Horus's contact segment 0x82BC1B48..0x82BC1D58, fused copy).
    // ---------------------------------------------------------------------------------
    // linear + angular x radius, with the two rotations of the image (0x82BC129C..0x82BC1334); the constants stay in registers.
    __forceinline __vector4 ContactMotion(__vector4 linear, __vector4 angular, __vector4 radius, __vector4 zxy, __vector4 yzx)
    {
        const __vector4 first = __vmaddfp(__vperm(angular, angular, yzx), __vperm(radius, radius, zxy), linear);
        return __vnmsubfp(__vperm(angular, angular, zxy), __vperm(radius, radius, yzx), first);
    }

    // Expanded in Anubis (0x82BC1270) and in Horus (0x82BC1B48); ARTIST has no copy of it.
    __forceinline void SolveContactRecord(rw::physics::ContactJacobian& lrJ, const __vector4 zxy, const __vector4 yzx, const __vector4 corner, const __vector4 centers,
                                          const __vector4 pickX, const __vector4 pickY, const __vector4 pickZ, const __vector4 jc)
    {
        rw::math::vpu::Vector4* const lpA = ReactionRows(lrJ.mBodyA);
        rw::math::vpu::Vector4* const lpB = ReactionRows(lrJ.mBodyB);
        // ARTIST 0x82BC1294..1418. Four-lane controls retain the positional
        // update in W and carry the packed metadata exactly as the loads do.
        __dcbt(0x200, &lrJ);
        __dcbt(0x280, &lrJ);
        const __vector4 zero = __vspltisb(0);
        const __vector4 ra = __lvx(&lrJ.mRA, 0), rb = __lvx(&lrJ.mRB, 0);
        const __vector4 a0 = lpA[0].mV, a1 = lpA[1].mV, a2 = lpA[2].mV, a3 = lpA[3].mV;
        const __vector4 b0 = lpB[0].mV, b1 = lpB[1].mV, b2 = lpB[2].mV, b3 = lpB[3].mV;
        const __vector4 pos = __vsubfp(ContactMotion(b1,b3,rb,zxy,yzx), ContactMotion(a1,a3,ra,zxy,yzx));
        const __vector4 vel = __vsubfp(ContactMotion(b0,b2,rb,zxy,yzx), ContactMotion(a0,a2,ra,zxy,yzx));
        const __vector4 total = __vaddfp(vel, pos);
        const __vector4 lambda = __lvx(&lrJ.mLambda, 0);
        const __vector4 jx = __lvx(&lrJ.mJx, 0), jy = __lvx(&lrJ.mJy, 0), jz = __lvx(&lrJ.mJz, 0);
        __vector4 raw = __vaddfp(lambda, __lvx(&lrJ.mBias, 0));
        raw = __vmaddfp(__vperm(jx,jx,jc), __vperm(total,pos,pickX), raw);
        raw = __vmaddfp(__vperm(jy,jy,jc), __vperm(total,pos,pickY), raw);
        raw = __vmaddfp(__vperm(jz,jz,jc), __vperm(total,pos,pickZ), raw);
        const __vector4 center = __vperm(lambda,zero,centers);
        const __vector4 mus = __vspltw(jy,3), mud = __vspltw(jz,3);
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

// ARTIST 0x82BC14C0: every contact record becomes its jacobian in place (contact.h, ContactJacobian). The rows of a body that is not
// active are cleared through a mask, the effective masses are inverted by one unrefined estimate, and the words the solver still
// needs travel in the last lanes. Locals are ours.
void Simulation::ContactBatchBuild()
{
    const __vector4 dt   = rw::math::vpu::VecFloat(GetTimeStep()).mV;
    const __vector4 dtSq = __vmulfp(dt, dt);
    Contact* contact = static_cast<Contact*>(m_CJ_Stack);

    u32 count = m_CT_Count;
    if (count != 0)
    {
    const __vector4 zero = __vspltisb(0);
    const __vector4 four = __vspltisw(4);
    const __vector4 spy  = __vspltisw(8);
    const __vector4 xyz  = __lvx(Select_1110, 0);
    const __vector4 x    = __lvx(Select_1000, 0);
    const __vector4 row2 = __lvx(Swizzle_Z0Z1X1W0, 0);
    const __vector4 row1 = __lvx(Swizzle_Y0Y1Z1W0, 0);
    const __vector4 yzx  = __lvx(Swizzle_YZXW, 0);
    const __vector4 zxy  = __lvx(Swizzle_ZXYW, 0);
    const __vector4 colX = __lvx(Permute_0X0Y1X1Y, 0);
    const __vector4 colY = __lvx(Swizzle_Z0W0Y1X1, 0);
    const __vector4 colZ = __lvx(Swizzle_X0Y0Z1X1, 0);

    for (u32 i = 0u; i < count; ++i, ++contact)
    {
        ContactJacobian* jac = reinterpret_cast<ContactJacobian*>(contact);
        __dcbt(0x100, contact);
        __dcbt(0x180, contact);

        __vector4 posA   = __lvx(&contact->mPosA, 0);
        __vector4 posB   = __lvx(&contact->mPosB, 0);
        __vector4 comA   = __lvx(&contact->mComA, 0);
        __vector4 comB   = __lvx(&contact->mComB, 0);
        __vector4 ri     = __lvx(&contact->mRi, 0);
        __vector4 up     = __lvx(&contact->mUp, 0);
        __vector4 at     = __lvx(&contact->mAt, 0);
        __vector4 vel    = __lvx(&contact->mVel, 0);
        __vector4 fullA  = __lvx(&contact->mIfullA, 0);
        __vector4 fullB  = __lvx(&contact->mIfullB, 0);
        __vector4 spltA  = __lvx(&contact->mIspltA, 0);
        __vector4 spltB  = __lvx(&contact->mIspltB, 0);
        __vector4 forceA  = __lvx(&contact->mForceA, 0);
        __vector4 forceB  = __lvx(&contact->mForceB, 0);
        __vector4 torqueA = __lvx(&contact->mTorqueA, 0);
        __vector4 torqueB = __lvx(&contact->mTorqueB, 0);

        // The bodies' inverse masses and inertias, cleared when the body is not active.
        __vector4 stateA = __vspltw(spltA, 3);
        __vector4 stateB = __vspltw(spltB, 3);
        __vector4 states = __vor(stateA, stateB);
        __vector4 maskA  = __vcmpequw(__vand(stateA, four), four);
        __vector4 maskB  = __vcmpequw(__vand(stateB, four), four);
        fullA = __vsel(zero, fullA, maskA);
        spltA = __vsel(zero, spltA, maskA);
        fullB = __vsel(zero, fullB, maskB);
        spltB = __vsel(zero, spltB, maskB);
        __vector4 upA = __vperm(fullA, spltA, row1);
        __vector4 atA = __vperm(fullA, spltA, row2);
        __vector4 upB = __vperm(fullB, spltB, row1);
        __vector4 atB = __vperm(fullB, spltB, row2);

        __vector4 rA = __vsubfp(posA, comA);
        __vector4 rB = __vsubfp(posB, comB);
        __vector4 rAyzx = __vperm(rA, rA, yzx);
        __vector4 rAzxy = __vperm(rA, rA, zxy);
        __vector4 rByzx = __vperm(rB, rB, yzx);
        __vector4 rBzxy = __vperm(rB, rB, zxy);

        // The reaction ids, the body pointers and the tag keep their words.
        __stvx(__vsel(comA, rA, xyz), &jac->mRA, 0);
        __stvx(__vsel(comB, rB, xyz), &jac->mRB, 0);
        __stvx(__vsel(posA, ri, xyz), &jac->mRi, 0);
        __stvx(__vsel(posB, up, xyz), &jac->mUp, 0);
        __stvx(__vsel(vel, at, xyz), &jac->mAt, 0);

        // The relative acceleration at the contact.
        __vector4 accA = __vmaddfp(rAzxy, __vperm(torqueA, torqueA, yzx), __vnmsubfp(rAyzx, __vperm(torqueA, torqueA, zxy), forceA));
        __vector4 accB = __vmaddfp(rBzxy, __vperm(torqueB, torqueB, yzx), __vnmsubfp(rByzx, __vperm(torqueB, torqueB, zxy), forceB));
        __vector4 acc  = __vsubfp(__vsel(zero, accB, maskB), __vsel(zero, accA, maskA));

        // Arm x axis for the normal and the two tangents, then through the inverse inertia of the body.
        __vector4 riYzx = __vperm(ri, ri, yzx);
        __vector4 riZxy = __vperm(ri, ri, zxy);
        __vector4 upYzx = __vperm(up, up, yzx);
        __vector4 upZxy = __vperm(up, up, zxy);
        __vector4 atYzx = __vperm(at, at, yzx);
        __vector4 atZxy = __vperm(at, at, zxy);
        __vector4 riCrossA = __vnmsubfp(rAzxy, riYzx, __vmaddfp(rAyzx, riZxy, zero));
        __vector4 upCrossA = __vnmsubfp(rAzxy, upYzx, __vmaddfp(rAyzx, upZxy, zero));
        __vector4 atCrossA = __vnmsubfp(rAzxy, atYzx, __vmaddfp(rAyzx, atZxy, zero));
        __vector4 riCrossB = __vnmsubfp(rBzxy, riYzx, __vmaddfp(rByzx, riZxy, zero));
        __vector4 upCrossB = __vnmsubfp(rBzxy, upYzx, __vmaddfp(rByzx, upZxy, zero));
        __vector4 atCrossB = __vnmsubfp(rBzxy, atYzx, __vmaddfp(rByzx, atZxy, zero));
        __vector4 riTurnA = TransformRows(riCrossA, fullA, upA, atA, zero);
        __vector4 riTurnB = TransformRows(riCrossB, fullB, upB, atB, zero);
        __vector4 upTurnA = TransformRows(upCrossA, fullA, upA, atA, zero);
        __vector4 upTurnB = TransformRows(upCrossB, fullB, upB, atB, zero);
        __vector4 atTurnA = TransformRows(atCrossA, fullA, upA, atA, zero);
        __vector4 atTurnB = TransformRows(atCrossB, fullB, upB, atB, zero);
        __stvx(__vsel(fullA, riTurnA, xyz), &jac->mTnA, 0);
        __stvx(__vsel(fullB, riTurnB, xyz), &jac->mTnB, 0);
        __stvx(upTurnA, &jac->mTupA, 0);
        __stvx(upTurnB, &jac->mTupB, 0);
        __stvx(atTurnA, &jac->mTatA, 0);
        __stvx(atTurnB, &jac->mTatB, 0);

        // The three effective masses, summed over the transposed products.
        __vector4 riMass = __vmaddfp(riCrossB, riTurnB, __vmaddfp(riCrossA, riTurnA, zero));
        __vector4 upMass = __vmaddfp(upCrossB, upTurnB, __vmaddfp(upCrossA, upTurnA, zero));
        __vector4 atMass = __vmaddfp(atCrossB, atTurnB, __vmaddfp(atCrossA, atTurnA, zero));
        __vector4 massHigh = __vmrghw(riMass, upMass);
        __vector4 massLow  = __vmrglw(riMass, upMass);
        __vector4 mass = __vaddfp(__vaddfp(__vperm(massLow, atMass, colZ), __vaddfp(__vperm(massHigh, atMass, colY), __vspltw(fullA, 3))),
                                  __vaddfp(__vperm(massHigh, atMass, colX), __vspltw(fullB, 3)));
        __vector4 scale = __vrefp(mass);

        // The axes transposed, and the separation, the rebound and the predicted separation along them.
        __vector4 axesHigh = __vmrghw(ri, up);
        __vector4 axesLow  = __vmrglw(ri, up);
        __vector4 axesX = __vperm(axesHigh, at, colX);
        __vector4 axesY = __vperm(axesHigh, at, colY);
        __vector4 axesZ = __vperm(axesLow, at, colZ);
        __vector4 step    = __vmaddfp(vel, dt, zero);
        __vector4 apart   = __vsubfp(posB, posA);
        __vector4 rebound = __vnmsubfp(step, __vspltw(ri, 3), zero);
        __vector4 ahead   = __vaddfp(step, __vaddfp(apart, __vmaddfp(acc, dtSq, zero)));
        __vector4 apartBias   = __vmaddfp(TransformRows(apart, axesX, axesY, axesZ, zero), scale, zero);
        __vector4 reboundBias = __vmaddfp(TransformRows(rebound, axesX, axesY, axesZ, zero), scale, zero);
        __vector4 aheadBias   = __vmaddfp(TransformRows(ahead, axesX, axesY, axesZ, zero), scale, zero);
        axesX = __vmaddfp(axesX, scale, zero);
        axesY = __vmaddfp(axesY, scale, zero);
        axesZ = __vmaddfp(axesZ, scale, zero);

        // The rebound is taken off the normal row's bias only where it is below the predicted one: whole when the bodies are apart,
        // with the separation when they overlap and it is negative, not at all otherwise (0x82BC19C0..0x82BC1A04).
        __vector4 bounce = __vsel(__vaddfp(apartBias, reboundBias), zero, __vcmpgefp(reboundBias, zero));
        bounce = __vsel(bounce, reboundBias, __vcmpgefp(apartBias, zero));
        bounce = __vsel(bounce, zero, __vcmpgefp(reboundBias, aheadBias));

        __stvx(zero, &jac->mLambda, 0);
        __stvx(__vsel(up, axesY, xyz), &jac->mJy, 0);
        __stvx(__vsel(at, axesZ, xyz), &jac->mJz, 0);
        __stvx(__vsel(__vand(states, spy), axesX, xyz), &jac->mJx, 0);
        __stvx(__vsel(__vspltw(apartBias, 0), __vsubfp(aheadBias, __vand(bounce, x)), xyz), &jac->mBias, 0);
    }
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
// ARTIST reads the count and the array once, in front of the iteration loop (0x82BC2698 / 0x82BC26A0), although the loop stores
// through other pointers; ours reads them again in every sweep. What made the original do so is not known.
void Simulation::Anubis_Pipeline()          // @ 0x82BC11C0  (contacts only)
{
    u32 luIteration = m_MaxIteration;                               // +0xAC
    if (luIteration == 0u)
        return;

    const __vector4 lZXY = __lvx(Swizzle_ZXYW, 0), lYZX = __lvx(Swizzle_YZXW, 0);
    const __vector4 lCorner = __lvx(Friction_Filters, 0), lCenters = __lvx(Combine_X1X0X0X1, 0);
    const __vector4 lPickX = __lvx(Combine_X0X0X0X1, 0), lPickY = __lvx(Combine_Y0Y0Y0Y1, 0), lPickZ = __lvx(Combine_Z0Z0Z0Z1, 0);
    const __vector4 lXYZX = __lvx(Swizzle_XYZX, 0);
    ContactJacobian* const lpJFirst = static_cast<ContactJacobian*>(m_CJ_Stack);
    const u32 luCountTotal = m_CT_Count;
    while (luIteration--)
    {
        u32 luCount = luCountTotal;
        ContactJacobian* lpJ = lpJFirst;
        __dcbt(0x000, lpJ);
        __dcbt(0x080, lpJ);
        __dcbt(0x100, lpJ);
        __dcbt(0x180, lpJ);
        for (u32 i = 0u; i < luCount; ++i, ++lpJ)
        {
            SolveContactRecord(*lpJ, lZXY, lYZX, lCorner, lCenters, lPickX, lPickY, lPickZ, lXYZX);
        }
    }
}

void Simulation::Osiris_Pipeline()          // @ 0x82BC2680  (joints only)
{
    u32 luIteration = m_MaxIteration;                               // +0xAC
    if (luIteration == 0u)
        return;

    const __vector4 lZXY = __lvx(Swizzle_ZXYW, 0), lYZX = __lvx(Swizzle_YZXW, 0), lGather = __lvx(Transpo_Z0W0W1W1, 0);
    Jacobian* const lpJFirst = static_cast<Jacobian*>(m_JJ_Stack);
    const u32 luCountTotal = m_JT_Count;
    while (luIteration--)
    {
        u32 luCount = luCountTotal;
        Jacobian* lpJ = lpJFirst;
        __dcbt(0x000, lpJ);
        __dcbt(0x080, lpJ);
        __dcbt(0x100, lpJ);
        for (u32 i = 0u; i < luCount; ++i, ++lpJ)
        {
            SolveJointRecord(lpJ, lZXY, lYZX, lGather);
        }
    }
}

void Simulation::Isis_Pipeline()            // @ 0x82BC2218  (drives only)
{
    u32 luIteration = m_MaxIteration;                               // +0xAC
    if (luIteration == 0u)
        return;

    const __vector4 lZXY = __lvx(Swizzle_ZXYW, 0), lYZX = __lvx(Swizzle_YZXW, 0), lGather = __lvx(Transpo_Z0W0W1W1, 0);
    const __vector4 lSelectXYZ = __lvx(Select_1110, 0);
    Jacobian* const lpJFirst = static_cast<Jacobian*>(m_DJ_Stack);
    const u32 luCountTotal = m_DR_Count;
    while (luIteration--)
    {
        u32 luCount = luCountTotal;
        Jacobian* lpJ = lpJFirst;
        __dcbt(0x000, lpJ);
        __dcbt(0x080, lpJ);
        __dcbt(0x100, lpJ);
        for (u32 i = 0u; i < luCount; ++i, ++lpJ)
        {
            SolveDriveRecord(lpJ, lZXY, lYZX, lGather, lSelectXYZ);
        }
    }
}

void Simulation::Horus_Pipeline()           // @ 0x82BC1A20  (any mix)
{
    u32 luIteration = m_MaxIteration;                               // +0xAC
    if (luIteration == 0u)
        return;

    const __vector4 lZXY = __lvx(Swizzle_ZXYW, 0), lYZX = __lvx(Swizzle_YZXW, 0), lGather = __lvx(Transpo_Z0W0W1W1, 0);
    const __vector4 lCorner = __lvx(Friction_Filters, 0), lCenters = __lvx(Combine_X1X0X0X1, 0);
    const __vector4 lPickX = __lvx(Combine_X0X0X0X1, 0), lPickY = __lvx(Combine_Y0Y0Y0Y1, 0), lPickZ = __lvx(Combine_Z0Z0Z0Z1, 0);
    const __vector4 lXYZX = __lvx(Swizzle_XYZX, 0);
    const __vector4 lSelectXYZ = __lvx(Select_1110, 0);
    ContactJacobian* const lpCFirst = static_cast<ContactJacobian*>(m_CJ_Stack);
    const u32 luContactsTotal = m_CT_Count;
    Jacobian* const lpJFirst = static_cast<Jacobian*>(m_JJ_Stack);
    const u32 luJointsTotal = m_JT_Count;
    Jacobian* const lpDFirst = static_cast<Jacobian*>(m_DJ_Stack);
    const u32 luDrivesTotal = m_DR_Count;
    while (luIteration--)
    {
        u32 luContacts = luContactsTotal;
        ContactJacobian* lpC = lpCFirst;
        __dcbt(0x000, lpC);
        __dcbt(0x080, lpC);
        __dcbt(0x100, lpC);
        __dcbt(0x180, lpC);
        for (u32 i = 0u; i < luContacts; ++i, ++lpC)
        {
            SolveContactRecord(*lpC, lZXY, lYZX, lCorner, lCenters, lPickX, lPickY, lPickZ, lXYZX);
        }

        u32 luJoints = luJointsTotal;
        Jacobian* lpJ = lpJFirst;
        __dcbt(0x000, lpJ);
        __dcbt(0x080, lpJ);
        __dcbt(0x100, lpJ);
        for (u32 i = 0u; i < luJoints; ++i, ++lpJ)
        {
            SolveJointRecord(lpJ, lZXY, lYZX, lGather);
        }

        u32 luDrives = luDrivesTotal;
        Jacobian* lpD = lpDFirst;
        __dcbt(0x000, lpD);
        __dcbt(0x080, lpD);
        __dcbt(0x100, lpD);
        for (u32 i = 0u; i < luDrives; ++i, ++lpD)
        {
            SolveDriveRecord(lpD, lZXY, lYZX, lGather, lSelectXYZ);
        }
    }
}

} // namespace physics
} // namespace rw
