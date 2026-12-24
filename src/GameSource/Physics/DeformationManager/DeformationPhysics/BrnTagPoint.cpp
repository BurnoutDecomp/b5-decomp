#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnTagPoint.h"

#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h"  // KI_MAX_NUM_DEFORMABLE_SENSORS_PER_DEFORMABLE_OBJECT
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#define CGS_ARTIST_BRNTAGPOINT_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnTagPoint.h"
// BrnPhysics::Deformation::TagPoint::Construct @ 0x825E7480
//
// Computes a deformation-skinned tag point's rest state by blending the two deformation
// sensors ("bones") it is bound to. The X360 build does this with VMX/AltiVec; the body
// below is the DE-SIMD'd scalar/vector equivalent (no __asm). The data flow reproduced
// from the pseudocode is:
//
//   posA   = sensorA.localSpaceSphere.centre + spec.offsetFromA   (per-lane add; the
//   posB   = sensorB.localSpaceSphere.centre + spec.offsetFromB    centre = first 16
//                                                                  bytes of the Sphere)
//   blend  = posA * spec.weightA + posB * spec.weightB            (the vmul/vmaddfp chain)
//   delta  = blend - spec.initialPosition                         (vsubfp)
//   mPos   = delta * 1.0 + spec.initialPosition  (== blend)       (final vmaddfp with a
//                                                                  ones vector; the
//                                                                  sub/add round-trips)
//
// and the combined scratch amount is
//   mfScratchAmount = sensorA.scratchAmount * spec.weightA + sensorB.scratchAmount * spec.weightB.
//
// The per-bone blend weights consumed by the position math are the w lanes of the spec's
// packed Vector3Plus offset records (vspltw ...,3), which equal mfWeightA / mfWeightB.
//
// NOTE: the X360 reads `*(sensor + 412)` (the local-space collision Sphere pointer) then
// loads its first 16 bytes — the sphere centre+radius (Vector4), NOT a transform row. We
// read that centre via a Vector4 view of the Sphere pointer so we don't depend on the
// Sphere's full layout (it has its own home; here it is forward-declared).

namespace BrnPhysics
{
namespace Deformation
{

void TagPoint::Construct(const TagPointSpec* lpType, const DeformationSensor* lpSensorArrayBase)
{
    CGS_ASSERT_AT(lpType->GetDeformationSensorA() >= 0, "lpType->GetDeformationSensorA() >= 0", CGS_ARTIST_BRNTAGPOINT_H_FILE, 117);
    CGS_ASSERT_AT(lpType->GetDeformationSensorA() < KI_MAX_NUM_DEFORMABLE_SENSORS_PER_DEFORMABLE_OBJECT,
               "lpType->GetDeformationSensorA() < KI_MAX_NUM_DEFORMABLE_SENSORS_PER_DEFORMABLE_OBJECT", CGS_ARTIST_BRNTAGPOINT_H_FILE, 118);
    CGS_ASSERT_AT(lpType->GetDeformationSensorB() >= 0, "lpType->GetDeformationSensorB() >= 0", CGS_ARTIST_BRNTAGPOINT_H_FILE, 119);
    CGS_ASSERT_AT(lpType->GetDeformationSensorB() < KI_MAX_NUM_DEFORMABLE_SENSORS_PER_DEFORMABLE_OBJECT,
               "lpType->GetDeformationSensorB() < KI_MAX_NUM_DEFORMABLE_SENSORS_PER_DEFORMABLE_OBJECT", CGS_ARTIST_BRNTAGPOINT_H_FILE, 120);

    // PS3 h:122..:128: the point starts at its initial position, then takes the sensors' position in full.
    mpSpec    = lpType;
    mpSensorA = &lpSensorArrayBase[lpType->GetDeformationSensorA()];
    mpSensorB = &lpSensorArrayBase[lpType->GetDeformationSensorB()];
    mPos      = lpType->GetInitialPosition();

    Update(1.0f);
}

}
}
