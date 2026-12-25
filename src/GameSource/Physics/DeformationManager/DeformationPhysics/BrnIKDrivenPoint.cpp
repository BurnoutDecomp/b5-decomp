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
