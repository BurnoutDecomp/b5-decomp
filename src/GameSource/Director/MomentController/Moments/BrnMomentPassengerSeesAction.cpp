#include "GameSource/Director/MomentController/Moments/BrnMomentPassengerSeesAction.h"
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Camera/BrnBehaviourParameterBank.h"   // the passenger-cam moment block

// BrnDirector::MomentPassengerSeesAction -- reconstructed from
// the console executable (home file BrnMomentPassengerSeesAction.cpp;
// member names verbatim from the declarations).
//
// Bodied here (7 ledger functions):
//   Construct   Prepare   Update
//   Release   SetParameters
//   GetName   GetInstanceType

namespace BrnDirector
{
    class AllVehicleData;   // BrnDirectorAllVehicleData.h (pointer-only reach here)

namespace
{
    // The crash window the passenger cam may start in / hold past (the 0.5s
    // read-only data both compares read).
    const f32 KF_PASSENGER_CRASH_WINDOW = 0.5f;

    // Camera-state head bits (the moment family's shared vocabulary):
}

namespace detail
{
    // ---- MomentSharedInfo reaches (un-homed record; the family precedent's
    // decl-only helpers; console shared-info offsets in comments). ----
}
using namespace detail;

// The inlined base Moment::Construct, the handle clear,
// the two vehicle-ref set-flag clears, and the parameter reset.
void MomentPassengerSeesAction::Construct()
{
    Moment::Construct();      // inlined in the console build (state/type/inhibit/camera)
    mPassengerCam.Construct();    // the console build zeroes the five handle fields inline
    mWitness.mbSet  = 0;
    mIncident.mbSet = 0;
    mpParameters    = 0;
}

bool MomentPassengerSeesAction::Prepare(Camera::BehaviourManager& /*lrBehaviourController*/)
{
    mfTimeCrashing = 0.0f;
    SetState(E_STATE_INVALID_SEARCHING);
    return true;
}

// The inlined guarded handle Release, the gate clears,
// the searching head bit, park at INACTIVE (0).
bool MomentPassengerSeesAction::Release()
{
    mPassengerCam.Release();
    SetConditionsNotMet();
    SetCanSwitchToMeNow(false);
    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
    SetState(E_STATE_INVALID_INACTIVE);
    return true;
}

void MomentPassengerSeesAction::SetParameters(const Moment::Parameters* lpParameters)
{
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

const char* MomentPassengerSeesAction::GetName() const
{
    return "MomentPassengerSeesAction";
}

Moment::EType MomentPassengerSeesAction::GetInstanceType()
{
    return E_MOMENT_PASSENGER_SEES_ACTION;
}

// Every frame the crash timer integrates while crashing
// (else clears). Then:
//   SEARCHING        in a crash's first 0.5s: seed the incident ref to the raw
//                    -1 record, resolve it against the vehicle data (the console build
//                    calls Get TWICE back-to-back -- kept), and require the
//                    crash vehicle index unchanged across the resolve; then
//                    (unless inhibited, bit 23) point the witness ref at the
//                    crash car, allocate the passenger cam with the bank's
//                    passenger block, and enter FOUND_PREPARING (bit 19).
//   FOUND_PREPARING  failed -> the virtual Release; not switchable -> the
//                    shared bit-20 hold; else VALID (and run its body now).
//   VALID            mirror the produced camera; past the 0.5s window take the
//                    shared bit-20 hold; once the crash ends, the virtual
//                    Release + back to SEARCHING.
void MomentPassengerSeesAction::Update(f32 lfTimeStep, Camera::BehaviourManager& lBehaviourManager,
                                       const MomentSharedInfo& lSharedInfo)
{
    // Two statements: PS3 BrnMomentPassengerSeesAction.cpp:81 and :85.
    if (lSharedInfo.mpGameState->mbCrashActive)
    {
        mfTimeCrashing += lfTimeStep;
    }
    else
    {
        mfTimeCrashing = 0.0f;
    }

    switch (GetState())
    {
    case E_STATE_INVALID_SEARCHING:
    {
        if (lSharedInfo.mpGameState->mbCrashActive
            && mfTimeCrashing < KF_PASSENGER_CRASH_WINDOW)
        {
            const EActiveRaceCarIndex leIncidentRaceCarIndex = lSharedInfo.mePlayerActiveRaceCarIndex;

            // Seed the incident ref to the player (DWARF VehicleRef::SetToPlayer, header-inline: ARTIST
            // 0x8225F040..0x8225F04C stores +0xC = 1, +0 = 0, +8 = 0, +4 = -1 through this = &mIncident)
            // then resolve it (the console build issues the resolve twice, back to back -- kept), and
            // require the crash vehicle unchanged across the resolve. Nothing reads the two rows.
            mIncident.SetToPlayer();
            const Vector3 lIncidentPos = mIncident.GetVehicle(lSharedInfo).mRaceCarState.mTransform.GetW();   // :106
            const Vector3 lIncidentVel = mIncident.GetVehicle(lSharedInfo).mRaceCarState.mLinearVelocity;     // :107

            if (leIncidentRaceCarIndex == lSharedInfo.mePlayerActiveRaceCarIndex)
            {
                if (!IsInhibited())
                {
                    mWitness.SetToRaceCar(leIncidentRaceCarIndex);
                    lBehaviourManager.NewBehaviour<Camera::BehaviourPassengerCam>(
                        mPassengerCam, 0, this, 1);
                    mPassengerCam.Get()->SetParameters(
                        &lBehaviourManager.GetBehaviourParameterBank().GetPassengerCamMomentParams());
                    SetCanSwitchToMeNow(false);
                    SetState(E_STATE_INVALID_FOUND_PREPARING);
                    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_FOR_BEHAVIOUR_TO_PREPARE);
                    return;
                }
                else
                {
                    SetCanSwitchToMeNow(false);
                    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_INHIBITED);
                    return;
                }
            }
            else
            {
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
        return;
    }

    case E_STATE_INVALID_FOUND_PREPARING:
        if (mPassengerCam.Get()->HasFailed())
        {
            Release();   // the live-vtable call (slot 4)
            return;
        }
        if (mPassengerCam.Get()->CanSwitchToMeNow())
        {
            SetState(E_STATE_VALID);
        }
        else
        {
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
            return;
        }
        break;   // fall into the valid body this frame

    case E_STATE_VALID:
        break;

    default:
        CGS_FAIL_AT("unhandled case in switch", "..\\..\\..\\GameSource\\Director/MomentController/Moments/BrnMomentPassengerSeesAction.cpp", 198);   //  (non-gating)
        return;
    }

    // ---- the VALID body ----
    SetCamera(mPassengerCam.GetCamera());
    if (mfTimeCrashing > KF_PASSENGER_CRASH_WINDOW)
    {
        SetCanSwitchToMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
        return;
    }
    if (!lSharedInfo.mpGameState->mbCrashActive)
    {
        Release();   // the live-vtable call (slot 4)
        SetState(E_STATE_INVALID_SEARCHING);
    }
}

}

// ---- [FX-DIRECTOR 2026-09-24] the vtable one-liners the moment factory needs --------------------
// MomentController::NewMoment's AllocateVoid<MomentPassengerSeesAction> placement-constructs the moment, which emits its
// vftable, so every slot needs a body. Read off the console vftable off_8200744C (AllocateVoid<MomentPassengerSeesAction>
// @0x8222E7E0 stores it at +0) and the ICF-folded slot bodies it points at:
//   slot 5 Destruct         0x8284CB38  `blr` (the one empty body all twelve moments share)
namespace BrnDirector
{
void MomentPassengerSeesAction::Destruct()
{
    // 0x8284CB38 is a lone `blr`: nothing to tear down.
}
}
