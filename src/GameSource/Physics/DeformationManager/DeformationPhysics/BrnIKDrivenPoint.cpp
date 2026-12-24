#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKDrivenPoint.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                  // Subtract/Dot/Normalize/MagnitudeSquared/IsZero
#define CGS_ARTIST_BRNIKDRIVENPOINT_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnIKDrivenPoint.h"
// BrnPhysics::Deformation::IKDrivenPoint::Construct @ 0x82615468
// BrnPhysics::Deformation::IKDrivenPoint::Update    @ 0x825E7608
//
// The X360 solves the constraint in VMX registers. The reconstruction uses native vector
// storage; existing Normalize and scalar checks retain their numerical limitations.

namespace BrnPhysics
{
namespace Deformation
{

// DWARF BrnIKDrivenPoint.h:104, locals h:187..:190. The offset from the tag point loses its part against the driven
// direction, then keeps the wanted distance.
inline Vector3 IKDrivenPoint::ResolveConstraint(Vector3 lTagPointPosition, Vector3 lCurrentPosition, VecFloat lvfDesiredDistance)
{
    Vector3 lDirection = GetDirection();
    Vector3 lOffsetFromTagPoint = lCurrentPosition - lTagPointPosition;
    Vector3 lResolveDirection = lDirection * rw::math::vpu::Min(rw::math::vpu::Dot(lDirection, lOffsetFromTagPoint), rw::math::vpu::GetVecFloat_Zero());
    lOffsetFromTagPoint -= lResolveDirection;
    Vector3 lTargetOffset = rw::math::vpu::NormalizeFast(lOffsetFromTagPoint) * lvfDesiredDistance;

    return lTagPointPosition + lTargetOffset;
}

// DWARF BrnIKDrivenPoint.h:52 (ARTIST 0x82615468), locals h:114..:135; PS3 h:119..:145 gives the statements.
void IKDrivenPoint::Construct(const IKDrivenPointSpec* lpData, const TagPoint* lpaTagPoints)
{
    Vector3 lvDirectionToB;
    Vector3 lTagPointAInitialPosition;
    Vector3 lTagPointBInitialPosition;
    VecFloat lvfProjectedDistFromA;

    mpSpec = lpData;
    mpTagPointA = &lpaTagPoints[lpData->GetTagPointAIndex()];
    mpTagPointB = &lpaTagPoints[lpData->GetTagPointBIndex()];
    mPositionPlusDistanceToA.SetVector3(lpData->GetInitialPos());
    mPositionPlusDistanceToA.SetPlus(lpData->GetDesiredDistanceFromTagPointA());

    lTagPointAInitialPosition = mpTagPointA->GetInitialPosition();
    lTagPointBInitialPosition = mpTagPointB->GetInitialPosition();
    lvDirectionToB = lTagPointBInitialPosition - lTagPointAInitialPosition;
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(rw::math::vpu::MagnitudeSquared(lvDirectionToB) - rw::math::vpu::GetVecFloat_One()),
               "!IsZero( RwMathVPU::MagnitudeSquared( lvDirectionToB ) - RwMathVPU::GetVecFloat_One() )", CGS_ARTIST_BRNIKDRIVENPOINT_H_FILE, 130);
    lvDirectionToB = rw::math::vpu::Normalize(lvDirectionToB);
    lvfProjectedDistFromA = rw::math::vpu::Dot(GetPosition() - lTagPointAInitialPosition, lvDirectionToB);

    Vector3 lDirection = GetPosition() - (lTagPointAInitialPosition + lvDirectionToB * lvfProjectedDistFromA);
    if (!rw::math::vpu::IsZero(lDirection))
    {
        lDirection = rw::math::vpu::Normalize(lDirection);
    }

    mDirectionPlusDistanceToB.SetVector3(lDirection);
    mDirectionPlusDistanceToB.SetPlus(mpSpec->GetDesiredDistanceFromTagPointB());

    Update();
}

// DWARF BrnIKDrivenPoint.h:64 (ARTIST 0x825E7608), locals h:159 / :160 / :176; PS3 h:167..:178.
void IKDrivenPoint::Update()
{
    Vector3 lNewPosition;
    VecFloat lvfDesiredDistanceFromTagPointA = mPositionPlusDistanceToA.GetPlus();
    VecFloat lvfDesiredDistanceFromTagPointB = mDirectionPlusDistanceToB.GetPlus();

    lNewPosition = ResolveConstraint(mpTagPointA->GetPosition(), GetPosition(), lvfDesiredDistanceFromTagPointA);
    lNewPosition = ResolveConstraint(mpTagPointB->GetPosition(), lNewPosition, lvfDesiredDistanceFromTagPointB);
    mPositionPlusDistanceToA.SetVector3(lNewPosition);

    f32 lfBlendFactor = mpSpec->GetDesiredDistanceFromTagPointA()
                        / (mpSpec->GetDesiredDistanceFromTagPointA() + mpSpec->GetDesiredDistanceFromTagPointB());
    mfScratchAmount = mpTagPointA->GetScratchAmount() * (1.0f - lfBlendFactor) + mpTagPointB->GetScratchAmount() * lfBlendFactor;
}

}
}
