#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/vector3_operation.h"                              // Vector3 alias
#include "SharedClasses/Physics/Deformation/BrnTagPointSpec.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"      // Sphere (Update reads the sensors' centres)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h"

// BrnPhysics::Deformation::TagPoint — a deformation-skinned vertex/locator on a
// vehicle. Each tag point is skinned to TWO deformation sensors ("bones") with per-bone
// weights (carried by its TagPointSpec); Construct() computes its rest state by blending
// the two sensor transforms applied to the spec's per-bone local offsets.
//
// Layout reconstructed from the X360 TagPoint::Construct pseudocode (offset authority),
// cross-checked against the DWARF member list. Console offsets (32 bytes total):
//
//   +0x00 Vector3                  mPos             (computed rest position; result+0)
//   +0x10 const TagPointSpec*      mpSpec           (result word 4; *(result+4) = lpType)
//   +0x14 const DeformationSensor* mpSensorA        (result word 5; base + 432*sensorA)
//   +0x18 const DeformationSensor* mpSensorB        (result word 6; base + 432*sensorB)
//   +0x1C f32                      mfScratchAmount  (result word 7; blended sensor weight)
//
// Asserts in Construct reference this header at lines 117-120 (the four sensor-index
// range checks). GROW this header — do not fork it — for further TagPoint TUs.

namespace BrnPhysics
{
namespace Deformation
{
    struct TagPoint
    {
    private:
        Vector3                   mPos;            // +0x00
        const TagPointSpec*       mpSpec;          // +0x10
        const DeformationSensor*  mpSensorA;       // +0x14
        const DeformationSensor*  mpSensorB;       // +0x18
        f32                       mfScratchAmount; // +0x1C

    public:
        // Compute the tag point's rest state from its spec and the deformation-sensor
        // array. lpSensorArrayBase points at element 0 of the owning DeformableObject's
        // sensor array (maDeformationSensors); the spec's sensor indices select the two
        // bones this tag point is skinned to.
        void Construct(const TagPointSpec* lpType, const DeformationSensor* lpSensorArrayBase);

        // DWARF h:66 (body at PS3 h:150..:163): move towards the position the two sensors give, by lvfAmount.
        void Update(VecFloat lvfAmount)
        {
            mPos += ((mpSensorA->GetLocalSpaceSphere()->GetPosition() + mpSpec->GetOffsetFromDeformationSensorA()) * mpSpec->GetWeightAVec()
                     + (mpSensorB->GetLocalSpaceSphere()->GetPosition() + mpSpec->GetOffsetFromDeformationSensorB()) * mpSpec->GetWeightBVec()
                     - mPos) * lvfAmount;

            mfScratchAmount = mpSensorA->GetScratchAmount() * mpSpec->GetWeightA()
                              + mpSensorB->GetScratchAmount() * mpSpec->GetWeightB();
        }

        // ---- trivial accessors, HEADER-INLINE (⭐ 2026-08-14, walls wave) ----------
        // None of these has an X360 or PS3 export symbol (checked in both name indexes), i.e. the
        // console kept them inline in this header; the old "declared only; bodies elsewhere" note
        // pointed at bodies that never existed anywhere (trial2_build.log named three of them as
        // unresolved). Inlined here as the member reads they are.
        // DWARF BrnTagPoint.h:66, body :159..:163: inlined by DeformableObject::UpdateIK 0x8260887C..0x826088F0.
        void Update(VecFloat lfAmount)
        {
            Vector3 lTargetPos = (mpSensorA->GetLocalPosition() + mpSpec->GetOffsetFromDeformationSensorA()) * mpSpec->GetWeightAVec()
                               + (mpSensorB->GetLocalPosition() + mpSpec->GetOffsetFromDeformationSensorB()) * mpSpec->GetWeightBVec();
            mPos += (lTargetPos - mPos) * lfAmount;
            mfScratchAmount = mpSensorA->GetScratchAmount() * mpSpec->GetWeightA() + mpSensorB->GetScratchAmount() * mpSpec->GetWeightB();
        }

        const Vector3&           GetPosition() const             { return mPos; }
        const DeformationSensor* GetDeformationSensorA() const   { return mpSensorA; }
        const DeformationSensor* GetDeformationSensorB() const   { return mpSensorB; }
        f32                      GetScratchAmount() const        { return mfScratchAmount; }
        void                     SetPosition(Vector3 lPos)       { mPos = lPos; }
        const TagPointSpec*      GetSpec()                       { return mpSpec; }

        // ⭐ INLINED walls leg 4 (console-inline): the spec's joint index (spec +64, s8; 255/-1 ==
        // no joint). CheckForForcedDetachment's tag scan + IKBodyPart::CheckForDetachment read it.
        s32 GetJointIndex() const { return static_cast<s32>(mpSpec->GetJointIndex()); }

        // Rest position comes from the spec (TagPointSpec::GetInitialPosition -- the xyz of
        // mInitialPositionAndDetachThreshold); the offset is current minus rest, per lane.
        Vector3 GetInitialPosition() const { return mpSpec->GetInitialPosition(); }
        Vector3 GetOffsetFromInitialPosition() const
        {
            return rw::math::vpu::Subtract(mPos, mpSpec->GetInitialPosition());
        }

        // ⭐ ADDITIVE named seat write (walls wave): DeformableObject::UpdateIK @0x826088F0 stores
        // the re-blended scratch STRAIGHT into tag+0x1C from manager-object code (the console pokes
        // the field directly). Same named-setter shape as SetPosition above.
        void SetScratchAmount(f32 lfAmount) { mfScratchAmount = lfAmount; }

        // ---- remaining authored API (declared only; bodies elsewhere) -------------
        // ⭐ HEADER-INLINE (2026-08-14, deformation-mount wave): no export on either console;
        // the caller IKBodyPart::DetachablePart @0x825C13F8 inlines it as
        // `*(*(tagPoint+16)+56)` == mpSpec->mfDetachThresholdSquared.
        f32                      GetDetachThresholdSquared() const { return mpSpec->GetDetachThresholdSquared(); }
        f32                      GetJointDetachThresholdSquared() const;
        // (GetJointIndex: inlined above, walls leg 4)
        bool                     HasJoint() const
        {
            return static_cast<u8>(mpSpec->GetJointIndex()) != 0xFFu;
        }
    };
}
}
