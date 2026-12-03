// ============================================================================
// GameSource/Director/Camera/BrnCameraFinaliser.cpp
//
// BrnDirector::CameraFinaliser::Update @0x82250440 -- the per-frame camera finalise pass
// MainDirector::Update runs immediately before publishing the camera.
// ============================================================================

#include "GameSource/Director/Camera/BrnCameraFinaliser.h"

#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"   // DirectorIO::InputBuffer (GetTimerStatusInterface)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatus (GetCurrentTimeStep)
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"  // BrnDirector::GameState (miThisFramesActionFlags)
#include "GameSource/Director/BrnDirectorResourceManager.h"            // GetShakeAnimGroup / GetCameraDefaults
#include "GameSource/Director/Camera/Camera.h"                         // Camera::Camera / CameraEffects
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"          // Attrib::Gen::shotgroup
#include "GameSource/AttribSys/Generated/classes/cameradefaults.h"     // Attrib::Gen::cameradefaults

namespace BrnDirector
{
    namespace
    {
        // GameState::miThisFramesActionFlags bit 4: a SMASH stunt element completed this frame
        // (MainDirector::ProcessInputQueue raises it; ArbStateRoaming.cpp:684 reads the same bit).
        const s32 KI_ACTION_FLAG_SMASH = 0x10;
    }

    // ------------------------------------------------------------------------
    // Update @0x82250440 (DWARF BrnDirectorModule.cpp:2604: locals lDefaults :2626,
    // lfFinalShakeAmount :2643; inlined fpu::Max<float>, cameradefaults::ImpactShakeScale,
    // Camera::GetEffects, CameraEffects::SetShakeAmplitude / SetShakeType).
    //   1  0x82250480  the camera-lag slerp over this frame's timestep;
    //   2  0x82250484  a camera CUT (state flag 6) zeroes the shake scale; a SMASH action this
    //                  frame (GameState::miThisFramesActionFlags & 0x10, ArbStateRoaming.cpp:684's
    //                  bit) raises it to at least 1 (`fsel`, fpu::Max);
    //   3  0x822504E0  the cameradefaults impact shake: amplitude = ImpactShakeScale * scale,
    //                  published only when it exceeds the live request, naming the shake type only
    //                  when the camera has none yet; then the scale decays by ImpactShakeDecayRate;
    //   4  0x82250530  the key-anim shake controller applies the request (the timer status and
    //                  the timestep are fetched again, 0x82250530..0x82250548).
    // ------------------------------------------------------------------------
    void CameraFinaliser::Update(const DirectorIO::InputBuffer* lpInputBuffer,
                                 GameState*                     lpGameState,
                                 const DirectorResourceManager* lpResourceManager,
                                 Camera::Camera*                lpCameraInOut)
    {
        mInertiaController.Update(lpCameraInOut,
            reinterpret_cast<const CgsSystem::TimerStatus*>(
                lpInputBuffer->GetTimerStatusInterface())->GetCurrentTimeStep());

        const Attrib::Gen::cameradefaults& lDefaults = lpResourceManager->GetCameraDefaults();

        if (lpCameraInOut->GetState().IsFlagSet(Camera::CameraState::E_FLAG_NEW_THIS_FRAME))
        {
            mfShakeScale = 0.0f;
        }
        if (lpGameState->miThisFramesActionFlags & KI_ACTION_FLAG_SMASH)
        {
            mfShakeScale = rw::math::fpu::Max(mfShakeScale, 1.0f);
        }

        const f32 lfFinalShakeAmount = lDefaults.ImpactShakeScale() * mfShakeScale;
        if (lfFinalShakeAmount > lpCameraInOut->GetEffects().GetShakeAmplitude())
        {
            if (lpCameraInOut->GetEffects().GetShakeType() == 0)
            {
                lpCameraInOut->GetEffects().SetShakeType(static_cast<u8>(lDefaults.ImpactShakeType()));
            }
            lpCameraInOut->GetEffects().SetShakeAmplitude(lfFinalShakeAmount);
        }
        mfShakeScale = rw::math::fpu::Lerp(mfShakeScale, 0.0f, lDefaults.ImpactShakeDecayRate());

        mKeyAnimShakeController.Update(
            reinterpret_cast<const CgsSystem::TimerStatus*>(
                lpInputBuffer->GetTimerStatusInterface())->GetCurrentTimeStep(),
            lpCameraInOut);
    }

    // ------------------------------------------------------------------------
    // Construct -- INLINED on the console into MainDirector::Construct @0x8225B448
    // (0x8225B7E0 `stw r31, 0x40(r9)` / 0x8225B7E4 `stfs f0, 0x7F0(r9)` / 0x8225B7E8
    // `bl KeyAnimShakeController::Construct` with r3 == r9 + 0x50 and r4 == the resource
    // manager, r9 == this). De-inlined to the three named calls so MainDirector never forms
    // `this + 0x50` itself.
    // ------------------------------------------------------------------------
    void CameraFinaliser::Construct(const DirectorResourceManager* lpResourceManager)
    {
        mInertiaController.Construct();
        mfShakeScale = 0.0f;
        mKeyAnimShakeController.Construct(lpResourceManager);
    }
}
