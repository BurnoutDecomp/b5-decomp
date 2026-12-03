#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedPartManager.h"
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#define CGS_ARTIST_BRNDEFORMABLEOBJECT_IKSKINNING_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp"
namespace BrnPhysics
{
namespace Deformation
{
    // ARTIST 0x825E0EC8: start at the streamed rest frame, apply driven-point skinning,
    // then follow a hinged physical part in the vehicle's graphics frame.
    void DeformableObject::UpdateLocator(Matrix44Affine& lrTransform, ETagPointType& lreType,
                                         const LocatorPointSpec* lpSpec,
                                         const rw::math::vpu::Matrix44Affine& lrInverseVehicleGraphics,
                                         DetachedPartManager* lpPartMgr)
    {
        CGS_ASSERT_AT(lpSpec != 0, "lpLocator", CGS_ARTIST_BRNDEFORMABLEOBJECT_IKSKINNING_FILE, 4272);
        CGS_ASSERT_AT(lpSpec->mu8SkinPoint < 128, "lpLocator->mu8SkinPoint < 128", CGS_ARTIST_BRNDEFORMABLEOBJECT_IKSKINNING_FILE, 4273);
        CGS_ASSERT_AT(lpPartMgr != 0, "lpDetachedPartManager", CGS_ARTIST_BRNDEFORMABLEOBJECT_IKSKINNING_FILE, 4274);

        const s32 liPartIndex = lpSpec->miIkPartIndex;
        CGS_ASSERT_AT(liPartIndex < mpDeformationSpec->GetNumberOfIKParts(),
                   "liPartIndex < mpDeformationSpec->GetNumIKParts()", CGS_ARTIST_BRNDEFORMABLEOBJECT_IKSKINNING_FILE, 4277);

        lrTransform = lpSpec->mLocatorMatrix;
        lrTransform.wAxis = rw::math::vpu::Add(
            lrTransform.wAxis, maVerletOffsets_Scratch[lpSpec->mu8SkinPoint].GetVector3());

        if (liPartIndex == -1)
            return;

        if (maPartStates[liPartIndex] == E_PART_STATE_HINGED)
        {
            // Console reloads the rest matrix in this arm, then adds the streamed mesh
            // offset and subtracts both the part graphics position and vehicle COM offset.
            const Vector3& lrMeshOffset = mpDeformationSpec->mMeshOffset;
            const Vector3& lrPartGraphicsPosition =
                maIKParts[liPartIndex].GetSpec()->GetPartGraphicsTransform().wAxis;
            const Vector3& lrCOMOffset =
                GetVehiclePhysics()->GetAttribs()->mBaseAttribs.mCOMOffset;
            lrTransform.wAxis.mV = __vaddfp(lrTransform.wAxis.mV,
                __vsubfp(__vsubfp(lrMeshOffset.mV, lrCOMOffset.mV), lrPartGraphicsPosition.mV));

            const PhysicalBodyPart* lpPart =
                lpPartMgr->GetPartFromIndex(static_cast<u16>(maIKParts[liPartIndex].GetPartPoolIndex()));
            // First product: physical part transform with local graphics minus initial COM
            // offset rotated into world. Second product: world to vehicle graphics space.
            lrTransform = rw::math::vpu::Mult(lrTransform, lpPart->GetEventRenderTransform());
            lrTransform = rw::math::vpu::Mult(lrTransform, lrInverseVehicleGraphics);
        }

        if (maPartStates[liPartIndex] == E_PART_STATE_DETATCHED)
            lreType = E_TAGPOINT_COUNT;
    }
}
}
