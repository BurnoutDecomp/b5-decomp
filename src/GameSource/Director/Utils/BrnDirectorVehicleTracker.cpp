// ============================================================================
// GameSource/Director/Utils/BrnDirectorVehicleTracker.cpp
//
// Bodies for BrnDirector::VehicleTracker: Construct (reset) and Update @0x8223B1A8
// (the per-frame sample/classify/ramp). GetImplicitVelocity @0x82205F70 is defined
// inline in the header. Reconstructed against the X360 binary's member layout (see
// the header's LAYOUT block).
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorVehicleTracker.cpp"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "rw/math/fpu/scalar_operation.h"      // rw::math::fpu::Clamp
#include "rw/math/vpu/vector3_operation.h"   // Vector3 lane ops
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"      // the REAL DirectorIO::InputBuffer
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"           // Camera::VehicleInfo (the race-car array)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatus::GetCurrentTimeStep

namespace BrnDirector
{

// THE PRIVATE `namespace DirectorIO { VehicleInfo; TimerStatusInterface; InputBuffer; }` SLICE
// THAT LIVED HERE IS GONE (2026-08-29, crash-camera wave). It was an ODR fork of types whose
// real home is DirectorModule/BrnDirectorModuleIO.h, and every accessor on it was declared and
// never defined -- which is precisely why VehicleTracker::Update could not link and why its
// caller in MainDirector::PreSceneQueryUpdate stayed gated for so long. Update now reads the
// real InputBuffer; see the notes at each re-fitted read.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// DWARF BrnDirectorVehicleTracker.h:65 / :68 -- the crash-energy bands, read out of the image with
// tools/re/x360rd.py (the "writable .data has nothing to read" note that gated the classifier was
// wrong: the bytes are in the image, only Hex-Rays declines to print them):
//     0x82CDA548 = 0x42480000 = 50.0   (the `fsubs f11, maxMPH, [548]` operand @0x8223B3E8)
//     0x82CDA54C = 0x41A00000 = 20.0   (the `fsubs f13, maxMPH, [54C]` operand @0x8223B3F0)
// A crash under (top speed - 50 mph) is LOW energy, under (top speed - 20 mph) NORMAL, else HIGH.
// ----------------------------------------------------------------------------
f32 VehicleTracker::sfMinSpeedBelowMaxMPHForNormalCrash    = 50.0f;
f32 VehicleTracker::sfMinSpeedBelowMaxMPHForHighSpeedCrash = 20.0f;
// The race-end ramp tunables, writable data at 0x82CDA550..0x82CDA558 (DWARF BrnDirectorVehicleTracker.h:71 / :74 / :77).
f32 VehicleTracker::KF_DISTANCE_TO_FINISH_BEFORE_FULL_EFFECTS = 500.0f;
f32 VehicleTracker::KF_DISTANCE_TO_FINISH_BEFORE_EFFECTS       = 1000.0f;
f32 VehicleTracker::KF_RACE_END_EFFECT_BLEND_FACTOR            = 0.05f;

// ----------------------------------------------------------------------------
// BrnDirector::VehicleTracker::Construct @0x821F77A8.
// Preserve the history journals and crash-class word; this reset only writes
// the five native fields below and calls the real score-data clear.
// ----------------------------------------------------------------------------
void VehicleTracker::Construct()
{
    mbFirstFrame = true;
    miVehicleIndex = -1;
    mScoreData.ClearData();
    mfRaceEndEffectAmount = 0.0f;
    mbIsFirstFrameOfCrash = false;
}

// ----------------------------------------------------------------------------
// BrnDirector::VehicleTracker::Update @0x8223B1A8
// ----------------------------------------------------------------------------
void VehicleTracker::Update(
    const GameState* lpGameState,
    const DirectorIO::InputBuffer* lpInput,
    EActiveRaceCarIndex lePlayerCarIndex,
    bool lbForceNextWorldCrashToBeFastTopDown)
{
    CGS_ASSERT_AT(lpGameState != NULL, "lpGameState != NULL", CGS_ARTIST_FILE, 60);
    CGS_ASSERT_AT(lpInput != NULL, "lpInput != NULL", CGS_ARTIST_FILE, 61);
    CGS_ASSERT_AT(miVehicleIndex != -1, "miVehicleIndex != -1", CGS_ARTIST_FILE, 63);
    CGS_ASSERT_AT(lpInput->GetUsedRaceCars()->IsBitSet(static_cast<u32>(miVehicleIndex)),
               "lpInput->GetUsedRaceCars()->IsBitSet(miVehicleIndex)", CGS_ARTIST_FILE, 64);

    // The race car's record, copied (VehicleInfo's copy constructor, 0x8223B370).
    Camera::VehicleInfo lVehicle = lpInput->GetRaceCarInfo()[miVehicleIndex];   // DWARF :66

    const f32 lfSimTimeStep =   // :68
        lpInput->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();

    mbIsFirstFrameOfCrash = false;

    // Crash-energy classification (only for the player car).
    if (miVehicleIndex == lePlayerCarIndex)
    {
        if (!lVehicle.mRaceCarState.mbCrashing)
        {
            meCrashType = E_CRASH_NOT_CRASHING;
        }
        else if (meCrashType == E_CRASH_NOT_CRASHING)
        {
            mbIsFirstFrameOfCrash = true;

            // @0x8223B3B8..0x8223B414. A NaN speed fails both `<` tests and lands HIGH.
            if (lbForceNextWorldCrashToBeFastTopDown && lpInput->GetPlayerCrashInfo()->mbHardstopVsWall)
            {
                meCrashType = E_CRASH_HIGH_ENERGY;
            }
            else
            {
                const f32 lfSpeedMPH        = lpInput->GetPlayerCrashInfo()->mfSpeedMPH;                                     // :90
                const f32 lfNormalThreshold = lVehicle.mRaceCarState.mfMaxSpeedMPH - sfMinSpeedBelowMaxMPHForNormalCrash;    // :91
                const f32 lfHighThreshold   = lVehicle.mRaceCarState.mfMaxSpeedMPH - sfMinSpeedBelowMaxMPHForHighSpeedCrash; // :92
                if (lfSpeedMPH < lfNormalThreshold)
                    meCrashType = E_CRASH_LOW_ENERGY;
                else if (lfSpeedMPH < lfHighThreshold)
                    meCrashType = E_CRASH_NORMAL;
                else
                    meCrashType = E_CRASH_HIGH_ENERGY;
            }
        }
    }

    if (miVehicleIndex == lePlayerCarIndex)   // PS3 :111, tested again
    {
        mScoreData = *lpInput->GetPlayerScoreData();
    }

    // Push this frame's samples into the history journals: seed every slot on the first
    // frame (so the window reads as steady state), then push one newest sample thereafter.
    if (mbFirstFrame)
    {
        mMphJournal.SetAll(lpInput->GetRaceCarInfo()[miVehicleIndex].mRaceCarState.mfSpeedMPH);
        mTimestepJournal.SetAll(0.0f);
        mPositionJournal.SetAll(lpInput->GetRaceCarInfo()[miVehicleIndex].mRaceCarState.mTransform.Pos());
        mLinearVelocityJournal.SetAll(lpInput->GetRaceCarInfo()[miVehicleIndex].mRaceCarState.mLinearVelocity);
    }
    else
    {
        mMphJournal.SetCurrent(lpInput->GetRaceCarInfo()[miVehicleIndex].mRaceCarState.mfSpeedMPH);
        mTimestepJournal.SetCurrent(lfSimTimeStep);
        mPositionJournal.SetCurrent(lpInput->GetRaceCarInfo()[miVehicleIndex].mRaceCarState.mTransform.Pos());
        mLinearVelocityJournal.SetCurrent(lpInput->GetRaceCarInfo()[miVehicleIndex].mRaceCarState.mLinearVelocity);
    }

    // Ramp the race-end cinematic effect amount: only while racing in a race event; it is zero otherwise.
    // The event type test is `lwz 0x120(gameState) ; cmpwi 0` at 0x8223B694 (a race; the member is s32 here).
    if (lpGameState->GetCurrentEventState() == GameState::E_EVENT_STATE_RACING && lpGameState->meEventType == 0)
    {
        f32 lfDesiredRaceEndAmount;   // :134
        if (mScoreData.GetDistanceToFinishLive() < KF_DISTANCE_TO_FINISH_BEFORE_EFFECTS)
        {
            if (mScoreData.GetDistanceToFinishLive() < KF_DISTANCE_TO_FINISH_BEFORE_FULL_EFFECTS)
            {
                lfDesiredRaceEndAmount = 1.0f;
            }
            else
            {
                lfDesiredRaceEndAmount = 1.0f - rw::math::fpu::Clamp(
                    (mScoreData.GetDistanceToFinishLive() - KF_DISTANCE_TO_FINISH_BEFORE_FULL_EFFECTS)
                        / (KF_DISTANCE_TO_FINISH_BEFORE_EFFECTS - KF_DISTANCE_TO_FINISH_BEFORE_FULL_EFFECTS),
                    0.0f, 1.0f);
            }
        }
        else
        {
            lfDesiredRaceEndAmount = 0.0f;
        }

        mfRaceEndEffectAmount += (lfDesiredRaceEndAmount - mfRaceEndEffectAmount) * KF_RACE_END_EFFECT_BLEND_FACTOR;
    }
    else
    {
        mfRaceEndEffectAmount = 0.0f;
    }

    mbFirstFrame = false;   // PS3 :161
}

} // namespace BrnDirector

#undef CGS_ARTIST_FILE
