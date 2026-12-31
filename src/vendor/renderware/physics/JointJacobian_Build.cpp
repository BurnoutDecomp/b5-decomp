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
// no build has names for them. Every value of both halves is ARTIST's; not exact: their order inside its runs of 64 is not yet.

namespace rw
{
namespace physics
{

void JointJacobian::Build(const Joint& joint, Simulation* stasis)
{
    using rw::math::vpu::Matrix33;
    using rw::math::vpu::VecFloat;
    using rw::math::vpu::Vector3;
    using rw::math::vpu::Vector4;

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

    // The anchors and the velocity each has at the end of the step (0x82BC4500..0x82BC4668). The lower bounds are set in front of the
    // velocities, the upper ones behind the box (0x82BC4614 / 0x82BC46DC).
    Vector3 rA = Mult(frames.GetChildPosition(), Matrix33(LoadVector3(bodyA.mRi), LoadVector3(bodyA.mUp), LoadVector3(bodyA.mAt)));
    Vector3 rB = Mult(frames.GetParentPosition(), Matrix33(LoadVector3(bodyB.mRi), LoadVector3(bodyB.mUp), LoadVector3(bodyB.mAt)));
    VecFloat dt(stasis->GetTimeStep());
    Vector3 angLo(-rw::math::fpu::MAX_FLOAT, -rw::math::fpu::MAX_FLOAT, -rw::math::fpu::MAX_FLOAT);
    Vector3 velA = PointMotion(bodyA.mVel, bodyA.mOmega, rA);
    Vector3 velB = PointMotion(bodyB.mVel, bodyB.mOmega, rB);
    Vector3 accA = PointMotion(bodyA.mForce, bodyA.mTorque, rA);
    Vector3 accB = PointMotion(bodyB.mForce, bodyB.mTorque, rB);
    velA = velA + accA * dt;
    velB = velB + accB * dt;
    Vector3 posA = LoadVector3(bodyA.mCom) + rA;
    Vector3 posB = LoadVector3(bodyB.mCom) + rB;
    Vector3 vel = velB - velA;
    Vector3 disp = posB - posA + vel * dt;

    // The linear box (0x82BC4670..0x82BC46D8).
    Vector3 velLocal(Dot(vel, mL.xAxis), Dot(vel, mL.yAxis), Dot(vel, mL.zAxis));
    Vector3 dispLocal(Dot(disp, mL.xAxis), Dot(disp, mL.yAxis), Dot(disp, mL.zAxis));
    Vector3 linMin = (velLocal - limits.GetLinearVelocityLimit()) * dt;
    Vector3 linMax = (velLocal + limits.GetLinearVelocityLimit()) * dt;
    Vector3 boxMin = dispLocal - limits.GetPositionLimit();
    Vector3 boxMax = dispLocal + limits.GetPositionLimit();
    Vector3 linLo  = Max(boxMin, Min(linMin, boxMax));
    Vector3 linHi  = Min(boxMax, Max(linMax, boxMin));

    Vector3 angHi(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);

    // The angular rows: lane x is the twist, y and z are the two swing axes.
    Vector3 axisT, axis1, axis2;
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
        // The constant is the literal 0x821817E0 (0x82BC4884); the default case's block stands before the cone's (0x82BC4894).
        if (!(mRel.xAxis.GetX().GetFloat() < 0.99999f))
        {
            axis1 = mB.yAxis;
            axis2 = mB.zAxis;
            break;
        }
        {
            f32 recipSine = 1.0f / Sqrt(mRel.yAxis.GetX() * mRel.yAxis.GetX() + mRel.zAxis.GetX() * mRel.zAxis.GetX()).GetFloat();
            axis1 = Cross(mA.xAxis, mB.xAxis) * VecFloat(recipSine);
            angLo.SetY((limits.GetSwingLimit() - mRel.xAxis.GetX().GetFloat()) * recipSine);
            axis2 = Cross(axis1, mA.xAxis);
        }
        break;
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
    const Vector4 armA = rA.mV;
    const Vector4 armB = rB.mV;
    const Vector4 lin0 = mL.xAxis.mV;
    const Vector4 lin1 = mL.yAxis.mV;
    const Vector4 lin2 = mL.zAxis.mV;
    const Vector4 angT = axisT.mV;
    const Vector4 ang1 = axis1.mV;
    const Vector4 ang2 = axis2.mV;
    const Vector4 linMinV = linLo.mV;
    const Vector4 linMaxV = linHi.mV;
    const Vector4 angMinV = angLo.mV;
    const Vector4 angMaxV = angHi.mV;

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

    // The state words hold the masks in the end (0x82BC4B60..0x82BC4B98). The second half works on both bodies side by side, as
    // ContactBatchBuild and Contact::GenerateFromCollision do.
    Vector4 spltA = __lvx(&bodyA.mIsplt, 0);
    Vector4 spltB = __lvx(&bodyB.mIsplt, 0);
    Vector4 fullA = __lvx(&bodyA.mIfull, 0);
    Vector4 fullB = __lvx(&bodyB.mIfull, 0);
    Vector4 maskA = __vspltw(spltA, 3);
    Vector4 maskB = __vspltw(spltB, 3);
    maskA = __vand(four, maskA);
    maskB = __vand(four, maskB);
    maskA = __vcmpequw(maskA, four);
    maskB = __vcmpequw(maskB, four);
    Vector4 activeFullA = __vsel(zero, fullA, maskA);
    Vector4 activeSpltA = __vsel(zero, spltA, maskA);
    Vector4 activeFullB = __vsel(zero, fullB, maskB);
    Vector4 activeSpltB = __vsel(zero, spltB, maskB);

    // The arms and two clear impulse rows.
    row[2].mV = zero;
    row[3].mV = zero;
    row[1].mV = __vsel(__lvx(&bodyB.mCom, 0), armB, xyz);
    row[0].mV = __vsel(__lvx(&bodyA.mCom, 0), armA, xyz);
    Vector4 upA = __vperm(activeFullA, activeSpltA, __lvx(Swizzle_Y0Y1Z1W0, 0));
    Vector4 atA = __vperm(activeFullA, activeSpltA, __lvx(Swizzle_Z0Z1X1W0, 0));
    Vector4 upB = __vperm(activeFullB, activeSpltB, __lvx(Swizzle_Y0Y1Z1W0, 0));
    Vector4 atB = __vperm(activeFullB, activeSpltB, __lvx(Swizzle_Z0Z1X1W0, 0));

    // The arms crossed with the linear axes: every arm.yzx * axis.zxy first, then arm.zxy * axis.yzx (0x82BC4C14..0x82BC4CB4).
    Vector4 lin0zxy = __vperm(lin0, lin0, zxy);
    Vector4 lin1zxy = __vperm(lin1, lin1, zxy);
    Vector4 lin2zxy = __vperm(lin2, lin2, zxy);
    Vector4 crossA0 = __vmaddfp(__vperm(armA, armA, yzx), lin0zxy, zero);
    Vector4 crossB0 = __vmaddfp(__vperm(armB, armB, yzx), lin0zxy, zero);
    Vector4 crossA1 = __vmaddfp(__vperm(armA, armA, yzx), lin1zxy, zero);
    Vector4 crossB1 = __vmaddfp(__vperm(armB, armB, yzx), lin1zxy, zero);
    Vector4 crossA2 = __vmaddfp(__vperm(armA, armA, yzx), lin2zxy, zero);
    Vector4 crossB2 = __vmaddfp(__vperm(armB, armB, yzx), lin2zxy, zero);
    Vector4 lin0yzx = __vperm(lin0, lin0, yzx);
    Vector4 lin1yzx = __vperm(lin1, lin1, yzx);
    Vector4 lin2yzx = __vperm(lin2, lin2, yzx);
    crossA0 = __vnmsubfp(__vperm(armA, armA, zxy), lin0yzx, crossA0);
    crossB0 = __vnmsubfp(__vperm(armB, armB, zxy), lin0yzx, crossB0);
    crossA1 = __vnmsubfp(__vperm(armA, armA, zxy), lin1yzx, crossA1);
    crossB1 = __vnmsubfp(__vperm(armB, armB, zxy), lin1yzx, crossB1);
    crossA2 = __vnmsubfp(__vperm(armA, armA, zxy), lin2yzx, crossA2);
    crossB2 = __vnmsubfp(__vperm(armB, armB, zxy), lin2yzx, crossB2);

    // The angular axes through both inverse inertias; they stand in front of the linear ones (0x82BC4CA4..0x82BC4D2C).
    Vector4 angX0 = __vspltw(angT, 0);
    Vector4 angX1 = __vspltw(ang1, 0);
    Vector4 angX2 = __vspltw(ang2, 0);
    Vector4 angY0 = __vspltw(angT, 1);
    Vector4 angY1 = __vspltw(ang1, 1);
    Vector4 angY2 = __vspltw(ang2, 1);
    Vector4 angA0 = __vmaddfp(activeFullA, angX0, zero);
    Vector4 angB0 = __vmaddfp(activeFullB, angX0, zero);
    Vector4 angA1 = __vmaddfp(activeFullA, angX1, zero);
    Vector4 angB1 = __vmaddfp(activeFullB, angX1, zero);
    Vector4 angA2 = __vmaddfp(activeFullA, angX2, zero);
    Vector4 angB2 = __vmaddfp(activeFullB, angX2, zero);
    Vector4 angZ0 = __vspltw(angT, 2);
    Vector4 angZ1 = __vspltw(ang1, 2);
    Vector4 angZ2 = __vspltw(ang2, 2);
    angA0 = __vmaddfp(upA, angY0, angA0);
    angB0 = __vmaddfp(upB, angY0, angB0);
    angA1 = __vmaddfp(upA, angY1, angA1);
    angB1 = __vmaddfp(upB, angY1, angB1);
    angA2 = __vmaddfp(upA, angY2, angA2);
    angB2 = __vmaddfp(upB, angY2, angB2);
    angA0 = __vmaddfp(atA, angZ0, angA0);
    angB0 = __vmaddfp(atB, angZ0, angB0);
    angA1 = __vmaddfp(atA, angZ1, angA1);
    angB1 = __vmaddfp(atB, angZ1, angB1);
    angA2 = __vmaddfp(atA, angZ2, angA2);
    angB2 = __vmaddfp(atB, angZ2, angB2);

    // Each cross product through the inverse inertia of its body.
    Vector4 linXA0 = __vspltw(crossA0, 0);
    Vector4 linXB0 = __vspltw(crossB0, 0);
    Vector4 linXA1 = __vspltw(crossA1, 0);
    Vector4 linXB1 = __vspltw(crossB1, 0);
    Vector4 linXA2 = __vspltw(crossA2, 0);
    Vector4 linXB2 = __vspltw(crossB2, 0);
    Vector4 linYA0 = __vspltw(crossA0, 1);
    Vector4 linYB0 = __vspltw(crossB0, 1);
    Vector4 linYA1 = __vspltw(crossA1, 1);
    Vector4 linYB1 = __vspltw(crossB1, 1);
    Vector4 linYA2 = __vspltw(crossA2, 1);
    Vector4 linYB2 = __vspltw(crossB2, 1);
    linXA0 = __vmaddfp(activeFullA, linXA0, zero);
    linXB0 = __vmaddfp(activeFullB, linXB0, zero);
    linXA1 = __vmaddfp(activeFullA, linXA1, zero);
    linXB1 = __vmaddfp(activeFullB, linXB1, zero);
    linXA2 = __vmaddfp(activeFullA, linXA2, zero);
    linXB2 = __vmaddfp(activeFullB, linXB2, zero);
    Vector4 linA0 = __vspltw(crossA0, 2);
    Vector4 linB0 = __vspltw(crossB0, 2);
    Vector4 linA1 = __vspltw(crossA1, 2);
    Vector4 linB1 = __vspltw(crossB1, 2);
    Vector4 linA2 = __vspltw(crossA2, 2);
    Vector4 linB2 = __vspltw(crossB2, 2);
    linYA0 = __vmaddfp(upA, linYA0, linXA0);
    linYB0 = __vmaddfp(upB, linYB0, linXB0);
    linYA1 = __vmaddfp(upA, linYA1, linXA1);
    linYB1 = __vmaddfp(upB, linYB1, linXB1);
    linYA2 = __vmaddfp(upA, linYA2, linXA2);
    linYB2 = __vmaddfp(upB, linYB2, linXB2);
    linA0 = __vmaddfp(atA, linA0, linYA0);
    linB0 = __vmaddfp(atB, linB0, linYB0);
    linA1 = __vmaddfp(atA, linA1, linYA1);
    linB1 = __vmaddfp(atB, linB1, linYB1);
    linA2 = __vmaddfp(atA, linA2, linYA2);
    linB2 = __vmaddfp(atB, linB2, linYB2);

    // The three groups; the products of B's angular axes fill the last lanes (0x82BC4DD0..0x82BC4F30).
    row[12].mV = lin0;
    row[13].mV = __vperm(linA0, angB0, __lvx(Combine_X0Y0Z0X1, 0));
    row[14].mV = __vperm(angA0, angB0, __lvx(Combine_X0Y0Z0Y1, 0));
    row[15].mV = __vperm(linB0, angB0, __lvx(Combine_X0Y0Z0Z1, 0));
    row[16].mV = __vsel(activeFullA, lin1, xyz);
    row[17].mV = __vperm(linA1, angB1, __lvx(Combine_X0Y0Z0X1, 0));
    row[18].mV = __vperm(angA1, angB1, __lvx(Combine_X0Y0Z0Y1, 0));
    row[19].mV = __vperm(linB1, angB1, __lvx(Combine_X0Y0Z0Z1, 0));
    row[20].mV = __vsel(activeFullB, lin2, xyz);
    row[21].mV = __vperm(linA2, angB2, __lvx(Combine_X0Y0Z0X1, 0));
    row[22].mV = __vperm(angA2, angB2, __lvx(Combine_X0Y0Z0Y1, 0));
    row[23].mV = __vperm(linB2, angB2, __lvx(Combine_X0Y0Z0Z1, 0));

    // The six effective masses, summed over the transposed products (0x82BC4E48..0x82BC4FA8). The estimates are not refined, and
    // the angular one is halved: its rows are derivatives of half angles.
    Vector4 mass0 = __vmaddfp(linA0, crossA0, zero);
    mass0 = __vmaddfp(linB0, crossB0, mass0);
    Vector4 inertia0 = __vaddfp(angA0, angB0);
    inertia0 = __vmaddfp(angT, inertia0, zero);
    Vector4 mass1 = __vmaddfp(linA1, crossA1, zero);
    mass1 = __vmaddfp(linB1, crossB1, mass1);
    Vector4 inertia1 = __vaddfp(angA1, angB1);
    inertia1 = __vmaddfp(ang1, inertia1, zero);
    Vector4 mass2 = __vmaddfp(linA2, crossA2, zero);
    mass2 = __vmaddfp(linB2, crossB2, mass2);
    Vector4 inertia2 = __vaddfp(angA2, angB2);
    inertia2 = __vmaddfp(ang2, inertia2, zero);
    Vector4 invmA = __vspltw(activeFullA, 3);
    Vector4 invmB = __vspltw(activeFullB, 3);
    Vector4 invMass = __vaddfp(invmA, invmB);
    Vector4 massHigh = __vmrghw(mass0, mass1);
    Vector4 massLow = __vmrglw(mass0, mass1);
    Vector4 massX = __vperm(massHigh, mass2, __lvx(Permute_0X0Y1X1Y, 0));
    Vector4 massY = __vperm(massHigh, mass2, __lvx(Swizzle_Z0W0Y1X1, 0));
    Vector4 massZ = __vperm(massLow, mass2, __lvx(Swizzle_X0Y0Z1X1, 0));
    Vector4 linSum = __vaddfp(__vaddfp(invMass, massX), __vaddfp(massY, massZ));
    Vector4 linScale = __vrefp(linSum);
    Vector4 inertiaHigh = __vmrghw(inertia0, inertia1);
    Vector4 inertiaLow = __vmrglw(inertia0, inertia1);
    Vector4 inertiaX = __vperm(inertiaHigh, inertia2, __lvx(Permute_0X0Y1X1Y, 0));
    Vector4 inertiaY = __vperm(inertiaHigh, inertia2, __lvx(Swizzle_Z0W0Y1X1, 0));
    Vector4 inertiaZ = __vperm(inertiaLow, inertia2, __lvx(Swizzle_X0Y0Z1X1, 0));
    Vector4 angSum = __vaddfp(__vaddfp(inertiaX, inertiaY), inertiaZ);
    Vector4 angScale = __vrefp(angSum);
    angScale = __vmaddfp(__lvx(OneHalf, 0), angScale, zero);

    // The transposed axes, scaled, with the bounds in the last lanes (0x82BC4FCC..0x82BC5078).
    Vector4 linHigh = __vmrghw(lin0, lin1);
    Vector4 linLow = __vmrglw(lin0, lin1);
    Vector4 linX = __vperm(linHigh, lin2, __lvx(Permute_0X0Y1X1Y, 0));
    Vector4 linY = __vperm(linHigh, lin2, __lvx(Swizzle_Z0W0Y1X1, 0));
    Vector4 linZ = __vperm(linLow, lin2, __lvx(Swizzle_X0Y0Z1X1, 0));
    Vector4 angHigh = __vmrghw(angT, ang1);
    Vector4 angLow = __vmrglw(angT, ang1);
    Vector4 angX = __vperm(angHigh, ang2, __lvx(Permute_0X0Y1X1Y, 0));
    Vector4 angY = __vperm(angHigh, ang2, __lvx(Swizzle_Z0W0Y1X1, 0));
    Vector4 angZ = __vperm(angLow, ang2, __lvx(Swizzle_X0Y0Z1X1, 0));
    linX = __vmaddfp(linX, linScale, zero);
    linY = __vmaddfp(linY, linScale, zero);
    linZ = __vmaddfp(linZ, linScale, zero);
    angX = __vmaddfp(angScale, angX, zero);
    angY = __vmaddfp(angScale, angY, zero);
    angZ = __vmaddfp(angScale, angZ, zero);
    Vector4 linLower = __vmaddfp(linMinV, linScale, zero);
    Vector4 linUpper = __vmaddfp(linMaxV, linScale, zero);
    Vector4 angLower = __vmaddfp(angScale, angMinV, zero);
    Vector4 angUpper = __vmaddfp(angScale, angMaxV, zero);
    row[4].mV = linX;
    row[5].mV = angX;
    row[6].mV = __vperm(linY, angLower, __lvx(Combine_X0Y0Z0X1, 0));
    row[7].mV = __vperm(angY, angLower, __lvx(Combine_X0Y0Z0Y1, 0));
    row[8].mV = __vperm(linZ, angUpper, __lvx(Combine_X0Y0Z0X1, 0));
    row[9].mV = __vperm(angZ, angUpper, __lvx(Combine_X0Y0Z0Y1, 0));
    row[10].mV = __vperm(linLower, angLower, __lvx(Combine_X0Y0Z0Z1, 0));
    row[11].mV = __vperm(linUpper, angUpper, __lvx(Combine_X0Y0Z0Z1, 0));
    // reinterpret_cast: the joint's address is the word at 0xCC (ARTIST 0x82BC502C stw r27)
    row[12].mV.u[3] = reinterpret_cast<u32>(&joint);
    row[4].mV.u[3] = joint.m_spy;
}

} // namespace physics
} // namespace rw
