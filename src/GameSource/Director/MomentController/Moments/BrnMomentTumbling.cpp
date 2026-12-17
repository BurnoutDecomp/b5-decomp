#include "GameSource/Director/MomentController/Moments/BrnMomentTumbling.h"
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/MomentController/Moments/BrnMomentTumbling.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"                         // Vector3 operator-/*/+ + Dot
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"   // AllVehicleData (used mask + race cars)

// BrnDirector::MomentTumbling -- reconstructed from the console executable
// (home file BrnMomentTumbling.cpp; member/parameter names verbatim
// from the declarations).
//
// Bodied here (7 ledger functions):
//   Construct   Update   Release
//   SetParameters   GetName
//   SignalIsGoodTimeToPlant
//   SetGyroCamParameters

namespace BrnDirector
{

namespace
{
    // Read-only-data constants: the per-frame angular-velocity smoothing factor
    // and the tumble speed-squared eligibility threshold (the declared
    // statics kfTumbleSensitivity / kfTumbleStartThreshold. The third static,
    // kfTumbleStopThreshold, is read by nothing this TU bodies).
    const f32 kfTumbleSensitivity = 0.1f;   // 0x82001AEC (rdata; the console splats it with lvewx)

    // How long a lapsed trucking tumble may keep running before it gives up
    // the switch gate (the state-3 running-time compare, 0x82001DA0).
    const f32 KF_TUMBLE_LAPSED_TIMEOUT = 0.5f;

    // The camera-state CURRENT flag the valid body raises while framing the
    // PLAYER's own tumble (SetFlag(9) -- mask 0x200; role not yet recovered).
}

namespace detail
{
    // ---- MomentSharedInfo reaches (un-homed record; the family precedent's
    // decl-only helpers; console shared-info offsets in comments). ----

    // The two Vector3 lanes embedded DIRECTLY in the shared record (this moment
    // lvx128s them off the record base, unlike the +1292-block lanes its
    // stationary-crash sibling reads):


    // The named camera parameter record SetGyroCamParameters picks its gyro block out of.

    // ⭐ RETIRED 2026-08-23 (moment-camera wave). This used to be a DECLARATION-ONLY
    // `VehicleInfo_GetVelocity(const VehicleInfo&)` shim -- an unresolved external AND an
    // undeclared type (`VehicleInfo` is not a name in BrnDirector; the real record is
    // BrnDirector::Camera::VehicleInfo), which is why this TU never compiled.
    // The "+816" lane it stood for IS a named member: Camera::VehicleInfo::mRaceCarState
    // .mLinearVelocity (BrnVehicleEvents.h RaceCarState @816). Both call sites now read it
    // by name, so nothing is stubbed and nothing is guessed.
}
using namespace detail;

// The inlined base Moment::Construct, the gyro handle
// clear, and the latch seeds (mbLookingAtTakedown and mfRunningTime are seeded
// per-allocation in Update, not here).
void MomentTumbling::Construct()
{
    Moment::Construct();   // inlined in the console build (state/type/inhibit/camera)
    mGyroCam.Construct();      // the console build zeroes the five handle fields inline
    mbUseLeftForThisCrash  = false;
    mbUseRightForThisCrash = false;
    mbFirstTryThisCrash    = true;
    mbTryTrucking          = true;
    mbTryLeft              = true;
    mpParameters           = 0;
}

// Arm the search: park the state machine at SEARCHING and clear the smoothed
// angular velocity the tumble test integrates (one 16-byte zero store over the
// whole lane register). It allocates nothing -- the gyro rig is allocated in
// Update, once the tumble conditions read true -- and always reports prepared.
bool MomentTumbling::Prepare(Camera::BehaviourManager& /*lrBehaviourController*/)
{
    SetState(E_STATE_INVALID_SEARCHING);
    mSmoothedAngularVelocity.SetZero();
    return true;
}

// The inlined guarded handle Release, the gate clears,
// the searching head bit, then park at INACTIVE (state 0 -- this moment's
// distinct Release target).
bool MomentTumbling::Release()
{
    mGyroCam.Release();
    SetConditionsNotMet();
    SetCanSwitchToMeNow(false);
    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
    SetState(E_STATE_INVALID_INACTIVE);
    return true;
}

// Adopt the tuning record (no type assert in the console build).
void MomentTumbling::SetParameters(const Moment::Parameters* lpParameters)
{
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

const char* MomentTumbling::GetName() const
{
    return "MomentTumbling";
}

// Push the subtype-selected gyro parameter block onto the rig this moment has
// just allocated. Five subtype arms, each naming one block of
// the named camera parameter record; the block names and the subtype names agree
// (see the RECORD MAP banner in BrnBehaviourParameterBank.h for how they are pinned).
//
// The TRUCKING_SIDE arm is the only one with state: it alternates left / right block
// across allocations and latches which side this crash settled on, so a crash that
// re-allocates the rig keeps the side it started with rather than flip-flopping.
//   - neither side latched: mbTryLeft picks the block, that side's latch goes up, and
//     mbTryLeft flips so the NEXT crash starts on the other side
//   - a side already latched: the left block when mbUseLeftForThisCrash is set, else the right block
//     (ARTIST 0x8220A1C8..0x8220A1EC re-tests mbUseLeftForThisCrash), no state change
void MomentTumbling::SetGyroCamParameters(const MomentSharedInfo& lrSharedInfo)
{
    // No reference local (DWARF lists only lSharedInfo): ARTIST reloads the shared record's named-parameter
    // pointer (+0x530) inside every arm (0x8220A168, 0x8220A1D0, 0x8220A1EC, 0x8220A208 ..).
    switch (mpParameters->meSubType)
    {
    case Parameters::E_SUBTYPE_TRUCKING_SIDE:
        if (!mbUseLeftForThisCrash && !mbUseRightForThisCrash)
        {
            if (mbTryLeft)
            {
                mGyroCam.Get()->SetParameters(
                    &lrSharedInfo.mpNamedBehaviourParams->mGyroCamDefaultSideTruckingLeftParams);
                mbUseLeftForThisCrash = true;
            }
            else
            {
                mGyroCam.Get()->SetParameters(
                    &lrSharedInfo.mpNamedBehaviourParams->mGyroCamDefaultSideTruckingRightParams);
                mbUseRightForThisCrash = true;
            }
            mbTryLeft = !mbTryLeft;
            return;
        }
        if (mbUseLeftForThisCrash)
        {
            mGyroCam.Get()->SetParameters(
                &lrSharedInfo.mpNamedBehaviourParams->mGyroCamDefaultSideTruckingLeftParams);
        }
        else
        {
            mGyroCam.Get()->SetParameters(
                &lrSharedInfo.mpNamedBehaviourParams->mGyroCamDefaultSideTruckingRightParams);
        }
        return;

    case Parameters::E_SUBTYPE_TRUCKING_FRONT:
        mGyroCam.Get()->SetParameters(&lrSharedInfo.mpNamedBehaviourParams->mGyroCamTruckFront);
        return;

    case Parameters::E_SUBTYPE_FOLLOW:
        mGyroCam.Get()->SetParameters(&lrSharedInfo.mpNamedBehaviourParams->mGyroCamFollow);
        return;

    case Parameters::E_SUBTYPE_LEAD:
        mGyroCam.Get()->SetParameters(&lrSharedInfo.mpNamedBehaviourParams->mGyroCamDefaultParams);
        return;

    case Parameters::E_SUBTYPE_SIDE:
        mGyroCam.Get()->SetParameters(&lrSharedInfo.mpNamedBehaviourParams->mGyroCamLeft);
        return;

    default:
        CGS_FAIL_AT("invalid subtype", CGS_ARTIST_FILE, 343);   //  (non-gating)
        return;
    }
}

// On a LEAD-subtype tumble, raise the gyro rig's plant
// request pair (behaviour +0x630/+0x631).
void MomentTumbling::SignalIsGoodTimeToPlant()
{
    CGS_ASSERT_AT(IsValid(), "IsValid()", CGS_ARTIST_FILE, 265);   //  (non-gating)
    if (mpParameters->meSubType == Parameters::E_SUBTYPE_LEAD)
    {
        mGyroCam.Get()->SignalGoodTimeToPlant();
    }
}

// Every frame FIRST smooth the tracked angular velocity:
//   mSmoothedAngularVelocity += (sharedAngularVelocity - mSmoothedAngularVelocity)
//                               * kfTumbleSensitivity
// (the console build runs this as a full-vector multiply-add, expressed here with the vpu
// vector operators -- the RaceIntro vector-op precedent). Then:
//   SEARCHING        while not crashing, re-arm the per-crash latches. Two
//                    triggers: the TAKEDOWN one (the takedown byte &&
//                    Parameters::mbTakedownMoment && the victim is a live race
//                    car (used-mask bit, with the BitArray bound tripwire) whose
//                    |velocity|^2 clears the tumble threshold) and the CRASH one
//                    (crashing && not blocked && the player's |velocity|^2
//                    clears it && Parameters::mbCrashMoment && replays enabled),
//                    OR the force flag. Allocate the gyro cam, push the
//                    subtype's parameters (SetGyroCamParameters, its own TU),
//                    attach it to the victim on a pure-takedown trigger, and
//                    enter FOUND_PREPARING.
//   FOUND_PREPARING  switchable -> zero the running time, consume the
//                    first-try latch, VALID (and run its body this frame);
//                    failed -> (re-arm the side latches while first-try) release
//                    the handle and back to SEARCHING; else hold (bit 20).
//   VALID            mirror the produced camera (raising current flag 9 while
//                    framing the player's own tumble); re-evaluate the keep
//                    condition (takedown- or crash-keep, sans the parameter
//                    gates); publish the rig's own switch gates (bits 30/24);
//                    while lapsed, integrate the running time (bit 21) and --
//                    for the trucking subtypes past 0.5s -- give up the switch
//                    gate (bit 22); force the tumble motion blur (0.25 on
//                    the trucking subtypes, else 0) and drop the moment when the rig
//                    fails.
void MomentTumbling::Update(f32 lfTimeStep, Camera::BehaviourManager& lBehaviourManager,
                            const MomentSharedInfo& lSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 89);   //  (non-gating)

    // kfSquaredIdealVelocity (DWARF BrnMomentTumbling.cpp:91): the |v|^2 tumble threshold, the
    // 200.0f the console reads at 0x82CDADAC (kfTumbleStartThreshold).
    const f32 kfSquaredIdealVelocity = 200.0f;

    // ---- the per-frame angular-velocity smoother (before the state machine) ----
    // The VecFloat splat is lvewx-loaded straight from the constant at 0x82001AEC (kfTumbleSensitivity).
    mSmoothedAngularVelocity = rw::math::vpu::Lerp(
        mSmoothedAngularVelocity,
        lSharedInfo.mPlayerInfo.mRaceCarState.mAngularVelocity,
        rw::math::vpu::VecFloat(kfTumbleSensitivity));

    switch (GetState())
    {
    case E_STATE_INVALID_SEARCHING:
    {
        if (!lSharedInfo.mpGameState->mbCrashActive)
        {
            mbFirstTryThisCrash    = true;
            mbUseLeftForThisCrash  = false;
            mbUseRightForThisCrash = false;
        }

        // ---- the takedown trigger ----
        bool lbInterestingTakedown = false;
        if (lSharedInfo.mpGameState->mbTakedownActive && mpParameters->mbTakedownMoment)
        {
            if (lSharedInfo.mpAllVehicleData->GetUsedRaceCarsBitArray().IsBitSet(
                    lSharedInfo.mpGameState->meTakedownVictimID))   // the  tripwire
            {
                lbInterestingTakedown = rw::math::vpu::MagnitudeSquared(
                    lSharedInfo.mpAllVehicleData->GetRaceCar(
                        EActiveRaceCarIndex(lSharedInfo.mpGameState->meTakedownVictimID))
                            .mRaceCarState.mLinearVelocity) > kfSquaredIdealVelocity;   // VehicleInfo +816
            }
        }

        // ---- the crash trigger ----
        bool lbInterestingCrash = false;
        if (lSharedInfo.mpGameState->mbCrashActive
            && !lSharedInfo.mpGameState->mbRoadRageTotalled)
        {
            lbInterestingCrash =
                rw::math::vpu::MagnitudeSquared(
                    lSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity) > kfSquaredIdealVelocity
                && mpParameters->mbCrashMoment
                && !lSharedInfo.mpGameState->mbGoToCrashModeAfterIntro;
        }

        const bool lbConditionsMet = lbInterestingTakedown || lbInterestingCrash
            || lSharedInfo.mbForceCollisionPolicysToStart;
        if (lbConditionsMet)
        {
            if (!IsInhibited())
            {
                mbLookingAtTakedown = lbInterestingTakedown && !lbInterestingCrash;
                lBehaviourManager.NewBehaviour<Camera::BehaviourGyroCam>(
                    mGyroCam, 0, this, 1);
                SetGyroCamParameters(lSharedInfo);
                if (mbLookingAtTakedown)
                {
                    mGyroCam.Get()->AttachToRaceCar(
                        lSharedInfo.mpGameState->meTakedownVictimID);
                }
                SetCanSwitchToMeNow(false);
                mfRunningTime = 0.0f;
                SetState(E_STATE_INVALID_FOUND_PREPARING);
                GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_FOR_BEHAVIOUR_TO_PREPARE);
            }
            else
            {
                SetCanSwitchToMeNow(false);
                GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_INHIBITED);
            }
        }
        else
        {
            SetConditionsNotMet();
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
        }
        return;
    }

    case E_STATE_INVALID_FOUND_PREPARING:
        if (mGyroCam.Get()->CanSwitchToMeNow())
        {
            mfRunningTime       = 0.0f;
            mbFirstTryThisCrash = false;
            SetState(E_STATE_VALID);
            break;   // fall into the valid body this frame
        }
        if (mGyroCam.Get()->HasFailed())
        {
            if (mbFirstTryThisCrash)
            {
                mbUseLeftForThisCrash  = false;
                mbUseRightForThisCrash = false;
            }
            mGyroCam.Release();
            SetState(E_STATE_INVALID_SEARCHING);
            return;
        }
        SetCanSwitchToMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
        return;

    case E_STATE_VALID:
        break;

    default:
        CGS_FAIL_AT("unhandled case in switch", CGS_ARTIST_FILE, 250);   //  (non-gating)
        return;
    }

    // ---- the VALID body (runs the frame the rig becomes switchable and every
    // valid frame after) ----
    SetCamera(mGyroCam.GetCamera());
    if (!mbLookingAtTakedown)
        GetNonConstCamera().mState.SetFlag(Camera::CameraState::E_FLAG_TUMBLING_PLAYER_FOCUSED, true);

    // Re-evaluate the keep condition (the trigger tests sans the parameter gates).
    bool lbInterestingTakedown = false;
    if (lSharedInfo.mpGameState->mbTakedownActive)
    {
        if (lSharedInfo.mpAllVehicleData->GetUsedRaceCarsBitArray().IsBitSet(
                lSharedInfo.mpGameState->meTakedownVictimID))   //  tripwire
        {
            lbInterestingTakedown = rw::math::vpu::MagnitudeSquared(
                lSharedInfo.mpAllVehicleData->GetRaceCar(
                    EActiveRaceCarIndex(lSharedInfo.mpGameState->meTakedownVictimID))
                        .mRaceCarState.mLinearVelocity) > kfSquaredIdealVelocity;   // VehicleInfo +816
        }
    }
    bool lbInterestingCrash = false;
    if (lSharedInfo.mpGameState->mbCrashActive)
    {
        lbInterestingCrash =
            rw::math::vpu::MagnitudeSquared(
                lSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity) > kfSquaredIdealVelocity
            && !lSharedInfo.mpGameState->mbGoToCrashModeAfterIntro;
    }

    // Publish the rig's own switch gates.
    if (!mGyroCam.Get()->CanSwitchFromMeNow())
    {
        SetCanSwitchFromMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTFROM_BEHAVIOUR_NOCUTFROM);
    }
    if (!mGyroCam.Get()->CanSwitchToMeNow())
    {
        SetCanSwitchToMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_BEHAVIOUR_NOCUTTO);
    }

    // While the keep condition has lapsed, integrate the running time.
    if ((mbLookingAtTakedown && !lbInterestingTakedown)
        || (!mbLookingAtTakedown && !lbInterestingCrash))
    {
        SetCanSwitchToMeNow(false);
        mfRunningTime += lfTimeStep;
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_OPPORTUNITY_WINDOW_PASSED);
    }

    // The trucking subtypes (everything but FOLLOW/LEAD: 0x822722C4..0x822722D8) time out 0.5s past
    // the lapse (0x82001DA0); they also keep the motion blur up (0.25 at 0x82003F40, world 1.0),
    // the FOLLOW/LEAD subtypes run car-blur-free (0x82272344 stores the zero register).
    const bool lbIsTruckingCamera =
        !(mpParameters->meSubType == Parameters::E_SUBTYPE_FOLLOW
          || mpParameters->meSubType == Parameters::E_SUBTYPE_LEAD);
    if (mfRunningTime > KF_TUMBLE_LAPSED_TIMEOUT && lbIsTruckingCamera)
    {
        SetCanSwitchToMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_TIME_LIMIT_NEARLY_ELAPSED);
    }
    GetNonConstCamera().GetEffects().mMotionBlurData.mbIsActive              = true;
    GetNonConstCamera().GetEffects().mMotionBlurData.mbIsExpensiveMotionBlur = true;
    if (lbIsTruckingCamera)
    {
        GetNonConstCamera().GetEffects().mMotionBlurData.mfCarsBlurAmount    = 0.25f;   // 0x82003F40
        GetNonConstCamera().GetEffects().mMotionBlurData.mfWorldBlurAmount   = 1.0f;
    }
    else
    {
        GetNonConstCamera().GetEffects().mMotionBlurData.mfCarsBlurAmount    = 0.0f;
        GetNonConstCamera().GetEffects().mMotionBlurData.mfWorldBlurAmount   = 1.0f;
    }

    if (mGyroCam.Get()->HasFailed())
    {
        mGyroCam.Release();
        SetState(E_STATE_INVALID_SEARCHING);
    }
}

}

// ---- [FX-DIRECTOR 2026-09-24] the vtable one-liners the moment factory needs --------------------
// MomentController::NewMoment's AllocateVoid<MomentTumbling> placement-constructs the moment, which emits its
// vftable, so every slot needs a body. Read off the console vftable off_8200742C (AllocateVoid<MomentTumbling>
// @0x8222E6F8 stores it at +0) and the ICF-folded slot bodies it points at:
//   slot 5 Destruct         0x8284CB38  `blr` (the one empty body all twelve moments share)
//   slot 7 GetInstanceType  0x827DF718  `li r3, 2 ; blr` -- E_MOMENT_TUMBLING
namespace BrnDirector
{
void MomentTumbling::Destruct()
{
    // 0x8284CB38 is a lone `blr`: nothing to tear down.
}

Moment::EType MomentTumbling::GetInstanceType()
{
    return E_MOMENT_TUMBLING;   // li r3, 2
}
}

#undef CGS_ARTIST_FILE
