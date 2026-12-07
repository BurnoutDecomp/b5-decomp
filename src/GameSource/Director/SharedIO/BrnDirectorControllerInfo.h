#pragma once

#include "BrnCommonTypes.h"
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"
#include <cstddef>

namespace BrnDirector { namespace DirectorIO {
// DecFIGS BrnDirectorControllerInfo.h:42; ARTIST 82251960 and
// BridgeControllerToDirector 823C0F70 agree on the flag/vector offsets.
struct ControllerInfo
{
    bool mbAnyInput;
    bool mbGameTalkRefreshRequest;
    bool mbCameraButtonHeldDown;
    bool mbCycleCameras;
    bool mbLookback;
    bool mbRequestSloMo;
    bool mbTakeScreenshot;
    bool mbTempBoredOfCamera;
    bool mbTempBoosting;
    bool mbHandbrake;
    Vector2 mCarModifier;
    Vector2 mCameraModifier;
    Camera::Utils::DebugController mDebugController;

    // DWARF h:46, header-inline (no per-file definition; ARTIST holds no out-of-line copy and
    // InputBuffer::Construct 0x822393D0 inlines it: nine flag bytes, both Vector2 zeros, then
    // DebugController's own clear, which is the out-of-line DebugControllerInfo::Clear 0x821F8738).
    // mbAnyInput is not cleared: ARTIST stores bytes +1..+9 only.
    void Clear()
    {
        mbGameTalkRefreshRequest = false;
        mbCameraButtonHeldDown = false;
        mbCycleCameras = false;
        mbLookback = false;
        mbRequestSloMo = false;
        mbTempBoosting = false;
        mbTakeScreenshot = false;
        mbTempBoredOfCamera = false;
        mbHandbrake = false;
        mCarModifier.SetZero();
        mCameraModifier.SetZero();
        mDebugController.Clear();
    }

    bool IsCycleCameraPressed() const { return mbCycleCameras; }
    bool IsCycleCameraHeld() const { return mbCameraButtonHeldDown; }
    bool IsLookbackHeld() const { return mbLookback; }
    bool IsGameTalkRefreshRequested() const { return mbGameTalkRefreshRequest; }
};
CGS_STATIC_ASSERT((offsetof(ControllerInfo, mCarModifier) == 16), "controller car vector");
CGS_STATIC_ASSERT((offsetof(ControllerInfo, mCameraModifier) == 32), "controller camera vector");
CGS_STATIC_ASSERT((sizeof(ControllerInfo) == 224), "controller snapshot");
typedef ControllerInfo ControlInput;
}
typedef DirectorIO::ControllerInfo ControllerInfo;
}
