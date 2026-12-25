#include "GameSource/Director/Camera/Utils/BrnCamera2DRotationController.h"

#include "GameSource/Director/Camera/Utils/CameraUtils.h"   // GetSmallestDifferenceBetweenDegsAngles
#include "rw/math/fpu/scalar_operation.h"                   // rw::math::fpu::Clamp

#include "rw/math/fpu/trig.h"                               // rw::math::fpu::ACos
#include "rw/math/vpu/vector2_operation.h"                  // Magnitude / Normalize / Dot

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{
    const f32 Camera2DRotationController::kfDefaultBlendFactor = 0.1f;
    const f32 Camera2DRotationController::kfDefaultReturnBlendFactor = 0.125f;
    const f32 Camera2DRotationController::kfDefaultMinRotationTime = 0.4f;
    const f32 Camera2DRotationController::kfDeadZoneRadius = 0.5f;

    // Inlined at ARTIST 82251830..82251858.
    void Camera2DRotationController::Construct()
    {
        mStickVector.SetZero();
        mfTimeSinceRotation = 0.0f;
        mfMinRotationTime = kfDefaultMinRotationTime;
        mfRotationAngleDegs = 0.0f;
        mfRotationBlendFactor = kfDefaultBlendFactor;
        mfRotationReturnBlendFactor = kfDefaultReturnBlendFactor;
        mbIsRotated = false;
        mbIsLookbackLastFrame = false;
        mbIsLookback = false;
    }

    // ARTIST 0x8220BFE0; the line numbers are the PS3 line table's.
    void Camera2DRotationController::Update(f32 lfTimestep, const Vector2 lStick, bool lbLookback, bool lbPaused)
    {
        mfTimeSinceRotation += lfTimestep;                 // :57
        mbIsLookbackLastFrame = mbIsLookback;
        mbIsLookback = lbLookback;

        if (rw::math::vpu::Magnitude(lStick) >= kfDeadZoneRadius)     // :63
        {
            if (!mbIsRotated)
            {
                mfTimeSinceRotation = 0.0f;
                mbIsRotated = true;
            }
            mStickVector = rw::math::vpu::Normalize(lStick);
        }
        else if (mbIsRotated && !lbPaused)                 // :76
        {
            if (mfTimeSinceRotation > mfMinRotationTime)
            {
                mbIsRotated = false;
                mStickVector.SetZero();
                return;
            }
        }

        // The held stick's angle from straight up, negative to the left.
        f32 lfTargetAngleDegs = 0.0f;                      // :90
        if (mbIsRotated)
        {
            lfTargetAngleDegs = rw::math::fpu::ACos(rw::math::fpu::Clamp(
                rw::math::vpu::Dot(Vector2(0.0f, 1.0f), mStickVector).GetFloat(), -1.0f, 1.0f)) * rw::math::fpu::RADIANS_TO_DEGREES;
            if (mStickVector.X() < 0.0f)                   // :96
            {
                lfTargetAngleDegs *= -1.0f;
            }
        }

        if (mbIsRotated)                                   // :104
        {
            mfRotationAngleDegs += GetSmallestDifferenceBetweenDegsAngles(mfRotationAngleDegs, lfTargetAngleDegs) * mfRotationBlendFactor;
        }
        else
        {
            mfRotationAngleDegs += GetSmallestDifferenceBetweenDegsAngles(mfRotationAngleDegs, lfTargetAngleDegs) * mfRotationReturnBlendFactor;
        }
        mfRotationAngleDegs = GetSmallestDifferenceBetweenDegsAngles(0.0f, mfRotationAngleDegs);
    }
}
}
}
