#include "GameSource/Director/Arbitrator/States/BrnArbStateCrashMode.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT (unhandled-state assert)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"        // BrnDirector::GameState
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"             // Camera effect-hook free functions
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourAftertouchCrash.h" // BehaviourAftertouchCrash
#include "GameSource/Director/Camera/BrnCameraEffects.h"                    // Camera::KF_SUPER_SLO_MO_FACTOR / KF_SLO_MO_FACTOR
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // [diag] CgsDev::Log::gpDebugPrint
#include <cstdlib>                                                            // [diag] getenv
#include "rw/math/fpu/scalar_operation.h"                                       // rw::math::fpu::Clamp / Min / Max

// ============================================================================
// BrnDirector::ArbStateCrashMode -- Construct / Prepare / GetName / DoCloseup / Release / Update.
//
// The crash-mode director state: it drives the aftertouch-crash camera behaviour during the
// post-crash slow-motion, the intro flash / borders / motion-blur ramp, a slow camera roll
// oscillation, and the periodic slow-mo "close-up" punctuations. All member access is BY NAME;
// the camera-effect pokes go through named Camera setters, the produced-camera copy goes through
// the behaviour handle, the roll/close-up writes through named behaviour setters, and the sibling-state
// hand-offs go through the ArbitratorStateContainer. The GameState snapshot it reacts to
// (lrSharedInfo.mpGameState) is read by named members, the Showtime request bytes through the
// DWARF-named GameState::ShowTimeInfo (+0x1DC).
// ----------------------------------------------------------------------------

// ---- crash-mode tuning variables: BrnArbStateCrashMode.cpp:22..39 (DWARF) ----------------------
// Global-namespace float32_t variables, printed WITHOUT `extern` by the dump (the dump prints
// `extern` before every variable with external linkage; the class statics below are `extern`
// in BrnArbStateCrashMode.h), so each had internal linkage: `static`, NOT const (the dump prints
// `const` before the constants it lists). ARTIST holds them as writable data and every reader
// loads them from memory through one anchor register: .data 0x82CDA4A4..0x82CDA4D0 in DWARF line
// order (one word per line; :28/:31/:34/:36 are blank lines), the two zero-valued durations in
// .bss (0x82FAA5E0 / 0x82FAA5E4; Update loads them as a pair, 0x82235530; findinit finds no
// writer). The values are the image's. Which variable a value belongs to follows the DWARF line
// order against the load sites: the extra-spin arm (ShowTimeInfo::mbExtraSpinThisFrame) loads
// 0x82CDA4B4 / 0x82CDA4B8 (EXTRA_SPIN_BLUR_DURATION / _MAXIMUM), the impact arm 0x82CDA4BC (the
// default duration) and 0x82CDA4C0 (the default ramp speed), and the blur floor is 0x82CDA4C4
// (BACKGROUND_BLUR_MAXIMUM).
static f32 KF_INTRO_FLASH_DURATION      = 0.0f;     // :22  .bss 0x82FAA5E0
static f32 KF_INTRO_BORDERS_DURATION    = 0.0f;     // :23  .bss 0x82FAA5E4
static f32 KF_INTRO_BLUR_IN_DURATION    = 2.0f;     // :24  0x82CDA4A4
static f32 KF_INTRO_BLUR_OUT_DURATION   = 1.0f;     // :25  0x82CDA4A8
static f32 KF_INTRO_BLUR_RAMP_SPEED     = 1.0f;     // :26  0x82CDA4AC
static f32 KF_INTRO_BLUR_MAXIMUM        = 0.2f;     // :27  0x82CDA4B0
static f32 KF_EXTRA_SPIN_BLUR_DURATION  = 1.0f;     // :29  0x82CDA4B4
static f32 KF_EXTRA_SPIN_BLUR_MAXIMUM   = 0.9f;     // :30  0x82CDA4B8
static f32 KF_DEFAULT_BLUR_DURATION     = 0.25f;    // :32  0x82CDA4BC
static f32 KF_DEFAULT_BLUR_RAMP_SPEED   = 100.0f;   // :33  0x82CDA4C0
static f32 KF_BACKGROUND_BLUR_MAXIMUM   = 0.05f;    // :35  0x82CDA4C4
static f32 KF_CAMERA_MAX_TILT_ANGLE     = 0.1f;     // :37  0x82CDA4C8
static f32 KF_CAMERA_TILT_LERP_SPEED    = 0.003f;   // :38  0x82CDA4CC
static f32 KF_CAMERA_TILT_CHANGE_TIME   = 30.0f;    // :39  0x82CDA4D0

namespace BrnDirector
{
    // The three close-up tunables are static data members of ArbStateCrashMode (DWARF
    // BrnArbStateCrashMode.h, `extern float32_t` at BrnArbStateCrashMode.cpp:41..43: the header
    // dump prints a class static member with `extern`), defined right after the file-scope block:
    // .data 0x82CDA4D4 / 0x82CDA4D8 / 0x82CDA4DC.
    f32 ArbStateCrashMode::KF_MIN_TIME_BETWEEN_CLOSEUPS = 1.0f;     // :41
    f32 ArbStateCrashMode::KF_CLOSEUP_DURATION          = 1.0f;     // :42
    f32 ArbStateCrashMode::KF_CLOSEUP_BLEND_IN_DURATION = 0.25f;    // :43

    namespace
    {
        // ---- shared read-only literals the console loads -------------------------------
        // KF_UNIT: the pooled literal 1.0f at its uses (ARTIST __real 0x82001C98; one name could not be defined in several unity members)
        // KF_ZERO: the pooled literal 0.0f at its uses (ARTIST __real 0x82001CC0; one name could not be defined in several unity members)
        const f32 KF_HIT_COUNT_CAP = 5.0f;          // vehicle-hit-count blur cap

        // The motion-blur "dead-zone" the ACTIVE path tests mfCurrentBlur against before pushing
        // a blur request. The console's bounds are ASYMMETRIC (read off the instructions, not a
        // decompiler's +/-eps simplification): the blur is treated as "settled" only while
        // KF_BLUR_DEADZONE_LO <= mfCurrentBlur <= KF_BLUR_DEADZONE_HI.
        const f32 KF_BLUR_DEADZONE_HI = 3.3333334e-5f;  // blur > this -> not settled
        const f32 KF_BLUR_DEADZONE_LO = 1.1920929e-7f;  // blur >= this -> maybe settled

        // The two time-dilation factors a close-up requests (DoCloseup) are CameraEffects' header constants
        // Camera::KF_SUPER_SLO_MO_FACTOR (1/30) and Camera::KF_SLO_MO_FACTOR (2/7), DWARF BrnCameraEffects.h:36 / :37
        // (image words 0x3D088889 / 0x3E924925): ARTIST reads both from one anchor in the unity's header-constant block
        // (0x82208F88 `lis`, then 0x82001778 and 0x8200177C), where two literal-pool constants each take their own `lis`.

        // The dirty-flag bits the ACTIVE path OR-pokes into the camera state's flag word.
        const s32 KU_CAMERA_DIRTY_TRANSFORM = 0x2;    // ACTIVE: every frame
        const s32 KU_CAMERA_DIRTY_EXIT      = 0x400;  // every Update exit

        // The motion-blur "shake/strobe" type id the blur-shake request carries.
        const u8 KU8_BLUR_SHAKE_TYPE = 8;

        // Clamp a value to >= 0.0f, returning 0.0f for negatives (the console's select idiom).
        inline f32 ClampToNonNegative(f32 lfValue)
        {
            return (lfValue >= 0.0f) ? lfValue : 0.0f;
        }
    }

    // ------------------------------------------------------------------------
    // Construct -- build the camera and seed the per-state flags / timers / tuning
    // defaults. (The aftertouch handle starts unallocated; meState starts INACTIVE.)
    // ------------------------------------------------------------------------
    void ArbStateCrashMode::Construct()
    {
        GetNonConstCamera().Construct();   // the base's embedded Camera
        ResetBaseCameraFlags();            // stb 0, +0x171 / +0x170 (0x82259C..: the base Construct half)

        mfFlashTime   = 0.0f;              // +0x198
        mfBordersTime = 0.0f;              // +0x19C
        mfBlurInTime  = 0.0f;              // +0x1A0
        mfBlurOutTime = 0.0f;              // +0x1A4
        mfCurrentBlur = 0.0f;              // +0x1A8

        meState = E_STATE_INACTIVE;        // +0x194 = 0

        mbLinearBlurRamp = true;           // +0x1B4 = 1
        mbBlurShake      = false;          // +0x1B5 = 0

        mfBlurRampSpeed  = KF_DEFAULT_BLUR_RAMP_SPEED;  // +0x1B0
        mfMaximumBlur    = 1.0f;        // +0x1AC = 1.0
        mfTiltAngle      = 0.0f;           // +0x1B8

        mfTiltChangeTime  = KF_CAMERA_TILT_CHANGE_TIME; // +0x1C0
        mfTargetTiltAngle = KF_CAMERA_MAX_TILT_ANGLE;   // +0x1BC
        mfCloseupTime     = 0.0f;          // +0x1C4

        mfTimeSinceCloseup = KF_MIN_TIME_BETWEEN_CLOSEUPS; // +0x1C8 (so the first close-up may fire)
        mbDoingCloseup     = false;        // +0x1CC = 0
        mbAllowCloseup     = true;         // +0x1CD = 1

        mAftertouch.Construct();           // +0x180 block zeroed (ARTIST stores it after the member block, 0x8225AD34)
    }

    // ------------------------------------------------------------------------
    // GetName
    // ------------------------------------------------------------------------
    const char* ArbStateCrashMode::GetName() const
    {
        return "ArbStateCrashMode";
    }

    // ------------------------------------------------------------------------
    // Prepare -- enter (or keep polling for) crash mode. Idempotent: the ACTIVE and
    // CHANGING_TO_ROAMING states answer "already prepared" straight away; otherwise the state
    // drops to PREPARING and, the first time through, allocates the aftertouch-crash behaviour
    // and installs the parameter bank's aftertouch-crash block on it. The answer is then the
    // handle's own "has the behaviour finished waiting for its first Prepare" poll, which the
    // manager's PrepareBehaviours pass clears at the tail of the director update -- so the
    // caller's CHANGING_TO_CRASH_MODE edge advances on the frame after the allocation.
    // ------------------------------------------------------------------------
    bool ArbStateCrashMode::Prepare(ArbStateSharedInfo& lrSharedInfo)
    {
        if (meState == E_STATE_ACTIVE || meState == E_STATE_CHANGING_TO_ROAMING)
        {
            return true;
        }

        meState = E_STATE_PREPARING;   // +0x194 = 1

        // DWARF BrnArbStateCrashMode.cpp:90: the manager's parameter bank is taken before the
        // allocation test (ARTIST forms manager+0x12530 ahead of the branch, 0x82265FB4/B8).
        const Camera::BehaviourParameterBank& lrBehaviourParameterBank =
            lrSharedInfo.mpBehaviourManager->GetBehaviourParameterBank();

        if (!mAftertouch.IsAllocated())
        {
            lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourAftertouchCrash>(mAftertouch, this, 0, 1);
            mAftertouch.Get()->SetParameters(
                &lrBehaviourParameterBank.GetNamedParameters().GetAftertouchCrashParameters());
        }

        // The callee already negates (it answers "ready", not "waiting"), so it is returned raw.
        return mAftertouch.IsBehaviourPrepared();
    }

    // ------------------------------------------------------------------------
    // DoCloseup -- drive the active slow-mo close-up: ramp the behaviour's close-up
    // blend toward 1.0 over KF_CLOSEUP_BLEND_IN_DURATION, then request the close-up's time
    // dilation (deeper for the super-slow-mo variant).
    // ------------------------------------------------------------------------
    void ArbStateCrashMode::DoCloseup(ArbStateSharedInfo& lrSharedInfo)
    {
        // closeupAmount = clamp(mfCloseupTime / KF_CLOSEUP_BLEND_IN_DURATION, 0, 1) (ARTIST
        // 0x82208F34..0x82208F44: the SDK's fsel Max/Min pair, i.e. rw::math::fpu::Clamp)
        const f32 lfCloseupBlend = rw::math::fpu::Clamp(mfCloseupTime / KF_CLOSEUP_BLEND_IN_DURATION, 0.0f, 1.0f);

        // The console re-resolves the behaviour + asserts IsAllocated() inside the pool lookup.
        Camera::BehaviourAftertouchCrash& lrBehaviour = *mAftertouch.Get();
        lrBehaviour.SetCloseupAmount0To1(lfCloseupBlend);

        // Request the close-up time dilation (the camera's slow-mo factor).
        const f32 lfTimeScale = mbSuperSloMoCloseUp ? Camera::KF_SUPER_SLO_MO_FACTOR
                                                    : Camera::KF_SLO_MO_FACTOR;
        GetNonConstCamera().SetRequestedTimeDilation(lfTimeScale);

        // Mark the camera transform dirty for this frame.
        GetNonConstCamera().mState_uFlags |= KU_CAMERA_DIRTY_TRANSFORM;

        (void)lrSharedInfo;   // the call site passes it, but DoCloseup reads nothing from it
    }

    // ------------------------------------------------------------------------
    // Release -- leave crash mode: drop to INACTIVE, release the aftertouch behaviour
    // back to the manager, and assert no behaviours remain allocated by this state.
    // ------------------------------------------------------------------------
    bool ArbStateCrashMode::Release(ArbStateSharedInfo& lrSharedInfo)
    {
        meState = E_STATE_INACTIVE;        // +0x194 = 0

        // The console inlines the handle's own Release here (drop the manager-side hold, then
        // clear all five words); it is the same body, by name.
        mAftertouch.Release();             // +0x180 block

        lrSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }

    // ------------------------------------------------------------------------
    // Update -- the crash-mode per-frame tick. Dispatches on meState:
    //   INACTIVE            : nothing (just mark the camera exit-dirty)
    //   PREPARING           : try to enter ACTIVE (Prepare); on success seed the intro blur/flash
    //                         block and fall into the ACTIVE body
    //   ACTIVE              : drive the aftertouch camera, tilt oscillation, flash/borders/blur
    //                         ramp, close-ups, then hand off to post-event when the event ends
    //   CHANGING_TO_ROAMING : copy the produced camera and hand off to the roaming state
    // ------------------------------------------------------------------------
    void ArbStateCrashMode::Update(ArbStateSharedInfo& lrSharedInfo)
    {
        switch (meState)
        {
        case E_STATE_INACTIVE:
            break;   // fall through to the shared exit (mark camera exit-dirty)

        case E_STATE_PREPARING:
            if (!Prepare(lrSharedInfo))   // vtable slot 1
            {
                break;   // still preparing -> shared exit
            }
            // Entered ACTIVE: seed the intro flash / borders / blur block, then run the ACTIVE
            // body this same frame (the console falls case-1 through into case-2).
            mfBlurInTime  = KF_INTRO_BLUR_IN_DURATION;   // +0x1A0
            mfMaximumBlur = KF_INTRO_BLUR_MAXIMUM;       // +0x1AC
            mbLinearBlurRamp = false;                    // +0x1B4 = 0
            mbBlurShake      = false;                    // +0x1B5 = 0
            meState = E_STATE_ACTIVE;                    // +0x194 = 2
            mfFlashTime    = KF_INTRO_FLASH_DURATION;    // +0x198
            mfBordersTime  = KF_INTRO_BORDERS_DURATION;  // +0x19C
            mfBlurOutTime  = KF_INTRO_BLUR_OUT_DURATION; // +0x1A4
            mfBlurRampSpeed = KF_INTRO_BLUR_RAMP_SPEED;  // +0x1B0
            // The console falls case 1 through into case 2 (the ACTIVE body runs this same frame).

        case E_STATE_ACTIVE:
        {
            // Copy the aftertouch behaviour's produced camera into ours, then mark dirty.
            GetNonConstCamera() = mAftertouch.GetCamera();
            GetNonConstCamera().mState_uFlags |= KU_CAMERA_DIRTY_TRANSFORM;

            // ---- camera roll/tilt oscillation -------------------------------------------
            // Count down the tilt-change timer; when it crosses zero, flip the target sign and
            // re-arm it.
            mfTiltChangeTime -= lrSharedInfo.mfSimTimestep;
            if (mfTiltChangeTime < 0.0f)
            {
                mfTiltChangeTime  = KF_CAMERA_TILT_CHANGE_TIME;
                mfTargetTiltAngle = -mfTargetTiltAngle;
            }
            // Lerp the current roll toward the target and drive it into the behaviour.
            mfTiltAngle += (mfTargetTiltAngle - mfTiltAngle) * KF_CAMERA_TILT_LERP_SPEED;
            mAftertouch.Get()->SetRollAngleRads(mfTiltAngle);

            // ---- intro flash / showtime hook --------------------------------------------
            if (mfFlashTime > 0.0f)
            {
                mfFlashTime -= lrSharedInfo.mfSimTimestep;
                GetNonConstCamera().GetEffects().SetStartHookNameString("2dFlash", 1.0f);
            }
            else
            {
                // No flash left: keep the "Showtime" post-FX playing, blended by how little boost
                // the player has.
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface, "Showtime",
                                              1.0f - lrSharedInfo.mpGameState->mfPlayerBoostPercentage);
            }

            // ---- periodic slow-mo close-up ----------------------------------------------
            // Trigger a new close-up once enough time has elapsed, close-ups are allowed, and the
            // game-state requests one this frame (0x82235664..0x82235688): a crush combo
            // (ShowTimeInfo::mbCrushComboThisFrame, +0x1EA) or an earnt multiplier
            // (mbEarntMultiplierThisFrame, +0x1EB), both raised by MainDirector::ProcessInputQueue
            // case 140 (E_ACTION_VEHICLE_HIT). The first doubles as the super-slow-mo selector
            // cached into mbSuperSloMoCloseUp (`stb r11, 0x1CE` of the +0x1EA byte).
            if (mfTimeSinceCloseup > KF_MIN_TIME_BETWEEN_CLOSEUPS && mbAllowCloseup)
            {
                const bool lbRequestSuperSloMo = lrSharedInfo.mpGameState->mShowTimeInfo.mbCrushComboThisFrame;      // +0x1EA
                const bool lbRequestNormal     = lrSharedInfo.mpGameState->mShowTimeInfo.mbEarntMultiplierThisFrame; // +0x1EB
                if (lbRequestSuperSloMo || lbRequestNormal)
                {
                    mfCloseupTime       = 0.0f;
                    mbSuperSloMoCloseUp = lbRequestSuperSloMo;
                    mbDoingCloseup      = true;
                }
            }

            if (mbDoingCloseup)
            {
                if (mfCloseupTime >= KF_CLOSEUP_DURATION)
                {
                    mbDoingCloseup = false;
                }
                else
                {
                    mfCloseupTime += lrSharedInfo.mfTimestep;
                    DoCloseup(lrSharedInfo);
                }
            }
            else
            {
                // No close-up: clear the behaviour's close-up blend and accumulate the gap timer.
                mAftertouch.Get()->SetCloseupAmount0To1(0.0f);
                mfTimeSinceCloseup += lrSharedInfo.mfTimestep;
            }

            // When NOT in a close-up, request the game-state's impact-time slow-mo factor.
            if (!mbDoingCloseup)
            {
                GetNonConstCamera().SetRequestedTimeDilation(lrSharedInfo.mpGameState->mfImpactTimeSloMoFactor);
            }

            // [diag] BRN_DIRECTOR_ACTION_DIAG -- NOT IN THE X360 BINARY. The crash-mode heartbeat
            // (first ACTIVE frame, then every 30th, capped): the time scale this state asked the
            // camera for, next to the GameState inputs it came from, so "Showtime crawls" and
            // "the close-up never starts" can each be read off one line.

            // ---- choose the blur "mode" for this frame ----------------------------------
            // 0x8223570C / 0x82235734: ShowTimeInfo::mbVehicleImpactThisFrame (+0x1E9, raised by
            // ProcessInputQueue case 144 E_ACTION_JUST_BOUNCED) selects the short shaking blur;
            // otherwise mbExtraSpinThisFrame (+0x1EC, case 145) selects the long one.
            // The impact arm loads the default duration / ramp speed (0x82CDA4BC / 0x82CDA4C0) and
            // sets the maximum to 1.0 (the pooled literal); the extra-spin arm loads
            // KF_EXTRA_SPIN_BLUR_DURATION / _MAXIMUM (0x82CDA4B4 / 0x82CDA4B8) and the default
            // ramp speed (names by DWARF line order against the addresses, see the block above).
            if (lrSharedInfo.mpGameState->mShowTimeInfo.mbVehicleImpactThisFrame)   // +0x1E9
            {
                mbBlurShake     = true;                       // +0x1B5 = 1
                mfBlurInTime    = KF_DEFAULT_BLUR_DURATION;   // +0x1A0
                mfBlurOutTime   = KF_DEFAULT_BLUR_DURATION;   // +0x1A4
                mfBlurRampSpeed = KF_DEFAULT_BLUR_RAMP_SPEED; // +0x1B0
                mfMaximumBlur   = 1.0f;                       // +0x1AC
                mbLinearBlurRamp = true;                      // +0x1B4 = 1
            }
            else if (lrSharedInfo.mpGameState->mShowTimeInfo.mbExtraSpinThisFrame)  // +0x1EC
            {
                mbBlurShake     = false;                       // +0x1B5 = 0
                mfBlurInTime    = KF_EXTRA_SPIN_BLUR_DURATION; // +0x1A0
                mfBlurOutTime   = KF_EXTRA_SPIN_BLUR_DURATION; // +0x1A4
                mfBlurRampSpeed = KF_DEFAULT_BLUR_RAMP_SPEED;  // +0x1B0
                mfMaximumBlur   = KF_EXTRA_SPIN_BLUR_MAXIMUM;  // +0x1AC
                mbLinearBlurRamp = true;                       // +0x1B4 = 1
            }

            // ---- ramp the motion blur in / out ------------------------------------------
            // (ARTIST 0x82235764..0x82235848; the min / max / clamp selects are the SDK's
            // rw::math::fpu::Min / Max / Clamp fsel forms.)
            if (mfBlurInTime + mfBlurOutTime <= 0.0f)
            {
                // Both ramp timers expired: reset to the blur floor and a linear ramp.
                mbLinearBlurRamp = true;             // +0x1B4 = 1
                mfCurrentBlur    = KF_BACKGROUND_BLUR_MAXIMUM;  // +0x1A8
            }
            else
            {
                // The combo level scales the shake amount, clamped to [1, 5] (0x82235790: `lwz
                // 0x1E0` -> extsw/fcfid, i.e. ShowTimeInfo::miComboLevel as a float).
                const f32 lfHitScale = rw::math::fpu::Clamp(
                    static_cast<f32>(lrSharedInfo.mpGameState->mShowTimeInfo.miComboLevel), 1.0f, KF_HIT_COUNT_CAP);

                f32 lfBlurFraction;
                if (mfBlurInTime > 0.0f)
                {
                    // Ramp IN: GROW mfCurrentBlur toward mfMaximumBlur (current + rampSpeed*step),
                    // decrement mfBlurInTime (+0x1A0).
                    const f32 lfRampRatio = mfBlurInTime / KF_DEFAULT_BLUR_DURATION;
                    mfBlurInTime -= lrSharedInfo.mfSimTimestep;
                    const f32 lfNextBlur = mfCurrentBlur + mfBlurRampSpeed * lrSharedInfo.mfSimTimestep;
                    mfCurrentBlur = rw::math::fpu::Min(lfNextBlur, mfMaximumBlur);
                    lfBlurFraction = rw::math::fpu::Clamp(lfRampRatio, 0.0f, 1.0f);
                }
                else
                {
                    // Ramp OUT: SHRINK mfCurrentBlur toward the blur floor (current - rampSpeed*step),
                    // decrement mfBlurOutTime (+0x1A4).
                    const f32 lfRampRatio = mfBlurOutTime / KF_DEFAULT_BLUR_DURATION;
                    mfBlurOutTime -= lrSharedInfo.mfSimTimestep;
                    const f32 lfNextBlur = mfCurrentBlur - mfBlurRampSpeed * lrSharedInfo.mfSimTimestep;
                    mfCurrentBlur = rw::math::fpu::Max(lfNextBlur, KF_BACKGROUND_BLUR_MAXIMUM);
                    lfBlurFraction = rw::math::fpu::Clamp(lfRampRatio, 0.0f, 1.0f);
                }

                const f32 lfShakeAmount = lfBlurFraction * lfHitScale;
                if (mbBlurShake)
                {
                    GetNonConstCamera().RequestMotionBlurShake(lfShakeAmount, 1.0f, KU8_BLUR_SHAKE_TYPE);
                }
            }

            // ---- push the current blur into the camera ----------------------------------
            // Only when mfCurrentBlur is OUTSIDE the (asymmetric) settled dead-zone.
            const bool lbBlurSettled =
                !(mfCurrentBlur > KF_BLUR_DEADZONE_HI) && (mfCurrentBlur >= KF_BLUR_DEADZONE_LO);
            if (!lbBlurSettled)
            {
                f32 lfBlur = mfCurrentBlur;
                if (!mbLinearBlurRamp)
                {
                    lfBlur = mfCurrentBlur * mfCurrentBlur;   // squared ramp
                }
                const f32 lfBlurNonNeg = ClampToNonNegative(lfBlur);
                const f32 lfBlurClamped = (1.0f - lfBlurNonNeg >= 0.0f) ? lfBlurNonNeg : 1.0f; // min(.,1)
                GetNonConstCamera().RequestMotionBlur(lfBlurClamped, lfBlurClamped);
            }

            // ---- borders post-FX --------------------------------------------------------
            GetNonConstCamera().GetEffects().SetShowBlackBars(mfBordersTime > 0.0f);   // 0.15 from CameraEffects::KF_BLACK_BAR_SIZE
            mfBordersTime = ClampToNonNegative(mfBordersTime - lrSharedInfo.mfSimTimestep);

            // ---- hand off to post-event when the event ends -----------------------------
            // Stay in crash mode while the event is ACTIVE and the game wants the post-intro
            // crash mode; otherwise stop the current effect and try to hand the frame to the
            // post-event state.
            const bool lbStayInCrashMode =
                lrSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_ACTIVE &&
                lrSharedInfo.mpGameState->mbGoToCrashModeAfterIntro;   // +0x11C

            if (!lbStayInCrashMode)
            {
                Camera::StopCurrentEffect(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface);
                ArbitratorStateContainer& lrContainer = *lrSharedInfo.mpStateContainer;
                if (lrContainer.mArbStatePostEvent.Prepare(lrSharedInfo))
                {
                    lrContainer.ChangeToState(ArbitratorStateContainer::E_STATE_POST_EVENT);
                    Release(lrSharedInfo);   // vtable slot 3
                }
            }
            break;
        }

        case E_STATE_CHANGING_TO_ROAMING:
        {
            // Copy the produced camera, then hand the frame to the roaming state.
            GetNonConstCamera() = mAftertouch.GetCamera();
            ArbitratorStateContainer& lrContainer = *lrSharedInfo.mpStateContainer;
            if (lrContainer.mArbStateRoaming.Prepare(lrSharedInfo))
            {
                lrContainer.ChangeToState(ArbitratorStateContainer::E_STATE_ROAMING);
                Release(lrSharedInfo);   // vtable slot 3
            }
            break;
        }

        default:
            CGS_FAIL_AT("unhandled state", "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateCrashMode.cpp", 311);
            break;
        }

        // Shared exit: mark the camera exit-dirty for every path.
        GetNonConstCamera().mState_uFlags |= KU_CAMERA_DIRTY_EXIT;
    }
}
