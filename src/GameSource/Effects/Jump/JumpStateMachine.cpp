// =============================================================================
// GameSource/Effects/Jump/JumpStateMachine.cpp  (X360 ARTIST)
//
// BrnEffects::JumpStateMachine -- the per-race-car effects state machine that drives
// the jump vapour trail and the landing dust / spark / debris effects. Reconstructed
// for SEMANTIC PARITY from the ARTIST X360 pseudocode + asm:
//
//   OnDetermineNextState @ 0x8229B9F8   OnChangeState  @ 0x82299510
//   SetVapourBlend       @ 0x82288A58   OnTick         -- no export (empty base slot)
//   FireWheelSparks      @ 0x82299670   FireWheelDebris
//
// The machine is ticked once per active car per frame: EffectsModule.cpp:1835 ->
// ActiveRaceCarData::Tick -> EffectsStateMachine::Tick (EffectsStateMachine.cpp:49),
// which calls OnDetermineNextState, then OnChangeState on any transition.
//
// The states this machine uses (EffectsStateMachine.h):
//   AllOff(0) -> Jumping(7) -> JumpingMovingDown(9) -> Landed(10) ->
//   FiringSparks(11) -> LandedWaiting(12) -> JumpingFinishing(13) -> AllOff(0)
// (LandedWaiting re-arms straight back to Jumping while CarState::mbJumping is set.)
//
// SetVapourBlend @ 0x82288A58
//   Compute and apply the jump-vapour LION effect's state blend. The car's linear
//   velocity direction and world Z axis, its upward speed and the debug "Jumping"
//   menu's vapour delay/ramp times drive two smoothstep ramps that are multiplied
//   together; the product is written to the vapour effect handle-run held in the
//   ActiveRaceCarData (mJumpEffectHandle). Reconstructed store-for-store from the
//   ARTIST X360 asm; SmoothStep call convention + Vector3/Vector2 brace-init mirror
//   the committed BoostStateMachine sibling.
//
//   Gates (all must hold or the blend stays 0):
//     speed = |mLinearVelocity| > 20.0                       (fast enough)
//     mLinearVelocity.y >= 0.0                           (horizontal or rising)
//     dot(normalize(mLinearVelocity), mTransform.zAxis) > 0  (facing into the jump)
//   Then blend = SmoothStep(dir) * SmoothStep(time); the debug "Force State Blend"
//   override replaces the computed blend when enabled.
// =============================================================================

#include "GameSource/Effects/Jump/JumpStateMachine.h"
#include "GameSource/Effects/EffectsModule.h"                 // BrnEffects::CarState, EffectsModule::ParticleModule()
#include "GameSource/Effects/ActiveRaceCarData.h"             // mJumpEffectHandle / maJumpLandingWheelEffectHandles
#include "GameSource/Effects/ParticleEffectHelper.h"          // RaceCarParticleEffectHelper
#include "GameSource/Effects/Particles/ParticleModule.h"      // BrnParticle::ParticleModule, LionEffect
#include "GameSource/Effects/Particles/BrnParticleDescription.h"  // ParticleDescription::HashString
#include "GameSource/Effects/BrnEffectsDebugComponent.h"      // EffectsDebugComponent / EffectsDebugJumping
#include "GameSource/Effects/Curves.h"                        // BrnEffects::Curves::SmoothStep
#include "GameSource/Effects/BrnEffectsUtils.h"               // Utils::Vector3Randomiser (FireWheelDebris)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"  // BrnPhysics::Vehicle::RaceCarState / WheelLite
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"            // CGS_ASSERT
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"    // rw::math::vpu::VecFloat (RandomVecFloat's splat)
#include <cmath>
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Jump/JumpStateMachine.cpp"

// The three LION effect paths, read out of the ARTIST image at the pointer table 0x82CDAE58 / 0x82CDAE5C /
// 0x82CDAE60 (.data, consecutive words in this order).
//
//   VAPOUR         -- 0x82CDAE58, started on entry to Jumping.
//   LANDING_DUST   -- 0x82CDAE5C, the junkyard-VFX landing burst.
//   LANDING_DUST_L -- 0x82CDAE60, the ordinary in-world landing burst.
// The selector between the last two is ParticleModule::mbIsInJunkyard.
// DWARF JumpStateMachine.cpp:21 / :22 / :23 print them in the global namespace (the `namespace ::` block) as
// EFFECT_JUMP_VAPOUR / EFFECT_LANDING_IN_JUNKYARD / EFFECT_JUMP_WHEEL_LANDING, `const char *` (the pointer is not const),
// with no `extern`: internal linkage, spelled `static` here. ARTIST reloads each from its .data slot at every use
// (OnChangeState 0x822995CC `lwz r30,-0x51a8(r10)`) and reaches two of them from one anchor in OnDetermineNextState
// (`addi r16,r11,-0x51a0` then `lwz r29,-4(r16)` / `lwz r29,0(r16)`, 0x8229BB98..0x8229BBD0). In an anonymous
// namespace inside BrnEffects the XDK anchors each pointer on its own symbol.
static const char* EFFECT_JUMP_VAPOUR =
    "gamedb://burnout5/Burnout/Effects/Cam_VaportrailF.lef.BurnoutFXLionEffectFile?ID=376725";
static const char* EFFECT_LANDING_IN_JUNKYARD =
    "gamedb://burnout5/Burnout/Effects/Cam_DustImpact.lef.BurnoutFXLionEffectFile?ID=382185";
static const char* EFFECT_JUMP_WHEEL_LANDING =
    "gamedb://burnout5/Burnout/Effects/Cam_DustImpactL.lef.BurnoutFXLionEffectFile?ID=614063";

// The speed ramp the burst count rides, and the count it maps onto. Below the low
// speed the ramp is negative and the whole burst is skipped. DWARF JumpStateMachine.cpp:25..:28: not
// const, so ARTIST reads them from .data (0x82CDAE64 / 0x82CDAE68 / 0x82CDAE6C / 0x82CDAE70, 0x82293A30..0x82293AD0).
static f32 KF_JUMP_DEBRIS_MIN_RACECAR_VELOCITY            = 17.877777099609375f;
static f32 KF_JUMP_DEBRIS_MAX_RACECAR_VELOCITY            = 53.63333511352539f;
static f32 KF_JUMP_DEBRIS_NUM_TO_SPAWN_AT_MIN_VELOCITY    = 20.0f;
static f32 KF_JUMP_DEBRIS_NUM_TO_SPAWN_AT_MAX_VELOCITY    = 40.0f;

namespace BrnEffects
{

// =============================================================================
// File-scope rodata recovered from the X360 build.
// =============================================================================

namespace
{
    // ---- OnDetermineNextState / OnChangeState literals ----
    // The squared landing speed above which the per-wheel dust effects are started
    // (flt_82013AF8 == 196.0, i.e. |mLinearVelocity| > 14 m/s). The X360 compares the
    // vmsum3fp128 self-dot against it directly, so the compare stays in the squared domain.

    // The accumulated fade time (seconds spent falling) above which the landing debris
    // burst fires (flt_82001C98 == 1.0).

    // The LandedWaiting dwell before the machine finishes the jump (flt_8200DD24 == 3.0).

    // The two ejection-cone bound PAIRS, lerped between by one shared draw: INF_MIN / SUP_MIN is the
    // pair used at interpolant 0 (narrow), INF_MAX / SUP_MAX at 1 (wide). Lateral spread widens from +-3 to +-7
    // and the upward component from [1, 4] to [1, 6]. DWARF JumpStateMachine.cpp:29..:32 names them
    // K_JUMP_DEBRIS_VELOCITY_INF_MIN / SUP_MIN / INF_MAX / SUP_MAX (the ledger registers these initializers under the
    // names below); _cinit slots 0x82CD02F4..0x82CD0300.
    Vector3 KV_DEBRIS_CONE_MIN_NARROW(-3.0f, 1.0f, -3.0f);
    Vector3 KV_DEBRIS_CONE_MAX_NARROW(3.0f, 4.0f, 3.0f);
    Vector3 KV_DEBRIS_CONE_MIN_WIDE(-7.0f, 1.0f, -7.0f);
    Vector3 KV_DEBRIS_CONE_MAX_WIDE(7.0f, 6.0f, 7.0f);

    // How much of the car's surface-tangential velocity a piece inherits: a draw in [0.8, 1.1] (DWARF :33 / :34,
    // _cinit slots 0x82CD0304 / 0x82CD0308: thunks 0x82C4AAA8 / 0x82C4AAD0, splats of 0x8200DD44 / 0x82004A1C).
    VecFloat K_JUMP_DEBRIS_MIN_INHERITED_VELOCITY(0.800000011920929f);
    VecFloat K_JUMP_DEBRIS_MAX_INHERITED_VELOCITY(1.100000023841858f);
}

// @ 0x82288A58
void JumpStateMachine::SetVapourBlend(f32 lTime,
                                      RaceCarParticleEffectHelper& lEffectHelper) const
{
    f32 lVapourDelayTime;
    f32 lVapourRampTime;
    const EffectsDebugJumping& params = lEffectHelper.DebugComponent()->JumpParams();
    lVapourDelayTime = params.VapourStartDelay();
    lVapourRampTime = params.VapourRampEndTime();

    Vector3 lvMotionDir;
    f32 lAmount = 0.0f;
    Vector3 lvVelocity = lEffectHelper.RaceCarState()->mLinearVelocity;
    VecFloat lvfSpeed = NormalizeReturnMagnitude(lvVelocity, lvMotionDir);

    if (lvfSpeed.GetFloat() > 20.0f /* 0x820054CC */ && lvVelocity.Y() >= 0.0f)
    {
        Vector3 lFacingDir = lEffectHelper.RaceCarState()->mTransform.GetZ();
        f32 lAngle = Dot(lvMotionDir, lFacingDir);
        if (lAngle > 0.0f)
        {
            // The time over [delay, ramp end] up to a half, then the alignment over [0.707, 1.0]: DWARF lists the two-point Evaluate
            // (:63) for both, whose middle 0.8535 is folded at 0x82288BC0. The PS3 also takes the time first (fmuls at cpp:455).
            // Literals: 0x82011C14, 0x82001C98, 0x82001DA0; 0x82011C10 is the folded middle.
            // The second result goes back into lAngle: the PS3's variable locations keep lAngle in the register of that result (0xF13E8, 0xF14D8, 0xF153C).
            lAmount = Curves::SmoothStep::Evaluate(Curves::SmoothStep::Vector2(lVapourDelayTime, lVapourRampTime),
                                                   Curves::SmoothStep::Vector2(0.0f, 0.5f), lTime);
            lAngle = Curves::SmoothStep::Evaluate(Curves::SmoothStep::Vector2(0.707f, 1.0f),
                                                  Curves::SmoothStep::Vector2(0.0f, 1.0f), lAngle);
            lAmount *= lAngle;
        }
    }

    lEffectHelper.SetDevStateBlend(&lEffectHelper.RaceCarData().mJumpEffectHandle, 1, lAmount);
}

// =============================================================================
// FireWheelSparks @ 0x82299670 (DWARF JumpStateMachine.cpp:308) -- THE LANDING SPARKS.
// FX-CRASHVFX 2026-09-25 (C2): parked until now on EffectsModule::FireJumpSparks, which had
// no body; both are bodied. In the asm's order:
//   gate     both REAR wheels on the ground -- CarState +0x40 -> maWheels[2] (+0xE0) and
//            maWheels[3] (+0x150), mRoadContact.mbIsOnGround (+0x28), `beq` out on either
//            (0x82299690..0x822996B0)
//   ground   the ActiveRaceCarData's ground height (helper +4, `lfs f31, 0x138(r10)`)
//   lerps    TWO RandomVecFloat() draws on the effects ring (helper +8 -> +0x2C3C0), each the
//            vector slot ((cursor + 3) & 4) and one LCG step: A = t1 * 0.5 (`vmulfp128`),
//            B = 0.5 * t2 + 0.5 (`vmaddcfp128 v125 = v0 * v125 + v0`) -- one point on each
//            half of the rear axle
//   points   posA = A * (p3 - p2) + p2 and normalA likewise (`vsubfp`, then ONE `vmaddcfp128`
//            per lane, 0x822997F4 / 0x822997F8); posB = (p3 - p2) * B + p2 and normalB
//            likewise (0x82299820 / 0x82299824) -- all four lanes
//   calls    EffectsModule::FireJumpSparks(dt, time, posA, normalA, the helper's race-car
//            state, ground, wheel 2's tag), then (..., posB, normalB, ..., wheel 3's tag)
// =============================================================================
void JumpStateMachine::FireWheelSparks(CarState& lCarState,
                                       RaceCarParticleEffectHelper& lEffectHelper) const
{
    const BrnPhysics::Vehicle::WheelLite& lRearLeftWheel  = lCarState.mpCarState->maWheels[2];
    const BrnPhysics::Vehicle::WheelLite& lRearRightWheel = lCarState.mpCarState->maWheels[3];
    if (lRearLeftWheel.mRoadContact.mbIsOnGround && lRearRightWheel.mRoadContact.mbIsOnGround)
    {
        const ActiveRaceCarData& lRaceCarData = lEffectHelper.RaceCarData();
        const f32 lfGroundHeight = lRaceCarData.GetGroundPositionY();
        CgsNumeric::Random& lRandom = lEffectHelper.EffectsModule().RandomNumberGenerator();

        const VecFloat lSparksLerpA = lRandom.RandomVecFloat() * rw::math::vpu::GetVecFloat_Half();
        const VecFloat lSparksLerpB = rw::math::vpu::GetVecFloat_Half() + lRandom.RandomVecFloat() * rw::math::vpu::GetVecFloat_Half();

        const Vector3 lSparksSpawnPosA = Lerp(lRearLeftWheel.mRoadContact.mPosition, lRearRightWheel.mRoadContact.mPosition, lSparksLerpA);
        const Vector3 lSparksSpawnPosB = Lerp(lRearLeftWheel.mRoadContact.mPosition, lRearRightWheel.mRoadContact.mPosition, lSparksLerpB);
        const Vector3 lSparksSpawnNormalA = Lerp(lRearLeftWheel.mRoadContact.mNormal, lRearRightWheel.mRoadContact.mNormal, lSparksLerpA);
        const Vector3 lSparksSpawnNormalB = Lerp(lRearLeftWheel.mRoadContact.mNormal, lRearRightWheel.mRoadContact.mNormal, lSparksLerpB);

        lEffectHelper.EffectsModule().FireJumpSparks(lCarState.mEffectsModuleParams.mDt, lCarState.mEffectsModuleParams.mTime, lSparksSpawnPosA,
                                                         lSparksSpawnNormalA, lEffectHelper.RaceCarState(), lfGroundHeight,
                                                         lRearLeftWheel.mRoadContact.mCollisionTag);
        lEffectHelper.EffectsModule().FireJumpSparks(lCarState.mEffectsModuleParams.mDt, lCarState.mEffectsModuleParams.mTime, lSparksSpawnPosB,
                                                         lSparksSpawnNormalB, lEffectHelper.RaceCarState(), lfGroundHeight,
                                                         lRearRightWheel.mRoadContact.mCollisionTag);
    }
}

// =============================================================================
// FireWheelDebris
//
// The landing debris burst: a spray of dark debris thrown off the line between the two
// REAR wheel contact patches, sized and counted by how fast the car is travelling.
//
// SPEED -> BURST COUNT. |mLinearVelocity| is mapped onto [0, 1] across
// KF_JUMP_DEBRIS_MIN_RACECAR_VELOCITY .. KF_JUMP_DEBRIS_MAX_RACECAR_VELOCITY; below the low end the ramp goes negative
// and the whole function returns. One scalar ring draw scales that ramp, the product is
// clamped at 1, and the count is the truncated KF_JUMP_DEBRIS_NUM_TO_SPAWN_AT_MIN_VELOCITY + t * (MAX - MIN).
//
// THE SPAWN SEGMENT is the two rear wheels' road-contact points, each lifted along the
// car's world up axis (mTransform.yAxis) by that wheel's radius; each burst picks a
// point on it with one ring draw. The mean of the two contact NORMALS is the surface the
// inherited velocity is flattened against: the car's velocity minus its component along
// that mean, scaled by a draw in [0.8, 1.1].
//
// THE EJECTION VELOCITY is Vector3Randomiser::RandomiseXYZ over a cone whose two bounds
// are themselves lerped (by ONE shared draw, hence DrawInterpolant) between a narrow and
// a wide pair -- so a single burst is either tight or broad, never mixed.
//
// THE ROTATION AXIS is a uniform point on the unit sphere by Marsaglia rejection: draw
// u, v in [-1, 1) until u*u + v*v < 1, then (2*u*s, 2*v*s, 2*(u*u+v*v) - 1) with
// s = sqrt(1 - u*u - v*v).
//
// The six burst-shape vectors are dynamically-initialised .bss splats (a literal read of
// their addresses returns zero by definition); each was recovered through its CRT init
// startup initialiser, which was located and disassembled to read the values off.
// =============================================================================
void JumpStateMachine::FireWheelDebris(CarState& lCarState,
                                       RaceCarParticleEffectHelper& lEffectHelper) const
{
    const BrnPhysics::Vehicle::WheelLite& lRearLeftWheel  = lCarState.mpCarState->maWheels[2];
    const BrnPhysics::Vehicle::WheelLite& lRearRightWheel = lCarState.mpCarState->maWheels[3];
    const BrnPhysics::Vehicle::RaceCarState* const lpRaceCarState = lEffectHelper.RaceCarState();
    CgsNumeric::Random& lRandom = lEffectHelper.EffectsModule().RandomNumberGenerator();

    const f32 lfRaceCarVelocity = Magnitude(lpRaceCarState->mLinearVelocity);
    const f32 lfBlend = (1.0f / (KF_JUMP_DEBRIS_MAX_RACECAR_VELOCITY - KF_JUMP_DEBRIS_MIN_RACECAR_VELOCITY))
                      * (lfRaceCarVelocity - KF_JUMP_DEBRIS_MIN_RACECAR_VELOCITY);
    if (lfBlend < 0.0f)
        return;

    const f32 lfLerp = rw::math::fpu::Min(lRandom.RandomFloat() * lfBlend, 1.0f);
    const f32 lfNumToSpawn = rw::math::fpu::Lerp(KF_JUMP_DEBRIS_NUM_TO_SPAWN_AT_MIN_VELOCITY, KF_JUMP_DEBRIS_NUM_TO_SPAWN_AT_MAX_VELOCITY, lfLerp);
    const u32 luNumToSpawn = static_cast<u32>(lfNumToSpawn);

    Utils::Vector3Randomiser lPosRandomiser;
    Utils::Vector3Randomiser lVelocityRandomiser;
    Utils::Vector3Randomiser lInheritedVelocityRandomiser;

    lPosRandomiser.Prepare(lRearLeftWheel.mRoadContact.mPosition + lpRaceCarState->mTransform.GetY() * VecFloat(lRearLeftWheel.mfRadius),
                           lRearRightWheel.mRoadContact.mPosition + lpRaceCarState->mTransform.GetY() * VecFloat(lRearRightWheel.mfRadius));
    const VecFloat lVelocityLerp = lRandom.RandomVecFloat();
    lVelocityRandomiser.Prepare(Lerp(KV_DEBRIS_CONE_MIN_NARROW, KV_DEBRIS_CONE_MIN_WIDE, lVelocityLerp),
                                Lerp(KV_DEBRIS_CONE_MAX_NARROW, KV_DEBRIS_CONE_MAX_WIDE, lVelocityLerp));
    const Vector3 lNormal = (lRearLeftWheel.mRoadContact.mNormal + lRearRightWheel.mRoadContact.mNormal) * rw::math::vpu::GetVecFloat_Half();
    const Vector3 lRaceCarVelocityAlongGround = lpRaceCarState->mLinearVelocity - lNormal * Dot(lpRaceCarState->mLinearVelocity, lNormal);
    lInheritedVelocityRandomiser.Prepare(lRaceCarVelocityAlongGround * K_JUMP_DEBRIS_MIN_INHERITED_VELOCITY,
                                         lRaceCarVelocityAlongGround * K_JUMP_DEBRIS_MAX_INHERITED_VELOCITY);

    const Vector4 lColour = rw::math::vpu::GetVector4_One();

    for (u32 luCount = 0; luCount < luNumToSpawn; ++luCount)
    {
        const Vector3 lDebrisPos = lPosRandomiser.RandomInterpolate(lRandom);
        const Vector3 lSpawnVelocity = lVelocityRandomiser.RandomiseXYZ(lRandom);
        const Vector3 lInheritedVelocity = lInheritedVelocityRandomiser.RandomInterpolate(lRandom);
        const Vector3 lDebrisVelocity = lSpawnVelocity + lInheritedVelocity;
        const Vector3 lRotationAxis = lRandom.RandomUnitVector();
        const f32 lfSizeRandom = lRandom.RandomFloat();
        const f32 lfSize = rw::math::fpu::Lerp(0.04f, 0.1f, lfSizeRandom * lfSizeRandom);   // 0x82009B88, range 0x82013270

        lEffectHelper.ParticleModule().SpawnDebris(lDebrisPos, lDebrisVelocity, BrnParticle::Native::eDebrisArray_Dark,
                                                   lRotationAxis, lfSize, lCarState.mEffectsModuleParams.mTime, lColour);
    }
}

// =============================================================================
// OnDetermineNextState @ 0x8229B9F8
//   The jump-effects transition table. Returns the next EffectsState; returning the
//   current state is the console's own "no transition" value (the base Tick's
//   `leNextState != mState` test then does nothing).
// =============================================================================
EffectsState JumpStateMachine::OnDetermineNextState(CarState& lCarState,
                                                    bool lTimeSignal,
                                                    EffectsState lCurrentState,
                                                    RaceCarParticleEffectHelper& lEffectHelper)
{
    // 0x8229BA18 / 0x8229BA24 -- the two unconditional kills, before the switch.
    // A crashing car (CarState +0x4D) or a hidden car (RaceCarState +0x452) drops the
    // whole machine straight to AllOff, whose entry action stops every jump effect.
    EffectsState lNextState = lCurrentState;   // DWARF :49, ahead of the test at :52 (ARTIST 0x8229BA08 `stw r6,0x50(r1)`)

    if (lCarState.mbCrashing || lEffectHelper.RaceCarState()->mbIsHidden)
    {
        return EffectsStateAllOff;
    }

    switch (lCurrentState)
    {
        case EffectsStateAllOff:                 // 0
            // Arm on the physics jump flag; clear the per-wheel landing latches first.
            if (lCarState.mbJumping)             // CarState +0x4E
            {
                mbWheelsOnGround[0] = false;   // this +0x10 (PS3 line table :67 .. :70, one statement per wheel)
                mbWheelsOnGround[1] = false;
                mbWheelsOnGround[2] = false;
                mbWheelsOnGround[3] = false;
                lNextState = EffectsStateJumping;
            }
            break;

        case EffectsStateJumping:                // 7
            // A pure entry state: the vapour effect is started by OnChangeState, and the
            // machine falls through to the "moving down" state on the very next tick.
            lNextState = EffectsStateJumpingMovingDown;
            break;

        case EffectsStateJumpingMovingDown:      // 9
            // Accumulate airborne time and drive the vapour trail's state blend from it.
            mFadeTime += lCarState.mEffectsModuleParams.mDt;      // this +0x0C += CarState +0x10 (mDt)
            SetVapourBlend(mFadeTime, lEffectHelper);
            if (!lCarState.mbJumping)
            {
                lNextState = EffectsStateLanded;
            }
            break;

        case EffectsStateLanded:                 // 10
        {
            // DWARF JumpStateMachine.cpp:94 / :99 / :102 (locals in this order).
            bool lbAtLeastOneWheelLanded = false;

            // The vapour trail ends the moment the car is back on the deck (:96).
            lEffectHelper.StopEffect(lEffectHelper.RaceCarData().mJumpEffectHandle);

            // ParticleModule +0x23136. In the junkyard the landing burst uses the full
            // dust effect and the car's own orientation; in the world it uses the lite
            // effect and a basis built from the wheel's contact.
            bool lbIsInJunkyard = lEffectHelper.ParticleModule().IsInJunkyard();

            // Landing speed gate, kept in the squared domain exactly as the console
            // (vmsum3fp128 self-dot of mLinearVelocity vs 196.0): DWARF's call list names
            // rw::math::vpu::MagnitudeSquared (:102).
            bool lbMovingFastEnough = (static_cast<f32>(MagnitudeSquared(lCarState.mpCarState->mLinearVelocity)) > 196.0f);

            if (lbMovingFastEnough || lbIsInJunkyard)
            {
                for (int liWheel = 0; liWheel < static_cast<int>(ActiveRaceCarData::KU_NUM_WHEELS); ++liWheel)
                {
                    const BrnPhysics::Vehicle::WheelLite& lWheel = lCarState.mpCarState->maWheels[liWheel];
                    if (lWheel.mRoadContact.mbIsOnGround)   // wheel +0x28
                    {
                        const char* lpcEffectToUse;
                        if (lbIsInJunkyard)
                        {
                            lpcEffectToUse = EFFECT_LANDING_IN_JUNKYARD;
                        }
                        else
                        {
                            lpcEffectToUse = EFFECT_JUMP_WHEEL_LANDING;
                        }

                        lEffectHelper.StartEffect(lpcEffectToUse, lEffectHelper.RaceCarData().maJumpLandingWheelEffectHandles[liWheel],
                                            lEffectHelper.WorldIndex());

                        // The console resolves the freshly-stored handle through the EFFECTS
                        // MODULE's own particle module (helper +0x08, member +0xA80), not
                        // through the helper's module reference -- transcribed as written.
                        BrnParticle::LionEffect* const lpLionEffect = lEffectHelper.EffectsModule().ParticleModule().GetLionEffect(
                            lEffectHelper.RaceCarData().maJumpLandingWheelEffectHandles[liWheel]);

                        if (lpLionEffect != 0)
                        {
                            // DWARF :140 .. :160. The world arm (:143..:154) comes first in the source and the junkyard arm
                            // (:160) after it: ARTIST falls through into the world arm's vector code (0x8229BC30 `bne` to
                            // the junkyard code at 0x8229BCE4).
                            if (!lbIsInJunkyard)
                            {
                                // The effect gets the wheel's velocity projected onto the contact plane as an
                                // override, and a basis built from the road normal and that velocity.
                                const Vector3 lWheelVelocity = lWheel.mVelocity;              // wheel +0x30
                                const Vector3 lSurfaceNormal = lWheel.mRoadContact.mNormal;   // wheel +0x10
                                const Vector3 lConstrainedVelocity = lWheelVelocity - lSurfaceNormal * Dot(lSurfaceNormal, lWheelVelocity);
                                lpLionEffect->SetVelocity(lConstrainedVelocity);
                                const Vector3 lYAxis = lSurfaceNormal;
                                const Vector3 lZAxis = Normalize(lConstrainedVelocity);
                                const Vector3 lXAxis = Cross(lYAxis, lZAxis);
                                const Matrix44Affine lTransform(lXAxis, lYAxis, lZAxis, lWheel.mRoadContact.mPosition);
                                lpLionEffect->SetTransform(lTransform);
                            }
                            else
                            {
                                // Junkyard arm: the effect wears the car's orientation, planted at the wheel's contact point.
                                Matrix44Affine lTransform = lCarState.mpCarState->mTransform;
                                lTransform.SetW(lWheel.mRoadContact.mPosition);   // DWARF matrix44affine.h:98, in the call list
                                lpLionEffect->SetTransform(lTransform);
                            }
                        }

                        mbWheelsOnGround[liWheel] = true;
                        lbAtLeastOneWheelLanded = true;
                    }
                }

                if (lbAtLeastOneWheelLanded)
                {
                    FireWheelSparks(lCarState, lEffectHelper);
                }
            }

            // A long fall earns a debris burst, once, then the fall clock is reset.
            if (mFadeTime > 1.0f)
            {
                FireWheelDebris(lCarState, lEffectHelper);
                mFadeTime = 0.0f;
            }

            // Move on once every wheel has touched down -- or immediately when the landing
            // was slow, because the speed gate above never armed and no wheel latch will
            // ever be set (this is the junkyard-only path out of Landed).
            if ((mbWheelsOnGround[0] && mbWheelsOnGround[1]
                 && mbWheelsOnGround[2] && mbWheelsOnGround[3])
                || !lbMovingFastEnough)
            {
                lNextState = EffectsStateFiringSparks;
            }
            break;
        }

        case EffectsStateFiringSparks:           // 11
            // Keep spraying sparks for as long as the debug "Landing Sparks Time" timer
            // (seeded by OnChangeState) runs.
            FireWheelSparks(lCarState, lEffectHelper);
            if (lTimeSignal)
            {
                lNextState = EffectsStateLandedWaiting;
            }
            break;

        case EffectsStateLandedWaiting:          // 12
            // A new jump inside the dwell re-arms the machine immediately (the console
            // compares the CarState +0x4E byte against 1, ARTIST 0x8229BE0C `cmplwi cr6,r11,1` and the PS3 body's
            // `cmpwi cr7,r0,1` at 0x10D2F0, where the other two tests of the byte, :60 and :85, compare with 0);
            // otherwise the 3 s dwell ends the jump.
            if (lCarState.mbJumping == true)
            {
                mTime = 0.0f;                    // base +0x08 (SetStateTimer, inlined)
                lNextState = EffectsStateJumping;
            }
            else if (lTimeSignal)
            {
                lNextState = EffectsStateJumpingFinishing;
            }
            break;

        case EffectsStateJumpingFinishing:       // 13
            lNextState = EffectsStateAllOff;
            break;

        default:
            CGS_FAIL_AT("Unknown state", CGS_ARTIST_FILE, 242);   // .cpp:242
            break;
    }

    return lNextState;
}

// =============================================================================
// OnChangeState @ 0x82299510
//   Entry action for each jump state: start/stop the vapour and landing-dust LION
//   effects and seed the state timer.
// =============================================================================
void JumpStateMachine::OnChangeState(EffectsState leNewState,
                                     RaceCarParticleEffectHelper& lHelper,
                                     CarState& /*lCarState*/)
{
    // DWARF's _compile entry lists liWheel (:257) and lLandingSparksTime (:281) as the only locals, and the call list
    // names the helper accessors where they are used: no cached ActiveRaceCar / WorldIndex local (ARTIST re-reads
    // helper+4 at every use, 0x822995B4 / 0x82299590).
    switch (leNewState)
    {
        case EffectsStateAllOff:                 // 0
        {
            // Everything off: the vapour trail and all four landing-dust runs.
            lHelper.StopEffect(lHelper.RaceCarData().mJumpEffectHandle);
            int liWheel;
            // DWARF types the array `uint32_t[4]` and names no wheel-count constant; the signed index and bound give
            // ARTIST's `cmpwi r30,0x128` (0x822995A4).
            for (liWheel = 0; liWheel < 4; liWheel++)
            {
                lHelper.StopEffect(lHelper.RaceCarData().maJumpLandingWheelEffectHandles[liWheel]);
            }
            break;
        }

        case EffectsStateJumping:                // 7
        {
            // Restart the vapour trail from scratch and re-zero the fall clock, then push
            // the (still zero) blend straight into the fresh handle.
            lHelper.StartEffect(EFFECT_JUMP_VAPOUR, lHelper.RaceCarData().mJumpEffectHandle, lHelper.WorldIndex());

            mFadeTime = 0.0f;                    // this +0x0C
            SetVapourBlend(mFadeTime, lHelper);  // the console passes the same f1 it just stored
            break;
        }

        case EffectsStateJumpingMovingDown:      // 9
        case EffectsStateLanded:                 // 10
        case EffectsStateJumpingFinishing:       // 13
            // No entry action.
            break;

        case EffectsStateFiringSparks:           // 11
        {
            // Spark dwell comes from the debug "Jumping" menu (EffectsDebugComponent +0x6C).
            float32_t lLandingSparksTime = lHelper.DebugComponent()->JumpParams().LandingSparksTime();
            mTime = lLandingSparksTime;
            break;
        }

        case EffectsStateLandedWaiting:          // 12
            mTime = 3.0f;      // base +0x08 (flt_8200DD24 == 3.0)
            break;

        default:
            CGS_FAIL_AT("Unknown state", CGS_ARTIST_FILE, 302);   // .cpp:302
            break;
    }
}

void JumpStateMachine::OnTick(CarState& /*lCarState*/,
                              RaceCarParticleEffectHelper& /*lHelper*/)
{
    // No X360 export: the base's empty slot, ICF-folded. Empty is faithful.
}

} // namespace BrnEffects

#undef CGS_ARTIST_FILE
