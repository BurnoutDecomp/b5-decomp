#include "GameSource/Director/MomentController/Moments/BrnMomentHardStop.h"
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/MomentController/Moments/BrnMomentHardStop.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT
#include "GameSource/Director/Camera/Behaviours/BehaviourRig.h"        // Camera::Behaviour (the candidates' base accessors)
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"  // Camera::BehaviourIceAnim::SetUseCollisionPolicy
#include "GameShared/GameClasses/Core/CgsStringUtils.h"               // CgsCore::SPrintf
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                 // CgsNumeric::Random
#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.h"   // DebugLog
#include "GameSource/Director/Utils/BrnShotSelector.h"                // ShotSelector::GetCrashShot
#include "GameSource/AttribSys/Enums/CrashEvents.h"                  // AttribSys::Enums::CrashEvents (the analysis bits)
#include "GameSource/AttribSys/Generated/classes/iceanim.h"           // Attrib::Gen::iceanim::ClassKey (SetupShot's tag test)
#include <cmath>                                                      // std::cos (KF_MAX_DOT_PRODUCT_FOR_HARD_STOP's dyn-init)

// BrnDirector::MomentHardStop -- reconstructed from the console executable
// (home file BrnMomentHardStop.cpp; member/parameter names verbatim
// from the declarations).
//
// Bodied here (5 ledger functions):
//   Construct   Prepare   Update
//   SetParameters                     GetName

// File-scope constants, DWARF BrnMomentHardStop.cpp:25 / :26 / :27: `const float32_t`, printed without
// `extern` in the dump (internal linkage), in the global namespace.
//   KF_MAX_ANGLE_FOR_HARD_STOP: 55 degrees. The only image evidence is the double the dynamic initializer
//     of KF_MAX_DOT_PRODUCT_FOR_HARD_STOP loads, 0x8200D520 = 0x3FEEB7C163000000 = 55 * (f64)0.017453292f.
//   KF_MAX_DOT_PRODUCT_FOR_HARD_STOP lives in .bss (0x82FAA848, which reads 0 in the image BY DEFINITION):
//     its CRT initializer 0x82C484E0 does `lfd f1, 0x8200D520; bl cos (0x82C096A0); frsp; stfs 0x82FAA848`
//     and the value is 0x3F12D5E8 (0.57357645f, cos 55 degrees). Update compares the car's up axis
//     against it (`vcmpgtfp.` @0x82271944).
//   KF_MIN_HEIGHT_FOR_HARD_STOP: the 4.0f literal 0x82004EF4 (`lfs` @0x8227196C) the above-ground distance
//     is compared against.
static const f32 KF_MAX_ANGLE_FOR_HARD_STOP = 55.0f;
static const f32 KF_MAX_DOT_PRODUCT_FOR_HARD_STOP = static_cast<f32>(std::cos(0.959931081160903));
static const f32 KF_MIN_HEIGHT_FOR_HARD_STOP = 4.0f;

namespace BrnDirector
{

// DWARF BrnMomentHardStop.cpp:29 / :30 / :31: MomentHardStop's static data (non-const, external linkage),
// the three words ARTIST holds in .data in this order: 0x82CDA53C = 3 (every 3rd high-energy world crash
// forces ultra slo-mo), 0x82CDA540 = 0.01f (the ultra slo-mo timestep scale range MAX), 0x82CDA544 =
// 0.005f (its MIN). Update reloads each of them from memory (`lwz` @0x82271BE0, `lfs` @0x82271C0C /
// @0x82271C2C).
u32 MomentHardStop::KU_CRASHES_BEFORE_FORCE_ULTRA_SLOMO = 3;
f32 MomentHardStop::KF_ULTRA_SLOMO_TIMESTEP_MAX_SCALE = 0.01f;
f32 MomentHardStop::KF_ULTRA_SLOMO_TIMESTEP_MIN_SCALE = 0.005f;

// PS3 BrnMomentHardStop.cpp:42 / :43; expanded by MomentParameterBank::Construct (0x82209E50, 0x82209E64).
void MomentHardStop::Parameters::Construct()
{
    mfDuration           = 3.0f;   // 0x82004270
    mfSpeedDiffThreshold = 5.0f;   // 0x8200426C
}

// The inlined base Moment::Construct, both handle clears,
// both shot infos invalidated ({-1,-1}), and the counter/parameters/ready resets.
void MomentHardStop::Construct()
{
    Moment::Construct();         // inlined in the console build (state/type/inhibit/camera)
    mRigCameraHandleA.Construct();   // the console build zeroes the five handle fields inline
    mRigCameraHandleB.Construct();
    mShotASelectionInfo.miType = -1;
    mShotASelectionInfo.miId   = -1;
    mShotBSelectionInfo.miType = -1;
    mShotBSelectionInfo.miId   = -1;
    muHighEnergyWorldCrashCount = 0;
    muNextShotIndex             = 0;
    mpParameters                = 0;
    mbReady                     = false;
}

// Reset the per-run state and enter SEARCHING.
bool MomentHardStop::Prepare(Camera::BehaviourManager& /*lrBehaviourController*/)
{
    mfRunningTime       = 0.0f;
    mbReady             = false;
    mbCrashingLastFrame = false;
    mbFirstFrame        = true;
    SetState(E_STATE_INVALID_SEARCHING);
    return true;
}

// Adopt the tuning record (no type assert in the console build).
void MomentHardStop::SetParameters(const Moment::Parameters* lpParameters)
{
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

const char* MomentHardStop::GetName() const
{
    return "MomentHardStop";
}

// Drop BOTH rig behaviours if held (each is the guarded handle Release the console
// build inlines: UnSetBehaviourUsedByHandle(pool, key) then clear the five words),
// clear the gates, raise the searching head bit, and park the state machine at
// INACTIVE. Always reports released.
bool MomentHardStop::Release()
{
    mRigCameraHandleA.Release();
    mRigCameraHandleB.Release();
    SetConditionsNotMet();
    SetCanSwitchToMeNow(false);
    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
    SetState(E_STATE_INVALID_INACTIVE);
    return true;
}

// The per-frame hard-stop state machine:
//   SEARCHING        evaluate crash eligibility; on a hit, snapshot the crash
//                    analysis, select the preferred (A) and fallback (B) crash
//                    shots, allocate both rig behaviours, roll the ultra-slo-mo,
//                    and enter FOUND_PREPARING.
//   FOUND_PREPARING  log per-candidate failures; both failed -> Release (the
//                    virtual) and back to SEARCHING; a candidate switchable
//                    pick it (A preferred), release the loser, enter VALID and
//                    RUN THE VALID BODY THE SAME FRAME (the console build's goto into the
//                    state-3 body -- the switch falls through).
//   VALID            mirror the winner's produced camera + its shot-selection
//                    info + the crash analysis + the optional ultra-slo-mo
//                    sim-time scale; integrate the running time; drop back to
//                    SEARCHING when the keep conditions lapse.
// The epilogue always clears the first-frame latch and re-latches
// mbCrashingLastFrame from the shared info.
// Locals are DWARF's (_compile/BrnDirectorUnity.cpp, BrnMomentHardStop.cpp:98..:384): the two
// lBehaviourIceAnim blocks (:270 / :278), the three lacMessage buffers (:241 / :298 / :313), lbCameraFinished
// (:355), lbSlowCrashFinished (:361), lbFirstFrameOfCrashing (:99), lbCrashConditionsMet (:101), leGroup (:122),
// lpShotRefA / lpShotRefB (:160 / :161). ARTIST 0x82271438 keeps the three buffers in separate frame slots
// (0xF0 / 0x70 / 0xB0) and reloads the shared-info members at every use.
void MomentHardStop::Update(f32 lfTimeStep, Camera::BehaviourManager& lBehaviourManager,
                            const MomentSharedInfo& lSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 92);

    switch (GetState())
    {
    case E_STATE_INVALID_SEARCHING:
    {
        using namespace AttribSys::Enums;   // DWARF cpp:98

        // The crash-start bit of the live analysis (0x20, `rlwinm 27,31,31` @0x822718B8), then the gates.
        const bool lbFirstFrameOfCrashing = (lSharedInfo.mpCrashAnalysis->mxEventFlags & CrashEvents::CrashStart) != 0;
        bool lbCrashConditionsMet =
            lbFirstFrameOfCrashing
            && !lSharedInfo.mpGameState->mbRoadRageTotalled
            && lSharedInfo.mpGameState->mbCanUseSlomo
            && lSharedInfo.mbAllowHardStopMoment
            && (lSharedInfo.mpPlayerCrashInfo->mbHardstopVsWall || lSharedInfo.mpPlayerCrashInfo->mbHardStopVsAI)
            && lSharedInfo.mpPlayerCar->mRaceCarState.mTransform.yAxis.GetY() > KF_MAX_DOT_PRODUCT_FOR_HARD_STOP
            && lSharedInfo.mpPlayerCar->mRaceCarState.mAboveGroundTestResult.mbValid
            && lSharedInfo.mpPlayerCar->mRaceCarState.mAboveGroundTestResult.mfVerticalDistance < KF_MIN_HEIGHT_FOR_HARD_STOP
            && !lSharedInfo.mpGameState->mbGoToCrashModeAfterIntro;

        // ARTIST materialises both bools: the chain's value (0x82271988 / 0x8227198C clrlwi) and then this
        // || (0x82271998..0x822719B0: the force byte normalised to 0/1, clrlwi, cmplwi, eq to the not-met
        // block at 0x82271D5C), and lays the inhibited / not-met blocks out last.
        lbCrashConditionsMet = lbCrashConditionsMet || lSharedInfo.mbForceCollisionPolicysToStart;
        if (lbCrashConditionsMet)
        {
            if (!IsInhibited())
            {
                meCrashType = lSharedInfo.mpPlayerTracker->GetCrashType();

                ShotSelector::EGroup leGroup;   // DWARF cpp:122
                switch (lSharedInfo.mpPlayerTracker->GetCrashType())
                {
                case 1:  leGroup = ShotSelector::E_GROUP_LOW_ENERGY_CRASH;  break;
                case 2:  leGroup = ShotSelector::E_GROUP_NORMAL_CRASH;      break;
                case 3:  leGroup = ShotSelector::E_GROUP_HIGH_ENERGY_CRASH; break;
                default:
                    CGS_FAIL_AT("Unhandled crash type", CGS_ARTIST_FILE, 146);   // ARTIST 0x822719F0: plain assert, cpp line 146
                    leGroup = ShotSelector::E_GROUP_NORMAL_CRASH;
                    break;
                }
                if ((lSharedInfo.mpGameState->meEventType == 3 || lSharedInfo.mpGameState->meEventType == 0)
                    && lSharedInfo.mpPlayerTracker->GetCrashType() == 3)
                {
                    leGroup = ShotSelector::E_GROUP_NORMAL_CRASH;
                }
                mCrashAnalysisUsedAtSelection = *lSharedInfo.mpCrashAnalysis;

                // Shot A: the aftertouch set when the forced top-down world crash holds, else the
                // side the analysis suggests; shot B: the generic property-4 fallback. Three call statements:
                // the PS3 line table puts the forced-path call on cpp:174, the left-side test on :179 and the
                // two side calls on :187 / :197 (preferred shot properties 1 / 2); the XDK then merges the
                // call tail as ARTIST's 0x82271A7C..0x82271AB8 does, where a ? 1u : 2u argument becomes
                // cntlzw arithmetic.
                const Attrib::RefSpec* lpShotRefA;   // DWARF cpp:160
                const Attrib::RefSpec* lpShotRefB;   // DWARF cpp:161
                if (lSharedInfo.mbForceNextWorldCrashToBeFastTopDown && lSharedInfo.mpPlayerCrashInfo->mbHardstopVsWall)
                {
                    lpShotRefA = lSharedInfo.mpShotSelector->GetCrashShot(
                        lSharedInfo.mpCrashAnalysis->mxEventFlags, &mShotASelectionInfo, 0, 0, 4, leGroup);
                }
                else if (mCrashAnalysisUsedAtSelection.mbSuggestLeftOfLineOfAction)
                {
                    lpShotRefA = lSharedInfo.mpShotSelector->GetCrashShot(
                        lSharedInfo.mpCrashAnalysis->mxEventFlags, &mShotASelectionInfo, 1, 0, 0, leGroup);
                }
                else
                {
                    lpShotRefA = lSharedInfo.mpShotSelector->GetCrashShot(
                        lSharedInfo.mpCrashAnalysis->mxEventFlags, &mShotASelectionInfo, 2, 0, 0, leGroup);
                }
                lpShotRefB = lSharedInfo.mpShotSelector->GetCrashShot(
                    lSharedInfo.mpCrashAnalysis->mxEventFlags, &mShotBSelectionInfo, 0, 0, 4, leGroup);

                lBehaviourManager.NewBehaviour(*lpShotRefA, &mRigCameraHandleA, 0, this, 1);
                lBehaviourManager.NewBehaviour(*lpShotRefB, &mRigCameraHandleB, 0, this, 1);
                SetupShot(&mRigCameraHandleA, lpShotRefA);
                SetupShot(&mRigCameraHandleB, lpShotRefB);

                mbUsingA = false;
                SetCanSwitchToMeNow(false);
                mfRunningTime = 0.0f;
                SetState(E_STATE_INVALID_FOUND_PREPARING);
                GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_FOR_BEHAVIOUR_TO_PREPARE);

                // Every KU_CRASHES_BEFORE_FORCE_ULTRA_SLOMOth high-energy world crash
                // (type 3, mode -1, analysis bit 3) rolls a random ultra-slo-mo scale.
                mbForceUltraSloMo = false;
                if (meCrashType == 3
                    && lSharedInfo.mpGameState->meEventType == -1
                    && (mCrashAnalysisUsedAtSelection.mxEventFlags & CrashEvents::WorldImpact) != 0)
                {
                    if (muHighEnergyWorldCrashCount % KU_CRASHES_BEFORE_FORCE_ULTRA_SLOMO == 0)
                    {
                        // The console inlines Random's LCG draw (the seed@+0x20 / ring@+0x28
                        // AddRandomFloatToBuffer step + the [1,2)->range map) == the
                        // committed RandomFloat(min, max).
                        mfUltraSloMoTimestepScale = lSharedInfo.mpRandom->RandomFloat(
                            KF_ULTRA_SLOMO_TIMESTEP_MIN_SCALE, KF_ULTRA_SLOMO_TIMESTEP_MAX_SCALE);
                        mbForceUltraSloMo = true;
                    }
                    ++muHighEnergyWorldCrashCount;
                }

                // The selection log line: "Hardstop: Front Rear Left Right  Use L/R".
                char lacMessage[64];   // DWARF cpp:241
                CgsCore::SPrintf(lacMessage, 64, "Hardstop: %s%s%s%s %s",
                                 (mCrashAnalysisUsedAtSelection.mxEventFlags & CrashEvents::FrontImpact) ? "Front " : "",
                                 (mCrashAnalysisUsedAtSelection.mxEventFlags & CrashEvents::RearImpact)  ? "Rear "  : "",
                                 (mCrashAnalysisUsedAtSelection.mxEventFlags & CrashEvents::LeftImpact)  ? "Left "  : "",
                                 (mCrashAnalysisUsedAtSelection.mxEventFlags & CrashEvents::RightImpact) ? "Right " : "",
                                 mCrashAnalysisUsedAtSelection.mbSuggestLeftOfLineOfAction ? "Use L" : "Use R");
                lSharedInfo.mpDebugLog->Append(lacMessage, rw::RGBA(0, 255, 128, 255));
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
        break;
    }

    case E_STATE_INVALID_FOUND_PREPARING:
    {
        // Per-candidate failure logging (name + validity dump).
        if (mRigCameraHandleA.Get()->HasFailed())
        {
            const Camera::BehaviourIceAnim& lBehaviourIceAnim = *static_cast<Camera::BehaviourIceAnim*>(mRigCameraHandleA.Get());   // DWARF cpp:270
            lSharedInfo.mpDebugLog->Append("Hardstop: Camera A failed", rw::RGBA(0, 0, 255, 255));
            lSharedInfo.mpDebugLog->Append(lBehaviourIceAnim.GetDebugParametersName(), rw::RGBA(255, 255, 255, 255));
            mRigCameraHandleA.GetCamera().GetState().GetValidityAccount().Print(*lSharedInfo.mpDebugLog);
        }
        if (mRigCameraHandleB.Get()->HasFailed())
        {
            const Camera::BehaviourIceAnim& lBehaviourIceAnim = *static_cast<Camera::BehaviourIceAnim*>(mRigCameraHandleB.Get());   // DWARF cpp:278
            lSharedInfo.mpDebugLog->Append("Hardstop: Camera B failed", rw::RGBA(0, 0, 255, 255));
            lSharedInfo.mpDebugLog->Append(lBehaviourIceAnim.GetDebugParametersName(), rw::RGBA(255, 255, 255, 255));
            mRigCameraHandleB.GetCamera().GetState().GetValidityAccount().Print(*lSharedInfo.mpDebugLog);
        }

        if (mRigCameraHandleA.Get()->HasFailed() && mRigCameraHandleB.Get()->HasFailed())
        {
            Release();   // the live-vtable call (slot 4)
            SetState(E_STATE_INVALID_SEARCHING);
            break;
        }

        if (mRigCameraHandleA.Get()->CanSwitchToMeNow())
        {
            char lacMessage[64];   // DWARF cpp:298
            mbUsingA = true;
            SetState(E_STATE_VALID);
            CgsCore::SPrintf(lacMessage, 64, "HardstopA: %s", mRigCameraHandleA.Get()->GetDebugParametersName());
            lSharedInfo.mpDebugLog->Append(lacMessage, rw::RGBA(0, 255, 128, 255));
            CgsCore::SPrintf(lacMessage, 64, "HardstopB: %s", mRigCameraHandleB.Get()->GetDebugParametersName());
            lSharedInfo.mpDebugLog->Append(lacMessage, rw::RGBA(0, 255, 128, 255));
            mRigCameraHandleB.Release();
        }
        else if (mRigCameraHandleB.Get()->CanSwitchToMeNow())
        {
            char lacMessage[64];   // DWARF cpp:313
            mbUsingA = false;
            SetState(E_STATE_VALID);
            CgsCore::SPrintf(lacMessage, 64, "HardstopA: %s", mRigCameraHandleA.Get()->GetDebugParametersName());
            lSharedInfo.mpDebugLog->Append(lacMessage, rw::RGBA(0, 255, 128, 255));
            CgsCore::SPrintf(lacMessage, 64, "HardstopB: %s", mRigCameraHandleB.Get()->GetDebugParametersName());
            lSharedInfo.mpDebugLog->Append(lacMessage, rw::RGBA(0, 255, 128, 255));
            mRigCameraHandleA.Release();
        }
        else
        {
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
            break;
        }
    }
        // fall through -- the console build runs the VALID body the same frame it picks a winner

    case E_STATE_VALID:
    {
        SetCanSwitchFromMeNow(false);
        GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTFROM_MONEY_SHOT);

        // Mirror the winner (camera + its shot-selection info), attach the crash
        // analysis, raise the per-frame hard-stop state flag, and (when rolled)
        // force the ultra-slo-mo sim-time scale.
        if (mbUsingA)
        {
            SetCamera(mRigCameraHandleA.GetCamera());
            GetNonConstCamera().SetShotSelectionInfo(mShotASelectionInfo);
        }
        else
        {
            SetCamera(mRigCameraHandleB.GetCamera());
            GetNonConstCamera().SetShotSelectionInfo(mShotBSelectionInfo);
        }
        GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_HARD_STOP_CAMERA, true);
        GetNonConstCamera().SetAnalysis(&mCrashAnalysisUsedAtSelection);
        if (mbForceUltraSloMo)
            GetNonConstCamera().GetEffects().SetSimTimeScale(mfUltraSloMoTimestepScale);

        // The active candidate's own switch-from gate.
        bool lbCameraFinished =   // DWARF cpp:355
            (mbUsingA && mRigCameraHandleA.Get()->CanSwitchFromMeNow())
            || (!mbUsingA && mRigCameraHandleB.Get()->CanSwitchFromMeNow());

        mfRunningTime += lfTimeStep;

        // Not crashing last frame, the active candidate releasable, no crash in progress now, and the
        // selected crash was type 1.
        bool lbSlowCrashFinished =   // DWARF cpp:361
            !mbCrashingLastFrame
            && lbCameraFinished
            && lSharedInfo.mpPlayerTracker->GetCrashType() == 0
            && meCrashType == 1;

        if (!GetNonConstCamera().GetState().IsFlagSet(Camera::CameraState::E_FLAG_VALID)
            || !lSharedInfo.mpGameState->mbCanUseSlomo
            || (lbCameraFinished && meCrashType != 1)
            || lbSlowCrashFinished)
        {
            Release();   // the live-vtable call (slot 4)
            SetState(E_STATE_INVALID_SEARCHING);
        }
        break;
    }

    default:
        CGS_FAIL_AT("unhandled case in switch", CGS_ARTIST_FILE, 384);
        break;
    }

    mbFirstFrame        = false;
    mbCrashingLastFrame = lSharedInfo.mpGameState->mbCrashActive;
}

// DWARF BrnMomentHardStop.cpp:440. ARTIST keeps no copy of it (no function of the name) and expands it twice
// in Update (0x82271B28..0x82271B50 / 0x82271B54..0x82271B7C): a shot whose reference carries the iceanim
// class key (the 8-byte compare against 0x4643E379A996C1EE) turns on the allocated behaviour's collision
// policy.
void MomentHardStop::SetupShot(Camera::BehaviourHandle<Camera::Behaviour>* lpShot, const Attrib::RefSpec* lpShotRef)
{
    if (lpShotRef->GetClassKey() == static_cast<u64>(Attrib::Gen::iceanim::ClassKey()))
    {
        Camera::BehaviourIceAnim* lpBehaviour = static_cast<Camera::BehaviourIceAnim*>(lpShot->Get());   // DWARF cpp:444
        lpBehaviour->SetUseCollisionPolicy(true);
    }
}

}

// ---- [FX-DIRECTOR 2026-09-24] the vtable one-liners the moment factory needs --------------------
// MomentController::NewMoment's AllocateVoid<MomentHardStop> placement-constructs the moment, which emits its
// vftable, so every slot needs a body. Read off the console vftable off_820073EC (AllocateVoid<MomentHardStop>
// @0x8222E528 stores it at +0) and the ICF-folded slot bodies it points at:
//   slot 5 Destruct         0x8284CB38  `blr` (the one empty body all twelve moments share)
//   slot 7 GetInstanceType  0x827E2F38  `li r3, 0 ; blr` -- E_MOMENT_HARD_STOP
namespace BrnDirector
{
void MomentHardStop::Destruct()
{
    // 0x8284CB38 is a lone `blr`: nothing to tear down.
}

Moment::EType MomentHardStop::GetInstanceType()
{
    return E_MOMENT_HARD_STOP;   // li r3, 0
}
}

#undef CGS_ARTIST_FILE
