#include "vendor/renderware/physics/Jacobian.hpp"
#include "vendor/renderware/physics/Joint.hpp"
#include "rw/physics/quaternion.h"
#include "rw/physics/simulation.h"
#include "rw/physics/xenonconstants.h"
#include "rw/math/fpu/constants.h"


// rw::physics::JointJacobian::Build, ARTIST 0x82BC42E8.
//
// A joint is an inequality constraint: its linear half is a box along the axes of the linear frame, its angular half a swing and
// twist limit, and every row carries a lower and an upper bound where a drive (DriveJacobian_Build.cpp) has an impulse and a
// limit. The record is the drive's: anchor arms, two zero rows, the six axes transposed and scaled by the inverse effective
// masses with the bounds in their last lanes, and the three groups of inverse inertia products.
// The first half is written with the vector classes, the second (from 0x82BC4B34) with bare vector operations. Locals are ours:
// no build has names for them.

namespace rw
{
namespace physics
{

void JointJacobian::Build(const Joint& joint, Simulation* stasis)
{
    using rw::math::vpu::Matrix33;
    using rw::math::vpu::VecFloat;
    using rw::math::vpu::Vector3;

    const JointFrames& frames = *joint.m_skel;
    const JointLimits& limits = *joint.m_limit;
    const RigidBody&   bodyA  = *joint.m_bodyA;
    const RigidBody&   bodyB  = *joint.m_bodyB;

    Jacobian_RQD rqd;

    rw::math::vpu::Quaternion childFrame  = Multiply(bodyA.mQuat, frames.GetChildAngularFrame());
    rw::math::vpu::Quaternion parentFrame = Multiply(bodyB.mQuat, frames.GetParentAngularFrame());
    rw::math::vpu::Quaternion linearFrame = Multiply(bodyB.mQuat, frames.GetParentLinearFrame());
    Quaternion qA(childFrame);
    Quaternion qB(parentFrame);
    Quaternion qL(linearFrame);

    rqd.Create(&qA, &qB);

    // The last column of the matrix is the relative rotation itself (0x82BC448C..0x82BC44AC).
    f32 w0 = rqd.RowW(0u);
    f32 w1 = rqd.RowW(1u);
    f32 w2 = rqd.RowW(2u);
    Quaternion qRel;
    qRel.x = w0;
    qRel.y = w1;
    qRel.z = w2;
    qRel.w = rqd.RowW(3u);

    Matrix33 mA   = qA.UnitQuaternionToMatrix();
    Matrix33 mB   = qB.UnitQuaternionToMatrix();
    Matrix33 mL   = qL.UnitQuaternionToMatrix();
    Matrix33 mRel = qRel.UnitQuaternionToMatrix();

    VecFloat dt(stasis->GetTimeStep());

    // The anchors and the velocity each has at the end of the step (0x82BC4500..0x82BC4668).
    Vector3 rA = Mult(frames.GetChildPosition(), Matrix33(LoadVector3(bodyA.mRi), LoadVector3(bodyA.mUp), LoadVector3(bodyA.mAt)));
    Vector3 rB = Mult(frames.GetParentPosition(), Matrix33(LoadVector3(bodyB.mRi), LoadVector3(bodyB.mUp), LoadVector3(bodyB.mAt)));
    Vector3 velA = PointMotion(bodyA.mVel, bodyA.mOmega, rA)
                 + PointMotion(bodyA.mForce, bodyA.mTorque, rA) * dt;
    Vector3 velB = PointMotion(bodyB.mVel, bodyB.mOmega, rB)
                 + PointMotion(bodyB.mForce, bodyB.mTorque, rB) * dt;
    Vector3 vel  = velB - velA;
    Vector3 disp = (LoadVector3(bodyB.mCom) + rB) - (LoadVector3(bodyA.mCom) + rA) + vel * dt;

    // The linear box (0x82BC4670..0x82BC46D8).
    Vector3 velLocal(Dot(vel, mL.xAxis), Dot(vel, mL.yAxis), Dot(vel, mL.zAxis));
    Vector3 dispLocal(Dot(disp, mL.xAxis), Dot(disp, mL.yAxis), Dot(disp, mL.zAxis));
    Vector3 linMin = (velLocal - limits.GetLinearVelocityLimit()) * dt;
    Vector3 linMax = (velLocal + limits.GetLinearVelocityLimit()) * dt;
    Vector3 boxMin = dispLocal - limits.GetPositionLimit();
    Vector3 boxMax = dispLocal + limits.GetPositionLimit();
    Vector3 linLo  = Max(boxMin, Min(linMin, boxMax));
    Vector3 linHi  = Min(boxMax, Max(linMax, boxMin));

    // The angular rows: lane x is the twist, y and z are the two swing axes.
    Vector3 axisT, axis1, axis2;
    Vector3 angLo(-rw::math::fpu::MAX_FLOAT, -rw::math::fpu::MAX_FLOAT, -rw::math::fpu::MAX_FLOAT);
    Vector3 angHi(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);

    switch (limits.GetSwingType())
    {
    case SWING_LOCKED:
        angLo.SetY(2.0f * w1);
        angHi.SetY(2.0f * w1);
        axis1 = Vector3(__lvx(&rqd.mData[4], 0));
        angLo.SetZ(2.0f * w2);
        angHi.SetZ(2.0f * w2);
        axis2 = Vector3(__lvx(&rqd.mData[8], 0));
        break;

    case SWING_HINGE:
        axis1 = mB.yAxis;
        if (limits.GetTwistType() == TWIST_LOCKED)
        {
            angLo.SetZ(2.0f * w2);
            angHi.SetZ(2.0f * w2);
            axis2 = Vector3(__lvx(&rqd.mData[8], 0));
        }
        else
        {
            angLo.SetZ(-mRel.yAxis.GetX());
            angHi.SetZ(-mRel.yAxis.GetX());
            axis2 = Cross(mA.xAxis, mB.yAxis);
        }
        // The sign of the denominator turns the inequality round (0x82BC483C..0x82BC4880).
        if (mRel.zAxis.GetX().GetFloat() != 0.0f)
        {
            f32 bound = (limits.GetSwingLimit() - mRel.xAxis.GetX().GetFloat()) / mRel.zAxis.GetX().GetFloat();
            if (mRel.zAxis.GetX().GetFloat() < 0.0f)
            {
                angHi.SetY(bound);
            }
            else
            {
                angLo.SetY(bound);
            }
        }
        break;

    case SWING_AXLE:
        axis1 = mB.yAxis;
        if (limits.GetTwistType() == TWIST_LOCKED)
        {
            angLo.SetZ(2.0f * w2);
            angHi.SetZ(2.0f * w2);
            axis2 = Vector3(__lvx(&rqd.mData[8], 0));
        }
        else
        {
            angLo.SetZ(-mRel.yAxis.GetX());
            angHi.SetZ(-mRel.yAxis.GetX());
            axis2 = Cross(mA.xAxis, mB.yAxis);
        }
        break;

    case SWING_CONE:
        // Below this cosine the two swing axes count as crossed (the pooled word at 0x821817E0, loaded on its own at 0x82BC4884).
        if (mRel.xAxis.GetX().GetFloat() < 0.99999f)
        {
            f32 recipSine = 1.0f / Sqrt(mRel.yAxis.GetX() * mRel.yAxis.GetX() + mRel.zAxis.GetX() * mRel.zAxis.GetX()).GetFloat();
            axis1 = Cross(mA.xAxis, mB.xAxis) * VecFloat(recipSine);
            angLo.SetY((limits.GetSwingLimit() - mRel.xAxis.GetX().GetFloat()) * recipSine);
            axis2 = Cross(axis1, mA.xAxis);
            break;
        }
        // parallel axes: the swing is free

    default:
        axis1 = mB.yAxis;
        axis2 = mB.zAxis;
        break;
    }

    switch (limits.GetTwistType())
    {
    case TWIST_LOCKED:
        angLo.SetX(2.0f * w0);
        angHi.SetX(2.0f * w0);
        axisT = Vector3(__lvx(&rqd.mData[0], 0));
        break;

    case TWIST_ARC:
        {
            axisT = mA.xAxis;
            f32 sine   = VecFloat(mRel.yAxis.GetZ().GetFloat() - mRel.zAxis.GetY().GetFloat());
            f32 cosine = VecFloat(mRel.yAxis.GetY().GetFloat() + mRel.zAxis.GetZ().GetFloat());
            if (sine != 0.0f)
            {
                f32 bound = ((mRel.xAxis.GetX().GetFloat() + 1.0f) * limits.GetTwistLimit() - cosine) / sine;
                if (sine < 0.0f)
                {
                    angHi.SetX(bound);
                }
                else
                {
                    angLo.SetX(bound);
                }
            }
        }
        break;

    default:
        axisT = mB.xAxis;
        break;
    }

    // The angular box, the linear one's shape (0x82BC4AC4..0x82BC4B30, 0x82BC4FB0..0x82BC5008).
    Vector3 omega = (LoadVector3(bodyB.mOmega) - LoadVector3(bodyA.mOmega)) + (LoadVector3(bodyB.mTorque) - LoadVector3(bodyA.mTorque)) * dt;
    Vector3 omegaLocal(Dot(axisT, omega), Dot(axis1, omega), Dot(axis2, omega));
    Vector3 coneMin = angLo + omegaLocal * dt;
    Vector3 coneMax = angHi + omegaLocal * dt;
    Vector3 angMin  = (omegaLocal - limits.GetAngularVelocityLimit()) * dt;
    Vector3 angMax  = (omegaLocal + limits.GetAngularVelocityLimit()) * dt;
    angLo = Max(coneMin, Min(angMin, coneMax));
    angHi = Min(coneMax, Max(angMax, coneMin));

    const __vector4 yzx = __lvx(Swizzle_YZXW, 0);
    const __vector4 zxy = __lvx(Swizzle_ZXYW, 0);
    const __vector4 armA = rA.mV;
    const __vector4 armB = rB.mV;
    const __vector4 lin0 = mL.xAxis.mV;
    const __vector4 lin1 = mL.yAxis.mV;
    const __vector4 lin2 = mL.zAxis.mV;
    const __vector4 angT = axisT.mV;
    const __vector4 ang1 = axis1.mV;
    const __vector4 ang2 = axis2.mV;
    const __vector4 linMinV = linLo.mV;
    const __vector4 linMaxV = linHi.mV;
    const __vector4 angMinV = angLo.mV;
    const __vector4 angMaxV = angHi.mV;

    // __restrict as in the solver (Jacobian.cpp): without it dcbz128 gives every address-taken local a stack slot of its own and the
    // frame grows from ARTIST's 0x2A0 to 0x4B0.
    rw::math::vpu::Vector4* __restrict row = mRows;
    __dcbz128(0x000, row);
    __dcbz128(0x080, row);
    __dcbz128(0x100, row);
    __dcbt(0, &bodyA);
    __dcbt(0, &bodyB);

    // A body that is not active has no inverse mass and no inverse inertia (0x82BC4B54..0x82BC4BF4).
    const __vector4 zero = __vspltisb(0);
    const __vector4 four = __vspltisw(4);
    const __vector4 xyz  = __lvx(Select_1110, 0);

    __vector4 fullA  = __lvx(&bodyA.mIfull, 0);
    __vector4 spltA  = __lvx(&bodyA.mIsplt, 0);
    __vector4 fullB  = __lvx(&bodyB.mIfull, 0);
    __vector4 spltB  = __lvx(&bodyB.mIsplt, 0);
    __vector4 maskA  = __vcmpequw(__vand(__vspltw(spltA, 3), four), four);
    __vector4 maskB  = __vcmpequw(__vand(__vspltw(spltB, 3), four), four);
    __vector4 activeFullA = __vsel(zero, fullA, maskA);
    __vector4 activeSpltA = __vsel(zero, spltA, maskA);
    __vector4 activeFullB = __vsel(zero, fullB, maskB);
    __vector4 activeSpltB = __vsel(zero, spltB, maskB);

    row[0].mV = __vsel(__lvx(&bodyA.mCom, 0), armA, xyz);
    row[1].mV = __vsel(__lvx(&bodyB.mCom, 0), armB, xyz);
    row[2].mV = zero;
    row[3].mV = zero;

    __vector4 upA = __vperm(activeFullA, activeSpltA, __lvx(Swizzle_Y0Y1Z1W0, 0));
    __vector4 atA = __vperm(activeFullA, activeSpltA, __lvx(Swizzle_Z0Z1X1W0, 0));
    __vector4 upB = __vperm(activeFullB, activeSpltB, __lvx(Swizzle_Y0Y1Z1W0, 0));
    __vector4 atB = __vperm(activeFullB, activeSpltB, __lvx(Swizzle_Z0Z1X1W0, 0));

    // The arms crossed with the linear axes (0x82BC4BD0..0x82BC4CB4).
    __vector4 crossA0 = __vnmsubfp(__vperm(armA, armA, zxy), __vperm(lin0, lin0, yzx), __vmaddfp(__vperm(armA, armA, yzx), __vperm(lin0, lin0, zxy), zero));
    __vector4 crossA1 = __vnmsubfp(__vperm(armA, armA, zxy), __vperm(lin1, lin1, yzx), __vmaddfp(__vperm(armA, armA, yzx), __vperm(lin1, lin1, zxy), zero));
    __vector4 crossA2 = __vnmsubfp(__vperm(armA, armA, zxy), __vperm(lin2, lin2, yzx), __vmaddfp(__vperm(armA, armA, yzx), __vperm(lin2, lin2, zxy), zero));
    __vector4 crossB0 = __vnmsubfp(__vperm(armB, armB, zxy), __vperm(lin0, lin0, yzx), __vmaddfp(__vperm(armB, armB, yzx), __vperm(lin0, lin0, zxy), zero));
    __vector4 crossB1 = __vnmsubfp(__vperm(armB, armB, zxy), __vperm(lin1, lin1, yzx), __vmaddfp(__vperm(armB, armB, yzx), __vperm(lin1, lin1, zxy), zero));
    __vector4 crossB2 = __vnmsubfp(__vperm(armB, armB, zxy), __vperm(lin2, lin2, yzx), __vmaddfp(__vperm(armB, armB, yzx), __vperm(lin2, lin2, zxy), zero));

    // Each through the inverse inertia of its body, and the angular axes through both.
    __vector4 linA0 = TransformRows(crossA0, activeFullA, upA, atA, zero);
    __vector4 linA1 = TransformRows(crossA1, activeFullA, upA, atA, zero);
    __vector4 linA2 = TransformRows(crossA2, activeFullA, upA, atA, zero);
    __vector4 linB0 = TransformRows(crossB0, activeFullB, upB, atB, zero);
    __vector4 linB1 = TransformRows(crossB1, activeFullB, upB, atB, zero);
    __vector4 linB2 = TransformRows(crossB2, activeFullB, upB, atB, zero);
    __vector4 angA0 = TransformRows(angT, activeFullA, upA, atA, zero);
    __vector4 angA1 = TransformRows(ang1, activeFullA, upA, atA, zero);
    __vector4 angA2 = TransformRows(ang2, activeFullA, upA, atA, zero);
    __vector4 angB0 = TransformRows(angT, activeFullB, upB, atB, zero);
    __vector4 angB1 = TransformRows(ang1, activeFullB, upB, atB, zero);
    __vector4 angB2 = TransformRows(ang2, activeFullB, upB, atB, zero);

    // The three groups; the products of B's angular axes fill the last lanes (0x82BC4DD0..0x82BC4F30).
    const __vector4 withX = __lvx(Combine_X0Y0Z0X1, 0);
    const __vector4 withY = __lvx(Combine_X0Y0Z0Y1, 0);
    const __vector4 withZ = __lvx(Combine_X0Y0Z0Z1, 0);
    row[12].mV = lin0;
    row[13].mV = __vperm(linA0, angB0, withX);
    row[14].mV = __vperm(angA0, angB0, withY);
    row[15].mV = __vperm(linB0, angB0, withZ);
    row[16].mV = __vsel(activeFullA, lin1, xyz);
    row[17].mV = __vperm(linA1, angB1, withX);
    row[18].mV = __vperm(angA1, angB1, withY);
    row[19].mV = __vperm(linB1, angB1, withZ);
    row[20].mV = __vsel(activeFullB, lin2, xyz);
    row[21].mV = __vperm(linA2, angB2, withX);
    row[22].mV = __vperm(angA2, angB2, withY);
    row[23].mV = __vperm(linB2, angB2, withZ);
    // reinterpret_cast: the joint's address is the word at 0xCC (ARTIST 0x82BC502C stw r27)
    row[12].mV.u[3] = reinterpret_cast<u32>(&joint);

    // The six effective masses, summed over the transposed products (0x82BC4E48..0x82BC4FA8). The estimates are not refined, and
    // the angular one is halved: its rows are derivatives of half angles.
    __vector4 mass0 = __vmaddfp(crossB0, linB0, __vmaddfp(crossA0, linA0, zero));
    __vector4 mass1 = __vmaddfp(crossB1, linB1, __vmaddfp(crossA1, linA1, zero));
    __vector4 mass2 = __vmaddfp(crossB2, linB2, __vmaddfp(crossA2, linA2, zero));
    __vector4 inertia0 = __vmaddfp(__vaddfp(angA0, angB0), angT, zero);
    __vector4 inertia1 = __vmaddfp(__vaddfp(angA1, angB1), ang1, zero);
    __vector4 inertia2 = __vmaddfp(__vaddfp(angA2, angB2), ang2, zero);

    const __vector4 rowX = __lvx(Permute_0X0Y1X1Y, 0);
    const __vector4 rowY = __lvx(Swizzle_Z0W0Y1X1, 0);
    const __vector4 rowZ = __lvx(Swizzle_X0Y0Z1X1, 0);
    __vector4 massHigh = __vmrghw(mass0, mass1);
    __vector4 massLow  = __vmrglw(mass0, mass1);
    __vector4 inertiaHigh = __vmrghw(inertia0, inertia1);
    __vector4 inertiaLow  = __vmrglw(inertia0, inertia1);
    __vector4 invMass = __vaddfp(__vspltw(activeFullA, 3), __vspltw(activeFullB, 3));
    __vector4 linSum = __vaddfp(__vaddfp(__vperm(massLow, mass2, rowZ), __vperm(massHigh, mass2, rowY)),
                                __vaddfp(__vperm(massHigh, mass2, rowX), invMass));
    __vector4 angSum = __vaddfp(__vperm(inertiaLow, inertia2, rowZ),
                                __vaddfp(__vperm(inertiaHigh, inertia2, rowX), __vperm(inertiaHigh, inertia2, rowY)));
    __vector4 linScale = __vrefp(linSum);
    __vector4 angScale = __vmaddfp(__vrefp(angSum), __lvx(OneHalf, 0), zero);

    // The transposed axes, scaled, with the bounds in the last lanes (0x82BC4FCC..0x82BC5078).
    __vector4 linHigh = __vmrghw(lin0, lin1);
    __vector4 linLow  = __vmrglw(lin0, lin1);
    __vector4 angHigh = __vmrghw(angT, ang1);
    __vector4 angLow  = __vmrglw(angT, ang1);
    __vector4 linX = __vmaddfp(__vperm(linHigh, lin2, rowX), linScale, zero);
    __vector4 linY = __vmaddfp(__vperm(linHigh, lin2, rowY), linScale, zero);
    __vector4 linZ = __vmaddfp(__vperm(linLow, lin2, rowZ), linScale, zero);
    __vector4 angX = __vmaddfp(__vperm(angHigh, ang2, rowX), angScale, zero);
    __vector4 angY = __vmaddfp(__vperm(angHigh, ang2, rowY), angScale, zero);
    __vector4 angZ = __vmaddfp(__vperm(angLow, ang2, rowZ), angScale, zero);
    __vector4 linLower = __vmaddfp(linMinV, linScale, zero);
    __vector4 linUpper = __vmaddfp(linMaxV, linScale, zero);
    __vector4 angLower = __vmaddfp(angMinV, angScale, zero);
    __vector4 angUpper = __vmaddfp(angMaxV, angScale, zero);

    row[4].mV  = linX;
    row[5].mV  = angX;
    row[6].mV  = __vperm(linY, angLower, withX);
    row[7].mV  = __vperm(angY, angLower, withY);
    row[8].mV  = __vperm(linZ, angUpper, withX);
    row[9].mV  = __vperm(angZ, angUpper, withY);
    row[10].mV = __vperm(linLower, angLower, withZ);
    row[11].mV = __vperm(linUpper, angUpper, withZ);
    row[4].mV.u[3] = joint.m_spy;
}

} // namespace physics
} // namespace rw
