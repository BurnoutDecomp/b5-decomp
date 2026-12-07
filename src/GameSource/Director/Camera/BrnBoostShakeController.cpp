// BrnDirector::BoostShakeController -- the camera boost-shake intensity driver.
// Reconstructed from BURNOUT_X360_ARTIST.XEX @0x8220E548.
//
// Bodied here (1 ledger function):
//   BoostShakeController::Update   @0x8220E548
//
// The X360 body is pure scalar FP: the car's speed against its boost top speed, remapped through the
// cameradefaults speed-shake window and scaled into the camera's shake amplitude (see Update).

#include "GameSource/Director/Camera/BrnBoostShakeController.h"

#include "GameSource/Director/Camera/Camera.h"                              // Camera::Camera, mEffects
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"    // RaceCarState
#include "GameSource/AttribSys/Generated/classes/cameradefaults.h"          // Attrib::Gen::cameradefaults
#include "rw/math/fpu/scalar_operation.h"                                   // rw::math::fpu::Clamp (the select is __fsel)

namespace BrnDirector
{
    // @0x8220E548 (DWARF locals lfShakeThreshold, lfShakeMaximum, lfSpeedRatio, lfShakeFactor). The car's speed
    // against its boost top speed, clamped to [0,1], remapped through the cameradefaults speed-shake window
    // (SpeedShakeThreshold .. SpeedShakeMaximumSpeed), clamped again and scaled by SpeedShakeScale into the
    // camera's shake amplitude, with the shake type copied across as a byte. A zero boost top speed forces the
    // amplitude to zero (the type is not touched). The two clamps are rwmath's fpu::Clamp (`fneg ; fsel`,
    // `fsubs 1 - x ; fsel`); the cameradefaults fields are read through its generated accessors.
    void BoostShakeController::Update(Camera::Camera* lpCamera,
                                      const BrnPhysics::Vehicle::RaceCarState& lrCarState,
                                      const Attrib::Gen::cameradefaults& lrCameraDefaults) const
    {
        const f32 lfShakeThreshold = lrCameraDefaults.SpeedShakeThreshold();
        const f32 lfShakeMaximum = lrCameraDefaults.SpeedShakeMaximumSpeed();

        if (lrCarState.mfMaxBoostSpeedMPH == 0.0f)
        {
            lpCamera->mEffects.mfShakeAmplitude = 0.0f;
        }
        else
        {
            const f32 lfSpeedRatio = rw::math::fpu::Clamp(lrCarState.mfSpeedMPH / lrCarState.mfMaxBoostSpeedMPH, 0.0f, 1.0f);
            const f32 lfShakeFactor = rw::math::fpu::Clamp((lfSpeedRatio - lfShakeThreshold) / (lfShakeMaximum - lfShakeThreshold), 0.0f, 1.0f);
            lpCamera->mEffects.mfShakeAmplitude = lfShakeFactor * lrCameraDefaults.SpeedShakeScale();
            lpCamera->mEffects.mu8ShakeType = static_cast<u8>(lrCameraDefaults.SpeedShakeType());
        }
    }
}
