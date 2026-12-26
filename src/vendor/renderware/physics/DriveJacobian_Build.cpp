#include "vendor/renderware/physics/Jacobian.hpp"
#include "vendor/renderware/physics/Drive.hpp"
#include "rw/physics/quaternion.h"
#include "rw/physics/simulation.h"
#include "rw/math/vpu/vector3_operation.h"   // GetVector3_Zero

// ⚠️ AFTER every include, not before: <windows.h> arrives through the platform headers this
// TU pulls in and defines `GetDriveType` as `GetDriveTypeA`, which silently renames the SDK
// accessor at every call site below (C2039). DriveDynamics.hpp drops the macro too, but a
// later include re-defines it, so the last word has to be here. Same class of collision as
// GetObject / GetMessage. The DWARF name (drivedynamics.h:158) is what is kept.
#ifdef GetDriveType
#undef GetDriveType
#endif

// rw::physics::DriveJacobian::Build, ARTIST 0x82BC5590.
//
// A drive is a soft or hard servo that pulls two bodies towards a relative pose. Build turns one into the 384-byte record the
// solver pipelines read: three linear rows along the axes of the parent's frame, three angular rows about the axes of the
// relative rotation, each with its impulse already divided by the effective mass, and an impulse limit.
//   rows 0 / 1    anchor arm of body A / B, reaction force id
//   rows 2 / 3    zero, acceleration gain of the linear / angular half
//   rows 4..9     the six axes transposed (linear and angular in turn), scaled by the inverse effective masses; limits
//   rows 10 / 11  linear / angular impulse, limit
//   rows 12..23   three groups: the linear axis, then the inverse inertia times the angular jacobians of A and B; the products
//                 of B's angular axes fill the last lanes
// Locals are ours: no build has names for them. The accesses follow ARTIST's code.

namespace rw
{
namespace physics
{

using rw::math::vpu::Matrix33;
using rw::math::vpu::VecFloat;
using rw::math::vpu::Vector3;

namespace
{
    typedef rw::math::fpu::Vector3Template<f32> Vector3U_32;

    // The first three lanes of a record row: the record is written as unaligned float triples (stvx to the stack, three lfs,
    // three stfs, e.g. 0x82BC6118..0x82BC618C), each followed by a word of its own.
    inline Vector3U_32& RowXyz(rw::math::vpu::Vector4& row)
    {
        return reinterpret_cast<Vector3U_32&>(row);
    }

    // a / b with b in a vector register: the quotient goes back into one and is read out of it again (0x82BC5A64..0x82BC5A84).
    inline VecFloat Quotient(f32 a, VecFloat::InParam b)
    {
        return VecFloat(a / b.GetFloat());
    }

    // The three gains of a servo, ARTIST 0x82BC5880..0x82BC59A8 (linear) and 0x82BC5D94..0x82BC5E9C (angular):
    //   SOFT_DRIVE : k h^2 / D, c h / D, (c h + k h^2) / D with D = c h + k h^2 + 1
    //   otherwise  : 1 / (1 + c h), 1, 1
    __forceinline void GetDriveGains(const DriveDynamics::Params& params, VecFloat::InParam dt, f32& pos, f32& vel, f32& acc)
    {
        if (params.GetDriveType() == SOFT_DRIVE)
        {
            f32 kh2 = dt * params.GetSpring() * dt;
            f32 ch  = dt * params.GetDamping();
            pos = kh2 / (ch + kh2 + 1.0f);
            vel = ch / (ch + kh2 + 1.0f);
            acc = (ch + kh2) / (ch + kh2 + 1.0f);
        }
        else
        {
            f32 ch = dt * params.GetDamping();
            vel = 1.0f;
            acc = 1.0f;
            pos = Quotient(1.0f, VecFloat(ch + 1.0f));
        }
    }

    // HARD_DRIVE limits the error to what the maximum velocity covers in a step (0x82BC59B4..0x82BC5AB0, 0x82BC5EA4..0x82BC5F8C).
    __forceinline void LimitDriveError(const DriveDynamics::Params& params, VecFloat::InParam dt, Vector3& error)
    {
        if (params.GetDriveType() == HARD_DRIVE)
        {
            f32 lenSqr  = MagnitudeSquared(error);
            f32 maxStep = dt * params.GetMaxVelocity();
            f32 scale   = (lenSqr > maxStep * maxStep) ? (f32)Quotient(maxStep, Sqrt(VecFloat(lenSqr))) : 1.0f;
            error = error * scale;
        }
    }
}

void DriveJacobian::Build(const Drive& drive, Simulation* stasis)
{
    const DriveFrames&   frames   = *drive.m_skel;
    const RigidBody&     bodyA    = *drive.m_bodyA;
    const RigidBody&     bodyB    = *drive.m_bodyB;
    const DriveDynamics& dynamics = *drive.m_crtl;

    Jacobian_RQD rqd;
    Matrix33     basis;
    {
        rw::math::vpu::Quaternion childFrame  = Multiply(bodyA.mQuat, frames.GetChildOrientation());
        rw::math::vpu::Quaternion parentFrame = Multiply(bodyB.mQuat, frames.GetParentOrientation());
        Quaternion qA(childFrame);
        Quaternion qB(parentFrame);

        rqd.Create(&qA, &qB);
        Matrix33 rotation = qB.UnitQuaternionToMatrix();
        basis = rotation;
    }

    VecFloat dt(stasis->GetTimeStep());

    // The anchors, and what each does in one step (0x82BC575C..0x82BC587C).
    Vector3 rA = Mult(frames.GetChildPosition(), Matrix33(LoadVector3(bodyA.mRi), LoadVector3(bodyA.mUp), LoadVector3(bodyA.mAt)));
    Vector3 posA = LoadVector3(bodyA.mCom) + rA;
    Vector3 velA = PointMotion(bodyA.mVel, bodyA.mOmega, rA) * dt;
    Vector3 accA = PointMotion(bodyA.mForce, bodyA.mTorque, rA) * dt * dt;
    Vector3 rB = Mult(frames.GetParentPosition(), Matrix33(LoadVector3(bodyB.mRi), LoadVector3(bodyB.mUp), LoadVector3(bodyB.mAt)));
    Vector3 posB = LoadVector3(bodyB.mCom) + rB;
    Vector3 velB = PointMotion(bodyB.mVel, bodyB.mOmega, rB) * dt;
    Vector3 accB = PointMotion(bodyB.mForce, bodyB.mTorque, rB) * dt * dt;

    // The linear half: the error along the three axes of the frame.
    f32 linPos, linVel, linAcc;
    GetDriveGains(dynamics.LinearParams(), dt, linPos, linVel, linAcc);
    Vector3 linError = posB - posA;
    LimitDriveError(dynamics.LinearParams(), dt, linError);
    Vector3 omega = (LoadVector3(bodyB.mOmega) - LoadVector3(bodyA.mOmega)) * dt;
    Vector3 alpha = (LoadVector3(bodyB.mTorque) - LoadVector3(bodyA.mTorque)) * dt * dt;
    Vector3 linBias = linError * VecFloat(linPos) + (velB - velA) * VecFloat(linVel) + (accB - accA) * VecFloat(linAcc);
    Vector3 linLocal(Dot(linBias, basis.xAxis), Dot(linBias, basis.yAxis), Dot(linBias, basis.zAxis));

    // The angular half: row i of the matrix is the derivative of the i-th half angle, its last lane that half angle's sine.
    f32 w0 = rqd.RowW(0u);
    f32 w1 = rqd.RowW(1u);
    f32 w2 = rqd.RowW(2u);
    f32 s0 = Quotient(1.0f, Sqrt(VecFloat(1.0f - w0 * w0)));
    f32 s1 = Quotient(1.0f, Sqrt(VecFloat(1.0f - w1 * w1)));
    f32 s2 = Quotient(1.0f, Sqrt(VecFloat(1.0f - w2 * w2)));
    Vector3 axis0 = Vector3(__lvx(&rqd.mData[0], 0)) * VecFloat(s0);
    Vector3 axis1 = Vector3(__lvx(&rqd.mData[4], 0)) * VecFloat(s1);
    Vector3 axis2 = Vector3(__lvx(&rqd.mData[8], 0)) * VecFloat(s2);

    Vector3 omegaLocal(Dot(axis0, omega), Dot(axis1, omega), Dot(axis2, omega));
    Vector3 alphaLocal(Dot(axis0, alpha), Dot(axis1, alpha), Dot(axis2, alpha));
    Vector3 angError = Vector3(w0 * s0, w1 * s1, w2 * s2) * 2.0f;

    f32 angPos, angVel, angAcc;
    GetDriveGains(dynamics.AngularParams(), dt, angPos, angVel, angAcc);
    LimitDriveError(dynamics.AngularParams(), dt, angError);
    Vector3 angLocal = angError * VecFloat(angPos) + omegaLocal * VecFloat(angVel) + alphaLocal * VecFloat(angAcc);

    // The record's head (0x82BC5F94..0x82BC602C).
    const BodyState stateA = bodyA.mState;
    const BodyState stateB = bodyB.mState;
    mRows[4].mV.u[3]  = drive.m_spy;
    // reinterpret_cast: the drive's address is the word at 0xCC (ARTIST 0x82BC5FAC stw r26)
    mRows[12].mV.u[3] = reinterpret_cast<u32>(&drive);
    RowXyz(mRows[0]) = Vector3U_32(rA);
    RowXyz(mRows[1]) = Vector3U_32(rB);
    mRows[0].mV.u[3] = bodyA.mId;
    mRows[1].mV.u[3] = bodyB.mId;

    // Per body: the inverse inertia times each row's angular jacobian, and its share of the six effective masses.
    Vector3 linMass(__vspltisw(0));
    Vector3 angMass(__vspltisw(0));

    if (stateA & ACTIVE_BODY)
    {
        mRows[16].mV.v[3] = bodyA.mInvm;
        Matrix33 invI = bodyA.GetWorldSpaceInverseInertia();
        Vector3 c0 = Cross(rA, basis.xAxis);
        Vector3 c1 = Cross(rA, basis.yAxis);
        Vector3 c2 = Cross(rA, basis.zAxis);
        Vector3 l0 = Mult(c0, invI);
        Vector3 l1 = Mult(c1, invI);
        Vector3 l2 = Mult(c2, invI);
        Vector3 a0 = Mult(axis0, invI);
        Vector3 a1 = Mult(axis1, invI);
        Vector3 a2 = Mult(axis2, invI);
        RowXyz(mRows[13]) = Vector3U_32(l0);
        RowXyz(mRows[17]) = Vector3U_32(l1);
        RowXyz(mRows[21]) = Vector3U_32(l2);
        RowXyz(mRows[14]) = Vector3U_32(a0);
        RowXyz(mRows[18]) = Vector3U_32(a1);
        RowXyz(mRows[22]) = Vector3U_32(a2);
        linMass = Vector3(mRows[16].mV.v[3] + (f32)Dot(l0, c0), mRows[16].mV.v[3] + (f32)Dot(l1, c1), mRows[16].mV.v[3] + (f32)Dot(l2, c2));
        angMass = Vector3(Dot(a0, axis0), Dot(a1, axis1), Dot(a2, axis2));
    }
    else
    {
        mRows[16].mV.v[3] = 0.0f;
        RowXyz(mRows[13]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[17]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[21]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[14]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[18]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[22]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
    }

    if (stateB & ACTIVE_BODY)
    {
        mRows[20].mV.v[3] = bodyB.mInvm;
        Matrix33 invI = bodyB.GetWorldSpaceInverseInertia();
        Vector3 c0 = Cross(rB, basis.xAxis);
        Vector3 c1 = Cross(rB, basis.yAxis);
        Vector3 c2 = Cross(rB, basis.zAxis);
        Vector3 l0 = Mult(c0, invI);
        Vector3 l1 = Mult(c1, invI);
        Vector3 l2 = Mult(c2, invI);
        Vector3 a0 = Mult(axis0, invI);
        Vector3 a1 = Mult(axis1, invI);
        Vector3 a2 = Mult(axis2, invI);
        RowXyz(mRows[15]) = Vector3U_32(l0);
        RowXyz(mRows[19]) = Vector3U_32(l1);
        RowXyz(mRows[23]) = Vector3U_32(l2);
        // The angular products of body B fill the last lanes of the three groups (0x82BC651C..0x82BC6534).
        mRows[13].mV.v[3] = a0.GetX().GetFloat();
        mRows[14].mV.v[3] = a0.GetY().GetFloat();
        mRows[15].mV.v[3] = a0.GetZ().GetFloat();
        mRows[17].mV.v[3] = a1.GetX().GetFloat();
        mRows[18].mV.v[3] = a1.GetY().GetFloat();
        mRows[19].mV.v[3] = a1.GetZ().GetFloat();
        mRows[21].mV.v[3] = a2.GetX().GetFloat();
        mRows[22].mV.v[3] = a2.GetY().GetFloat();
        mRows[23].mV.v[3] = a2.GetZ().GetFloat();
        linMass += Vector3(mRows[20].mV.v[3] + (f32)Dot(l0, c0), mRows[20].mV.v[3] + (f32)Dot(l1, c1), mRows[20].mV.v[3] + (f32)Dot(l2, c2));
        angMass += Vector3(Dot(a0, axis0), Dot(a1, axis1), Dot(a2, axis2));
    }
    else
    {
        mRows[20].mV.v[3] = 0.0f;
        RowXyz(mRows[15]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[19]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        RowXyz(mRows[23]) = Vector3U_32(rw::math::vpu::GetVector3_Zero());
        mRows[13].mV.v[3] = 0.0f;
        mRows[14].mV.v[3] = 0.0f;
        mRows[15].mV.v[3] = 0.0f;
        mRows[17].mV.v[3] = 0.0f;
        mRows[18].mV.v[3] = 0.0f;
        mRows[19].mV.v[3] = 0.0f;
        mRows[21].mV.v[3] = 0.0f;
        mRows[22].mV.v[3] = 0.0f;
        mRows[23].mV.v[3] = 0.0f;
    }

    // The effective masses are inverted lane by lane and folded into the rows (0x82BC6608..0x82BC66F8).
    linMass.SetX(1.0f / linMass.GetX().GetFloat());
    angMass.SetX(1.0f / angMass.GetX().GetFloat());
    linMass.SetY(1.0f / linMass.GetY().GetFloat());
    angMass.SetY(1.0f / angMass.GetY().GetFloat());
    linMass.SetZ(1.0f / linMass.GetZ().GetFloat());
    angMass.SetZ(1.0f / angMass.GetZ().GetFloat());

    mRows[2].mV.v[3] = linAcc;
    mRows[3].mV.v[3] = angAcc;

    RowXyz(mRows[12]) = Vector3U_32(basis.xAxis);
    RowXyz(mRows[16]) = Vector3U_32(basis.yAxis);
    RowXyz(mRows[20]) = Vector3U_32(basis.zAxis);

    RowXyz(mRows[10]) = Vector3U_32(linLocal * linMass);
    RowXyz(mRows[11]) = Vector3U_32(angLocal * angMass);

    // The impulse limits, one per solver row (0x82BC677C..0x82BC68D8).
    mRows[6].mV.v[3]  = dt * dynamics.LinearParams().GetMaxStrength() * dt;
    mRows[7].mV.v[3]  = dt * dynamics.LinearParams().GetMaxStrength() * dt;
    mRows[10].mV.v[3] = dt * dynamics.LinearParams().GetMaxStrength() * dt;
    mRows[8].mV.v[3]  = dt * dynamics.AngularParams().GetMaxStrength() * dt;
    mRows[9].mV.v[3]  = dt * dynamics.AngularParams().GetMaxStrength() * dt;
    mRows[11].mV.v[3] = dt * dynamics.AngularParams().GetMaxStrength() * dt;

    // The solver reads one component of the three rows at a time, so the axes go out transposed (0x82BC68DC..0x82BC6A04).
    RowXyz(mRows[4]) = Vector3U_32(Vector3(basis.xAxis.GetX(), basis.yAxis.GetX(), basis.zAxis.GetX()) * linMass);
    RowXyz(mRows[6]) = Vector3U_32(Vector3(basis.xAxis.GetY(), basis.yAxis.GetY(), basis.zAxis.GetY()) * linMass);
    RowXyz(mRows[8]) = Vector3U_32(Vector3(basis.xAxis.GetZ(), basis.yAxis.GetZ(), basis.zAxis.GetZ()) * linMass);
    RowXyz(mRows[5]) = Vector3U_32(Vector3(axis0.GetX(), axis1.GetX(), axis2.GetX()) * angMass);
    RowXyz(mRows[7]) = Vector3U_32(Vector3(axis0.GetY(), axis1.GetY(), axis2.GetY()) * angMass);
    RowXyz(mRows[9]) = Vector3U_32(Vector3(axis0.GetZ(), axis1.GetZ(), axis2.GetZ()) * angMass);

    RowXyz(mRows[2]).Set(0.0f, 0.0f, 0.0f);
    RowXyz(mRows[3]).Set(0.0f, 0.0f, 0.0f);
    // +0x5C (the last lane of row 5) is written by no path: the joint builder clears the record first, this one does not.
}

} // namespace physics
} // namespace rw
