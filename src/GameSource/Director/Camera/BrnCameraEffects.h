#ifndef GAMESOURCE_DIRECTOR_CAMERA_BRN_CAMERA_EFFECTS_H
#define GAMESOURCE_DIRECTOR_CAMERA_BRN_CAMERA_EFFECTS_H
#define CGS_ARTIST_BRNCAMERAEFFECTS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\camera\\BrnCameraEffects.h"
#include "types.hpp"
#include "SharedClasses/Graphics/BrnEffectsData.h"          // BrnDirector::Camera::MotionBlurData
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT (the hook-name tripwires)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"   // BrnDirector::HookNameStringWrapper

// ============================================================================
// GameSource/Director/Camera/BrnCameraEffects.h
//
// BrnDirector::Camera::CameraEffects -- the director camera's per-frame effects
// parameter block (motion blur, post-FX request, fade/overlay, bloom, time-of-day,
// shake, game-camera blend, ...). DWARF home BrnCameraEffects.h:32.
//
// This is the SHARED home for the type that BrnDirector::Camera::Camera embeds by
// value (mEffects). The class is reconstructed at the SIZE the X360 proves: the
// Camera::Construct asm @0x82255E68 inlines the effects-block constructor as a run
// of stores into the camera's +0x68..+0x122 span, and the next camera member
// (mDepthOfField) lands at +0x124 -- so CameraEffects is exactly 0x124-0x68 = 0xBC
// (188) bytes.
//
// FLAG (size): the file-local CameraEffects definition in BrnCameraEffects.cpp (a
// different TU) currently rounds to 0xD8; the X360 Camera layout proves 0xBC. The
// 0xBC here is the offset-authoritative one (it is what makes mDepthOfField land at
// the asm-attested +0x124 and the state flags word at +0x140). The fields below are
// pinned NAME-by-NAME only where the Camera::Construct asm writes them; the rest of
// the block stays an explicit reserved span (CameraEffects' own ledger TU fills it
// in). Construct() is DECLARATION-ONLY here -- the per-TU `cl /c` gate does not link;
// its body lands with the CameraEffects TU.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
namespace Camera
{

// DWARF BrnCameraEffects.h:36 / :37 (header constants, internal linkage): the two slow-motion sim-time scales,
// flt_8200DB9C = 1/30 and flt_8200DBA0 = 2/7 (adjacent in ARTIST's .rdata, in this order). Only the ones an
// includer's inline accessors read are emitted.
const float KF_SUPER_SLO_MO_FACTOR = 0.033333335f;
const float KF_SLO_MO_FACTOR       = 0.2857143f;

// DWARF: BrnCameraEffects.h:32 (struct BrnDirector::Camera::CameraEffects).
struct CameraEffects
{
    // Zero/identity-initialise the effects block. Inlined into Camera::Construct on
    // the X360 (no out-of-line call); de-inlined here to the single named call.
    // @ (inlined) -- body lands with the CameraEffects TU.
    void Construct();

    // Blend two effects blocks: byte-copies lLhs as the base (188 = 0xBC bytes, the
    // X360-proven CameraEffects stride) then overwrites the interpolated sub-fields.
    // @0x8220B050 -- body lands with the CameraEffects TU (BrnCameraEffects.cpp).
    static CameraEffects Interpolate(const CameraEffects& lLhs, const CameraEffects& lRhs, f32 lfT);

    // --- Layout (offsets relative to the CameraEffects sub-object @ camera +0x68) ---
    // Only the offsets the Camera::Construct asm pins by store are named; everything
    // else is a reserved span owned by the CameraEffects TU.

    // +0x00 / +0x21: the start/stop camera-PFX hook-name wrappers (both NUL'd by
    //   Construct). CARVED by the CameraEffects class TU (the five hook-name
    //   accessors @0x821F1910/0x821F1968/0x821F19C0/0x821F1A18/0x821F1A70 return
    //   this+0 / this+0x21 and read the has-flags at +0xB7/+0xB8).
    HookNameStringWrapper mStartHookNameString;   // +0x00 (33 bytes)
    HookNameStringWrapper mStopHookNameString;    // +0x21 (33 bytes -> ends +0x42)

    // +0x44: the embedded motion-blur parameter block (the Construct asm zeroes its two
    //   blur amounts at +0x44/+0x48 and its two bool flags at +0x4C/+0x4D). Shared type
    //   from BrnEffectsData.h.
    MotionBlurData mMotionBlurData;             // +0x44 (12 bytes -> ends +0x50)

    // +0x50 .. +0x7B: the staged BACKGROUND post-FX hook request (BrnDirectorEffectTrigger.h
    //   BackgroundEffectRequest: name @+0x50, blend @+0x74, mbStartRequested @+0x78,
    //   mbStopRequest @+0x79). Attested by MainDirector::Update @0x82274070
    //   (RegisterAndUpdateRequest(camera + 0xB8 == effects + 0x50)) and by
    //   BridgeDirectorToGui @0x823DD5C0 (its 498/499 legs test camera+224/+225 and read the
    //   blend through GetBackgroundStartRequestBlendAmount(camera + 184)). Construct zeroes
    //   the name's first byte (+0x50) and the start flag (+0x78) -- the two stores the old
    //   reserved span kept. TYPED 2026-09-17 (was maReserved50[0x28] + maReserved78[4]).
    BackgroundEffectRequest mBackgroundEffectRequest;   // +0x50 (0x2C -> ends +0x7C)

    // +0x7C: the requested camera post-FX id (Construct zeroes it; MomentPlayerStunt
    //   @0x82272750 compares it against the 2dFlash id 575791 to publish state flag
    //   20 -- the "SetRequestedPostFX" word the arbitrator FLAG names).
    u32 muRequestedPostFxId;                      // +0x7C

    // +0x80: the start-hook blend amount (GetStartHookNameBlendAmount @0x821F1910
    //   `lfs f1, 0x80`, guarded by mbHasStartHookNameString -- the REAL blend member;
    //   the earlier +0x9C mis-name is what the mfSimTimeScale reconcile retired).
    f32 mfStartHookNameBlendAmount;               // +0x80

    // +0x84 .. +0x8F: mfRaceEndEffectAmount (+0x84), muFadeColor (+0x88) and meOverlay (+0x8C)
    //   per the DWARF member order (BrnCameraEffects.h:304/:306/:307). NOT carved here: nothing
    //   in this wave reads them and Construct does not write them, so they stay a NOMINAL span
    //   until a consumer attests each one. NOTE the +0x84 mfRaceEndEffectAmount is the REAL
    //   race-end amount; the member this file already calls mfRaceEndEffectAmount at +0xA8 is
    //   the DWARF's mfBlackBarAmount (:317) -- see the FLAG on that member.
    // +0x84 -- CARVED for its first attested consumer: CameraControl::UpdateParams
    // @0x826F66F8 reads it (`lfs f13, 0xEC(camera)`, i.e. mEffects + 0x84) as the ramp
    // target whenever CameraState::E_FLAG_APPLYING_RACE_END_EFFECT is set. The comment
    // above already named it; this is the consumer it was waiting for.
    f32 mfRaceEndEffectAmount;         // +0x84
    // +0x88 -- CARVED 2026-09-27 (OWNERLIST lane L5) for its first attested writer: the ICE camera's
    // fade, ICE::ICECamera::SetFadeColor @0x8252B500, which packs the clamped channels into one ARGB
    // word and stores it with `stw r10, 0x100(r3)` -- ICECamera +0x100 == its embedded Camera (+0x10)
    // + mEffects (+0x68) + 0x88. DWARF name and type: BrnCameraEffects.h:306 `uint32_t muFadeColor`.
    u32 muFadeColor;                   // +0x88
    s32 meOverlay;                     // +0x8C (DWARF :307, BrnDirector::OverlayEnums::EOverlay, whose values no build lists)

    // +0x90 / +0x94: the per-camera BLOOM MODIFIERS (DWARF :309 mfBloomThreshold, :310
    //   mfBloomLuminance). CARVED 2026-08-16 out of the old maReserved84 span, X360-attested by
    //   BrnEffects::EffectsModule::GenerateRenderRequests @0x8227FF10, which ADDS them to the
    //   BloomData it has just built from vault asset 191270 before it writes the base effects
    //   frame -- `bloom.mfLuminance += camera+0xFC` / `bloom.mfThreshold += camera+0xF8`, i.e.
    //   effects +0x94 and +0x90. They are ADDITIVE OFFSETS, not replacements, which is why the
    //   accessor pair below is named ...Modifier (the DWARF's own accessor names, :115/:122).
    //   Construct zeroes both (the committed byte-wise zeroing of this exact 8-byte range).
    f32 mfBloomThreshold;                       // +0x90
    f32 mfBloomLuminance;                       // +0x94

    // +0x98: the requested world clock (hours, 0..24). CARVED 2026-07-31 from the DWARF
    //   member order (BrnCameraEffects.h:311 puts mfTimeOfDay immediately before
    //   mfSimTimeScale @+0x9C) and X360-attested by ArbStateCarSelect::Update, which stores
    //   16.5 here for the junkyard / game-intro states and 12.5 for the outro, always paired
    //   with the mbSetTimeOfDay byte below (DWARF :329, the byte right after
    //   mbHasStopHookNameString @+0xB8).
    f32 mfTimeOfDay;                            // +0x98

    // +0x9C: the requested sim-time (timestep) scale. Construct sets it to 1.0f
    //   (normal speed). RECONCILED 2026-07 (was "mfStartHookBlendAmount", an
    //   uncited name): MomentHardStop::Update @0x82271788 stores its DWARF-named
    //   mfUltraSloMoTimestepScale here (the crash ultra-slomo, 0.005..0.01), and
    //   ArbStateTakedown writes 2/7 (~0.286 -- the takedown slow-mo) -- both are
    //   TIME scales, matching the un-homed "CameraEffects::SetSimTimeScale" the
    //   arbitrator FLAG lists. Interpolate's lerp fits a time-scale blend equally.
    f32 mfSimTimeScale;                         // +0x9C

    // +0xA0: the GAME-CAMERA BLEND amount. CARVED 2026-07-31 out of the previous nominal
    //   4-byte span, X360-attested by BrnDirector::KeyAnimController::UpdateCameraFromICE
    //   @0x8221E630, which stores `ICETake::GetValueFloat(CAMERA_BLEND_AMOUNT) * 0.01f` here
    //   (`stfs f0, 0x108(camera)` == effects +0xA0) -- the authored ICE element is literally
    //   named CAMERA_BLEND_AMOUNT (ICEData.cpp element [10], a 0..100 percentage), and it
    //   lands three words before the shake triple alongside mfCameraLag, whose own element is
    //   CAMERA_LAG_AMOUNT. This is the `mfGameCameraBlend` the FLAG on mfShakeFrequency below
    //   says the DWARF names "elsewhere in the PS3 0xD8-sized block": on the X360 0xBC layout
    //   it is here. Construct zeroes it. Same 4 bytes, same placement -- no size change.
    f32 mfGameCameraBlend;                      // +0xA0

    // +0xA4: the camera-lag (inertia) amount (DWARF member name mfCameraLag).
    //   X360-attested: BrnDirector::InertiaController::Update @0x8221ECD0 reads
    //   camera+0x10C (== effects +0xA4) as a float and slerps the camera toward its
    //   previous transform by (1 - this value). Construct zeroes it.
    f32 mfCameraLag;

    // +0xA8: race-end effect amount (DWARF member name mfRaceEndEffectAmount,
    //   BrnCameraEffects.cpp's DWARF member list). X360-attested: CameraEffects::
    //   Interpolate @0x8220B050 lerps this float the same way as mfSimTimeScale
    //   (fsubs/fmadds pair at +0xA8, alongside the +0x9C pair) -- a real interpolated
    //   field, not filler. Construct zeroes it.
    // ⭐ RENAMED 2026-09-16. This member was committed as `mfRaceEndEffectAmount`, and
    // both this header (see the +0x84 note above) and Camera.cpp:265 already recorded
    // that the DWARF calls the field at +0xA8 mfBlackBarAmount (:317, with the
    // Set/GetShowBlackBarsAmount accessors) while the REAL race-end amount is the
    // +0x84 field. Carving +0x84 for CameraControl::UpdateParams turned that latent
    // duplicate name into a hard redefinition, so the name is now the DWARF's.
    f32 mfBlackBarAmount;                       // +0xA8

    // +0xAC / +0xB0 / +0xB4: the camera-shake request triple (DWARF names
    //   mfShakeAmplitude / mfShakeFrequency / mu8ShakeType, BrnCameraEffects.cpp's DWARF
    //   member list). X360-attested as a coherent triple:
    //   * PerlinShakeController::Update @0x8221E798 reads camera+0x114/+0x118
    //     (== effects +0xAC/+0xB0) as the shake AMPLITUDE (compared > 0) and FREQUENCY
    //     (multiplied into the Perlin-noise phase), via the DWARF-named
    //     Camera::GetEffects()/CameraEffects::GetShakeAmplitude() accessors;
    //   * Camera::SetImpactShake(amplitude, frequency, shakeType) writes +0xAC/+0xB0/+0xB4
    //     in argument order (see Camera.h);
    //   * Construct zeroes the amplitude and sets +0xB0 to 1.0f -- the default shake
    //     frequency. (+0xB0 was previously guessed as a "game-camera blend"; the DWARF
    //     order puts mfGameCameraBlend elsewhere in the PS3 0xD8-sized block, which the
    //     X360 0xBC layout does not carry at this offset.)
    f32 mfShakeAmplitude;                       // +0xAC (zeroed by Construct)
    f32 mfShakeFrequency;                       // +0xB0 (Construct sets 1.0f)
    u8  mu8ShakeType;                           // +0xB4

    // +0xB5 / +0xB6: the two blend-shape selectors that go with mfGameCameraBlend @+0xA0.
    //   CARVED 2026-07-31 out of the previous nominal 2-byte span, X360-attested by
    //   BrnDirector::KeyAnimController::UpdateCameraFromICE @0x8221E630: `stb` of
    //   ICETake::GetValueInt(BLEND_CURVE) at camera +0x11D (== effects +0xB5) and of
    //   GetValueInt(INTERPOLATE_TYPE) at camera +0x11E (== effects +0xB6). Those are
    //   ICEData.cpp elements [36] and [37], both on the take's BLEND channel (channel 1)
    //   together with element [10] CAMERA_BLEND_AMOUNT and [11] CAMERA_LAG_AMOUNT -- one
    //   coherent blend request. Zeroed by Construct. Same 2 bytes, same placement.
    u8  mu8BlendCurve;                          // +0xB5
    u8  mu8InterpolateType;                     // +0xB6

    // +0xB7 / +0xB8: the hook-name presence flags (member NAMES from the accessor
    //   asserts, BrnCameraEffects.h:175/:194).
    bool mbHasStartHookNameString;                // +0xB7
    bool mbHasStopHookNameString;                 // +0xB8

    // +0xB9: "the requested world clock above is live this frame" (DWARF :329
    //   mbSetTimeOfDay -- the byte immediately after mbHasStopHookNameString). Zeroed by
    //   Construct; raised (with mfTimeOfDay) by ArbStateCarSelect's junkyard / game-intro
    //   / outro arms. CARVED 2026-07-31 alongside mfTimeOfDay above.
    bool mbSetTimeOfDay;                          // +0xB9

    // DWARF :330; ARTIST Renderer::Update 82405FA8..5FC8 reads +0xBA.
    bool mbRequestingScreenshot;                  // +0xBA; the padding after it, at +0x42 and in the request block is not
                                                  // copied by the assignment (ARTIST 0x82218DA8)

    // The shake-request read accessors (DWARF: CameraEffects::GetShakeAmplitude is named
    // by the PerlinShakeController::Update hint; GetShakeFrequency by symmetry).
    f32 GetShakeAmplitude() const { return mfShakeAmplitude; }
    f32 GetShakeFrequency() const { return mfShakeFrequency; }
    // DWARF BrnCameraEffects.h:313 / :322 / :325 (CameraFinaliser::Update's inlined callees).
    void    SetShakeAmplitude(f32 lfAmplitude) { mfShakeAmplitude = lfAmplitude; }
    void    SetShakeFrequency(f32 lfFrequency) { mfShakeFrequency = lfFrequency; }
    u8      GetShakeType() const               { return mu8ShakeType; }
    void    SetShakeType(u8 lu8ShakeType)      { mu8ShakeType = lu8ShakeType; }

    // ---- the time-of-day REQUEST read pair (DWARF BrnCameraEffects.h:148 / :151) --------
    // The DWARF declares four members for this request: SetTimeOfDay(float32_t) (:142),
    // ClearTimeOfDay() (:145), IsTimeOfDaySet() const (:148) and GetTimeOfDay() const (:151).
    // NONE of them has a standalone X360 export (they are absent from the ledger): ARTIST
    // inlines every one of them at its call sites, which is why only the two FIELDS above
    // are asm-attested. The two READERS are de-inlined here, named exactly as the DWARF
    // names them, so the single consumer -- WorldModule::Update @0x827D63E8 -- never forms
    // `camera + 289` / `camera + 256` itself:
    //     0x827D7CEC  lbzx  r11, r31, 0x5E1DE1   <- mbSetTimeOfDay  (IsTimeOfDaySet)
    //     0x827D7D10  lfsx  f13, r31, 0x5E1DC0   <- mfTimeOfDay     (GetTimeOfDay)
    // (0x5E1DC0/0x5E1DE1 are WorldModule::mLastCameraInput +0x100/+0x121, i.e. this block's
    // +0x98/+0xB9 -- mLastCameraInput itself sits at WorldModule +0x5E1CC0, independently
    // pinned by the `lvx128 v1, r31, 0x5E1CF0` at 0x827D7D94 that feeds
    // EnvironmentManager::Update the camera POSITION, camera +0x30.)
    // SetTimeOfDay's inlined copies are in ArbStateCarSelect::Update (0x8226FC94..0x8226FC9C).
    // UNITS: HOURS of the day (0..24). The consumer converts with `* 60.0f * 60.0f`.
    void SetTimeOfDay(f32 lfTimeOfDay) { mbSetTimeOfDay = true; mfTimeOfDay = lfTimeOfDay; }
    bool IsTimeOfDaySet() const { return mbSetTimeOfDay; }
    f32  GetTimeOfDay() const   { return mfTimeOfDay; }

    // ---- the hook-name accessor set (class:CameraEffects TU; all header-inline in
    // the original -- the h:175/:178/:194 class-body copies and the h:497/:524
    // out-of-class copies are separate functions). All tripwires
    // non-gating (the X360 returns the member regardless). ----

    // @0x821F1910 (h:175) -- the start-hook blend amount.
    f32 GetStartHookNameBlendAmount() const
    {
        CGS_ASSERT_AT(mbHasStartHookNameString, "mbHasStartHookNameString", CGS_ARTIST_BRNCAMERAEFFECTS_FILE, 175);   // :175 (non-gating)
        return mfStartHookNameBlendAmount;
    }

    // DWARF h:171 / :178 and :188 / :194: the name itself (ARTIST 0x821F1A18 h:497, 0x821F1A70 h:524) and the wrapper that
    // holds it (0x821F1968 h:178, 0x821F19C0 h:194).
    bool HasStartHookNameString() const { return mbHasStartHookNameString; }
    const char* GetStartHookNameString() const
    {
        CGS_ASSERT_AT(mbHasStartHookNameString, "mbHasStartHookNameString", CGS_ARTIST_BRNCAMERAEFFECTS_FILE, 497);   // :497 (non-gating)
        return mStartHookNameString.mHookNameString;
    }
    const HookNameStringWrapper& GetStartHookNameStringWrapper() const
    {
        CGS_ASSERT_AT(mbHasStartHookNameString, "mbHasStartHookNameString", CGS_ARTIST_BRNCAMERAEFFECTS_FILE, 178);   // :178 (non-gating)
        return mStartHookNameString;
    }

    bool HasStopHookNameString() const { return mbHasStopHookNameString; }
    const char* GetStopHookNameString() const
    {
        CGS_ASSERT_AT(mbHasStopHookNameString, "mbHasStopHookNameString", CGS_ARTIST_BRNCAMERAEFFECTS_FILE, 524);     // :524 (non-gating)
        return mStopHookNameString.mHookNameString;
    }
    const HookNameStringWrapper& GetStopHookNameStringWrapper() const
    {
        CGS_ASSERT_AT(mbHasStopHookNameString, "mbHasStopHookNameString", CGS_ARTIST_BRNCAMERAEFFECTS_FILE, 194);     // :194 (non-gating)
        return mStopHookNameString;
    }
    // The background request (DWARF: the request sub-object MainDirector::Update hands to
    // BackgroundEffectRequest::RegisterAndUpdateRequest and the GUI bridge reads).
    const BackgroundEffectRequest& GetBackgroundEffectRequest() const { return mBackgroundEffectRequest; }
    BackgroundEffectRequest&       GetBackgroundEffectRequest()       { return mBackgroundEffectRequest; }
    f32 GetCameraLag() const      { return mfCameraLag; }

    // The bloom-modifier accessors (DWARF BrnCameraEffects.h:115/:119/:122/:126). Header inlines:
    // no standalone X360 body exists for any of the four -- the only reader in the image is
    // GenerateRenderRequests @0x8227FF10, which loads both floats inline -- so these are the
    // de-inlined named form of that read, added so the base-frame producer never forms
    // `camera + 248`.
    f32  GetBloomThresholdModifier() const      { return mfBloomThreshold; }
    void SetBloomThresholdModifier(f32 lfValue) { mfBloomThreshold = lfValue; }
    f32  GetBloomLuminanceModifier() const      { return mfBloomLuminance; }
    void SetBloomLuminanceModifier(f32 lfValue) { mfBloomLuminance = lfValue; }

    // DWARF BrnCameraEffects.h:289. Header-inline in the original; sound uses
    // this value to distinguish impact-time and ordinary slow motion.
    // @0x826F66F8's source expression. See mfRaceEndEffectAmount above.
    f32 GetRaceEndEffectAmount() const { return mfRaceEndEffectAmount; }

    f32 GetSimTimeScale() const { return mfSimTimeScale; }

    // DWARF BrnCameraEffects.h:213 / :216, header-inline. ARTIST's ParticleModule::Update inlines both (0x822819A0..
    // 0x822819F8): normal = (scale > 1/30) && (scale <= 2/7), super = !(scale > 1/30) (taken on an unordered compare).
    // DWARF :207, header-inline: ARTIST stores KF_SLO_MO_FACTOR (0x8200177C, 2/7) into +0x9C at each caller
    // (DestructionPathTakedownPlayer::Update 0x82265B44..0x82265B4C; ARTIST holds no out-of-line copy).
    void SetUsingNormalSloMo()      { mfSimTimeScale = KF_SLO_MO_FACTOR; }
    // DWARF :204 / :210, header-inline (ShutdownTakedownPlayer::Update's call list names both). Real time is the scale
    // Construct stores (1.0f); super slow motion is KF_SUPER_SLO_MO_FACTOR.
    void SetUsingRealTime()         { mfSimTimeScale = 1.0f; }
    void SetUsingSuperSloMo()       { mfSimTimeScale = KF_SUPER_SLO_MO_FACTOR; }
    bool IsUsingSuperSloMo() const  { return !(mfSimTimeScale > KF_SUPER_SLO_MO_FACTOR); }
    bool IsUsingNormalSloMo() const { return mfSimTimeScale > KF_SUPER_SLO_MO_FACTOR && mfSimTimeScale <= KF_SLO_MO_FACTOR; }

    // The two ICE-camera writers (DWARF: ICE::ICECamera::SetSimTimeMultiplier calls
    // CameraEffects::SetSimTimeScale, ICECamera::SetFadeColor calls CameraEffects::SetFadeColor --
    // references/DecFIGS/dwarfdump/SDKs/Packages/ICE/ICECamera.cpp :84 / :104). Neither has an X360
    // symbol; the console inlines each to one store: `stfs f0, 0x114(r10)` in
    // ICECameraMover::UpdateSimTime @0x8252E49C (ICECamera +0x114 == mEffects +0x9C) and
    // `stw r10, 0x100(r3)` @0x8252B59C (== mEffects +0x88).
    void SetSimTimeScale(f32 lfSimTimeScale) { mfSimTimeScale = lfSimTimeScale; }
    void SetFadeColor(u32 luColourARGB)      { muFadeColor = luColourARGB; }

    // DWARF BrnCameraEffects.h:163 SetStartHookNameString(const char*, float32_t), header-inline. (MomentPlayerJumping::Update @0x82275AA4..: the moment registers
    // its "Jump_Effect" start hook on the stack camera it is about to adopt with the
    // inlined triple store -- HookNameStringWrapper::Set on mStartHookNameString, the
    // +0xB7 gate byte, the +0x80 blend). De-inlined to a named CameraEffects operation
    // so callers never poke the fields by offset; the store ORDER matches the asm.
    void SetStartHookNameString(const char* lpcName, f32 lfBlendAmount)
    {
        mStartHookNameString.Set(lpcName);
        mbHasStartHookNameString   = true;
        mfStartHookNameBlendAmount = lfBlendAmount;
    }

    // DWARF BrnCameraEffects.h:166 / :182 / :264, header-inline (StopCurrentEffect 0x82205BB8
    // works on the camera's effects block through them: the stop-name Set keeps `this` in r31).
    void ClearStartHookNameString() { mbHasStartHookNameString = false; }
    // DWARF BrnCameraEffects.h:138 (the twin of the start-hook clear above; one byte store, ARTIST holds no out-of-line copy:
    // ReplayDirector::Update 0x8225C534 inlines it).
    void ClearStopHookNameString() { mbHasStopHookNameString = false; }
    void SetStopHookNameString(const char* lpcName)
    {
        mStopHookNameString.Set(lpcName);
        mbHasStopHookNameString = true;
    }
    u32  GetRequestedPostFX() const { return muRequestedPostFxId; }   // DWARF h:261
    void SetRequestedPostFX(u32 luPostFX) { muRequestedPostFxId = luPostFX; }

    // DWARF BrnCameraEffects.h:134, header-inline (ArbStateRoaming::ProcessPossibleFX 0x82234EC4).
    // The amount is a fraction of the full letterbox: the console scales it by KF_BLACK_BAR_SIZE.
    void SetShowBlackBarsAmount(f32 lfAmount) { mfBlackBarAmount = lfAmount * KF_BLACK_BAR_SIZE; }

    // DWARF BrnCameraEffects.h:130, header-inline: the letterbox amount is KF_BLACK_BAR_SIZE when
    // the bars are on and 0 when off. Its readers load the static from memory (ARTIST .data
    // 0x82CDA5E0 = 0.15, eight references: ArbStateCrashMode::Update 0x82235904 and the moments'
    // Update tails).
    // Two stores (PS3 h:411 / :413; ARTIST 0x822358F8..0x8223590C).
    void SetShowBlackBars(bool lbShow)
    {
        if (lbShow)
        {
            mfBlackBarAmount = KF_BLACK_BAR_SIZE;
        }
        else
        {
            mfBlackBarAmount = 0.0f;
        }
    }

    // :280
    MotionBlurData& GetMotionBlurData() { return mMotionBlurData; }

private:
    // DWARF BrnCameraEffects.h:293 (`extern float32_t`, a private static member), defined in
    // BrnCameraEffects.cpp.
    static f32 KF_BLACK_BAR_SIZE;
};

} // namespace Camera
} // namespace BrnDirector

#endif // GAMESOURCE_DIRECTOR_CAMERA_BRN_CAMERA_EFFECTS_H

#undef CGS_ARTIST_BRNCAMERAEFFECTS_FILE
