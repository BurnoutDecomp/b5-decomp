#ifndef GAMESOURCE_DIRECTOR_CAMERA_BRN_DEPTH_OF_FIELD_H
#define GAMESOURCE_DIRECTOR_CAMERA_BRN_DEPTH_OF_FIELD_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (the SetParams range tripwires)
#include "rw/math/fpu/scalar_operation.h"            // rw::math::fpu::Clamp (the static SetParams)

// The assert path of this header's inline bodies: the three SetParams copies in ARTIST
// (0x821F1AC8, 0x821F1C20, 0x82204528) load the lowercase absolute spelling. A unit that
// ARTIST compiled with another spelling predefines the macro before including this header.
#ifndef CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE
#define CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\camera\\BrnDepthOfField.h"
#endif

// ============================================================================
// GameSource/Director/Camera/BrnDepthOfField.h
//
// BrnDirector::Camera::DepthOfField -- the camera depth-of-field parameter block: the focus
// distance band (start / perfect-start / perfect-end / end, all in metres) plus a blurriness
// scalar. DWARF (BrnDepthOfField.h) declares Construct / Clear / Interpolate with bodies in
// BrnDepthOfField.cpp (:37 / :45 / :60) and every other member inline in this header: the three
// SetParams overloads (:57 / :64 / :69, bodies out of class with asserts on :123..:128,
// :146..:149 and :178..:180), the five band getters (:72..:84) and SetBlurriness (:88).
// ARTIST keeps standalone copies of the three SetParams overloads (0x821F1AC8 / 0x821F1C20 /
// 0x82204528) and expands the rest at every caller.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
namespace Camera
{

class DepthOfField
{
public:
    // Default-initialise the focus band to the camera defaults
    // (start=0.1, perfect-start=0.2, perfect-end=0.3, end=0.4 metres, blurriness=0.0).
    // The director Camera::Construct asm @0x82255E68 inlines this as five raw stfs into
    // the DOF sub-object at camera +0x124..+0x134 (no SetParams range asserts emitted),
    // so it is a plain default-init, NOT a SetParams call. Body: BrnDepthOfField.cpp.
    void Construct();
    static DepthOfField Interpolate(const DepthOfField& lFrom, const DepthOfField& lTo, f32 lfParametric0To1);

    // Set the depth-of-field parameters. @0x821F1AC8 (standalone copy). Validates the band is
    // ordered and the blurriness is in [0,1] (asserts only), then stores all five f32 values.
    //
    // Argument -> register -> field mapping (from the asm fmr/stfs sequence):
    //   lfFocusStartDistanceMeters         (f1 / fp29) -> mfFocusStartDistanceMeters        @+0x00
    //   lfPerfectFocusStartDistanceMeters  (f2 / fp28) -> mfPerfectFocusStartDistanceMeters @+0x04
    //   lfPerfectFocusEndDistanceMeters    (f3 / fp27) -> mfPerfectFocusEndDistanceMeters   @+0x08
    //   lfFocusEndDistanceMeters           (f4 / fp26) -> mfFocusEndDistanceMeters          @+0x0C
    //   lfBlurriness                       (f5 / fp30) -> mfBlurriness                       @+0x10
    void SetParams(f32 lfFocusStartDistanceMeters,
                   f32 lfPerfectFocusStartDistanceMeters,
                   f32 lfPerfectFocusEndDistanceMeters,
                   f32 lfFocusEndDistanceMeters,
                   f32 lfBlurriness);

    // The plane form: a near / far focus band plus a blur depth that eats into it from both
    // ends, and the blurriness. @0x821F1C20 (IDA calls it `BrnDepthOfField`). Its only caller
    // is BehaviourRig::Update @0x822427C0 (0x822435A8), which passes the rig parameters'
    // mfDOFNear / mfDOFFar / mfDOFBlurDepth / mfDOFIntensity in f1..f4.
    void SetParams(f32 lfNearPlane, f32 lfFarPlane, f32 lfBlurDepth, f32 lfBlurriness);

    // The static (BrnLooker mbUseStaticDOF) form: a band centred on a scaled focal length with
    // an authored DOF span, at full blurriness. @0x82204528 (an unnamed export; its asserts
    // load this header's lines 178..180). DWARF :69 `SetParams(float32_t, float32_t)`; BrnLooker
    // calls it as `sub_82204528(camera+0x124, focalLength, dof)`.
    void SetParams(f32 lfFocalLength, f32 lfDepthOfField);

    // The band read accessors (DWARF BrnDepthOfField.h:72 / :75 / :78 / :81 / :84). None of
    // them is a standalone X360 function: every reader loads the lane inline.
    // BrnEffects::EffectsModule::GenerateRenderRequests @0x8227FF10 copies the whole block out
    // of its camera input into the base effects frame with a five-iteration word loop, and
    // CameraInput + 292 IS this sub-object (director camera +0x124).
    f32  GetFocusStartDistanceMeters() const        { return mfFocusStartDistanceMeters; }          // +0x00
    f32  GetPerfectFocusStartDistanceMeters() const { return mfPerfectFocusStartDistanceMeters; }   // +0x04
    f32  GetPerfectFocusEndDistanceMeters() const   { return mfPerfectFocusEndDistanceMeters; }     // +0x08
    f32  GetFocusEndDistanceMeters() const          { return mfFocusEndDistanceMeters; }            // +0x0C
    f32  GetBlurriness() const                      { return mfBlurriness; }                        // +0x10
    bool IsActive() const                           { return mfBlurriness > 0.0f; }                 // DWARF :110, ARTIST 0x8227FF44..0x8227FF5C

    // DWARF :88, header-inline. INLINED on the X360 at every site (BrnLooker's Zoom path,
    // ArbStateCrashNav, the takedown players: `stfs f0, 0x134(camera)`); ARTIST holds no
    // out-of-line copy. NOT wrapped in SetParams' range asserts: the inlined single-lane
    // stores carry no assert prologue.
    void SetBlurriness(f32 lfBlurriness)            { mfBlurriness = lfBlurriness; }

private:
    // Layout pinned store-for-store from the asm (stfs displacements off r30):
    f32 mfFocusStartDistanceMeters;        // +0x00  stfs f29, 0(r30)
    f32 mfPerfectFocusStartDistanceMeters; // +0x04  stfs f28, 4(r30)
    f32 mfPerfectFocusEndDistanceMeters;   // +0x08  stfs f27, 8(r30)
    f32 mfFocusEndDistanceMeters;          // +0x0C  stfs f26, 0xC(r30)
    f32 mfBlurriness;                      // +0x10  stfs f30, 0x10(r30)
};

// ----------------------------------------------------------------------------
// DepthOfField::SetParams @0x821F1AC8, the five-distance form (DWARF :57, body on :118..:130).
//
// The asm validates the band ordering + the blurriness range with a chain of fcmpu/assert
// guards, then commits the five f32 stores:
//   stfs f30, 0x10(r30)  ; mfBlurriness
//   stfs f29, 0(r30)     ; mfFocusStartDistanceMeters
//   stfs f28, 4(r30)     ; mfPerfectFocusStartDistanceMeters
//   stfs f27, 8(r30)     ; mfPerfectFocusEndDistanceMeters
//   stfs f26, 0xC(r30)   ; mfFocusEndDistanceMeters
// ----------------------------------------------------------------------------
inline void DepthOfField::SetParams(f32 lfFocusStartDistanceMeters,
                                    f32 lfPerfectFocusStartDistanceMeters,
                                    f32 lfPerfectFocusEndDistanceMeters,
                                    f32 lfFocusEndDistanceMeters,
                                    f32 lfBlurriness)
{
    CGS_ASSERT_AT(lfBlurriness >= 0.0f,
        "lfBlurriness >= 0.0f", CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 123 /* ARTIST 0x821F1B28 */);
    CGS_ASSERT_AT(lfBlurriness <= 1.0f,
        "lfBlurriness <= 1.0f", CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 124 /* ARTIST 0x821F1B54 */);
    CGS_ASSERT_AT(lfFocusStartDistanceMeters >= 0.0f,
        "lfFocusStartDistanceMeters >= 0.0f",
            CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 125 /* ARTIST 0x821F1B78 */);
    CGS_ASSERT_AT(lfPerfectFocusStartDistanceMeters >= lfFocusStartDistanceMeters,
        "lfPerfectFocusStartDistanceMeters >= lfFocusStartDistanceMeters",
            CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 126 /* ARTIST 0x821F1B9C */);
    CGS_ASSERT_AT(lfPerfectFocusEndDistanceMeters >= lfPerfectFocusStartDistanceMeters,
        "lfPerfectFocusEndDistanceMeters >= lfPerfectFocusStartDistanceMeters",
            CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 127 /* ARTIST 0x821F1BC0 */);
    CGS_ASSERT_AT(lfFocusEndDistanceMeters >= lfPerfectFocusEndDistanceMeters,
        "lfFocusEndDistanceMeters >= lfPerfectFocusEndDistanceMeters",
            CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 128 /* ARTIST 0x821F1BE4 */);

    mfBlurriness                      = lfBlurriness;                      // stfs f30, 0x10
    mfFocusStartDistanceMeters        = lfFocusStartDistanceMeters;        // stfs f29, 0x00
    mfPerfectFocusStartDistanceMeters = lfPerfectFocusStartDistanceMeters; // stfs f28, 0x04
    mfPerfectFocusEndDistanceMeters   = lfPerfectFocusEndDistanceMeters;   // stfs f27, 0x08
    mfFocusEndDistanceMeters          = lfFocusEndDistanceMeters;          // stfs f26, 0x0C
}

// ----------------------------------------------------------------------------
// DepthOfField::SetParams(near, far, blurDepth, blurriness) @0x821F1C20 (DWARF :64, body
// asserts on :146..:149).
//
// The console body, in store order:
//   stfs f27, 0x10   mfBlurriness                      = blurriness
//   stfs f31, 0x00   mfFocusStartDistanceMeters        = near
//   stfs f28, 0x0C   mfFocusEndDistanceMeters          = far
//   stfs .., 0x04    mfPerfectFocusStartDistanceMeters = (near + blurDepth) + 0.01
//   stfs .., 0x08    mfPerfectFocusEndDistanceMeters   = (far - blurDepth) - 0.01
// 0.01 is flt_82002138 (0x3C23D70A). Each sum is two separate fadds/fsubs, rounded in turn.
// ----------------------------------------------------------------------------
inline void DepthOfField::SetParams(f32 lfNearPlane, f32 lfFarPlane, f32 lfBlurDepth, f32 lfBlurriness)
{
    CGS_ASSERT_AT(lfBlurDepth >= 0.0f,
        "lfBlurDepth >= 0.0f", CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 146 /* ARTIST 0x821F1C7C */);
    CGS_ASSERT_AT(lfBlurriness >= 0.0f && lfBlurriness <= 1.0f,
        "lfBlurriness >= 0.0f && lfBlurriness <= 1.0f",
            CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 147 /* ARTIST 0x821F1CB0 */);
    CGS_ASSERT_AT(lfNearPlane >= 0.0f,
        "lfNearPlane >= 0.0f", CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 148 /* ARTIST 0x821F1CD4 */);
    CGS_ASSERT_AT(lfFarPlane > lfNearPlane,
        "lfFarPlane > lfNearPlane", CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 149 /* ARTIST 0x821F1CF8 */);

    mfBlurriness                      = lfBlurriness;                    // +0x10
    mfFocusStartDistanceMeters        = lfNearPlane;                     // +0x00
    mfFocusEndDistanceMeters          = lfFarPlane;                      // +0x0C
    mfPerfectFocusStartDistanceMeters = (lfNearPlane + lfBlurDepth) + 0.01f;   // 0x82002138, +0x04
    mfPerfectFocusEndDistanceMeters   = (lfFarPlane - lfBlurDepth) - 0.01f;    // 0x82002138, +0x08
}

// ----------------------------------------------------------------------------
// DepthOfField::SetParams(focal length, DOF) @0x82204528 (DWARF :69, body asserts on
// :178..:180).
//
// The BrnLooker mbUseStaticDOF leg: turn a FOCAL DISTANCE and an authored DOF setting into a
// focus band centred on that distance, at full blurriness. Its asserts carry this header's
// lines 178 / 179 / 180 (`li r5, 0xB2 / 0xB3 / 0xB4`) and the texts "lfFocalDistance >= 0.0f",
// "lfClearDepth >= 0.0f", "lfDepthOfField >= lfClearDepth"; r3 is the DOF block and the four
// stores land on +0x00/+0x04/+0x08/+0x0C with +0x10 forced to 1.0f.
//
// THE ASM (0x82204528-0x82204688). f1 == lfFocalLength, f2 == lfDepthOfField:
//   fadds f12, f2, f27(1.0) / fmuls f0, f12, flt_8200426C(5.0)   ; lfDepthOfField = (dof+1)*5
//   fcmpu f0, flt_82004A20(10.0) / ble ...                        ; only past 10 does the
//   fsubs f12, f0, 10.0 / fmuls f13, f12, flt_82004744(0.2)       ;   PERFECT (clear) span open
//   fsel f12, -f0,  0.0, f0    -> max(lfDepthOfField, 0)
//   fsel f13, -f13, 0.0, f13   -> max(lfClearDepth,   0)
//   fsel f11, -f1,  0.0, f1    -> max(lfFocalLength,  0)
//   fsel f29, 10000-f12, f12, flt_82005D9C(10000.0)  -> lfDepthOfField clamped to [0, 10000]
//   fsel f30, 10000-f11, f11, 10000.0                -> lfFocalDistance clamped to [0, 10000]
//   fsel f28, f29-f13, f13, f29                      -> lfClearDepth = min(lfClearDepth, span)
//   ... the three asserts ...
//   stfs f27,  0x10(r30)   ; mfBlurriness = 1.0f  -- UNCONDITIONAL
//   stfs f30 - f29*0.5, 0x00 / f30 - f28*0.5, 0x04 / f30 + f28*0.5, 0x08 / f30 + f29*0.5, 0x0C
//
// CONSTANT PROVENANCE (the addresses are the image's literal slots):
//   0x82001C98 1.0f, 0x82001CC0 0.0f, 0x8200426C 5.0f, 0x82004A20 10.0f, 0x82004744 0.2f,
//   0x82005D9C 10000.0f, 0x82001DA0 0.5f.
// ----------------------------------------------------------------------------
inline void DepthOfField::SetParams(f32 lfFocalDistance, f32 lfDepthOfField)
{
    // The authored DOF setting is remapped before anything else: (dof + 1) * 5 metres of total
    // span, and the PERFECTLY-focused core only starts to open once that span passes 10 m.
    // DWARF lists one local, lfClearDepth (BrnDepthOfField.h:168); the three clamps are the
    // rw::math::fpu::Clamp<float> forms (fsel pairs in ARTIST).
    lfDepthOfField = (lfDepthOfField + 1.0f) * 5.0f;      // 0x82001C98, 0x8200426C

    f32 lfClearDepth = 0.0f;                              // 0x82001CC0
    if (lfDepthOfField > 10.0f)                           // 0x82004A20
        lfClearDepth = (lfDepthOfField - 10.0f) * 0.2f;   // 0x82004A20, 0x82004744

    lfDepthOfField = rw::math::fpu::Clamp(lfDepthOfField, 0.0f, 10000.0f);   // 0x82005D9C
    lfFocalDistance = rw::math::fpu::Clamp(lfFocalDistance, 0.0f, 10000.0f); // 0x82005D9C
    lfClearDepth = rw::math::fpu::Clamp(lfClearDepth, 0.0f, lfDepthOfField);

    CGS_ASSERT_AT(lfFocalDistance >= 0.0f, "lfFocalDistance >= 0.0f",
        CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 178 /* ARTIST 0x822045E8 */);
    CGS_ASSERT_AT(lfClearDepth >= 0.0f, "lfClearDepth >= 0.0f",
        CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 179 /* ARTIST 0x8220460C */);
    CGS_ASSERT_AT(lfDepthOfField >= lfClearDepth, "lfDepthOfField >= lfClearDepth",
        CGS_ARTIST_BRNDEPTHOFFIELD_H_FILE, 180 /* ARTIST 0x82204630 */);

    mfBlurriness                      = 1.0f;                                          // 0x82001C98, stfs f27, 0x10
    mfFocusStartDistanceMeters        = lfFocalDistance - (lfDepthOfField * 0.5f);     // 0x82001DA0, +0x00
    mfPerfectFocusStartDistanceMeters = lfFocalDistance - (lfClearDepth * 0.5f);       // 0x82001DA0, +0x04
    mfPerfectFocusEndDistanceMeters   = lfFocalDistance + (lfClearDepth * 0.5f);       // 0x82001DA0, +0x08
    mfFocusEndDistanceMeters          = lfFocalDistance + (lfDepthOfField * 0.5f);     // 0x82001DA0, +0x0C
}
} // namespace Camera
} // namespace BrnDirector

#endif // GAMESOURCE_DIRECTOR_CAMERA_BRN_DEPTH_OF_FIELD_H
