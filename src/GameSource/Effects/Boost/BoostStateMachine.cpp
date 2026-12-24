// =============================================================================
// GameSource/Effects/Boost/BoostStateMachine.cpp  (X360 ARTIST)
//
// BrnEffects::BoostStateMachine -- the effects state machine that drives a race
// car's boost / exhaust-smoke / exhaust-pop particle effects. Reconstructed for
// SEMANTIC PARITY from the ARTIST X360 pseudocode + asm:
//
//   OnConstruct          @ 0x82280620   OnChangeState        @ 0x8229E3D8
//   OnDetermineNextState @ 0x82288230   OnTick               @ 0x82298BE0
//   Reset                @ 0x82298B20   SetWorldIndex        @ 0x82280578
//   SetBlendValue        @ 0x82280660   SetEnabled           @ 0x82280710
//   StartEffects         @ 0x8229B920   StopEffects          @ 0x822990C0
//
// The Set*/Start/Stop helpers all walk the live tagged effects, resolve each tag
// to its playing-LION slot via ParticleModule::GetLionEffect (inlined in the X360
// build as `module[handle & 0x7F]` with a stored-handle match), and poke the slot.
// =============================================================================

#define CGS_ARTIST_UNITY_BOOSTSTATEMACHINE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Boost/BoostStateMachine.cpp"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "GameSource/Effects/Boost/BoostStateMachine.h"
#include "GameSource/Effects/EffectsStateMachine.h"
#include "GameSource/Effects/EffectsModule.h"                 // BrnEffects::CarState
#include "GameSource/Effects/ParticleEffectHelper.h"          // ParticleEffectHelper / RaceCarParticleEffectHelper
#include "GameSource/Effects/Particles/ParticleModule.h"      // BrnParticle::ParticleModule, LionEffect
#include "GameSource/Effects/Particles/BrnParticleDescription.h"  // BrnParticle::ParticleDescription::HashString
#include "GameSource/Effects/Curves.h"                        // BrnEffects::Curves::SmoothStep
#include "GameSource/Effects/BrnEffectsDebugComponent.h"      // BrnEffects::EffectsDebugComponent
#include "GameSource/Replays/Serialisers/BrnReplayEffectsSerialiser.h"  // EffectsSerialiser(StaticLayout)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"  // BrnPhysics::Vehicle::RaceCarState (wheels + transform)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h"  // VehicleLocatorData / Output / ETagPointType
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT
#include "rw/math/fpu/scalar_operation.h"                     // rw::math::fpu::Max (OnChangeState's lfBlend, DWARF :346)

#include "GameSource/Effects/Particles/Native/BrnParticleMath.h"

// File-scope variables of DWARF BoostStateMachine.cpp. DWARF prints them in the global namespace (its `namespace ::`
// block) and without `extern`: internal linkage, which `static` spells here. The pointers are plain non-const
// `const char *` slots, as DWARF declares them, so ARTIST reads each from .data: EXHAUST_EFFECT (:27) at 0x82CDAE48,
// BOOST_EFFECTS (:29) in the three words that follow (0x82CDAE4C), both addressed from one anchor in OnChangeState
// (`lwz r5,-0x51b8(r11)` @0x8229E538; `addi r11,r11,-0x51b8 ; addi r11,r11,4` @0x8229E508 / 0x8229E510). In an anonymous
// namespace inside BrnEffects the XDK anchors each variable on its own symbol (92.4 instead of exact).
//
// EXHAUST_EFFECT is the exhaust-smoke LION effect started while in ExhaustSmokeOn.
static const char* EXHAUST_EFFECT =
    "gamedb://burnout5/Burnout/Effects/ExhaustSmoke.lef.BurnoutFXLionEffectFile?ID=323059";

// BOOST_EFFECTS[3], indexed by CarState::meBoostType (BrnWorld::EBoostType: 0=Danger, 1=Aggression, 2=Stunt).
// The count is the number of boost TYPES (3), distinct from KU_MAX_BOOST_EFFECTS (the 4 effect SLOTS).
//
// The three strings that stood here were invented placeholders ("BoostDanger" / "BoostAggression" / "BoostStunt").
// The pointer array is at 0x82CDAE4C (OnChangeState 0x8229E3D8 indexes it by meBoostType); its three words and the
// strings they point at, read with tools/re/x360rd.py:
//     0x82CDAE4C -> 0x8200D818  "...BoostYellow.lef...?ID=560104"
//     0x82CDAE50 -> 0x8200D7C0  "...BoostRed.lef...?ID=559640"
//     0x82CDAE54 -> 0x8200D768  "...BoostGreen.lef...?ID=560102"
// (the three words after them, 0x82CDAE58 / 5C / 60, are the Cam_* effects of a neighbouring table, so the array is
// exactly 3 long).
//
// The name is the lookup key, so a wrong name is a silent total failure. StartEffects hashes the string with
// ParticleDescription::HashString (FNV-1a, case-folded) and ParticleModule::StartLionEffect 0x82289F50 matches that
// hash against the ParticleDescriptionCollection; a miss takes the console's "Couldn't locate lion effect
// description" exit and returns KU_HANDLE_INVALID. Measured both ways against the shipped X360 PARTICLES.BUNDLE:
//     BoostYellow  0x82B1D830  present
//     BoostRed     0xD07A9AFA  present
//     BoostGreen   0x658A7FD9  present
//     "BoostDanger" 0x7DAC27A0 ABSENT FROM BOTH BUNDLES
static const char* BOOST_EFFECTS[3] =
{
    // EBoostType 0 == E_BOOST_TYPE_DANGER      (rodata 0x8200D818)
    "gamedb://burnout5/Burnout/Effects/BoostYellow.lef.BurnoutFXLionEffectFile?ID=560104",
    // EBoostType 1 == E_BOOST_TYPE_AGGRESSION  (rodata 0x8200D7C0)
    "gamedb://burnout5/Burnout/Effects/BoostRed.lef.BurnoutFXLionEffectFile?ID=559640",
    // EBoostType 2 == E_BOOST_TYPE_STUNT       (rodata 0x8200D768)
    "gamedb://burnout5/Burnout/Effects/BoostGreen.lef.BurnoutFXLionEffectFile?ID=560102",
};

// DWARF BoostStateMachine.cpp:36 `const char *const KAC_EXHAUST_POP_EFFECT`: the effect started on entry to
// ExhaustPopRestart (.rdata 0x8200D710, loaded directly by ARTIST at 0x8229E554). Global scope with the other
// file-scope variables (DWARF's `namespace ::` block), not an anonymous namespace inside BrnEffects.
static const char* const KAC_EXHAUST_POP_EFFECT =
    "gamedb://burnout5/Burnout/Effects/BoostRecharge.lef.BurnoutFXLionEffectFile?ID=321336";

// The vehicle speed (m/s) above which the exhaust-pop transition is suppressed
// (.rdata 0x8200DD34 == 13.4112, ~= 30 mph). DWARF :38 `const float32_t KF_EXHAUST_MAX_VEHICLE_SPEED`, also in the
// global namespace.
static const f32 KF_EXHAUST_MAX_VEHICLE_SPEED = 13.4112f;

namespace BrnEffects
{

// =============================================================================
// File-scope rodata recovered from the X360 build.
// =============================================================================

namespace
{
    // The default boost-transition smoothstep input range (rodata flt_8200DD24 /
    // flt_8200DD28) used when the debug component is NOT overriding it.
    const f32 KF_BOOST_TRANSITION_MIN_DEFAULT = 3.0f;
    const f32 KF_BOOST_TRANSITION_MAX_DEFAULT = 6.0f;

    // The exhaust-smoke intensity scale applied to the max of (vehicle speed, wheel
    // surface speeds) in the ExhaustSmokeOn state (rodata flt_820119C8).
    const f32 KF_EXHAUST_SMOKE_SPEED_SCALE = 0.074564546f;

    // The number of boost nozzle locators (E_TAGPOINT_FXBOOSTPOINT1..4).
    const u32 KU_NUM_BOOST_LOCATORS = 4;

    // ParticleModule::GetLionEffect was inlined into each of the Set*/Start/Stop loops
    // in the X360 build. The assert it carries (luArrayIndex < KU_MAX_PLAYING_EFFECTS,
    // BoostStateMachine.cpp line 0x17E == 382) cannot fire (the handle index mask is
    // 7 bits, < 128 == KU_MAX_PLAYING_EFFECTS) but is reproduced for parity.
    const u32 KU_MAX_PLAYING_EFFECTS = 128;

}

// =============================================================================
// OnConstruct @ 0x82280620
//   Reset the boost state machine's added state: zero the tag count / state /
//   exhaust delta, invalidate the 4 tag handles, prime mfExhaustSmokeBlend to 1.0.
// =============================================================================
void BoostStateMachine::OnConstruct()
{
    mTime              = 0.0f;          // +0x08  (base mTime / state timer)
    muNumBoostTags     = 0;             // +0x0C
    mState             = EffectsStateAllOff;  // +0x04 (base mState = 0)
    for (u32 lu = 0; lu < KU_MAX_BOOST_EFFECTS; ++lu)
    {
        mEffects[lu].muHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;  // +0x10.. = -1
    }
    mfExhaustSmokeBlend = 1.0f;         // +0x20
}

// =============================================================================
// SetBlendValue @ 0x82280660
//   Set the state blend on every live boost effect slot (and flag it changed).
// =============================================================================
void BoostStateMachine::SetBlendValue(ParticleEffectHelper& lParticleEffectHelper, f32 lfBlend)
{
    for (u32 lu = 0; lu < muNumBoostTags; ++lu)
    {
        BrnParticle::LionEffect* lpEffect = lParticleEffectHelper.ParticleModule().GetLionEffect(mEffects[lu].muHandle);
        if (lpEffect != NULL)
        {
            lpEffect->mfStateBlendFactor = lfBlend;
            lpEffect->muFlags |= BrnParticle::LionEffect::EPPE_FLAG_CHANGED;
        }
    }
}

// =============================================================================
// SetEnabled @ 0x82280710
//   Enable (flags |= ENABLED|CHANGED) or disable (clear ENABLED, set CHANGED)
//   every live boost effect slot.
// =============================================================================
void BoostStateMachine::SetEnabled(ParticleEffectHelper& lParticleEffectHelper, bool lbEnabled)
{
    for (u32 lu = 0; lu < muNumBoostTags; ++lu)
    {
        BrnParticle::LionEffect* lpEffect = lParticleEffectHelper.ParticleModule().GetLionEffect(mEffects[lu].muHandle);
        if (lpEffect != NULL)
        {
            if (lbEnabled)
            {
                lpEffect->muFlags |= (BrnParticle::LionEffect::EPPE_FLAG_ENABLED
                                    | BrnParticle::LionEffect::EPPE_FLAG_CHANGED);
            }
            else
            {
                lpEffect->muFlags = static_cast<u16>(
                    (lpEffect->muFlags & ~BrnParticle::LionEffect::EPPE_FLAG_ENABLED)
                    | BrnParticle::LionEffect::EPPE_FLAG_CHANGED);
            }
        }
    }
}

// =============================================================================
// SetWorldIndex @ 0x82280578
//   Set the world index on every live boost effect slot (and flag it changed).
// =============================================================================
void BoostStateMachine::SetWorldIndex(ParticleEffectHelper& lParticleEffectHelper, u32 luWorldIndex)
{
    for (u32 lu = 0; lu < muNumBoostTags; ++lu)
    {
        BrnParticle::LionEffect* lpEffect = lParticleEffectHelper.ParticleModule().GetLionEffect(mEffects[lu].muHandle);
        if (lpEffect != NULL)
        {
            lpEffect->muWorldIndex = luWorldIndex;
            lpEffect->muFlags |= BrnParticle::LionEffect::EPPE_FLAG_CHANGED;
        }
    }
}

// =============================================================================
// StopEffects @ 0x822990C0
//   Stop every live boost effect (resolved slot) and invalidate the tag handles.
//   Does NOT clear the tag count.
// =============================================================================
void BoostStateMachine::StopEffects(ParticleEffectHelper& lParticleEffectHelper)
{
    for (u32 lu = 0; lu < muNumBoostTags; ++lu)
    {
        BrnParticle::LionEffect* lpEffect = lParticleEffectHelper.ParticleModule().GetLionEffect(mEffects[lu].muHandle);
        if (lpEffect != NULL)
        {
            lParticleEffectHelper.ParticleModule().StopLionEffect(lpEffect);
        }
        mEffects[lu].muHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
    }
}

// =============================================================================
// Reset @ 0x82298B20
//   Stop every live boost effect, invalidate the tags, then clear the tag count and
//   construct the base state machine (mState = AllOff, mTime = 0.0f).
//   DEV BUG: dev's body reset mfExhaustSmokeBlend (+0x20) instead of mTime (+0x08):
//   ARTIST's last three stores are 0xC (count), +4 (mState) and +8 (mTime), the
//   inlined EffectsStateMachine::Construct; +0x20 is never written here.
// =============================================================================
void BoostStateMachine::Reset(ParticleEffectHelper& lParticleEffectHelper)
{
    for (u32 lu = 0; lu < muNumBoostTags; ++lu)
    {
        BrnParticle::LionEffect* lpEffect = lParticleEffectHelper.ParticleModule().GetLionEffect(mEffects[lu].muHandle);
        if (lpEffect != NULL)
        {
            lParticleEffectHelper.ParticleModule().StopLionEffect(lpEffect);
        }
        mEffects[lu].muHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
    }

    muNumBoostTags = 0;   // +0x0C
    Construct();          // +0x04 mState = AllOff, +0x08 mTime = 0.0f (flt_82001CC0)
}

// =============================================================================
// StartEffects @ 0x8229B920
//   For each tag slot: stop any existing playing effect, then start the named LION
//   effect (keying it by ParticleDescription::HashString) at the given world index,
//   storing the new handle back into the tag.
// =============================================================================
void BoostStateMachine::StartEffects(ParticleEffectHelper& lParticleEffectHelper,
                                     const char* lpcEffectName, u32 luWorldIndex)
{
    // DWARF BoostStateMachine.cpp:488 lists luBoostTag only and no call; ParticleEffectHelper::StartEffect (header-inline,
    // it stops the handle's previous effect first) expands inside the loop (ARTIST 0x8229B920).
    u32 luBoostTag;
    for (luBoostTag = 0; luBoostTag < muNumBoostTags; ++luBoostTag)
    {
        lParticleEffectHelper.StartEffect(lpcEffectName, mEffects[luBoostTag].muHandle, luWorldIndex);
    }
}

// =============================================================================
// OnChangeState @ 0x8229E3D8
//   Run on entry to each state: start/stop the relevant effects and seed the
//   exhaust-smoke blend / state timer.
// =============================================================================
void BoostStateMachine::OnChangeState(EffectsState leNewState,
                                      RaceCarParticleEffectHelper& lHelper,
                                      CarState& lCarState)
{
    // The case groups follow the original source order (ARTIST's jump table 0x8229E410 lands at 0x8229E42C AllOff,
    // 0x8229E44C BoostStopping, 0x8229E470 Boosting, 0x8229E528 ExhaustSmokeOn, 0x8229E548 ExhaustPopRestart,
    // 0x8229E594 ExhaustPop, default 0x8229E5A8; the PS3 line table puts them at BoostStateMachine.cpp:299, :306,
    // :318, :331, :345, :354 and the default at :360).
    switch (leNewState)
    {
        case EffectsStateAllOff:                 // 0
            mfExhaustSmokeBlend = 1.0f;          // +0x20 (flt_82001C98)
            StopEffects(lHelper);
            break;

        case EffectsStateBoostStopping:          // 4
            mTime = 0.75f;                       // +0x08 (flt_82004018)
            SetEnabled(lHelper, false);
            break;

        case EffectsStateBoosting:               // 1
            CGS_ASSERT_AT(lCarState.meBoostType >= 0, "lCarState.meBoostType >= 0", CGS_ARTIST_UNITY_BOOSTSTATEMACHINE_CPP_FILE, 318);
            // DWARF lists the local `lStrStream` (BoostStateMachine.cpp:319): the assert is a streamed one, the value
            // goes out through operator<<(s32) 0x821F0E50 (ARTIST 0x8229E4AC..0x8229E4E0).
            CGS_ASSERT_STREAM_AT(lCarState.meBoostType < 3, "Boost type out of range: " << lCarState.meBoostType, CGS_ARTIST_UNITY_BOOSTSTATEMACHINE_CPP_FILE, 319);
            StartEffects(lHelper, BOOST_EFFECTS[lCarState.meBoostType], lHelper.WorldIndex());
            break;

        case EffectsStateExhaustSmokeOn:         // 2
            StartEffects(lHelper, EXHAUST_EFFECT, lHelper.WorldIndex());
            break;

        case EffectsStateExhaustSmokeStopping:   // 3
            // No entry action.
            break;

        case EffectsStateExhaustPopRestart:      // 5
        {
            StartEffects(lHelper, KAC_EXHAUST_POP_EFFECT, lHelper.WorldIndex());
            // DWARF BoostStateMachine.cpp:346 `const float32_t lfBlend`, call list rw::math::fpu::Max<float>: the
            // fsel on the negated difference at 0x8229E578..0x8229E584 is Max(0.0f, 1.0f - intensity).
            const f32 lfBlend = rw::math::fpu::Max(0.0f, 1.0f - lCarState.mfExhaustPopIntensity);   // CarState +0x48 (`*(a4 + 72)`)
            SetBlendValue(lHelper, lfBlend);
            break;
        }

        case EffectsStateExhaustPop:             // 6
            mTime = 0.5f;                         // +0x08 (flt_82001DA0)
            break;

        default:
            CGS_FAIL_AT("Unknown state in BrnEffects::BoostStateMachine", CGS_ARTIST_UNITY_BOOSTSTATEMACHINE_CPP_FILE, 360);
            break;
    }
}

// =============================================================================
// OnDetermineNextState @ 0x82288230
//   The boost effects transition table. Returns the next EffectsState.
// =============================================================================
EffectsState BoostStateMachine::OnDetermineNextState(CarState& lCarState,
                                                     bool lbStateTimerExpired,
                                                     EffectsState leCurrentState,
                                                     RaceCarParticleEffectHelper& lHelper)
{
    // Early-out: once the car is fully drivable again after a crash, all boost
    // effects are forced off (asm: mpRaceCarState->mbFullyDrivableFromCrash @ +0x452).
    if (lHelper.RaceCarState()->mbFullyDrivableFromCrash)
    {
        return EffectsStateAllOff;
    }

    switch (leCurrentState)
    {
        case EffectsStateAllOff:                 // 0
            if (lCarState.mbIsBoosting)
            {
                return EffectsStateBoosting;
            }
            if (lCarState.mbExhaustPopThisFrame)   // +0x4C (`*(a2 + 76)`)
            {
                return EffectsStateExhaustPopRestart;
            }
            // Engine running, below the exhaust-pop speed cap, not jumping -> start the
            // exhaust smoke; otherwise stay put.
            if (lCarState.mbEngineRunning
                && lCarState.mfSpeedMPH < KF_EXHAUST_MAX_VEHICLE_SPEED
                && !lCarState.mbCrashing)   // +0x4D (`*(a2 + 77)`)
            {
                return EffectsStateExhaustSmokeOn;
            }
            return leCurrentState;

        case EffectsStateBoosting:               // 1
        {
            // Stay boosting while still boosting and (not jumping, or in one of the two
            // game modes where jumping keeps boost VFX: game mode 16 or 2).
            const bool lbKeepBoosting =
                (!lCarState.mbCrashing   // +0x4D (`*(a2 + 77)`)
                 || lHelper.CurrentGameMode() == 16
                 || lHelper.CurrentGameMode() == 2)
                && lCarState.mbIsBoosting;
            if (!lbKeepBoosting)
            {
                return EffectsStateBoostStopping;
            }

            // The boost-transition smoothstep maps the boost-transition progress to the
            // exhaust-smoke blend; the debug component can override the input range.
            f32 lfMin = KF_BOOST_TRANSITION_MIN_DEFAULT;
            f32 lfMax = KF_BOOST_TRANSITION_MAX_DEFAULT;
            const EffectsDebugComponent* lpDebug = lHelper.DebugComponent();
            if (lpDebug != NULL && lpDebug->IsBoostTransitionEditing())
            {
                lfMin = lpDebug->BoostTransitionMin();
                lfMax = lpDebug->BoostTransitionMax();
            }

            const rw::math::fpu::Vector3Template<f32> lvParams(lfMin,
                BrnParticleMath::ScalarMultiplyAdd(lfMax - lfMin, 0.5f, lfMin), lfMax);
            const rw::math::fpu::Vector2Template<f32> lvScale(0.0f, 1.0f);
            const f32 lfBlend = 1.0f - BrnEffects::Curves::SmoothStep::Evaluate(lvParams, lvScale,
                                                       lCarState.mfBoostAmount);   // CarState +0x3C (`v14 = *(a2 + 60)`)
            SetBlendValue(lHelper, lfBlend);
            return leCurrentState;
        }

        case EffectsStateExhaustSmokeOn:         // 2
        {
            if (lCarState.mbIsBoosting)
            {
                return EffectsStateBoosting;
            }
            if (lCarState.mbExhaustPopThisFrame)   // +0x4C (`*(a2 + 76)`)
            {
                return EffectsStateExhaustPopRestart;
            }
            // Over the speed cap, engine off, or jumping -> begin stopping the smoke.
            if (!(lCarState.mfSpeedMPH < KF_EXHAUST_MAX_VEHICLE_SPEED)
                || !lCarState.mbEngineRunning
                || lCarState.mbCrashing)   // +0x4D (`*(a2 + 77)`)
            {
                return EffectsStateExhaustSmokeStopping;
            }

            // Exhaust-smoke intensity = clamp(max(|linearVelocity|, per-wheel surface
            // speed) * KF_EXHAUST_SMOKE_SPEED_SCALE, 0, 1). The X360 inlines the vector
            // magnitude (vmsum3fp128 + rsqrt refine) and the running max via fsel.
            const BrnPhysics::Vehicle::RaceCarState& lCar = *lCarState.mpCarState;
            const Vector3& lvVel = lCar.mLinearVelocity;
            const __vector4 lvV = __lvx(&lvVel, 0);
            const __vector4 lvLengthSquared = __vmsum3fp(lvV, lvV);
            const __vector4 lvZero = XMVectorZero();
            const __vector4 lvOne = XMVectorReplicate(1.0f);
            const __vector4 lvHalf = XMVectorReplicate(0.5f);
            __vector4 lvEstimate = __vrsqrtefp(lvLengthSquared);
            for (u32 luStep = 0; luStep < 2; ++luStep)
            {
                const __vector4 lvSquare = __vmulfp(lvEstimate, lvEstimate);
                const __vector4 lvHalfEstimate = __vmulfp(lvEstimate, lvHalf);
                const __vector4 lvError = __vnmsubfp(lvLengthSquared, lvSquare, lvOne);
                lvEstimate = __vmaddfp(lvHalfEstimate, lvError, lvEstimate);
            }
            f32 lfMax = __vsel(__vmulfp(lvLengthSquared, lvEstimate), lvZero,
                               __vcmpeqfp(lvZero, lvLengthSquared)).x;
            for (int liWheel = 0; liWheel < 4; ++liWheel)
            {
                const f32 lfWheelSurfaceSpeed =
                    lCar.maWheels[liWheel].mfRadiansPerSecond * lCar.maWheels[liWheel].mfRadius;
                // Scalar fsubs/fsel: unordered differences select the wheel operand.
                const f32 lfDifference = lfMax - lfWheelSurfaceSpeed;
                lfMax = lfDifference >= 0.0f ? lfMax : lfWheelSurfaceSpeed;
            }

            f32 lfIntensity = lfMax * KF_EXHAUST_SMOKE_SPEED_SCALE;
            lfIntensity = -lfIntensity >= 0.0f ? 0.0f : lfIntensity;
            lfIntensity = 1.0f - lfIntensity >= 0.0f ? lfIntensity : 1.0f;
            mfExhaustSmokeBlend = lfIntensity;   // +0x20
            SetBlendValue(lHelper, lfIntensity);
            return leCurrentState;
        }

        case EffectsStateExhaustSmokeStopping:   // 3
            if (lCarState.mbIsBoosting)
            {
                return EffectsStateBoosting;
            }
            if (lCarState.mbExhaustPopThisFrame)   // +0x4C (`*(a2 + 76)`)
            {
                return EffectsStateExhaustPopRestart;
            }
            // Fade the smoke out; once fully blended (>= 1.0) the effects are all off.
            mfExhaustSmokeBlend += lCarState.GetDt();   // `*(a1+32) = *(a2+16) + *(a1+32)` == CarState +0x10
            SetBlendValue(lHelper, mfExhaustSmokeBlend);
            if (mfExhaustSmokeBlend < 1.0f)
            {
                return leCurrentState;
            }
            return EffectsStateAllOff;

        case EffectsStateBoostStopping:          // 4
            if (lCarState.mbIsBoosting)
            {
                return EffectsStateBoosting;
            }
            // Otherwise: timer-expired -> AllOff, else stay.
            return lbStateTimerExpired ? EffectsStateAllOff : leCurrentState;

        case EffectsStateExhaustPopRestart:      // 5
            return EffectsStateExhaustPop;

        case EffectsStateExhaustPop:             // 6
            if (lCarState.mbIsBoosting)
            {
                return EffectsStateBoosting;
            }
            if (lCarState.mbExhaustPopThisFrame)   // +0x4C (`*(a2 + 76)`)
            {
                return EffectsStateExhaustPopRestart;
            }
            // (the EffectsStateBoostStopping fall-through): timer -> AllOff, else stay.
            return lbStateTimerExpired ? EffectsStateAllOff : leCurrentState;

        default:
            CGS_FAIL_AT("Unknown state", CGS_ARTIST_UNITY_BOOSTSTATEMACHINE_CPP_FILE, 281);
            return leCurrentState;
    }
}

// DWARF TaggedEffect::AddTag: a tag slot drops the effect it still held.
inline void BoostStateMachine::TaggedEffect::AddTag(ParticleEffectHelper& lEffectHelper, const BrnPhysics::Deformation::LocatorPointSpec& lTagPoint)
{
    BrnParticle::LionEffect* lpLionEffect = lEffectHelper.ParticleModule().GetLionEffect(muHandle);
    if (lpLionEffect != NULL)
    {
        lEffectHelper.ParticleModule().StopLionEffect(lpLionEffect);
    }
    muHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
}

// DWARF BoostStateMachine.cpp:60. Inlined in ActiveRaceCarData::ExtractTags (0x8229B75C..0x8229B7C4).
void BoostStateMachine::AddTag(ParticleEffectHelper& lEffectHelper, const BrnPhysics::Deformation::LocatorPointSpec& lTagPoint)
{
    mEffects[muNumBoostTags].AddTag(lEffectHelper, lTagPoint);
    ++muNumBoostTags;
}

// =============================================================================
// OnTick @ 0x82298BE0
//   Per frame: refresh the boost-effect world transforms from the car's boost
//   locators (or stop the effects with no live locator), and round-trip the boost
//   locators through the replay effects serialiser while recording / playing.
// =============================================================================
void BoostStateMachine::OnTick(CarState& lCarState, RaceCarParticleEffectHelper& lEffectHelper)
{
    const EffectsDebugComponent* lpDebugComponent = lEffectHelper.DebugComponent();
    if (lpDebugComponent != NULL && lpDebugComponent->IsForceStateBlend())
    {
        const f32 lValue = lpDebugComponent->ForceStateBlendValue();
        SetBlendValue(lEffectHelper, lValue);
    }
    else if (lEffectHelper.VehicleLocators() == NULL && !lCarState.mpEffectsSerialiser->IsPlaying())
    {
        return;
    }

    // One bit and one world transform per boost effect. A replay supplies both; otherwise they come from the vehicle's four boost tag
    // points (types 0x29..0x2C, 0x82298D10..0x82298F1C), as many of them as the car has tags for.
    u8 luActiveMask = 0;
    Matrix44Affine laBoostTransforms[4];

    if (lCarState.mpEffectsSerialiser->IsPlaying())
    {
        lCarState.mpEffectsSerialiser->GetStaticLayout()->GetBoostLocators(lCarState.muRaceCarIndex, luActiveMask, laBoostTransforms);
    }
    else
    {
        const BrnPhysics::Deformation::VehicleLocatorData* lpData = lEffectHelper.VehicleLocators()->mpLocatorData;
        const Matrix44Affine lRaceCarTransform = lEffectHelper.RaceCarState()->mTransform;

        const s32 liNumLocators = lpData->miNumGenericLocators;
        for (s32 lnLocatorLoop = 0; lnLocatorLoop < liNumLocators; ++lnLocatorLoop)
        {
            if (lpData->maGenericLocatorTypes[lnLocatorLoop] == BrnPhysics::Deformation::E_TAGPOINT_FXBOOSTPOINT1 && muNumBoostTags > 0)
            {
                laBoostTransforms[0] = lpData->maGenericLocators[lnLocatorLoop] * lRaceCarTransform;
                luActiveMask |= 1;
            }
            if (lpData->maGenericLocatorTypes[lnLocatorLoop] == BrnPhysics::Deformation::E_TAGPOINT_FXBOOSTPOINT2 && muNumBoostTags > 1)
            {
                laBoostTransforms[1] = lpData->maGenericLocators[lnLocatorLoop] * lRaceCarTransform;
                luActiveMask |= 2;
            }
            if (lpData->maGenericLocatorTypes[lnLocatorLoop] == BrnPhysics::Deformation::E_TAGPOINT_FXBOOSTPOINT3 && muNumBoostTags > 2)
            {
                laBoostTransforms[2] = lpData->maGenericLocators[lnLocatorLoop] * lRaceCarTransform;
                luActiveMask |= 4;
            }
            if (lpData->maGenericLocatorTypes[lnLocatorLoop] == BrnPhysics::Deformation::E_TAGPOINT_FXBOOSTPOINT4 && muNumBoostTags > 3)
            {
                laBoostTransforms[3] = lpData->maGenericLocators[lnLocatorLoop] * lRaceCarTransform;
                luActiveMask |= 8;
            }
        }
    }

    if (luActiveMask & 1)
    {
        lEffectHelper.SetEffectTransform(mEffects[0].muHandle, laBoostTransforms[0]);
    }
    else
    {
        lEffectHelper.StopEffect(mEffects[0].muHandle);
    }
    if (luActiveMask & 2)
    {
        lEffectHelper.SetEffectTransform(mEffects[1].muHandle, laBoostTransforms[1]);
    }
    else
    {
        lEffectHelper.StopEffect(mEffects[1].muHandle);
    }
    if (luActiveMask & 4)
    {
        lEffectHelper.SetEffectTransform(mEffects[2].muHandle, laBoostTransforms[2]);
    }
    else
    {
        lEffectHelper.StopEffect(mEffects[2].muHandle);
    }
    if (luActiveMask & 8)
    {
        lEffectHelper.SetEffectTransform(mEffects[3].muHandle, laBoostTransforms[3]);
    }
    else
    {
        lEffectHelper.StopEffect(mEffects[3].muHandle);
    }

    if (lCarState.mpEffectsSerialiser->IsRecording())
    {
        lCarState.mpEffectsSerialiser->GetStaticLayout()->SetBoostLocators(lCarState.muRaceCarIndex, luActiveMask, laBoostTransforms);
    }
}

} // namespace BrnEffects
