#include "types.hpp"
#include "GameSource/Director/Camera/BrnCameraEffects.h"
#include "SharedClasses/Graphics/BrnEffectsData.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Clamp (the select is __fsel)

#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnDirector::Camera::MotionBlurData::Construct    @ 0x821F84E8
//   BrnDirector::Camera::MotionBlurData::Interpolate  @ 0x8220AF20
//   BrnDirector::Camera::CameraEffects::Interpolate   @ 0x8220B050
//
// CameraEffects itself is the canonical, X360-size-proven (0xBC) type declared in
// BrnCameraEffects.h (this TU's own header) and embedded by value in Camera::mEffects
// (see Camera.h / Camera.cpp's static_assert(sizeof(CameraEffects) == 0xBC)). Only
// Interpolate's BODY lands here; the type is not redefined in this TU.

namespace BrnDirector
{
namespace Camera
{
    // DWARF BrnCameraEffects.h:293: the letterbox amount SetShowBlackBars(true) applies. A writable
    // .data word in ARTIST (0x82CDA5E0 = 0x3E19999A).
    f32 CameraEffects::KF_BLACK_BAR_SIZE = 0.15f;

    static f32 Lerp(f32 lfStart, f32 lfEnd, f32 lfT)
    {
        return lfStart + ((lfEnd - lfStart) * lfT);
    }

    // MotionBlurData is the shared type from SharedClasses/Graphics/BrnEffectsData.h
    // (#included above), not a local fork.

    void MotionBlurData::Construct()
    {
        mfCarsBlurAmount = 0.0f;
        mfWorldBlurAmount = 0.0f;
        mbIsActive = false;
        mbIsExpensiveMotionBlur = false;   // ARTIST 0x821F84E8 leaves the two tail pad bytes alone
    }

    // ------------------------------------------------------------------------
    // BrnDirector::Camera::MotionBlurData::Set @0x8220AED8
    //
    // Store the two flags, then store each amount CLAMPED TO [0,1]. The whole body is 17
    // instructions and every one of them is accounted for:
    //   0x8220AED8  fneg  f13, f1                  ; -cars
    //   0x8220AEE0  fneg  f12, f2                  ; -world
    //   0x8220AEE4  stb   r4, 8(r3)                ; mbIsActive              <- arg1 (bool)
    //   0x8220AEE8  stb   r5, 9(r3)                ; mbIsExpensiveMotionBlur <- arg2 (bool)
    //   0x8220AEEC  lfs   f0, flt_82001CC0         ; 0.0f  (DATA_DUMP.md: flt_82001CC0 == 0.0f;
    //                                              ;        the same symbol BrnRendererModule.cpp
    //                                              ;        already cites for its clear colour)
    //   0x8220AEF4  fsel  f13, f13, f0, f1         ; cars  = (-cars  >= 0) ? 0.0f : cars   (lower clamp)
    //   0x8220AEF8  fsel  f12, f12, f0, f2         ; world = (-world >= 0) ? 0.0f : world
    //   0x8220AEFC  lfs   f0, flt_82001C98         ; 1.0f  (0x3F800000 -- the same constant
    //                                              ;        Camera.cpp already reads as 1.0f)
    //   0x8220AF00  fsubs f11, f0, f13             ; 1 - cars
    //   0x8220AF04  fsubs f10, f0, f12             ; 1 - world
    //   0x8220AF08  fsel  f13, f11, f13, f0        ; cars  = (1-cars  >= 0) ? cars  : 1.0f (upper clamp)
    //   0x8220AF0C  stfs  f13, 0(r3)               ; mfCarsBlurAmount
    //   0x8220AF10  fsel  f0,  f10, f12, f0        ; world = (1-world >= 0) ? world : 1.0f
    //   0x8220AF14  stfs  f0,  4(r3)               ; mfWorldBlurAmount
    // The store ORDER is the asm's: both bytes first, then cars, then world. The two fsel pairs per
    // amount are rwmath's fpu::Clamp(v, 0, 1) = Min(1, Max(0, v)), whose body is __fsel (the ternaries
    // this replaces compiled to fcmpu / branch pairs, 35.9).
    //
    // This is the SAME clamp the committed Camera::SetShowtimeBlurAndBars performs inline (its
    // caller re-materialises the sequence per lane); the difference is the argument order, which
    // the FLAG on that function already records. Set is the console's own canonical setter, and
    // its ONLY caller is EffectsModule::GenerateRenderRequests @0x8227FF10.
    // ------------------------------------------------------------------------
    // DWARF BrnCameraEffects.h:76 / :77. ARTIST has no storage for them (the products fold); the values are the PS3 words at
    // 0x10000288 (car) and 0x10000284 (world), both 0x3F800000.
    const f32 MotionBlurData::KF_DEFAULT_CAR_BLEND_AMOUNT   = 1.0f;
    const f32 MotionBlurData::KF_DEFAULT_WORLD_BLEND_AMOUNT = 1.0f;

    void MotionBlurData::Set(bool lbIsActive, bool lbIsExpensiveMotionBlur,
                             f32 lfCarsBlurAmount, f32 lfWorldBlurAmount)
    {
        mbIsActive              = lbIsActive;                 // stb r4, 8(r3)
        mbIsExpensiveMotionBlur = lbIsExpensiveMotionBlur;    // stb r5, 9(r3)

        mfCarsBlurAmount  = rw::math::fpu::Clamp(lfCarsBlurAmount,  0.0f, 1.0f);    // stfs f13, 0(r3)
        mfWorldBlurAmount = rw::math::fpu::Clamp(lfWorldBlurAmount, 0.0f, 1.0f);    // stfs f0,  4(r3)
    }

    MotionBlurData MotionBlurData::Interpolate(const MotionBlurData& lLhs, const MotionBlurData& lRhs, f32 lfT)
    {
        if (!lLhs.mbIsActive && !lRhs.mbIsActive)
        {
            return lLhs;
        }

        // DWARF BrnCameraEffects.cpp:89 lTemp (the fade-out, two Lerps) comes before :98 lTemp (the fade-in):
        // ARTIST lays the arms out in that order (0x8220AF5C fade-out, 0x8220AF98 fade-in, 0x8220AFE8 blend).
        if (lLhs.mbIsActive && !lRhs.mbIsActive)
        {
            MotionBlurData lTemp = lLhs;
            lTemp.mfCarsBlurAmount = Lerp(lLhs.mfCarsBlurAmount, 0.0f, lfT);
            lTemp.mfWorldBlurAmount = Lerp(lLhs.mfWorldBlurAmount, 0.0f, lfT);
            return lTemp;
        }

        if (!lLhs.mbIsActive && lRhs.mbIsActive)
        {
            MotionBlurData lTemp = lRhs;
            lTemp.mfCarsBlurAmount = lRhs.mfCarsBlurAmount * lfT;
            lTemp.mfWorldBlurAmount = lRhs.mfWorldBlurAmount * lfT;
            return lTemp;
        }

        // The blend builds in a stack temporary that is copied to the return slot (0x8220B004..0x8220B048); DWARF's
        // only name for such a temporary in this function is lTemp (:89 / :98).
        MotionBlurData lTemp = lLhs;
        lTemp.mfCarsBlurAmount = Lerp(lLhs.mfCarsBlurAmount, lRhs.mfCarsBlurAmount, lfT);
        lTemp.mfWorldBlurAmount = Lerp(lLhs.mfWorldBlurAmount, lRhs.mfWorldBlurAmount, lfT);
        lTemp.mbIsExpensiveMotionBlur = lRhs.mbIsExpensiveMotionBlur;
        return lTemp;
    }

    CameraEffects CameraEffects::Interpolate(const CameraEffects& lLhs, const CameraEffects& lRhs, f32 lfT)
    {
        CameraEffects lResult;
        std::memcpy(&lResult, &lLhs, sizeof(lResult));

        lResult.mfSimTimeScale =
            Lerp(lLhs.mfSimTimeScale, lRhs.mfSimTimeScale, lfT);
        lResult.mfBlackBarAmount =
            Lerp(lLhs.mfBlackBarAmount, lRhs.mfBlackBarAmount, lfT);
        lResult.mMotionBlurData =
            MotionBlurData::Interpolate(lLhs.mMotionBlurData, lRhs.mMotionBlurData, lfT);

        return lResult;
    }

    // ------------------------------------------------------------------------
    // BrnDirector::Camera::CameraEffects::Construct (destub wave 2026-07-26)
    //
    // Default-initialise the effects block. INLINED on the X360: both director-
    // camera bring-up paths (Camera::Construct @0x82255E68 and Camera::Clear
    // @0x8223CE70, the r11 = camera+0x68 store run) emit the same store set:
    // NUL both hook-name heads, zero the motion-blur block, zero the reserved
    // request bytes/words (+0x50/+0x78/+0x7C), zero the fade floats (+0x90/
    // +0x94/+0xA0), zero the lag/race-end/shake amounts (+0xA4/+0xA8/+0xAC),
    // zero the shake type + trailing flags (+0xB4/+0xB7..+0xBA), and set the
    // two 1.0 defaults: mfSimTimeScale (+0x9C) and mfShakeFrequency (+0xB0).
    // Store-for-store against the @0x8223CF98..0x8223CFF4 run.
    // ------------------------------------------------------------------------
    void CameraEffects::Construct()
    {
        mMotionBlurData.Construct();                    // stfs 0 @+0x44/+0x48, stb 0 @+0x4C/+0x4D
        mBackgroundEffectRequest.Construct();           // DWARF's BackgroundEffectRequest::Construct (BrnDirectorEffectTrigger.h:216): stb 0 @+0x78, stb 0 @+0x50
        mfBloomThreshold          = 0.0f;               // stfs 0 @+0x90 (carved 2026-08-16 out of
        mfBloomLuminance          = 0.0f;               // stfs 0 @+0x94  the maReserved84 span)
        mfGameCameraBlend         = 0.0f;               // stfs 0 @+0xA0 (carved from maReservedA0)
        mbSetTimeOfDay            = false;              // stb 0 @+0xB9 (carved from maReservedB9)
        mfCameraLag               = 0.0f;               // stfs 0 @+0xA4
        mbHasStartHookNameString  = false;              // stb 0 @+0xB7
        mfSimTimeScale            = 1.0f;               // stfs 1.0 @+0x9C
        mbHasStopHookNameString   = false;              // stb 0 @+0xB8
        mfShakeAmplitude          = 0.0f;               // stfs 0 @+0xAC
        mbRequestingScreenshot    = false;              // stb 0 @+0xBA
        mfShakeFrequency          = 1.0f;               // stfs 1.0 @+0xB0
        mStartHookNameString.mHookNameString[0] = '\0'; // stb 0 @+0x00
        mfBlackBarAmount          = 0.0f;               // stfs 0 @+0xA8
        mStopHookNameString.mHookNameString[0]  = '\0'; // stb 0 @+0x21
        mu8ShakeType              = 0;                  // stb 0 @+0xB4
        muRequestedPostFxId       = 0;                  // stw 0 @+0x7C
    }
}
}
