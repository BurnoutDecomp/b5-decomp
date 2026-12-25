// ============================================================================
// SDKs/Packages/ICE/ICEControllerBubble.cpp
//
// ICE::ICEController -- the "bubble" (spherical yaw / pitch / radius) view of the take's eye and look-at points.
//   ToBubble    @0x8253A2F8
//   FromBubble  @0x8253A6A0
// ARTIST only: neither function has DWARF.
// ============================================================================

#include "SDKs/Packages/ICE/ICEController.hpp"
#include "SDKs/Packages/ICE/ICEAuthor.hpp"
#include "SDKs/Packages/ICE/ICEData.hpp"                 // ICETake value/interval accessors
#include "SDKs/Packages/ICE/ICEMath.hpp"                 // ICEMath::ATan / SinCos / Identity, Vector4, Matrix4
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"   // CameraSpaceHandler::GetTransformToWorld
#include "rw/math/vpu/matrix44affine_operation.h"        // Mult(Vector4, Matrix44Affine)
#include "rw/math/vpu/vector2_operation.h"               // Magnitude(Vector2)
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace ICE
{

// The vector with a zero w lane times the affine. ARTIST expands it six times here with one frame slot for the vector and its
// four-lane form (0x8253A480..0x8253A4F0); no build names it.
static inline Vector3 RotateVector(Vector3::InParam lVector, const Matrix4& lrMatrix)
{
    return Vector3(rw::math::vpu::Mult(Vector4(lVector, 0.0f), lrMatrix).mV);
}

// ---------------------------------------------------------------------------
// ToBubble
//
// The eye point (elements 0..2, space element 30) relative to the look-at point (elements 3..5, space element 31) as yaw,
// pitch and radius. Both are turned into world axes with a zero w lane, so neither space's translation counts
// (0x8253A494..0x8253A4E8, 0x8253A548..0x8253A568). The planar length is the
// divisor of the pitch (0x8253A604).
// ---------------------------------------------------------------------------
void ICEController::ToBubble()
{
    const u16 lu16Key = (u16)(GetIntervalKey(mEditTake.GetCurrentInterval(miCurrentChannel)) + IsEndKeyState(-1));

    const f32 lfEyeX = mEditTake.GetValueFloat(0, lu16Key);
    const f32 lfEyeY = mEditTake.GetValueFloat(1, lu16Key);
    const f32 lfEyeZ = mEditTake.GetValueFloat(2, lu16Key);
    Vector3 lEye(lfEyeX, lfEyeY, lfEyeZ);
    const f32 lfLookX = mEditTake.GetValueFloat(3, lu16Key);
    const f32 lfLookY = mEditTake.GetValueFloat(4, lu16Key);
    const f32 lfLookZ = mEditTake.GetValueFloat(5, lu16Key);
    Vector3 lLook(lfLookX, lfLookY, lfLookZ);

    Matrix4 lMatrix;
    mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lMatrix, (u8)mEditTake.GetValueInt(30));
    lEye = RotateVector(lEye, lMatrix);
    mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lMatrix, (u8)mEditTake.GetValueInt(31));
    lLook = RotateVector(lLook, lMatrix);

    const Vector3 lDirection = lEye - lLook;
    const f32 lfPlanarLength = rw::math::vpu::Magnitude(Vector2(lDirection.GetX(), lDirection.GetZ()));
    mi16BubbleYaw   = (s16)(u16)ICEMath::ATan(lDirection.GetZ(), lDirection.GetX());
    mi16BubblePitch = (s16)(u16)ICEMath::ATan(lfPlanarLength, lDirection.GetY());
    mfBubbleRadius  = ICEMath::Length(&lDirection);
}

// ---------------------------------------------------------------------------
// FromBubble
//
// The inverse. With the orientation flag set the eye moves around the look-at point (elements 0..2 are written), without
// it the look-at point moves around the eye (elements 3..5). The rows are used with a zero w lane, as in ToBubble.
// ---------------------------------------------------------------------------
void ICEController::FromBubble()
{
    f32 lfSinYaw, lfCosYaw;
    ICEMath::SinCos(&lfSinYaw, &lfCosYaw, Angle((u16)mi16BubbleYaw));
    f32 lfSinPitch, lfCosPitch;
    ICEMath::SinCos(&lfSinPitch, &lfCosPitch, Angle((u16)mi16BubblePitch));

    const Vector3 lDirection(mfBubbleRadius * lfCosPitch * lfSinYaw, mfBubbleRadius * lfSinPitch, mfBubbleRadius * lfCosPitch * lfCosYaw);

    Matrix4 lMatrix;
    ICEMath::Identity(&lMatrix);

    const u16 lu16Key = (u16)(GetIntervalKey(mEditTake.GetCurrentInterval(miCurrentChannel)) + IsEndKeyState(-1));
    if (!miFlagOrient)
    {
        const f32 lfEyeX = mEditTake.GetValueFloat(0, lu16Key);
        const f32 lfEyeY = mEditTake.GetValueFloat(1, lu16Key);
        const f32 lfEyeZ = mEditTake.GetValueFloat(2, lu16Key);
        Vector3 lEye(lfEyeX, lfEyeY, lfEyeZ);
        mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lMatrix, (u8)mEditTake.GetValueInt(30));
        lEye = RotateVector(lEye, lMatrix);

        GetWorldTransformationMatrix(&lMatrix, (u8)mEditTake.GetValueInt(31), (u8)mEditTake.GetValueInt(33));
        lEye = RotateVector(lEye - lDirection, lMatrix);
        SetKeyElementValue(3, lEye.GetX());
        SetKeyElementValue(4, lEye.GetY());
        SetKeyElementValue(5, lEye.GetZ());
    }
    else
    {
        const f32 lfLookX = mEditTake.GetValueFloat(3, lu16Key);
        const f32 lfLookY = mEditTake.GetValueFloat(4, lu16Key);
        const f32 lfLookZ = mEditTake.GetValueFloat(5, lu16Key);
        Vector3 lLook(lfLookX, lfLookY, lfLookZ);
        mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lMatrix, (u8)mEditTake.GetValueInt(31));
        lLook = RotateVector(lLook, lMatrix);

        GetWorldTransformationMatrix(&lMatrix, (u8)mEditTake.GetValueInt(30), (u8)mEditTake.GetValueInt(32));
        lLook = RotateVector(lLook + lDirection, lMatrix);
        SetKeyElementValue(0, lLook.GetX());
        SetKeyElementValue(1, lLook.GetY());
        SetKeyElementValue(2, lLook.GetZ());
    }
}

} // namespace ICE
