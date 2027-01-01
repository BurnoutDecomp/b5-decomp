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
    using rw::math::vpu::Vector4;

    inline Vector4* ReactionRows(u32 luAddress)
    {
        return reinterpret_cast<Vector4*>(luAddress);
    }

    // The permute controls and vector constants of the solvers are xenonconstants.h's: this unit holds the whole set, 0x82181650..0x821817CF.
    //
    // The record solvers are force-inlined: ARTIST has no copy of them, although this library is built for size and each body stands
    // in two pipelines. They read every row in place, as the PS3's bodies do (0xE61F38, 0xE62340, 0xE62F04, 0xE63390 load a row again
    // at each use and after each store). The callers hold the record and the two reaction blocks in __restrict pointers: ARTIST moves
    // row loads over the stores of the bodies (0x82BC28F8 / 0x82BC2904 behind 0x82BC28E4) and reads the count and the array once for
    // all sweeps (0x82BC2698 / 0x82BC26A0); local copies of the count and the array do not give the first.

    // One contact record, one iteration: Anubis 0x82BC1270..0x82BC14AC, Horus 0x82BC1B48..0x82BC1D58.
    __forceinline void SolveContactRecord(ContactJacobian* jac, Vector4* bodyA, Vector4* bodyB, __vector4 zxy, __vector4 yzx, __vector4 corner, __vector4 centers,
                                          __vector4 pickX, __vector4 pickY, __vector4 pickZ, __vector4 xyzx)
    {
        const __vector4 zero = __vspltisb(0);
        __dcbt(0x200, jac);
        __dcbt(0x280, jac);

        __vector4 rAzxy = __vperm(__lvx(&jac->mRA, 0), __lvx(&jac->mRA, 0), zxy);
        __vector4 rAyzx = __vperm(__lvx(&jac->mRA, 0), __lvx(&jac->mRA, 0), yzx);
        __vector4 rBzxy = __vperm(__lvx(&jac->mRB, 0), __lvx(&jac->mRB, 0), zxy);
        __vector4 rByzx = __vperm(__lvx(&jac->mRB, 0), __lvx(&jac->mRB, 0), yzx);
        __vector4 posA = __vnmsubfp(__vperm(bodyA[3].mV, bodyA[3].mV, zxy), rAyzx, __vmaddfp(__vperm(bodyA[3].mV, bodyA[3].mV, yzx), rAzxy, bodyA[1].mV));
        __vector4 posB = __vnmsubfp(__vperm(bodyB[3].mV, bodyB[3].mV, zxy), rByzx, __vmaddfp(__vperm(bodyB[3].mV, bodyB[3].mV, yzx), rBzxy, bodyB[1].mV));
        __vector4 velA = __vnmsubfp(__vperm(bodyA[2].mV, bodyA[2].mV, zxy), rAyzx, __vmaddfp(__vperm(bodyA[2].mV, bodyA[2].mV, yzx), rAzxy, bodyA[0].mV));
        __vector4 velB = __vnmsubfp(__vperm(bodyB[2].mV, bodyB[2].mV, zxy), rByzx, __vmaddfp(__vperm(bodyB[2].mV, bodyB[2].mV, yzx), rBzxy, bodyB[0].mV));
        __vector4 pos = __vsubfp(posB, posA);
        __vector4 vel = __vaddfp(__vsubfp(velB, velA), pos);

        // The friction window: static while the impulse stays inside it, dynamic outside (0x82BC13FC..0x82BC1410).
        __vector4 old = __lvx(&jac->mLambda, 0);
        __vector4 center = __vperm(old, zero, centers);
        __vector4 mus = __vspltw(__lvx(&jac->mJy, 0), 3);
        __vector4 mud = __vspltw(__lvx(&jac->mJz, 0), 3);
        __vector4 minStatic = __vnmsubfp(mus, center, zero);
        __vector4 maxStatic = __vmaddfp(mus, center, corner);
        __vector4 minDynamic = __vnmsubfp(mud, center, zero);
        __vector4 maxDynamic = __vmaddfp(mud, center, corner);
        __vector4 raw = __vmaddfp(__vperm(__lvx(&jac->mJz, 0), __lvx(&jac->mJz, 0), xyzx), __vperm(vel, pos, pickZ),
                        __vmaddfp(__vperm(__lvx(&jac->mJy, 0), __lvx(&jac->mJy, 0), xyzx), __vperm(vel, pos, pickY),
                        __vmaddfp(__vperm(__lvx(&jac->mJx, 0), __lvx(&jac->mJx, 0), xyzx), __vperm(vel, pos, pickX), __vaddfp(old, __lvx(&jac->mBias, 0)))));
        __vector4 next = __vsel(maxDynamic, __vsel(minDynamic, raw, __vcmpgefp(raw, minStatic)), __vcmpgefp(maxStatic, raw));
        __stvx(next, &jac->mLambda, 0);

        __vector4 delta = __vsubfp(next, old);
        __vector4 dp = __vspltw(delta, 3);
        __vector4 worldPos = __vmaddfp(__lvx(&jac->mRi, 0), dp, zero);
        __vector4 dx = __vspltw(delta, 0);
        __vector4 dy = __vspltw(delta, 1);
        __vector4 dz = __vspltw(delta, 2);
        bodyA[3].mV = __vmaddfp(__lvx(&jac->mTnA, 0), dp, bodyA[3].mV);
        bodyB[3].mV = __vnmsubfp(__lvx(&jac->mTnB, 0), dp, bodyB[3].mV);
        __vector4 world = __vmaddfp(__lvx(&jac->mAt, 0), dz, __vmaddfp(__lvx(&jac->mUp, 0), dy, __vmaddfp(__lvx(&jac->mRi, 0), dx, zero)));
        bodyA[2].mV = __vmaddfp(__lvx(&jac->mTatA, 0), dz, __vmaddfp(__lvx(&jac->mTupA, 0), dy, __vmaddfp(__lvx(&jac->mTnA, 0), dx, bodyA[2].mV)));
        bodyB[2].mV = __vnmsubfp(__lvx(&jac->mTatB, 0), dz, __vnmsubfp(__lvx(&jac->mTupB, 0), dy, __vnmsubfp(__lvx(&jac->mTnB, 0), dx, bodyB[2].mV)));
        __vector4 invmA = __vspltw(__lvx(&jac->mTnA, 0), 3);
        __vector4 invmB = __vspltw(__lvx(&jac->mTnB, 0), 3);
        bodyA[1].mV = __vmaddfp(worldPos, invmA, bodyA[1].mV);
        bodyB[1].mV = __vnmsubfp(worldPos, invmB, bodyB[1].mV);
        bodyA[0].mV = __vmaddfp(world, invmA, bodyA[0].mV);
        bodyB[0].mV = __vnmsubfp(world, invmB, bodyB[0].mV);
    }

    // The last lanes of three rows as one vector (0x82BC27C0..0x82BC27D4). The name is ours.
    __forceinline __vector4 LastLanes(__vector4 x, __vector4 y, __vector4 z, __vector4 gather)
    {
        return __vperm(__vmrglw(x, y), z, gather);
    }

    // The impulse of a joint or drive record on the two bodies (rows 12..23 mean the same in both builders):
    //     A0 += invmA * (row12*dL.x + row16*dL.y + row20*dL.z)      (invm in 16.w / 20.w)
    //     B0 -= invmB * (the same world impulse)
    //     A2 += row13*dL.x + row17*dL.y + row21*dL.z                (I_A^-1.(rA x L_i))
    //         + row14*dA.x + row18*dA.y + row22*dA.z                (I_A^-1.axis_i)
    //     B2 -= row15*dL.x + row19*dL.y + row23*dL.z                (I_B^-1.(rB x L_i))
    //         + {13.w,14.w,15.w}*dA.x + {17..19.w}*dA.y + {21..23.w}*dA.z
    // ARTIST 0x82BC281C..0x82BC2938 touches the next record first.
    __forceinline void ApplyJacobianDeltas(const Jacobian* jac, Vector4* bodyA, Vector4* bodyB,
                                           __vector4 linear, __vector4 angular, __vector4 zero, __vector4 gather)
    {
        __dcbt(0x180, jac);
        __dcbt(0x200, jac);
        __dcbt(0x280, jac);

        const Vector4* row = jac->mRows;
        __vector4 lx = __vspltw(linear, 0);
        __vector4 ly = __vspltw(linear, 1);
        __vector4 lz = __vspltw(linear, 2);
        __vector4 ax = __vspltw(angular, 0);
        __vector4 ay = __vspltw(angular, 1);
        __vector4 az = __vspltw(angular, 2);
        __vector4 world = __vmaddfp(row[20].mV, lz, __vmaddfp(row[16].mV, ly, __vmaddfp(row[12].mV, lx, zero)));
        __vector4 turnLA = __vmaddfp(row[21].mV, lz, __vmaddfp(row[17].mV, ly, __vmaddfp(row[13].mV, lx, bodyA[2].mV)));
        __vector4 turnAA = __vmaddfp(row[22].mV, az, __vmaddfp(row[18].mV, ay, __vmaddfp(row[14].mV, ax, zero)));
        __vector4 turnLB = __vnmsubfp(row[23].mV, lz, __vnmsubfp(row[19].mV, ly, __vnmsubfp(row[15].mV, lx, bodyB[2].mV)));
        __vector4 turnAB = __vnmsubfp(LastLanes(row[21].mV, row[22].mV, row[23].mV, gather), az,
                           __vnmsubfp(LastLanes(row[17].mV, row[18].mV, row[19].mV, gather), ay,
                           __vnmsubfp(LastLanes(row[13].mV, row[14].mV, row[15].mV, gather), ax, zero)));
        bodyA[0].mV = __vmaddfp(world, __vspltw(row[16].mV, 3), bodyA[0].mV);
        bodyB[0].mV = __vnmsubfp(world, __vspltw(row[20].mV, 3), bodyB[0].mV);
        bodyA[2].mV = __vaddfp(turnLA, turnAA);
        bodyB[2].mV = __vaddfp(turnLB, turnAB);
    }

    // One joint record, one iteration: Osiris 0x82BC26DC..0x82BC293C, Horus 0x82BC1D88..0x82BC1FAC.
    //
    // The new impulse is max(x + lo, 0) + min(x + hi, 0) (0x82BC27D8..0x82BC2814): free rows have (lo, hi) = (-FLT_MAX, +FLT_MAX)
    // and go to 0, locked rows have lo == hi == the error, a cone has one side only.
    __forceinline void SolveJointRecord(Jacobian* jac, Vector4* bodyA, Vector4* bodyB, __vector4 zxy, __vector4 yzx, __vector4 gather)
    {
        const __vector4 zero = __vspltisw(0);
        Vector4* row = jac->mRows;
        __dcbt(0, bodyA);
        __dcbt(0, bodyB);

        __vector4 velA = __vnmsubfp(__vperm(bodyA[2].mV, bodyA[2].mV, zxy), __vperm(row[0].mV, row[0].mV, yzx),
                                    __vmaddfp(__vperm(bodyA[2].mV, bodyA[2].mV, yzx), __vperm(row[0].mV, row[0].mV, zxy), bodyA[0].mV));
        __vector4 velB = __vnmsubfp(__vperm(bodyB[2].mV, bodyB[2].mV, zxy), __vperm(row[1].mV, row[1].mV, yzx),
                                    __vmaddfp(__vperm(bodyB[2].mV, bodyB[2].mV, yzx), __vperm(row[1].mV, row[1].mV, zxy), bodyB[0].mV));
        __vector4 vel = __vsubfp(velB, velA);
        __vector4 spin = __vsubfp(bodyB[2].mV, bodyA[2].mV);
        __vector4 linear = __vmaddfp(row[8].mV, __vspltw(vel, 2), __vmaddfp(row[6].mV, __vspltw(vel, 1), __vmaddfp(row[4].mV, __vspltw(vel, 0), row[2].mV)));
        __vector4 angular = __vmaddfp(row[9].mV, __vspltw(spin, 2), __vmaddfp(row[7].mV, __vspltw(spin, 1), __vmaddfp(row[5].mV, __vspltw(spin, 0), row[3].mV)));
        linear = __vaddfp(__vmaxfp(__vaddfp(row[10].mV, linear), zero), __vminfp(__vaddfp(row[11].mV, linear), zero));
        angular = __vaddfp(__vmaxfp(__vaddfp(LastLanes(row[6].mV, row[7].mV, row[10].mV, gather), angular), zero),
                           __vminfp(__vaddfp(LastLanes(row[8].mV, row[9].mV, row[11].mV, gather), angular), zero));
        __vector4 linearDelta = __vsubfp(linear, row[2].mV);
        __vector4 angularDelta = __vsubfp(angular, row[3].mV);
        row[2].mV = linear;
        row[3].mV = angular;

        ApplyJacobianDeltas(jac, bodyA, bodyB, linearDelta, angularDelta, zero, gather);
    }

    // One drive record, one iteration: Isis 0x82BC227C..0x82BC24E4, Horus 0x82BC1FD8..0x82BC2208.
    //
    // The new impulse is clamp((old + J.v) * gain + bias, -limit, limit); the gains are the last lanes of the two impulse rows and
    // stay there (the selects at 0x82BC23B4 / 0x82BC23BC). The limits stand in the last lanes of rows 6, 7, 10 and 8, 9, 11.
    __forceinline void SolveDriveRecord(Jacobian* jac, Vector4* bodyA, Vector4* bodyB, __vector4 zxy, __vector4 yzx, __vector4 gather, __vector4 xyz)
    {
        const __vector4 zero = __vspltisw(0);
        Vector4* row = jac->mRows;
        __dcbt(0, bodyA);
        __dcbt(0, bodyB);

        __vector4 velA = __vnmsubfp(__vperm(bodyA[2].mV, bodyA[2].mV, zxy), __vperm(row[0].mV, row[0].mV, yzx),
                                    __vmaddfp(__vperm(bodyA[2].mV, bodyA[2].mV, yzx), __vperm(row[0].mV, row[0].mV, zxy), bodyA[0].mV));
        __vector4 velB = __vnmsubfp(__vperm(bodyB[2].mV, bodyB[2].mV, zxy), __vperm(row[1].mV, row[1].mV, yzx),
                                    __vmaddfp(__vperm(bodyB[2].mV, bodyB[2].mV, yzx), __vperm(row[1].mV, row[1].mV, zxy), bodyB[0].mV));
        __vector4 vel = __vsubfp(velB, velA);
        __vector4 spin = __vsubfp(bodyB[2].mV, bodyA[2].mV);
        __vector4 linear = __vmaddfp(row[8].mV, __vspltw(vel, 2), __vmaddfp(row[6].mV, __vspltw(vel, 1), __vmaddfp(row[4].mV, __vspltw(vel, 0), row[2].mV)));
        __vector4 angular = __vmaddfp(row[9].mV, __vspltw(spin, 2), __vmaddfp(row[7].mV, __vspltw(spin, 1), __vmaddfp(row[5].mV, __vspltw(spin, 0), row[3].mV)));
        linear = __vmaddfp(linear, __vspltw(row[2].mV, 3), row[10].mV);
        angular = __vmaddfp(angular, __vspltw(row[3].mV, 3), row[11].mV);
        __vector4 linearLimit = LastLanes(row[6].mV, row[7].mV, row[10].mV, gather);
        __vector4 angularLimit = LastLanes(row[8].mV, row[9].mV, row[11].mV, gather);
        linear = __vmaxfp(__vminfp(linear, linearLimit), __vsubfp(zero, linearLimit));
        angular = __vmaxfp(__vminfp(angular, angularLimit), __vsubfp(zero, angularLimit));
        __vector4 linearDelta = __vsubfp(linear, row[2].mV);
        __vector4 angularDelta = __vsubfp(angular, row[3].mV);
        row[2].mV = __vsel(row[2].mV, linear, xyz);
        row[3].mV = __vsel(row[3].mV, angular, xyz);

        ApplyJacobianDeltas(jac, bodyA, bodyB, linearDelta, angularDelta, zero, gather);
    }
} // anonymous namespace

// ARTIST 0x82BC14C0: every contact record becomes its jacobian in place (contact.h, ContactJacobian). The rows of a body that is not
// active are cleared through a mask, the effective masses are inverted by one unrefined estimate, and the words the solver still
// needs travel in the last lanes. Locals are ours; no build has names or lines for them. The records are read by index (0x82BC1568: the
// two dcbt addresses are taken back from row 10). Every value is ARTIST's; not exact: the order inside its runs of 64 is not yet.
void Simulation::ContactBatchBuild()
{
    const __vector4 dt   = rw::math::vpu::VecFloat(GetTimeStep()).mV;
    const __vector4 dtSq = __vmulfp(dt, dt);
    Contact* contacts = static_cast<Contact*>(m_CJ_Stack);

    u32 luCount = m_CT_Count;
    // The constants are loaded behind the test of the count, which the loop does not repeat (0x82BC14DC..0x82BC1568; the PS3 has the same, 0xE64348).
    if (luCount > 0u)
    {
        const __vector4 xyz  = __lvx(Select_1110, 0);
        const __vector4 row2 = __lvx(Swizzle_Z0Z1X1W0, 0);
        const __vector4 row1 = __lvx(Swizzle_Y0Y1Z1W0, 0);
        const __vector4 yzx  = __lvx(Swizzle_YZXW, 0);
        const __vector4 zxy  = __lvx(Swizzle_ZXYW, 0);
        const __vector4 colX = __lvx(Permute_0X0Y1X1Y, 0);
        const __vector4 colY = __lvx(Swizzle_Z0W0Y1X1, 0);
        const __vector4 colZ = __lvx(Swizzle_X0Y0Z1X1, 0);
        const __vector4 x    = __lvx(Select_1000, 0);
        const __vector4 four = __vspltisw(4);
        const __vector4 zero = __vspltisb(0);
        const __vector4 spy  = __vspltisw(8);
        u32 i = luCount;
        do
        {
            Contact* contact = contacts;
            ContactJacobian* jac = reinterpret_cast<ContactJacobian*>(contact);
            __dcbt(0x100, contact);
            __dcbt(0x180, contact);

            __vector4 posA = __lvx(&contact->mPosA, 0);
            __vector4 posB = __lvx(&contact->mPosB, 0);
            __vector4 comA = __lvx(&contact->mComA, 0);
            __vector4 comB = __lvx(&contact->mComB, 0);
            __vector4 ri = __lvx(&contact->mRi, 0);
            __vector4 up = __lvx(&contact->mUp, 0);
            __vector4 at = __lvx(&contact->mAt, 0);
            __vector4 vel = __lvx(&contact->mVel, 0);
            __vector4 fullA = __lvx(&contact->mIfullA, 0);
            __vector4 fullB = __lvx(&contact->mIfullB, 0);
            __vector4 spltA = __lvx(&contact->mIspltA, 0);
            __vector4 spltB = __lvx(&contact->mIspltB, 0);
            __vector4 forceA = __lvx(&contact->mForceA, 0);
            __vector4 forceB = __lvx(&contact->mForceB, 0);
            __vector4 torqueA = __lvx(&contact->mTorqueA, 0);
            __vector4 torqueB = __lvx(&contact->mTorqueB, 0);

            // The state words are read first and hold the masks in the end (0x82BC1590..0x82BC162C).
            __vector4 maskA = __vspltw(spltA, 3);
            __vector4 maskB = __vspltw(spltB, 3);
            __vector4 states = __vor(maskA, maskB);
            __vector4 rA = __vsubfp(posA, comA);
            __vector4 rB = __vsubfp(posB, comB);

            // The reaction ids, the body pointers and the tag keep their words.
            __stvx(__vsel(posA, ri, xyz), &jac->mRi, 0);
            __stvx(__vsel(posB, up, xyz), &jac->mUp, 0);
            __stvx(__vsel(vel, at, xyz), &jac->mAt, 0);
            __stvx(__vsel(comA, rA, xyz), &jac->mRA, 0);
            __stvx(__vsel(comB, rB, xyz), &jac->mRB, 0);

            // The bodies' inverse masses and inertias, cleared when the body is not active.
            maskA = __vand(maskA, four);
            maskB = __vand(maskB, four);
            maskA = __vcmpequw(maskA, four);
            maskB = __vcmpequw(maskB, four);
            fullA = __vsel(zero, fullA, maskA);
            spltA = __vsel(zero, spltA, maskA);
            fullB = __vsel(zero, fullB, maskB);
            spltB = __vsel(zero, spltB, maskB);
            __vector4 upA = __vperm(fullA, spltA, row1);
            __vector4 atA = __vperm(fullA, spltA, row2);
            __vector4 upB = __vperm(fullB, spltB, row1);
            __vector4 atB = __vperm(fullB, spltB, row2);

            // Arm x axis for the normal and the two tangents and arm x torque, for both bodies side by side as in Contact::GenerateFromCollision
            // (contact.h): first every arm.yzx * axis.zxy, then arm.zxy * axis.yzx with the rotations in the same variables. A rotation that is
            // set again holds the first products in front of it (0x82BC16B4..0x82BC1710).
            __vector4 armA = __vperm(rA, rA, yzx);
            __vector4 armB = __vperm(rB, rB, yzx);
            __vector4 cri = __vperm(ri, ri, zxy);
            __vector4 cup = __vperm(up, up, zxy);
            __vector4 cat = __vperm(at, at, zxy);
            __vector4 ctqA = __vperm(torqueA, torqueA, zxy);
            __vector4 ctqB = __vperm(torqueB, torqueB, zxy);
            __vector4 riCrossA = __vmaddfp(armA, cri, zero);
            __vector4 riCrossB = __vmaddfp(armB, cri, zero);
            __vector4 upCrossA = __vmaddfp(armA, cup, zero);
            __vector4 upCrossB = __vmaddfp(armB, cup, zero);
            __vector4 atCrossA = __vmaddfp(armA, cat, zero);
            __vector4 atCrossB = __vmaddfp(armB, cat, zero);
            __vector4 accA = __vnmsubfp(armA, ctqA, forceA);
            __vector4 accB = __vnmsubfp(armB, ctqB, forceB);
            __vector4 apart = __vsubfp(posB, posA);
            __vector4 step = __vmaddfp(vel, dt, zero);
            cri = __vperm(ri, ri, yzx);
            cup = __vperm(up, up, yzx);
            armA = __vperm(rA, rA, zxy);
            armB = __vperm(rB, rB, zxy);
            cat = __vperm(at, at, yzx);
            ctqA = __vperm(torqueA, torqueA, yzx);
            ctqB = __vperm(torqueB, torqueB, yzx);
            riCrossA = __vnmsubfp(armA, cri, riCrossA);
            riCrossB = __vnmsubfp(armB, cri, riCrossB);
            upCrossA = __vnmsubfp(armA, cup, upCrossA);
            upCrossB = __vnmsubfp(armB, cup, upCrossB);
            atCrossA = __vnmsubfp(armA, cat, atCrossA);
            atCrossB = __vnmsubfp(armB, cat, atCrossB);
            accA = __vmaddfp(armA, ctqA, accA);
            accB = __vmaddfp(armB, ctqB, accB);

            // Through the inverse inertia of the body.
            __vector4 riXA = __vspltw(riCrossA, 0);
            __vector4 riXB = __vspltw(riCrossB, 0);
            __vector4 upXA = __vspltw(upCrossA, 0);
            __vector4 upXB = __vspltw(upCrossB, 0);
            __vector4 atXA = __vspltw(atCrossA, 0);
            __vector4 atXB = __vspltw(atCrossB, 0);
            __vector4 riYA = __vspltw(riCrossA, 1);
            __vector4 riYB = __vspltw(riCrossB, 1);
            __vector4 upYA = __vspltw(upCrossA, 1);
            __vector4 upYB = __vspltw(upCrossB, 1);
            __vector4 atYA = __vspltw(atCrossA, 1);
            __vector4 atYB = __vspltw(atCrossB, 1);
            __vector4 riTurnA = __vspltw(riCrossA, 2);
            __vector4 riTurnB = __vspltw(riCrossB, 2);
            __vector4 upTurnA = __vspltw(upCrossA, 2);
            __vector4 upTurnB = __vspltw(upCrossB, 2);
            __vector4 atTurnA = __vspltw(atCrossA, 2);
            __vector4 atTurnB = __vspltw(atCrossB, 2);
            riXA = __vmaddfp(fullA, riXA, zero);
            riXB = __vmaddfp(fullB, riXB, zero);
            upXA = __vmaddfp(fullA, upXA, zero);
            upXB = __vmaddfp(fullB, upXB, zero);
            atXA = __vmaddfp(fullA, atXA, zero);
            atXB = __vmaddfp(fullB, atXB, zero);
            riYA = __vmaddfp(upA, riYA, riXA);
            riYB = __vmaddfp(upB, riYB, riXB);
            upYA = __vmaddfp(upA, upYA, upXA);
            upYB = __vmaddfp(upB, upYB, upXB);
            atYA = __vmaddfp(upA, atYA, atXA);
            atYB = __vmaddfp(upB, atYB, atXB);
            riTurnA = __vmaddfp(atA, riTurnA, riYA);
            riTurnB = __vmaddfp(atB, riTurnB, riYB);
            upTurnA = __vmaddfp(atA, upTurnA, upYA);
            upTurnB = __vmaddfp(atB, upTurnB, upYB);
            atTurnA = __vmaddfp(atA, atTurnA, atYA);
            atTurnB = __vmaddfp(atB, atTurnB, atYB);
            __vector4 invmA = __vspltw(fullA, 3);
            __vector4 invmB = __vspltw(fullB, 3);
            __stvx(__vsel(fullA, riTurnA, xyz), &jac->mTnA, 0);
            __stvx(__vsel(fullB, riTurnB, xyz), &jac->mTnB, 0);
            __stvx(upTurnA, &jac->mTupA, 0);
            __stvx(upTurnB, &jac->mTupB, 0);
            __stvx(atTurnA, &jac->mTatA, 0);
            __stvx(atTurnB, &jac->mTatB, 0);

            // The three effective masses, summed over the transposed products; the axes transposed.
            __vector4 riMass = __vmaddfp(riCrossA, riTurnA, zero);
            __vector4 upMass = __vmaddfp(upCrossA, upTurnA, zero);
            __vector4 atMass = __vmaddfp(atCrossA, atTurnA, zero);
            __vector4 axesHigh = __vmrghw(ri, up);
            riMass = __vmaddfp(riCrossB, riTurnB, riMass);
            accA = __vsel(zero, accA, maskA);
            accB = __vsel(zero, accB, maskB);
            __vector4 acc = __vsubfp(accB, accA);

            // The separation, the rebound and the predicted separation along the axes.
            __vector4 rebound = __vnmsubfp(step, __vspltw(ri, 3), zero);
            __vector4 axesLow = __vmrglw(ri, up);
            upMass = __vmaddfp(upCrossB, upTurnB, upMass);
            atMass = __vmaddfp(atCrossB, atTurnB, atMass);
            __vector4 axesX = __vperm(axesHigh, at, colX);
            __vector4 axesY = __vperm(axesHigh, at, colY);
            __vector4 axesZ = __vperm(axesLow, at, colZ);
            __vector4 ahead = __vaddfp(step, __vaddfp(apart, __vmaddfp(acc, dtSq, zero)));
            __vector4 massHigh = __vmrghw(riMass, upMass);
            __vector4 massLow = __vmrglw(riMass, upMass);
            __vector4 massX = __vperm(massHigh, atMass, colX);
            __vector4 massY = __vperm(massHigh, atMass, colY);
            __vector4 massZ = __vperm(massLow, atMass, colZ);
            __vector4 mass = __vaddfp(__vaddfp(massZ, __vaddfp(massX, invmA)), __vaddfp(massY, invmB));
            __vector4 scale = __vrefp(mass);
            __vector4 apartX = __vspltw(apart, 0);
            __vector4 reboundX = __vspltw(rebound, 0);
            __vector4 aheadX = __vspltw(ahead, 0);
            __vector4 apartY = __vspltw(apart, 1);
            __vector4 reboundY = __vspltw(rebound, 1);
            __vector4 aheadY = __vspltw(ahead, 1);
            __vector4 apartBias = __vspltw(apart, 2);
            __vector4 reboundBias = __vspltw(rebound, 2);
            __vector4 aheadBias = __vspltw(ahead, 2);
            apartX = __vmaddfp(axesX, apartX, zero);
            reboundX = __vmaddfp(axesX, reboundX, zero);
            aheadX = __vmaddfp(axesX, aheadX, zero);
            apartY = __vmaddfp(axesY, apartY, apartX);
            reboundY = __vmaddfp(axesY, reboundY, reboundX);
            aheadY = __vmaddfp(axesY, aheadY, aheadX);
            apartBias = __vmaddfp(axesZ, apartBias, apartY);
            reboundBias = __vmaddfp(axesZ, reboundBias, reboundY);
            aheadBias = __vmaddfp(axesZ, aheadBias, aheadY);
            apartBias = __vmaddfp(apartBias, scale, zero);
            reboundBias = __vmaddfp(reboundBias, scale, zero);
            aheadBias = __vmaddfp(aheadBias, scale, zero);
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
            __stvx(__vsel(__vand(spy, states), axesX, xyz), &jac->mJx, 0);
            __stvx(__vsel(__vspltw(apartBias, 0), __vsubfp(aheadBias, __vand(bounce, x)), xyz), &jac->mBias, 0);
            ++contacts;
            --i;
        } while (i > 0u);
    }
}

// The four solver pipelines: m_MaxIteration sweeps over the records of the frame. Horus is the other three's bodies in one sweep
// (0x82BC1B48, 0x82BC1D88, 0x82BC1FD8).
void Simulation::Anubis_Pipeline()          // 0x82BC11C0, contacts only
{
    u32 iterations = m_MaxIteration;
    if (iterations == 0u)
        return;

    const __vector4 zxy = __lvx(Swizzle_ZXYW, 0);
    const __vector4 yzx = __lvx(Swizzle_YZXW, 0);
    const __vector4 centers = __lvx(Combine_X1X0X0X1, 0);
    const __vector4 pickX = __lvx(Combine_X0X0X0X1, 0);
    const __vector4 pickY = __lvx(Combine_Y0Y0Y0Y1, 0);
    const __vector4 pickZ = __lvx(Combine_Z0Z0Z0Z1, 0);
    const __vector4 xyzx = __lvx(Swizzle_XYZX, 0);
    const __vector4 corner = __lvx(Friction_Filters, 0);
    while (iterations--)
    {
        ContactJacobian* __restrict contact = static_cast<ContactJacobian*>(m_CJ_Stack);
        __dcbt(0x000, contact);
        __dcbt(0x080, contact);
        __dcbt(0x100, contact);
        __dcbt(0x180, contact);
        u32 contacts = m_CT_Count;
        while (contacts--)
        {
            Vector4* __restrict bodyA = ReactionRows(contact->mBodyA);
            Vector4* __restrict bodyB = ReactionRows(contact->mBodyB);
            SolveContactRecord(contact, bodyA, bodyB, zxy, yzx, corner, centers, pickX, pickY, pickZ, xyzx);
            ++contact;
        }
    }
}

void Simulation::Osiris_Pipeline()          // 0x82BC2680, joints only
{
    u32 iterations = m_MaxIteration;
    if (iterations == 0u)
        return;

    const __vector4 zxy = __lvx(Swizzle_ZXYW, 0);
    const __vector4 yzx = __lvx(Swizzle_YZXW, 0);
    const __vector4 gather = __lvx(Transpo_Z0W0W1W1, 0);
    while (iterations--)
    {
        u32 joints = m_JT_Count;
        Jacobian* __restrict joint = static_cast<Jacobian*>(m_JJ_Stack);
        __dcbt(0x000, joint);
        __dcbt(0x080, joint);
        __dcbt(0x100, joint);
        while (joints--)
        {
            Vector4* __restrict bodyA = ReactionRows(joint->mRows[0].mV.u[3]);
            Vector4* __restrict bodyB = ReactionRows(joint->mRows[1].mV.u[3]);
            SolveJointRecord(joint, bodyA, bodyB, zxy, yzx, gather);
            ++joint;
        }
    }
}

void Simulation::Isis_Pipeline()          // 0x82BC2218, drives only
{
    u32 iterations = m_MaxIteration;
    if (iterations == 0u)
        return;

    const __vector4 zxy = __lvx(Swizzle_ZXYW, 0);
    const __vector4 yzx = __lvx(Swizzle_YZXW, 0);
    const __vector4 gather = __lvx(Transpo_Z0W0W1W1, 0);
    const __vector4 xyz = __lvx(Select_1110, 0);
    while (iterations--)
    {
        u32 drives = m_DR_Count;
        Jacobian* __restrict drive = static_cast<Jacobian*>(m_DJ_Stack);
        __dcbt(0x000, drive);
        __dcbt(0x080, drive);
        __dcbt(0x100, drive);
        while (drives--)
        {
            Vector4* __restrict bodyA = ReactionRows(drive->mRows[0].mV.u[3]);
            Vector4* __restrict bodyB = ReactionRows(drive->mRows[1].mV.u[3]);
            SolveDriveRecord(drive, bodyA, bodyB, zxy, yzx, gather, xyz);
            ++drive;
        }
    }
}

void Simulation::Horus_Pipeline()          // 0x82BC1A20, any mix
{
    u32 iterations = m_MaxIteration;
    if (iterations == 0u)
        return;

    const __vector4 zxy = __lvx(Swizzle_ZXYW, 0);
    const __vector4 yzx = __lvx(Swizzle_YZXW, 0);
    const __vector4 centers = __lvx(Combine_X1X0X0X1, 0);
    const __vector4 pickX = __lvx(Combine_X0X0X0X1, 0);
    const __vector4 pickY = __lvx(Combine_Y0Y0Y0Y1, 0);
    const __vector4 pickZ = __lvx(Combine_Z0Z0Z0Z1, 0);
    const __vector4 xyzx = __lvx(Swizzle_XYZX, 0);
    const __vector4 corner = __lvx(Friction_Filters, 0);
    const __vector4 gather = __lvx(Transpo_Z0W0W1W1, 0);
    const __vector4 xyz = __lvx(Select_1110, 0);
    while (iterations--)
    {
        ContactJacobian* __restrict contact = static_cast<ContactJacobian*>(m_CJ_Stack);
        __dcbt(0x000, contact);
        __dcbt(0x080, contact);
        __dcbt(0x100, contact);
        __dcbt(0x180, contact);
        u32 contacts = m_CT_Count;
        while (contacts--)
        {
            Vector4* __restrict bodyA = ReactionRows(contact->mBodyA);
            Vector4* __restrict bodyB = ReactionRows(contact->mBodyB);
            SolveContactRecord(contact, bodyA, bodyB, zxy, yzx, corner, centers, pickX, pickY, pickZ, xyzx);
            ++contact;
        }

        u32 joints = m_JT_Count;
        Jacobian* __restrict joint = static_cast<Jacobian*>(m_JJ_Stack);
        __dcbt(0x000, joint);
        __dcbt(0x080, joint);
        __dcbt(0x100, joint);
        while (joints--)
        {
            Vector4* __restrict bodyA = ReactionRows(joint->mRows[0].mV.u[3]);
            Vector4* __restrict bodyB = ReactionRows(joint->mRows[1].mV.u[3]);
            SolveJointRecord(joint, bodyA, bodyB, zxy, yzx, gather);
            ++joint;
        }

        u32 drives = m_DR_Count;
        Jacobian* __restrict drive = static_cast<Jacobian*>(m_DJ_Stack);
        __dcbt(0x000, drive);
        __dcbt(0x080, drive);
        __dcbt(0x100, drive);
        while (drives--)
        {
            Vector4* __restrict bodyA = ReactionRows(drive->mRows[0].mV.u[3]);
            Vector4* __restrict bodyB = ReactionRows(drive->mRows[1].mV.u[3]);
            SolveDriveRecord(drive, bodyA, bodyB, zxy, yzx, gather, xyz);
            ++drive;
        }
    }
}

} // namespace physics
} // namespace rw
