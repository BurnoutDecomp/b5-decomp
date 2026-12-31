// The first two in ARTIST's order of the unit's constant block (0x8207A8E4, 0x8207A8F4).
#include "rw/rwcore_structs.h"
#include "SDKs/EATech/eathread/eathread.h"
#include "SDKs/Packages/ICE/ICECamera.hpp"
#include "GameSource/Director/Camera/Camera.h"   // BrnDirector::Camera::Camera
#include "rw/math/vpu/types.h"                    // rw::math::vpu::Matrix44Affine

namespace ICE
{
    // PROVISIONAL NAME: ARTIST's block holds one more 1e-5 behind LENS_BASE (ICEMath.hpp), in this unit alone of the 27 that hold LENS_BASE.
    // Nothing reads it and neither DWARF nor the PS3 build has it; an unread word stays in the block only when the constant is external.
    extern const f32 KF_UNREAD_8207A94C = 1.0e-5f;
}

// ============================================================================
// SDKs/Packages/ICE/ICECamera.cpp
//
// ICE::ICECamera::SetCameraMatrix @0x82531AC8 -- install a new take matrix on the
// ICE camera. From the X360 asm:
//   1. Copy the 64-byte Matrix44Affine arg into the director camera's transform at
//      this+0x10 (== mCamera.mTransform). The asm does this as four lvx128/stvx128
//      pairs over 16-byte rows at offsets 0x10/0x20/0x30/0x40 of `this` -- i.e. a
//      whole-matrix copy. Reconstructed as the structured value assignment.
//   2. mCamera.ValidateTransformWithDebugInfo() on the camera sub-object at this+0x10.
//   3. Mark the camera dirty: OR bit1 (|=2) into the flags word at this+0x150
//      (== mCamera.mState_uFlags). The DWARF renders this as the
//      BrnDirector::Camera::CameraState::SetFlag / CgsContainers::BitArray::
//      SetBitToBool pair; the asm is a plain `ld r11,0x150(r31); ori r11,r11,2;
//      std r11,0x150(r31)`, so we model it as the OR on the named flags member.
// It returns nothing, as DWARF declares (ICECamera.hpp:123); ValidateTransformWithDebugInfo leaves no result in r3 either.
//
// Parameter shape: the DWARF's SetCameraMatrix(Matrix4*, float32_t). RESHAPED 2026-09-27
//   (OWNERLIST lane L5) from a single `const Matrix44Affine&`, now that its one caller --
//   ICECameraMover::UpdateFrameEnd @0x8253D988 -- is bodied: that caller passes its own
//   Matrix4 mWorldToCamera (`addi r4, r31, 0x120`) and the frame sim time in f1 (`fmuls f1,
//   f0, f31`), and this body reads only r4. The DWARF's local `Matrix44Affine lCamera` built
//   from the four rows is the copy the asm makes row by row.
//
// THE EIGHT MOVER SETTERS (2026-09-27, OWNERLIST lane L5 -- the pause camera). The DWARF homes
// every one of them in this file (references/DecFIGS/dwarfdump/SDKs/Packages/ICE/ICECamera.cpp
// :84 / :104 / :152 / :222 / :353 / :416 / :434 / :453); ARTIST keeps a symbol only for
// SetFadeColor @0x8252B500 and inlines the rest into the mover, so each body below is the store
// its inlined expansion makes (cited per function).
// ============================================================================

namespace ICE
{
    void ICECamera::SetCameraMatrix(Matrix4* lpMatrix, f32 /*lfTime*/)
    {
        // Pin the two X360-proven offsets (member fn -> has private access; type is
        // complete here). matrix copy lands at this+0x10, dirty-flags at this+0x150.
        CGS_STATIC_ASSERT((offsetof(ICECamera, mCamera) == 0x10),
                      "ICECamera transform (mCamera.mTransform) must land at this+0x10");
        CGS_STATIC_ASSERT((offsetof(ICECamera, mCamera) + 0x140 == 0x150),
                      "ICECamera dirty-flags word must land at this+0x150");

        // 1. Copy the take matrix into the director camera's transform (this+0x10): four
        //    lvx128/stvx128 row moves, 0x82531ADC..0x82531B08.
        mCamera.SetTransform(*lpMatrix);

        // 2. Revalidate the freshly-installed transform.

        // 3. Mark the camera transform dirty: set bit1 of the state flags word
        //    (this+0x150). |= 2.
        mCamera.GetState().SetFlag(BrnDirector::Camera::CameraState::E_FLAG_VALID, true);
    }

    // ------------------------------------------------------------------------
    // SetSimTimeMultiplier (DWARF ICECamera.cpp:84). Inlined into ICECameraMover::UpdateSimTime:
    // `stfs f0, 0x114(r10)` @0x8252E49C, r10 = the camera -- ICECamera +0x114 == mCamera (+0x10)
    // .mEffects (+0x68) .mfSimTimeScale (+0x9C). The DWARF names the callee
    // CameraEffects::SetSimTimeScale.
    // ------------------------------------------------------------------------
    void ICECamera::SetSimTimeMultiplier(f32 lfTime)
    {
        mCamera.GetEffects().SetSimTimeScale(lfTime);
    }

    // ------------------------------------------------------------------------
    // SetFadeColor @0x8252B500 (DWARF ICECamera.cpp:104; locals luRed :106, luGreen :107, luBlue :108,
    // luAlpha :109, luColourARGB :113; calls ICEMath::Clamp, ICEMath::FloatToUInt, CameraEffects::SetFadeColor).
    // Each channel is clamped into [0, 255] (flt_82010C20 == 0x437F0000 == 255.0; flt_82001CC0 == 0.0) by
    // ICEMath::Clamp, whose body is the scalar.h Min<float> / Max<float> pair (two fsels per channel):
    //     v = fsel(-x, 0.0, x)       0x8252B520..0x8252B52C   (Max(0, x): a NaN x stays NaN)
    //     v = fsel(255 - v, v, 255)  0x8252B534..0x8252B550   (Min(255, v): a NaN v becomes 255)
    // then truncated (fctidz / stfiwx: the unsigned conversion of ICEMath::FloatToUInt) and packed ARGB with
    // three `insrwi rD, rS, 24, 0` (rD = rS << 8 | rD & 0xFF), alpha first:
    //     ((alpha << 8 | red) << 8 | green) << 8 | blue
    // and stored with `stw r10, 0x100(r3)` == mCamera.mEffects.muFadeColor (+0x88).
    // ------------------------------------------------------------------------
    void ICECamera::SetFadeColor(f32 lfRed, f32 lfGreen, f32 lfBlue, f32 lfAlpha)
    {
        const u32 luRed   = ICEMath::FloatToUInt(ICEMath::Clamp(lfRed,   0.0f, 255.0f));
        const u32 luGreen = ICEMath::FloatToUInt(ICEMath::Clamp(lfGreen, 0.0f, 255.0f));
        const u32 luBlue  = ICEMath::FloatToUInt(ICEMath::Clamp(lfBlue,  0.0f, 255.0f));
        const u32 luAlpha = ICEMath::FloatToUInt(ICEMath::Clamp(lfAlpha, 0.0f, 255.0f));
        u32 luColourARGB = (luAlpha << 8) | (luRed & 0xFFu);
        luColourARGB     = (luColourARGB << 8) | (luGreen & 0xFFu);
        luColourARGB     = (luColourARGB << 8) | (luBlue & 0xFFu);
        mCamera.GetEffects().SetFadeColor(luColourARGB);
    }

    // ------------------------------------------------------------------------
    // SetDepthOfField (DWARF ICECamera.cpp:152: Camera::GetDepthOfField + DepthOfField::SetParams).
    // Inlined into ICECameraMover::UpdateFocus: `addi r3, r10, 0x134` (ICECamera +0x134 == mCamera
    // +0x124 == mDepthOfField) then `bl DepthOfField::SetParams` @0x8252E748 / @0x8252E774 with the
    // five floats in f1..f5, in DepthOfField::SetParams' own order.
    // ------------------------------------------------------------------------
    void ICECamera::SetDepthOfField(f32 lfFocusStartDistanceMeters, f32 lfPerfectFocusStartDistanceMeters,
                                    f32 lfPerfectFocusEndDistanceMeters, f32 lfFocusEndDistanceMeters,
                                    f32 lfBlurriness)
    {
        mCamera.GetDepthOfField().SetParams(lfFocusStartDistanceMeters, lfPerfectFocusStartDistanceMeters,
                                            lfPerfectFocusEndDistanceMeters, lfFocusEndDistanceMeters,
                                            lfBlurriness);
    }

    // ------------------------------------------------------------------------
    // SetFieldOfView (DWARF ICECamera.cpp:222: Camera::SetFOV). Inlined into
    // ICECameraMover::UpdateLens: the "lfFOV > 0.0f" assert citing Camera.h:424 (0x8252E634..
    // 0x8252E658) and `stfs f31, 0x68(r31)` (ICECamera +0x68 == mCamera +0x58 == mfFOV) -- exactly
    // Camera::SetFOV's body.
    // ------------------------------------------------------------------------
    void ICECamera::SetFieldOfView(f32 lfScale)
    {
        mCamera.SetFOV(lfScale);
    }

    // ------------------------------------------------------------------------
    // SetBloom (DWARF ICECamera.cpp:353: Camera::GetEffects + CameraEffects::
    // SetBloomLuminanceModifier / SetBloomThresholdModifier). Inlined into
    // ICECameraMover::UpdateBloom: `stfs f0, 0x108(r11)` / `stfs f13, 0x10C(r11)` @0x8252E40C /
    // @0x8252E410 -- mEffects +0x90 mfBloomThreshold and +0x94 mfBloomLuminance.
    // ------------------------------------------------------------------------
    void ICECamera::SetBloom(f32 lfBloomThreshold, f32 lfBloomLuminance)
    {
        mCamera.GetEffects().SetBloomThresholdModifier(lfBloomThreshold);
        mCamera.GetEffects().SetBloomLuminanceModifier(lfBloomLuminance);
    }

    // ------------------------------------------------------------------------
    // SetOverlay / ClearOverlay (DWARF ICECamera.cpp:416 / :434). Inlined into
    // ICECameraMover::UpdateOverlay: `stw r3, 0(r11)` @0x8252E508 and `stw r7(=0), 0(r11)`
    // @0x8252E4FC, the camera's first member mICEOverlay.
    // ------------------------------------------------------------------------
    void ICECamera::SetOverlay(s32 liOverlay)
    {
        mICEOverlay.SetOverlay(liOverlay);
    }

    void ICECamera::ClearOverlay()
    {
        mICEOverlay.UnSetOverlay();
    }

    // ------------------------------------------------------------------------
    // SetHideOverlay (DWARF ICECamera.cpp:453, `SetHideOverlay(bool lbHide)`, onto the member
    // ICECamera.hpp:134 `bool mbShowOverlay`). Both of the console's inlined expansions store the
    // byte 1 into +0x04: ICECameraMover::Construct @0x8252B928 and ICECameraMover::UpdateOverlay
    // @0x8252E530 (`li r10, 1 ; stb r10, 4(r11)`).
    // FLAG (inferred, byte-exact either way): the body is modelled as mbShowOverlay = !lbHide, so
    // both mover sites pass false. ARTIST has no reader of +0x04 (no ICE overlay renderer is
    // linked), so only the stored byte is observable, and it is the console's.
    // ------------------------------------------------------------------------
    void ICECamera::SetHideOverlay(bool lbHide)
    {
        mbShowOverlay = !lbHide;
    }
}
