#include "GameSource/Physics/PhysicsUtilities/ExternalPhysicsBody.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <xboxmath.h>  // XMVectorPow (rw::math::vpu::Pow)
#define KAC_EXTERNALPHYSICSBODY_H "..\\..\\..\\GameSource\\Physics/PhysicsUtilities/ExternalPhysicsBody.h"  // ARTIST 0x82092F38 (header-inline adders)
#define KAC_EXTERNALPHYSICSBODY_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/PhysicsUtilities/ExternalPhysicsBody.cpp"  // unity path; native 120-byte class gates remain
#include <cstddef>   // offsetof
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/PhysicsUtilities/ExternalPhysicsBody.cpp"

CGS_STATIC_ASSERT((sizeof(BrnPhysics::ExternalPhysicsBody) == 0x120),
              "sizeof == 0x120 (the four 16-byte accumulators end the class)");

namespace
{
    struct EpbLayoutProbe : public BrnPhysics::ExternalPhysicsBody
    {
        using BrnPhysics::ExternalPhysicsBody::mLocalInverseInertia;
        using BrnPhysics::ExternalPhysicsBody::mWorldInverseInertia;
        using BrnPhysics::ExternalPhysicsBody::mfMass;
        using BrnPhysics::ExternalPhysicsBody::mTotalLinearForce;
        using BrnPhysics::ExternalPhysicsBody::mTotalTorque;
        using BrnPhysics::ExternalPhysicsBody::mTotalLinearImpulse;
        using BrnPhysics::ExternalPhysicsBody::mTotalAngularImpulse;
    };

    CGS_STATIC_ASSERT((sizeof(EpbLayoutProbe) == sizeof(BrnPhysics::ExternalPhysicsBody)),
                  "the probe adds nothing, so it shares the class's frame");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mLocalInverseInertia) == 0x70),
                  "mLocalInverseInertia @ +0x70");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mWorldInverseInertia) == 0xA0),
                  "mWorldInverseInertia @ +0xA0");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mfMass)               == 0xD0),
                  "mfMass @ +0xD0");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mTotalLinearForce)    == 0xE0),
                  "mTotalLinearForce @ +0xE0");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mTotalTorque)         == 0xF0),
                  "mTotalTorque @ +0xF0");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mTotalLinearImpulse)  == 0x100),
                  "mTotalLinearImpulse @ +0x100");
    CGS_STATIC_ASSERT((offsetof(EpbLayoutProbe, mTotalAngularImpulse) == 0x110),
                  "mTotalAngularImpulse @ +0x110");
}

namespace BrnPhysics
{
    namespace vpu = rw::math::vpu;

    void ExternalPhysicsBody::AddWorldSpaceForce(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad force added ", KAC_EXTERNALPHYSICSBODY_H, 449);
        mTotalLinearForce += value;
    }

    void ExternalPhysicsBody::AddWorldSpaceTorque(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad torque added ", KAC_EXTERNALPHYSICSBODY_H, 533);
        mTotalTorque += value;
    }

    void ExternalPhysicsBody::AddWorldSpaceImpulse(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad impulse added ", KAC_EXTERNALPHYSICSBODY_H, 491);
        mTotalLinearImpulse += value;
    }

    void ExternalPhysicsBody::AddWorldSpaceAngularImpulse(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad angular impulse added ", KAC_EXTERNALPHYSICSBODY_H, 575);
        mTotalAngularImpulse += value;
    }

    void ExternalPhysicsBody::AddLocalSpaceForce(Vector3 value)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(value), "Bad force added ", KAC_EXTERNALPHYSICSBODY_H, 457);
        mTotalLinearForce += vpu::Mult3x3(value, mTransform);
    }

    // ARTIST825A1B10: all lanes of dt/mass/impulses participate.
    // ExternalPhysicsBody.cpp:275. The impulses add to force * dt, the sum takes the reciprocal mass.
    void ExternalPhysicsBody::CalculateNewVelocity(VecFloat lfTimeStep)
    {
        VecFloat lfInvMass = vpu::Reciprocal(mfMass);

        CGS_ASSERT_AT(rw::math::vpu::IsValid(mAngularVelocity), "rw::math::IsValid(mAngularVelocity)", KAC_EXTERNALPHYSICSBODY_CPP, 279);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mLinearVelocity), "rw::math::IsValid(mLinearVelocity)", KAC_EXTERNALPHYSICSBODY_CPP, 280);

        mLinearVelocity += (mTotalLinearForce * lfTimeStep + mTotalLinearImpulse) * lfInvMass;

        Vector3 lAngularMomentum = mTotalTorque * lfTimeStep + mTotalAngularImpulse;

        mAngularVelocity += vpu::Mult(lAngularMomentum, mWorldInverseInertia);

        CGS_ASSERT_AT(rw::math::vpu::IsValid(mAngularVelocity), "rw::math::IsValid(mAngularVelocity)", KAC_EXTERNALPHYSICSBODY_CPP, 291);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mLinearVelocity), "rw::math::IsValid(mLinearVelocity)", KAC_EXTERNALPHYSICSBODY_CPP, 292);

        ZeroForces();
    }

    // ExternalPhysicsBody.cpp:310. The rows turn in the order Z, Y, X (:326 / :327 / :328).
    void ExternalPhysicsBody::IntegrateTransform(VecFloat lfTimeStep)
    {
        mTransform.Pos() += mLinearVelocity * lfTimeStep;

        Vector3 lTimedAngularVelocity = mAngularVelocity * lfTimeStep;

        mTransform.GetZ() -= vpu::Cross(mTransform.GetZ(), lTimedAngularVelocity);
        mTransform.GetY() -= vpu::Cross(mTransform.GetY(), lTimedAngularVelocity);
        mTransform.GetX() -= vpu::Cross(mTransform.GetX(), lTimedAngularVelocity);

        mTransform = vpu::OrthoNormalize3x3(mTransform);

        CalculateWorldIntertia();
    }

    // ExternalPhysicsBody.cpp:347: the local tensor between the inverse orientation and the orientation.
    void ExternalPhysicsBody::CalculateWorldIntertia()
    {
        Matrix44Affine lInverseTransform;
        Matrix33 lOrientation;
        Matrix33 lInverseOrientation;

        CGS_ASSERT_AT(rw::math::vpu::IsValid(mTransform), "rw::math::IsValid( mTransform )", KAC_EXTERNALPHYSICSBODY_CPP, 353);

        lInverseTransform = vpu::InverseOfMatrixWithOrthonormal3x3(mTransform);
        lOrientation.GetX() = mTransform.GetX();
        lOrientation.GetY() = mTransform.GetY();
        lOrientation.GetZ() = mTransform.GetZ();

        lInverseOrientation.GetX() = lInverseTransform.GetX();
        lInverseOrientation.GetY() = lInverseTransform.GetY();
        lInverseOrientation.GetZ() = lInverseTransform.GetZ();

        mWorldInverseInertia = lInverseOrientation * mLocalInverseInertia;
        mWorldInverseInertia = mWorldInverseInertia * lOrientation;

        CGS_ASSERT_AT(rw::math::vpu::IsValid(mWorldInverseInertia), "rw::math::IsValid( mWorldInverseInertia )", KAC_EXTERNALPHYSICSBODY_CPP, 367);
    }

    void ExternalPhysicsBody::AddLocalForce(Vector3 lForce, rw::physics::InputSpace leForceSpace,
        Vector3 lPosition, rw::physics::InputSpace lePositionSpace)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lForce), "Bad positioned force added", KAC_EXTERNALPHYSICSBODY_CPP, 134);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "Force applied at a bad position", KAC_EXTERNALPHYSICSBODY_CPP, 135);

        Vector3 lTorque;

        if (leForceSpace == rw::physics::BODY_SPACE)
        {
            lForce = mTransform.GetX() * lForce.X() + mTransform.GetY() * lForce.Y() + mTransform.GetZ() * lForce.Z();
        }

        if (lePositionSpace == rw::physics::WORLD_SPACE)
        {
            lPosition -= mTransform.Pos();
        }
        else
        {
            lPosition = mTransform.GetX() * lPosition.X() + mTransform.GetY() * lPosition.Y() + mTransform.GetZ() * lPosition.Z();
        }

        lTorque = vpu::Cross(lPosition, lForce);

        mTotalLinearForce += lForce;
        mTotalTorque += lTorque;
    }

    void ExternalPhysicsBody::AddLocalImpulse(Vector3 lImpulse, rw::physics::InputSpace leImpulseSpace,
        Vector3 lPosition, rw::physics::InputSpace lePositionSpace)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lImpulse), "Bad positioned impulse added", KAC_EXTERNALPHYSICSBODY_CPP, 184);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "Impulse applied at a bad position", KAC_EXTERNALPHYSICSBODY_CPP, 185);

        Vector3 lAngularImpulse;

        if (leImpulseSpace == rw::physics::BODY_SPACE)
        {
            lImpulse = mTransform.GetX() * lImpulse.X() + mTransform.GetY() * lImpulse.Y() + mTransform.GetZ() * lImpulse.Z();
        }

        if (lePositionSpace == rw::physics::WORLD_SPACE)
        {
            lPosition -= mTransform.Pos();
        }
        else
        {
            lPosition = mTransform.GetX() * lPosition.X() + mTransform.GetY() * lPosition.Y() + mTransform.GetZ() * lPosition.Z();
        }

        lAngularImpulse = vpu::Cross(lPosition, lImpulse);

        mTotalLinearImpulse += lImpulse;
        mTotalAngularImpulse += lAngularImpulse;
    }

    void ExternalPhysicsBody::GetImpulsesFromLocalImpulse(Vector3 lImpulse, rw::physics::InputSpace leImpulseSpace,
        Vector3 lPosition, rw::physics::InputSpace lePositionSpace, Vector3* lpLinearImpulseOut, Vector3* lpAngularImpulseOut) const
    {
        Vector3 lAngularImpulse;

        if (leImpulseSpace == rw::physics::BODY_SPACE)
        {
            lImpulse = mTransform.GetX() * lImpulse.X() + mTransform.GetY() * lImpulse.Y() + mTransform.GetZ() * lImpulse.Z();
        }

        if (lePositionSpace == rw::physics::WORLD_SPACE)
        {
            lPosition -= mTransform.Pos();
        }
        else
        {
            lPosition = mTransform.GetX() * lPosition.X() + mTransform.GetY() * lPosition.Y() + mTransform.GetZ() * lPosition.Z();
        }

        lAngularImpulse = vpu::Cross(lPosition, lImpulse);

        *lpLinearImpulseOut = lImpulse;
        *lpAngularImpulseOut = lAngularImpulse;
    }

    void ExternalPhysicsBody::Construct()
    {
        ExternallySimulatedBody::Construct();
        ZeroForces();
    }

    void ExternalPhysicsBody::Destruct()
    {
        ExternallySimulatedBody::Destruct();
        ZeroForces();
    }

    void ExternalPhysicsBody::Release()
    {
        ExternallySimulatedBody::Release();
        ZeroForces();
    }

    bool ExternalPhysicsBody::Prepare()
    {
        ExternallySimulatedBody::Prepare();
        ZeroForces();
        CalculateWorldIntertia();
        return true;
    }

    // ExternalPhysicsBody.cpp:528
    VecFloat ExternalPhysicsBody::CalculateCollisionImpulseWithInanimateObject(Vector3 lPoint,
        Vector3 lPointVel, Vector3 lCollisionNormal, VecFloat lvfRestitution, Vector3* lpImpulseOut, VecFloat* lpvfInvInertiaOut)
    {
        VecFloat lvfNumerator;
        Vector3 lR;
        VecFloat lvfFabsf;
        Vector3 lTemp, lTemp2;
        VecFloat lvfDenominator;
        VecFloat lvfImpVal;
        VecFloat lvfMass;

        lvfNumerator = -(vpu::GetVecFloat_One() + lvfRestitution) * vpu::Dot(lCollisionNormal, lPointVel);
        lR = lPoint - mTransform.Pos();
        lTemp = vpu::Cross(lR, lCollisionNormal);
        lTemp2 = vpu::Mult(lTemp, *GetWorldInverseInertia());
        lTemp = vpu::Cross(lTemp2, lR);
        lvfMass = GetMass();
        lvfDenominator = vpu::GetVecFloat_One() / lvfMass + vpu::Dot(lTemp, lCollisionNormal);

        CGS_ASSERT_AT(lpvfInvInertiaOut != 0, "lpvfInvInertiaOut != NULL", KAC_EXTERNALPHYSICSBODY_CPP, 551);
        *lpvfInvInertiaOut = lvfDenominator;

        lvfImpVal = lvfNumerator / lvfDenominator;
        lvfFabsf = vpu::Abs(lvfImpVal);

        *lpImpulseOut = lCollisionNormal * lvfFabsf;

        return lvfImpVal;
    }

    // ExternalPhysicsBody.cpp:583
    VecFloat ExternalPhysicsBody::CalculateCollisionImpulseWithBody(const ExternalPhysicsBody& lBody2,
        Vector3 lPoint1, Vector3 lPoint2, Vector3 lImpactVel, Vector3 lCollisionNormal, VecFloat lvfRestitution,
        Vector3* lpImpulseOut, VecFloat* lpfInvInertiaAOut, VecFloat* lpfInvInertiaBOut) const
    {
        VecFloat lvfNumerator;
        VecFloat lvfFabsf;
        VecFloat lvfDenominator;
        VecFloat lvfImpVal;
        Vector3 lvf1;
        Vector3 lvf2;
        Vector3 lTemp;
        Vector3 lApart;
        Vector3 lBpart;
        VecFloat lvfMassA;
        VecFloat lvfMassB;

        lvfNumerator = -(vpu::GetVecFloat_One() + lvfRestitution) * vpu::Dot(lCollisionNormal, lImpactVel);
        lvf1 = lPoint1 - mTransform.Pos();
        lvf2 = lPoint2 - lBody2.mTransform.Pos();
        lTemp = vpu::Cross(lvf1, lCollisionNormal);
        lApart = vpu::Cross(vpu::Mult(lTemp, *GetWorldInverseInertia()), lvf1);
        lTemp = vpu::Cross(lvf2, lCollisionNormal);
        lBpart = vpu::Cross(vpu::Mult(lTemp, *lBody2.GetWorldInverseInertia()), lvf2);
        lvfMassA = GetMass();
        lvfMassB = lBody2.GetMass();

        VecFloat lvfOneOverMassA = vpu::GetVecFloat_One() / lvfMassA;
        VecFloat lvfOneOverMassB = vpu::GetVecFloat_One() / lvfMassB;
        lvfDenominator = lvfOneOverMassA + lvfOneOverMassB + vpu::Dot(lApart + lBpart, lCollisionNormal);

        CGS_ASSERT_AT(lpfInvInertiaAOut != 0, "lpfInvInertiaAOut != NULL", KAC_EXTERNALPHYSICSBODY_CPP, 622);
        *lpfInvInertiaAOut = lvfOneOverMassA + vpu::Dot(lApart, lCollisionNormal);

        CGS_ASSERT_AT(lpfInvInertiaBOut != 0, "lpfInvInertiaBOut != NULL", KAC_EXTERNALPHYSICSBODY_CPP, 625);
        *lpfInvInertiaBOut = lvfOneOverMassB + vpu::Dot(lBpart, lCollisionNormal);

        lvfImpVal = lvfNumerator / lvfDenominator;
        lvfFabsf = vpu::Abs(lvfImpVal);

        *lpImpulseOut = lCollisionNormal * -lvfFabsf;

        return lvfImpVal;
    }

    void ExternalPhysicsBody::DampenAngularVelocity(VecFloat lvfDampingPerSecond, VecFloat lvfDeltaTime)
    {
        mAngularVelocity *= vpu::Pow(lvfDampingPerSecond, kvfSixty * lvfDeltaTime);
    }

    void ExternalPhysicsBody::DampPitchYawRoll(VecFloat lvfPitchDamping, VecFloat lvfYawDamping,
        VecFloat lvfRollDamping, VecFloat lvfDeltaTime)
    {
        if (!vpu::IsZero(lvfDeltaTime))
        {
            mAngularVelocity -= mTransform.GetX() * (vpu::Dot(mAngularVelocity, mTransform.GetX()) * vpu::Pow(lvfPitchDamping, kvfSixty * lvfDeltaTime));
            mAngularVelocity -= mTransform.GetY() * (vpu::Dot(mAngularVelocity, mTransform.GetY()) * vpu::Pow(lvfYawDamping, kvfSixty * lvfDeltaTime));
            mAngularVelocity -= mTransform.GetZ() * (vpu::Dot(mAngularVelocity, mTransform.GetZ()) * vpu::Pow(lvfRollDamping, kvfSixty * lvfDeltaTime));
        }
    }

    // ExternalPhysicsBody.cpp:437
    void ExternalPhysicsBody::ReadPropertiesFromChangeInertiaEvent(
        const CgsPhysics::PhysicsSimulationIO::InChangeRigidBodyInertia* lpRigidBodyInertia)
    {
        if ((lpRigidBodyInertia->mu32Flags & 4u) && (lpRigidBodyInertia->mu32Flags & 2u))
        {
            rw::physics::Inertia lInertia = lpRigidBodyInertia->mInertia;
            Vector3 lInvInertia = lInertia.GetInverseInertia();

            mLocalInverseInertia.SetIdentity();
            mLocalInverseInertia.XAxis() *= lInvInertia.X();
            mLocalInverseInertia.YAxis() *= lInvInertia.Y();
            mLocalInverseInertia.ZAxis() *= lInvInertia.Z();

            mfMass = 1.0f / lInertia.GetInverseMass();

            CalculateWorldIntertia();
        }
    }

    void ExternalPhysicsBody::CheckState(const char* lpDescription) const
    {
        if (!rw::math::vpu::IsValid(mTransform))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad transform", KAC_EXTERNALPHYSICSBODY_CPP, 679);
        }
        if (!rw::math::vpu::IsValid(mLocalInverseInertia))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad local inverse inertia", KAC_EXTERNALPHYSICSBODY_CPP, 685);
        }
        if (!rw::math::vpu::IsValid(mWorldInverseInertia))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad world inverse inertia", KAC_EXTERNALPHYSICSBODY_CPP, 691);
        }
        if (!rw::math::vpu::IsValid(mfMass))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad mass", KAC_EXTERNALPHYSICSBODY_CPP, 697);
        }
        if (!rw::math::vpu::IsValid(mTotalLinearForce))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad total linear force", KAC_EXTERNALPHYSICSBODY_CPP, 704);
        }
        if (!rw::math::vpu::IsValid(mTotalTorque))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad total torque", KAC_EXTERNALPHYSICSBODY_CPP, 710);
        }
        if (!rw::math::vpu::IsValid(mTotalLinearImpulse))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad total linear impulse", KAC_EXTERNALPHYSICSBODY_CPP, 716);
        }
        if (!rw::math::vpu::IsValid(mTotalAngularImpulse))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad total angular impulse", KAC_EXTERNALPHYSICSBODY_CPP, 722);
        }
        if (!rw::math::vpu::IsValid(mLinearVelocity))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad linear velocity", KAC_EXTERNALPHYSICSBODY_CPP, 728);
        }
        if (!rw::math::vpu::IsValid(mAngularVelocity))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpDescription;
            }
            CGS_FAIL_AT("Bad angular velocity", KAC_EXTERNALPHYSICSBODY_CPP, 734);
        }
    }

    Vector3 ExternalPhysicsBody::GetLinearMomentum(VecFloat deltaTime) const
    {
        return mLinearVelocity * mfMass + mTotalLinearForce * deltaTime + mTotalLinearImpulse;
    }

    // ExternalPhysicsBody.cpp:408: the RenderWare body's mass properties, read back into this body.
    void ExternalPhysicsBody::ReadPropertiesFromRenderware(const rw::physics::RigidBody* lpRigidBody)
    {
        Vector3 lInvInertia = lpRigidBody->GetInertia()->GetInverseInertia();

        mLocalInverseInertia.SetIdentity();
        mLocalInverseInertia.XAxis() *= lInvInertia.X();
        mLocalInverseInertia.YAxis() *= lInvInertia.Y();
        mLocalInverseInertia.ZAxis() *= lInvInertia.Z();

        mfMass = 1.0f / lpRigidBody->GetInverseMass();

        mWorldInverseInertia = lpRigidBody->GetWorldSpaceInverseInertia();
    }
}

#undef CGS_ARTIST_FILE
