// ============================================================================
// GameSource/Director/Camera/Behaviours/BehaviourBystanderCamImpactControllers.cpp
//
// ⭐ A PARTFILE OF BehaviourBystanderCam.cpp -- see the header's banner for why the split
// exists (two reconstructions of BehaviourBystanderCam.h coexist in this tree and would be a
// C2011 the moment the arbitrator state container reached one of them). Bodies, X360-pinned:
//   BrnDirector::Camera::ImpactSlomoController::Update   @0x82227230
//   BrnDirector::Camera::ImpactShakeController::Update   @0x82243720
//
// ⛔⛔ WHY THIS FILE EXISTS AT ALL, AND WHAT IT CORRECTS.
// Both bodies already existed in BehaviourBystanderCam.cpp -- and a previous wave's handoff
// recorded that "ApplySlomoAndShake is a MOUNT away, not a decompile away". THAT WAS NOT TRUE,
// and it is worth stating plainly because it was the load-bearing claim of the whole plan:
// that TU reaches every foreign object through a `namespace detail` layer of ~30 free-function
// shims (`Camera_SetTimeScale`, `AllVehicleData_GetPlayer`, `PlayerTracker_GetCurrentVelY`,
// `Vehicle_GetSpeed`, ...) that are DECLARED AND NEVER DEFINED, anywhere in the tree. Mounting
// it would have opened ~28 unresolved externals, and -- worse -- the one that carries the whole
// feature, `Camera_SetTimeScale`, is the single observable effect of the slow-motion
// controller. A quiet stub for it would have linked green and produced no slow motion.
// So the two bodies are re-expressed here AGAINST THE REAL TYPES: Camera, AllVehicleData,
// VehicleTracker, VehicleRef, CameraImpactEffect, CameraShake. No shims, no offset casts.
//
// ⭐ AND THE TIME-SCALE SLOT RESOLVES TO A CHANNEL THIS TREE ALREADY PUBLISHES.
// The asm writes `stfs f0, 0x104(camera)`. Camera::mEffects is at camera +0x68 and
// CameraEffects::mfSimTimeScale is at effects +0x9C, so 0x68 + 0x9C == 0x104 -- i.e. the slot
// IS Camera::mEffects.mfSimTimeScale, the exact float MainDirector's slow-motion gate reads
// (BrnMainDirector.cpp: `lCamera.GetEffects().mfSimTimeScale`, cross-checked there as
// stack 0xC0 + 0x104 == 0x1C4). One channel, both ends real.
//
// SOURCE-OF-TRUTH: the ARTIST X360 pseudocode+asm for behaviour and calling convention; the
// DecFIGS DWARF for declaration shape. Both call sites' argument lists were recovered FROM THE
// ASM, because Hex-Rays loses four of six pointer arguments at each of them (the f32 timestep
// takes f1 and leaves the r5 GPR slot unwritten, so the decompiler stops tracking the tail).
// ============================================================================

#include "GameSource/Director/Camera/Behaviours/BehaviourBystanderCamImpactControllers.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"             // CgsCore::KF_MPH_TO_MPS (unk 0x82F31928)

#include "GameSource/Director/Camera/Camera.h"                        // Camera::Camera (mEffects / mTransform / mfFOV)
#include "GameSource/Director/Camera/BrnCameraEffects.h"                  // KF_SLO_MO_FACTOR / KF_SUPER_SLO_MO_FACTOR (DWARF BrnCameraEffects.h:36 / :37)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"             // Utils::GetZoomFromFOVDegs
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"        // Camera::VehicleInfo (the published car record)
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"      // AllVehicleData::GetPlayer
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"      // VehicleTracker (the velocity journal)
#include "GameSource/Director/Utils/BrnVehicleRef.h"                  // VehicleRef::Get
#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.h" // DebugPrinter (threaded only)

#include <cmath>   // std::fabs (the low-speed dampening in the shake controller)

namespace BrnDirector
{
namespace Camera
{

// DWARF BehaviourBystanderCam.h:65, a private class static: the minimum-speed gate, 30 mph held in squared m/s (179.86).
// _cinit slot 0x82CD01B4, thunk 0x82C49480: `fmuls f13, f0, f0` (KF_MPH_TO_MPS, 0x82F31928) then `fmuls` by 900.0
// (0x8200D5F8), splatted into 0x82FAA730, which Update compares against at 0x82227300.
const ::VecFloat ImpactSlomoController::K_MIN_VELOCITY_SQUARED_MPS((CgsCore::KF_MPH_TO_MPS * CgsCore::KF_MPH_TO_MPS) * 900.0f);

namespace
{
    // ---- ImpactShakeController constants ------------------------------------------------
    // ImpactShakeController::Update's five tunables are function locals in DWARF (BehaviourBystanderCam.cpp
    // :144 kfScale, :145 kfMaxImpactOutput, :146 kfImpactDampeningSpeedRange, :157 sfMinDistanceSq, :158
    // sfMaxDistanceSq); they live inside Update below. The four non-const ones are .data words in ARTIST
    // (0x82CDAD7C / 78 / 74 / 70), read through memory: the division by (far - near) stays a real fdivs.
    // KF_UNIT: the pooled literal 1.0f at its uses (ARTIST __real 0x82001C98; one name could not be defined in several unity members)
    // KF_ZERO: the pooled literal 0.0f at its uses (ARTIST __real 0x82001CC0; one name could not be defined in several unity members)
}

// ============================================================================
// BrnDirector::Camera::ImpactSlomoController::Update @0x82227230 (DWARF BehaviourBystanderCam.cpp:46)
//
// A burst of slow motion when the car, faster than 30 mph and more than a metre above the ground (or above none), starts to
// fall. The impact force and speed the function sets up (:79..:84, the shake controller's own) are not used: ARTIST keeps
// their two GetPlayer calls, 0x822272D0 / 0x822272D8.
// ============================================================================
void ImpactSlomoController::Update(Camera& lrCamera, f32 lfTimestep,
                                   const AllVehicleData& lrVehicles,
                                   const VehicleTracker& lrPlayerTracker,
                                   DebugPrinter& /*lrDebugPrinter*/,
                                   bool lbDontSetRealTime)
{
    static f32 sfSlomoDuration        = 2.0f;   // :48  0x82CDAD34
    static f32 sfMinTimeBetweenSlomos = 2.0f;   // :49  0x82CDAD30

    mbFirstFrameOfSlomo = false;                // :51

    if (mfTimeInSlomo > 0.0f)                   // :53
    {
        if (mfTimeInSlomo >= sfSlomoDuration)   // :56
        {
            mfTimeInSlomo = 0.0f;
            mfTimeSinceLastSlomo = 0.0f;
            if (!lbDontSetRealTime)
            {
                lrCamera.GetEffects().SetUsingRealTime();
            }
        }
        else
        {
            mfTimeInSlomo += lfTimestep;        // :70
            lrCamera.GetEffects().SetUsingNormalSloMo();
        }
    }
    else
    {
        bool lbShouldDoSlomo = false;           // :76

        float      lfImpactForce               = lrVehicles.GetPlayer().mfHardestImpact;   // :79
        f32        kfScale                     = 8.0e-08f;   // :80, the shake controller's (0x82CDAD7C)
        const f32  kfMaxImpactOutput           = 0.5f;       // :81
        f32        kfImpactDampeningSpeedRange = 30.0f;      // :82, the shake controller's (0x82CDAD78)
        f32        lfAbsSpeed = rw::math::fpu::Abs(lrVehicles.GetPlayer().mRaceCarState.mfSpeedMPH);   // :84

        if (rw::math::vpu::MagnitudeSquared(lrPlayerTracker.GetLinearVelocityJournal().GetCurrent()) > K_MIN_VELOCITY_SQUARED_MPS   // :97
            && lrPlayerTracker.GetLinearVelocityJournal().GetPrevious(0).GetY() > rw::math::vpu::GetVecFloat_Zero()
            && lrPlayerTracker.GetLinearVelocityJournal().GetCurrent().GetY() < rw::math::vpu::GetVecFloat_Zero()
            && (!lrVehicles.GetPlayer().mRaceCarState.mAboveGroundTestResult.mbValid
                || lrVehicles.GetPlayer().mRaceCarState.mAboveGroundTestResult.mfVerticalDistance > 1.0f))
        {
            lbShouldDoSlomo = true;
        }

        if (mfTimeSinceLastSlomo >= sfMinTimeBetweenSlomos && lbShouldDoSlomo)   // :105
        {
            mfTimeInSlomo += lfTimestep;
            lrCamera.GetEffects().SetUsingNormalSloMo();
            mbFirstFrameOfSlomo = true;
        }
        else if (!lbDontSetRealTime)            // :113
        {
            lrCamera.GetEffects().SetUsingRealTime();
        }
        mfTimeSinceLastSlomo += lfTimestep;     // :118
    }
}

// ============================================================================
// BrnDirector::Camera::ImpactShakeController::Update @0x82243720
//
//   strength = 8e-08 * vehicle.mfHardestImpact                    // *(veh+0x4E0)
//   absSpeed = |vehicle.mRaceCarState.mfSpeedMPH|                 // |*(veh+0x3CC)|
//   if (absSpeed < 30) strength *= absSpeed / 30                  // low-speed dampening
//   strength = clamp(strength, 0, 0.5)                            // the fneg/fsel pair
//   distSq   = |camera.pos - vehicle.pos|^2                       // vsubfp + vmsum3fp128
//   if (distSq > 25) strength *= 1 - (clamp(distSq,25,6400) - 25) / (6400 - 25)
//   strength = clamp(strength, 0, 1)
//   mImpactEffect.RegisterImpact(strength / GetZoomFromFOVDegs(camera.mfFOV))
//   <build a default CameraImpactEffect::Parameters on the stack>
//   CameraShake::Update(mImpactEffect.mCameraShake, camera.mTransform, params.mShakeParams,
//                       random, dt * params.mfShakeFrequencyScale,
//                       impactFactor * params.mfShakeMagnitude)
//   impactFactor += -impactFactor * params.mfShakeDecayFactor
//
// ⭐ THE SEVEN-FLOAT STACK BLOCK IS A `CameraImpactEffect::Parameters`, NOT A LOOSE ARRAY.
// The previous reconstruction carried it as `float laShakeParams[7]` with 0.05 / 15.0 / 5.0
// spelled as bare literals at the two use sites. Read against the type, the block is exactly
// {CameraShake::Parameters mShakeParams (0.06, 0.0, 1.15, 0.11); mfShakeDecayFactor 0.05;
//  mfShakeMagnitude 15.0; mfShakeFrequencyScale 5.0} -- and each of the three trailing tunables
// is then used for precisely the thing its DWARF name says: the decay eases the factor toward
// zero, the magnitude scales the shake, the frequency scale multiplies the timestep. The stack
// store offsets (var_70 .. var_58, four bytes apart) pin each lane's source literal.
// ============================================================================
void ImpactShakeController::Update(Camera& lrCamera, f32 lfTimestep,
                                   const AllVehicleData& lrVehicles,
                                   const VehicleTracker& /*lrPlayerTracker*/,
                                   Utils::Random& lrRandom,
                                   DebugPrinter& /*lrDebugPrinter*/,
                                   const VehicleRef& lrVehicleRef)
{
    // The console re-resolves the reference for each probe (three VehicleRef::Get calls).
    f32        lfImpactForce               = lrVehicleRef.Get(&lrVehicles)->mfHardestImpact;   // :143  veh +0x4E0
    static f32 kfScale                     = 8.0e-08f;   // :144  0x82CDAD7C (7.99999995e-08), impact -> strength
    const f32  kfMaxImpactOutput           = 0.5f;       // :145  flt_82001DA0, first clamp's upper bound
    static f32 kfImpactDampeningSpeedRange = 30.0f;      // :146  0x82CDAD78, low-speed dampening range

    lfImpactForce *= kfScale;                                                                  // :147

    f32 lfAbsSpeed = rw::math::fpu::Abs(lrVehicleRef.Get(&lrVehicles)->mRaceCarState.mfSpeedMPH);   // :148  veh +0x3CC
    if (lfAbsSpeed < kfImpactDampeningSpeedRange)
    {
        lfImpactForce *= lfAbsSpeed / kfImpactDampeningSpeedRange;                             // :151
    }

    // clamp(strength, 0.0, 0.5) -- the console's fneg/fsel lower bound then fsub/fsel upper.
    lfImpactForce = rw::math::fpu::Clamp(lfImpactForce, 0.0f, kfMaxImpactOutput);

    // Distance fade. asm: lvx camera+0x30 and (vehicle + 0x1F0) + 0x30 -- the position row of
    // the camera's transform and of the car's published RaceCarState::mTransform.
    f32 lfDistToPlayerSq = rw::math::vpu::MagnitudeSquared(                                    // :156
        lrCamera.mTransform.Pos() - lrVehicleRef.Get(&lrVehicles)->mRaceCarState.mTransform.Pos());
    static f32 sfMinDistanceSq = 25.0f;     // :157  0x82CDAD74, distance-fade near radius^2
    static f32 sfMaxDistanceSq = 6400.0f;   // :158  0x82CDAD70, distance-fade far radius^2
    if (lfDistToPlayerSq > sfMinDistanceSq)
    {
        lfImpactForce *= 1.0f - ((rw::math::fpu::Clamp(lfDistToPlayerSq, sfMinDistanceSq, sfMaxDistanceSq) - sfMinDistanceSq)
                                 / (sfMaxDistanceSq - sfMinDistanceSq));                       // :161
    }

    // clamp(force, 0.0, 1.0).
    lfImpactForce = rw::math::fpu::Clamp(lfImpactForce, 0.0f, 1.0f);

    mImpactEffect.RegisterImpact(lfImpactForce / Utils::GetZoomFromFOVDegs(lrCamera.mfFOV));

    // :173 / :176 (PS3 line table): the default impact tunings, then the effect's own update, which the
    // console expands here (0x8224387C..0x822438CC).
    Utils::CameraImpactEffect::Parameters lImpactEffectParams;   // :172
    lImpactEffectParams.Construct();
    mImpactEffect.Update(lrCamera, lImpactEffectParams, lrRandom, lfTimestep);
}

} // namespace Camera
} // namespace BrnDirector
