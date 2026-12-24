#include "GameSource/Director/MomentController/BrnMoment.h"   // MomentBystanderSeesAction (concretely homed there)
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/MomentController/Moments/BrnMomentBystanderSeesAction.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Camera/BrnBehaviourParameterBank.h"           // the bystander-cam moment blocks
#include "GameSource/Director/Camera/Behaviours/BehaviourBystanderCam.h"    // BehaviourBystanderCam (SetParameters/SetTarget)

// BrnDirector::MomentBystanderSeesAction -- reconstructed from
// the console executable (home file BrnMomentBystanderSeesAction.cpp;
// member names verbatim from the declarations: mpParameters, mBystander
//
// Bodied here (5 ledger functions):
//   Construct   Update   SetParameters
//   Release   GetName
// (Prepare was bodied with the BrnMoment.h base TU.)

namespace BrnDirector
{

namespace
{
    // Camera-state head bits (the moment family's shared vocabulary):

    // The motion blur the valid body forces on the mirrored camera each frame.
    const f32 KF_BYSTANDER_CARS_BLUR_AMOUNT  = 0.25f;
    const f32 KF_BYSTANDER_WORLD_BLUR_AMOUNT = 1.0f;
}

namespace detail
{
    // ---- MomentSharedInfo reaches (un-homed record; the family precedent's
    // decl-only helpers; console shared-info offsets in comments; role names
    // FLAG-inferred from the uses). ----
}
using namespace detail;

// PS3 BrnMomentBystanderSeesAction.cpp:39..:43; expanded by MomentParameterBank::Construct (0x82209E68..0x82209E8C).
void MomentBystanderSeesAction::Parameters::Construct()
{
    mbCloseCamera    = false;
    mbCrashMoment    = true;
    mbTakedownMoment = true;
}

// the inlined base Moment::Construct, the parameter-pointer
// reset, and the bystander-handle clear.
void MomentBystanderSeesAction::Construct()
{
    Moment::Construct();   // inlined in the console build (state/type/inhibit/camera)
    mBystander.Construct();    // the console build zeroes the five handle fields inline
    mpParameters = 0;
}

// adopt the tuning record (no type assert in the console build).
void MomentBystanderSeesAction::SetParameters(const Moment::Parameters* lpParameters)
{
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

// drop the bystander cam if held (the inlined handle Release),
// clear the conditions/switch gates, raise the searching head bit, reset the
// state. Returns true.
bool MomentBystanderSeesAction::Release()
{
    mBystander.Release();
    SetConditionsNotMet();
    SetCanSwitchToMeNow(false);
    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
    SetState(E_STATE_INVALID_SEARCHING);
    return true;
}

const char* MomentBystanderSeesAction::GetName() const
{
    return "MomentBystanderSeesAction";
}

// the per-frame bystander state machine:
//   SEARCHING        two trigger conditions -- the CRASH one (crashing &&
//                    Parameters::mbCrashMoment && not blocked/disabled, or the
//                    force flag) framing the crashing car, and the TAKEDOWN one
//                    (the takedown byte && Parameters::mbTakedownMoment) framing
//                    the victim. Either allocates a bystander cam with the
//                    close/far parameter block (Parameters::mbCloseCamera) and
//                    its target, then enters FOUND_PREPARING.
//   FOUND_PREPARING  failed -> Release (the virtual); not yet switchable
//                    hold; else VALID (and run the valid tail this frame).
//   VALID            (the shared switch tail) mirror the produced camera, force
//                    the bystander motion blur, and drop the moment when the
//                    conditions/keep gate lapse.
void MomentBystanderSeesAction::Update(f32 lfTimeStep, Camera::BehaviourManager& lBehaviourManager,
                                       const MomentSharedInfo& lSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 87);   //  (non-gating)

    switch (GetState())
    {
    case E_STATE_INVALID_SEARCHING:
    {
        // The close/far parameter block (DWARF lpNamedParameters / lpBystanderParams; the bank's named record at manager
        // +0x12540, the close block at +0xEDC and the far block at +0x1014 inside it, ARTIST 0x822668E0..0x822668F8).
        const NamedParameters* lpNamedParameters =
            &lBehaviourManager.GetBehaviourParameterBank().GetNamedParameters();
        const Camera::BehaviourBystanderCam::Parameters* lpBystanderParams =
            mpParameters->mbCloseCamera
                ? &lpNamedParameters->mBystanderCloseParameters
                : &lpNamedParameters->mBystanderFarParameters;

        bool lbCrashConditionsMet =                                                   // :106
            (lSharedInfo.mpGameState->mbCrashActive
             && mpParameters->mbCrashMoment
             && !lSharedInfo.mpGameState->mbRoadRageTotalled
             && !lSharedInfo.mpGameState->mbGoToCrashModeAfterIntro);

        bool lbTakedownConditionsMet =                                          // :110
            lSharedInfo.mpGameState->mbTakedownActive && mpParameters->mbTakedownMoment;

        lbCrashConditionsMet = lbCrashConditionsMet || lSharedInfo.mbForceCollisionPolicysToStart;
        // The three arms in PS3 line order: :112 / :116 crash, :130 / :132 takedown, then neither (ARTIST 0x8226698C,
        // 0x82266A14, 0x82266A90; the two inhibited arms are merged at 0x822669FC).
        if (lbCrashConditionsMet)
        {
            if (!IsInhibited())
            {
                lBehaviourManager.NewBehaviour<Camera::BehaviourBystanderCam>(
                    mBystander, 0, this, 1);
                mBystander.Get()->SetParameters(lpBystanderParams);
                mBystander.Get()->SetTarget(
                    static_cast<EActiveRaceCarIndex>(lSharedInfo.mePlayerActiveRaceCarIndex));
                SetCanSwitchToMeNow(false);
                SetState(E_STATE_INVALID_FOUND_PREPARING);
                GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_FOR_BEHAVIOUR_TO_PREPARE);
            }
            else
            {
                SetCanSwitchToMeNow(false);
                GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_INHIBITED);
            }
        }
        else if (lbTakedownConditionsMet)
        {
            if (!IsInhibited())
            {
                lBehaviourManager.NewBehaviour<Camera::BehaviourBystanderCam>(
                    mBystander, 0, this, 1);
                mBystander.Get()->SetParameters(lpBystanderParams);
                mBystander.Get()->SetTarget(
                    static_cast<EActiveRaceCarIndex>(lSharedInfo.mpGameState->meTakedownVictimID));
                SetCanSwitchToMeNow(false);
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
        if (mBystander.Get()->HasFailed())
        {
            Release();   // the live-vtable call (slot 4)
            return;
        }
        if (mBystander.Get()->CanSwitchToMeNow())
        {
            SetState(E_STATE_VALID);
            break;   // fall into the shared valid tail
        }
        SetCanSwitchToMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
        return;

    case E_STATE_VALID:
        break;   // the shared valid tail

    default:
        CGS_FAIL_AT("unhandled case in switch", CGS_ARTIST_FILE, 196);   //  (non-gating)
        return;
    }

    // ---- the shared VALID tail (runs the frame the behaviour becomes switchable
    // and every valid frame after) ----
    SetCamera(mBystander.GetCamera());
    GetNonConstCamera().GetEffects().mMotionBlurData.mfCarsBlurAmount        = KF_BYSTANDER_CARS_BLUR_AMOUNT;
    GetNonConstCamera().GetEffects().mMotionBlurData.mfWorldBlurAmount       = KF_BYSTANDER_WORLD_BLUR_AMOUNT;
    GetNonConstCamera().GetEffects().mMotionBlurData.mbIsActive              = true;
    GetNonConstCamera().GetEffects().mMotionBlurData.mbIsExpensiveMotionBlur = true;
    if (!mBystander.Get()->CanSwitchToMeNow())
    {
        SetCanSwitchToMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_BEHAVIOUR_NOCUTTO);
    }

    if ((!lSharedInfo.mpGameState->mbCrashActive
         && !lSharedInfo.mpGameState->mbTakedownActive)
        || lSharedInfo.mpGameState->mbGoToCrashModeAfterIntro
        || !mBystander.GetCamera().mState.IsFlagSet(Camera::CameraState::E_FLAG_VALID))
    {
        Release();   // the live-vtable call (slot 4)
    }
}

// MomentBystanderSeesAction::SetPerceivedDistanceModificationFactor
//
// ⭐ ADDED 2026-08-29 (crash-camera wave). ArbStateCrashing::Update calls this with 0.5 once a
// bystander shot has held a crash for longer than kfMomentTime, pulling the framing in so the
// car stays readable in a long crash.
// The console body, in order:
//   read mBystander's allocated flag at +0x184  ; assert "IsAllocated "
//   resolve the behaviour through the handle words at +0x188 / +0x18C (GetBehaviour)
//   then the INLINED BehaviourBystanderCam::SetPerceivedDistanceModificationFactor (h:268):
//     read the behaviour's +0x358 float and compare it with the new value;
//       equal -> return, so it ONLY writes when the value actually changes
//     store the new value to behaviour +0x358      ; mfPerceivedDistanceModificationFactor
//     `stb 1` to the behaviour's +0xCF             ; mLooker (+0xB0).mbForceZoomTargetUpdate
// The inequality guard is the behaviour's own: raising the looker's latch every frame would make
// the zoom re-snap its FOV band continuously.
void MomentBystanderSeesAction::SetPerceivedDistanceModificationFactor(f32 lfFactor)
{
    // The IsAllocated() assert (BrnBehaviourManager.h:589, ARTIST 0x82219808) is BehaviourHandle::Get's own.
    mBystander.Get()->SetPerceivedDistanceModificationFactor(lfFactor);
}

}

#undef CGS_ARTIST_FILE
