#include "GameSource/Director/MomentController/Moments/BrnMomentStationaryCrash.h"
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/MomentController/Moments/BrnMomentStationaryCrash.cpp"
#include <cmath>                                                      // fabsf (the rotation wrap test)
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"                            // rw::math::vpu::Dot
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"         // Attrib::Gen::shotgroup (Num_ShotList / ShotList)
#include "GameSource/AttribSys/Generated/classes/iceanim.h"           // Attrib::Gen::iceanim (GetAnimGuid)
// NOTE: the DirectorResourceManager reached below is BrnBehaviourIceAnim.h's
// minimal slice (grown with the crash banks + GetKeyAnimFromGuid) -- the real
// BrnDirectorResourceManager.h home is MUTUALLY EXCLUSIVE with that slice.

// BrnDirector::MomentStationaryCrash -- reconstructed from the console executable
// (home file BrnMomentStationaryCrash.cpp; member names verbatim from
// the declarations).
//
// Bodied here (5 ledger functions):
//   Construct   Prepare   Update
//   Release   GetName

namespace BrnDirector
{

namespace
{
    const f32 KF_TWO_PI  = 6.2831855f;    // a full integrated turn -> the tumbling variant
    // KF_HALF_PI: rwmath's HALF_PI (fpu/constants.h:71; the unity's copy 0x82001754)
    const f32 KF_MAX_SPEED_SQ = 100.0f;   // |velocity|^2 eligibility bound (a single-lane vector compare)

    // Camera-state head bits (the moment family's shared vocabulary):
}


// The inlined base Moment::Construct, the handle clear,
// and the take/rotation/tumbling/parameters resets (mfTimeCrashing is NOT touched
// here -- Prepare seeds it).
void MomentStationaryCrash::Construct()
{
    Moment::Construct();        // inlined in the console build (state/type/inhibit/camera)
    mIceCameraHandle.Construct();   // the console build zeroes the five handle fields inline
    muTake            = 0;
    mfRotationAngle   = 0.0f;
    mbIsTumblingCrash = false;
    mpParameters      = 0;
}

bool MomentStationaryCrash::Prepare(Camera::BehaviourManager& /*lrBehaviourController*/)
{
    mfTimeCrashing = 0.0f;
    SetState(E_STATE_INVALID_SEARCHING);
    return true;
}

// The inlined guarded BehaviourHandle::Release, then back
// to SEARCHING.
bool MomentStationaryCrash::Release()
{
    mIceCameraHandle.Release();
    SetState(E_STATE_INVALID_SEARCHING);
    return true;
}

const char* MomentStationaryCrash::GetName() const
{
    return "MomentStationaryCrash";
}

// Every frame: integrate the crash rotation (the
// angular-velocity . rotation-axis dot, scaled by the shared timestep) while the
// player is crashing, latching the tumbling variant past a full turn. Then:
//   SEARCHING        eligible while (nearly) stationary (|v|^2 < 100) and the
//                    rotation rate is below pi/2: resolve the tumbling- or
//                    stationary-crash shot group, read its first ICE take, and --
//                    if the take still fits in the crash (duration - 0.1s vs the
//                    time already crashing) and the moment is not inhibited --
//                    allocate the ICE-anim behaviour with that shot.
//   FOUND_PREPARING  failed -> Release (the virtual) + SEARCHING; not yet
//                    switchable -> hold; switchable -> VALID and RUN THE VALID
//                    BODY THE SAME FRAME (the console build falls through).
//   VALID            mirror the produced camera; drop back to SEARCHING when the
//                    keep gate clears or the take finishes/fails.
void MomentStationaryCrash::Update(f32 lfTimeStep, Camera::BehaviourManager& lBehaviourManager,
                                   const MomentSharedInfo& lSharedInfo)
{
    // ---- the per-frame rotation integrator (before the state machine) ----
    const f32 lfZAngVel = rw::math::vpu::Dot(
        lSharedInfo.mpPlayerCar->mRaceCarState.mAngularVelocity,
        lSharedInfo.mpPlayerCar->mRaceCarState.mTransform.zAxis);
    if (lSharedInfo.mpGameState->mbCrashActive)
    {
        mfRotationAngle += lSharedInfo.mfSimTimestep * lfZAngVel;
        if (fabsf(mfRotationAngle) > KF_TWO_PI)
            mbIsTumblingCrash = true;
    }
    else
    {
        mbIsTumblingCrash = false;
        mfRotationAngle   = 0.0f;
    }

    switch (GetState())
    {
    case E_STATE_INVALID_SEARCHING:
    {
        if (KF_MAX_SPEED_SQ > rw::math::vpu::Dot(lSharedInfo.mpPlayerCar->mRaceCarState.mLinearVelocity,
                                                 lSharedInfo.mpPlayerCar->mRaceCarState.mLinearVelocity)
            && lfZAngVel < rw::math::fpu::HALF_PI)
        {
            const Attrib::Gen::shotgroup* lpShotGroup = mbIsTumblingCrash
                ? &lBehaviourManager.GetDirectorResourceManager()->GetAfterCrash()      // rm +1448
                : &lBehaviourManager.GetDirectorResourceManager()->GetAfterCrashSafe();   // rm +1464

            CGS_ASSERT_AT(lpShotGroup->Num_ShotList() > 0,
                       "lpShotGroup->Num_ShotList() > 0", CGS_ARTIST_FILE, 110);   //  (non-gating)

            // The group's first ShotList element (DWARF lpShot / lIceAnim: the iceanim view of it
            // carries the take guid; the 24-byte null-element fallback is ShotList()'s own).
            const Attrib::RefSpec* lpShot = &lpShotGroup->ShotList(0);
            const Attrib::Gen::iceanim lIceAnim(*lpShot, 0);

            const ICE::ICETakeData* lpTakeData =
                lSharedInfo.mpDirectorResourceManager->GetKeyAnimFromGuid(lIceAnim.GetAnimGuid());
            CGS_ASSERT_AT(lpTakeData != 0, "lpTakeData != NULL", CGS_ARTIST_FILE, 114);   //  (non-gating)

            if (!(lpTakeData->GetLength() - 0.1f   // 0.1f = 0x82004014
                  < lSharedInfo.mpGameState->mfCrashTimeRemaining))
            {
                if (!IsInhibited())
                {
                    lBehaviourManager.NewBehaviour<Camera::BehaviourIceAnim>(
                        mIceCameraHandle, 0, this, 1);
                    mIceCameraHandle.Get()->SetParameters(lpShot);
                    mIceCameraHandle.Get()->SetUseCollisionPolicy(true);   // +0xE28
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
                // Too far into the crash for the take to fit.
                SetConditionsNotMet();
                SetCanSwitchToMeNow(false);
                GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
            }
        }
        else
        {
            SetConditionsNotMet();
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
        }
        break;
    }

    case E_STATE_INVALID_FOUND_PREPARING:
        if (mIceCameraHandle.Get()->HasFailed())
        {
            Release();   // the live-vtable call (slot 4)
            SetState(E_STATE_INVALID_SEARCHING);
            break;
        }
        if (mIceCameraHandle.Get()->CanSwitchToMeNow())
        {
            SetState(E_STATE_VALID);
        }
        else
        {
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
            break;
        }
        // fall through -- the console build runs the VALID body the same frame

    case E_STATE_VALID:
        SetCamera(mIceCameraHandle.GetCamera());
        SetCanSwitchFromMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTFROM_MONEY_SHOT);

        if (!GetNonConstCamera().mState.IsFlagSet(Camera::CameraState::E_FLAG_VALID)
            || mIceCameraHandle.Get()->HasFinishedOrFailed())
        {
            Release();   // the live-vtable call (slot 4)
            SetState(E_STATE_INVALID_SEARCHING);
        }
        break;

    default:
        CGS_FAIL_AT("unhandled case in switch", CGS_ARTIST_FILE, 183);   //  (non-gating)
        break;
    }
}

}

// ---- [FX-DIRECTOR 2026-09-24] the vtable one-liners the moment factory needs --------------------
// MomentController::NewMoment's AllocateVoid<MomentStationaryCrash> placement-constructs the moment, which emits its
// vftable, so every slot needs a body. Read off the console vftable off_8200750C (AllocateVoid<MomentStationaryCrash>
// @0x8222ED50 stores it at +0) and the ICF-folded slot bodies it points at:
//   slot 5 Destruct         0x8284CB38  `blr` (the one empty body all twelve moments share)
//   slot 3 SetParameters    0x821F76A8  `stw r4, 0x194(r3)` -- mpParameters
//   slot 7 GetInstanceType  0x828A80E8  `li r3, 0xB ; blr` -- E_MOMENT_STATIONARY_CRASH
namespace BrnDirector
{
void MomentStationaryCrash::Destruct()
{
    // 0x8284CB38 is a lone `blr`: nothing to tear down.
}

void MomentStationaryCrash::SetParameters(const Moment::Parameters* lpParameters)
{
    mpParameters = static_cast<const Parameters*>(lpParameters);   // stw r4, 0x194(r3)
}

Moment::EType MomentStationaryCrash::GetInstanceType()
{
    return E_MOMENT_STATIONARY_CRASH;   // li r3, 0xB
}
}

#undef CGS_ARTIST_FILE
