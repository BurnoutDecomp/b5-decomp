// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. StuntOffencesManager::GetTailgateeIndex 0x82613960): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/StuntOffences/BrnStuntOffencesManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"   // RaceCarPhysics (GetTransform/GetAngularVelocity/GetLinearVelocity/GetNumberOfWheelsOnTheGround/IsCrashing)
#include "GameSource/Math/BrnMathUtils.h"                                      // BrnMath::Flatten
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"        // BrnPhysics::Vehicle::RaceCarState (OutputStuntsInProgress publishes into it BY NAME)
#include "GameShared/GameClasses/Core/CgsAssert.h"                             // CgsDev::Assert::{Begin,Fire,End}Assert
#include "rw/math/vpu/vector3_operation.h"                                     // rw::math::vpu::{Dot, Add, Subtract, Mult, Normalize, Magnitude, MagnitudeSquared, Max, Abs}
#include "rw/math/vpu/matrix44affine_operation.h"                             // rw::math::vpu::InverseOfMatrixWithOrthonormal3x3, operator*
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "rw/math/vpu/vector2_operation.h"                                     // rw::math::vpu::{Magnitude, Normalize, IsZero, Dot} (Vector2)
#include "rw/math/fpu/constants.h"                                             // rw::math::fpu::{RADIANS_TO_DEGREES, PI}
#include "GameSource/GameState/BrnGameEvents.h"                                // InProgressStuntEvent, CompletedStuntEvent, RequestGameTrainingEvent
#include "SharedClasses/Progression/BrnTrainingTypes.h"                          // BrnProgression::E_TRAINING_TYPE_BARREL_ROLL_FAILED
#include <cfloat>
#include <cmath>      // std::atan2, std::fabs, std::sqrt, std::cos, std::floor
#include <cstddef>    // offsetof
#include <cstring>    // std::memmove
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemCpy

namespace vpu = rw::math::vpu;

// ============================================================================================
// MODULE-STATIC rdata thresholds. DWARF declares these as file-scope `extern const float32_t`
// (BrnStuntOffencesManager.h:260-271). FLAG: the X360 inlined the literals into the function asm,
// so the NUMERIC seeds below are the resolved per-comparison float constants from the pseudocode
// (deg/rad/sec). Every value is from the asm and noted at its use site; the symbolic names mirror
// the DWARF. None are fabricated -- where a constant was NOT in the exports it is flagged in-line.
// ============================================================================================
namespace BrnPhysics
{
    const f32 StuntOffencesManager::KF_MIN_TIME_IN_THE_AIR = 0.38f;   // SetCurrentCarInAirStatus: airtime > 0.38s -> count as a jump
    const f32 StuntOffencesManager::KF_MIN_ANGLE_FOR_AIR_SPIN = 30.0f;   // CheckForRollsAndSpins: spin lane (deg), in progress and completed
    const f32 StuntOffencesManager::KF_MIN_ANGLE_FOR_BARREL_ROLL_COMPLETED = 200.0f;  // CheckForRollsAndSpins: roll lane (deg), completed on landing
    const f32 StuntOffencesManager::KF_MIN_ANGLE_FOR_BARREL_ROLL_IN_PROGRESS = 35.0f;   // CheckForRollsAndSpins: roll lane (deg), in progress
    const f32 StuntOffencesManager::KF_MAX_HANDBREAK_HOLD_TIME = 1.0f;    // CheckForHandBreakTurns: stabilise window (s)
    const f32 StuntOffencesManager::KF_MIN_FOR_HANDBREAK_TURN = 90.0f;   // CheckForHandBreakTurns: deg accumulated -> handbrake turn
    const f32 StuntOffencesManager::KF_HANDBRAKE_STABLE_END_TIME = 1.0f;    // CheckForHandBreakTurns: end-of-turn stable time (s)
    const f32 StuntOffencesManager::KF_MAX_TIME_FOR_CLEAN_LANDING_CHECK = 0.2f;    // CheckForCleanLanding: window (s)
    const f32 StuntOffencesManager::KF_MAX_TIME_FOR_SUCCESSFUL_LANDING_CHECK = 1.0f;    // FLAG: successful-landing countdown seed (s); see CheckForSuccessfulLanding
    const f32 StuntOffencesManager::KF_MAX_ANGLE_FOR_CLEAN_LANDING = 10.0f;   // CheckForCleanLanding: degrees
    const f32 StuntOffencesManager::KF_MIN_AMOUNT_AIR_TIME_FOR_CLEAN_LANDING = 0.75f;   // CheckForCleanLanding: min airtime (s)
    const f32 StuntOffencesManager::KF_MIN_AMOUNT_AIR_TIME_FOR_SUCCESSFUL_LANDING = 0.38f; // CheckForSuccessfulLanding: min airtime (s)
}

namespace
{
    // X360 source file string used by every CgsDev::Assert::FireAssert in this TU.
#define CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE \
        "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/StuntOffences/BrnStuntOffencesManager.cpp"

    // ARTIST initializer 0x82C5EB08 writes the cosine of 0x8209D74C to 0x82FB9E78.
    const f32 KF_TAILGATING_CONE_COS = vpu::Cos(VecFloat(0.346f)).GetFloat();

    // ARTIST initializer 0x82C5EB58, the last of this unit, writes the square of ninety miles an hour (90 at 0x82004F64) to
    // 0x82FB8380. No function of the image reads it and DWARF does not list it: the name is ours.
    const f32 KF_UNREAD_82FB8380 = (CgsCore::KF_MPH_TO_MPS * 90.0f) * (CgsCore::KF_MPH_TO_MPS * 90.0f);
}

namespace BrnPhysics
{
    // ============================================================================================
    // @0x82642408  Update -- per-frame spine for the player's active car.
    // ============================================================================================
    void StuntOffencesManager::Update(Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                                      Vehicle::VehicleDriver* lpaRaceCarDrivers,
                                      EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                      const CgsContainers::BitArray<8>* lpUsedRaceCars,
                                      BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                      f32 lfTimeStep)
    {
        CGS_ASSERT_AT(lpaRaceCarPhysics != 0, "lpaRaceCarPhysics != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 76);
        CGS_ASSERT_AT(lpGameEventQueue != 0, "lpGameEventQueue != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 77);
        CGS_ASSERT_AT(lpUsedRaceCars != 0, "lpUsedRaceCars != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 78);
        CGS_ASSERT_AT(lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                      "lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 79);

        if (lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
        {
            CGS_FAIL_AT("lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 80);
        }
        else if (lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0)
        {
            // 5216 * idx + base  ==  &lpaRaceCarPhysics[idx]  (host indexes by typed pointer)
            Vehicle::RaceCarPhysics* lpCar = &lpaRaceCarPhysics[lePlayerActiveRaceCarIndex];

            SetCurrentCarInAirStatus(lpCar, lfTimeStep);
            CheckForTakenOffLanding(lpCar);
            UpdateInAirRotations(lpCar, lpGameEventQueue, lfTimeStep);
            CheckForRollsAndSpins(lpCar, lpGameEventQueue, lfTimeStep);
            CheckForHandBreakTurns(lpCar, lpGameEventQueue, lfTimeStep);
            CheckForCleanLanding(lpCar, lpGameEventQueue, lfTimeStep);
            CheckForSuccessfulLanding(lpCar, lfTimeStep);
            CheckForDrift(lpCar, lpGameEventQueue, lfTimeStep);
            CheckForConvoy(lpaRaceCarPhysics, lpaRaceCarDrivers, lePlayerActiveRaceCarIndex,
                           lpUsedRaceCars, lfTimeStep);

        }

        OutputStuntsCompleted(lpGameEventQueue);

        // shift IN_THE_AIR_NOW(4) -> IN_THE_AIR_LAST_FRAME(8), clearing all other state bits.
        muCurrentRaceCarState = (muCurrentRaceCarState << 1) & E_CURRENT_CAR_STATE_IN_THE_AIR_LAST_FRAME;
    }

    // ============================================================================================
    // @0x826135A8  SetCurrentCarInAirStatus -- maintain the IN_THE_AIR_NOW state + air timer.
    // ============================================================================================
    void StuntOffencesManager::SetCurrentCarInAirStatus(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                                        f32 lfTimeStep)
    {
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 268);

        s32 liNumberOfWheelsOnTheGround = lpRaceCarPhysics->GetNumberOfWheelsOnTheGround();

        // Reset or crashing: drop the jump and take the current position as the next takeoff point (0x82613660..0x82613688).
        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_CAR_HAS_BEEN_RESET) || lpRaceCarPhysics->IsCrashing())
        {
            mfTimeInTheAirSoFar    = 0.0f;
            mfDistanceInAirSoFar   = 0.0f;
            mfDistanceOfLastJump   = 0.0f;
            mfCompletedAir         = 0.0f;
            mfCompletedAirDistance = 0.0f;
            UnSetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW);
            UnSetCurrentRaceCarState(E_CURRENT_CAR_STATE_LANDING);
            mvPositionAtTakeoff = BrnMath::Flatten(lpRaceCarPhysics->GetPosition());
        }

        if (liNumberOfWheelsOnTheGround == 0 && lpRaceCarPhysics->HasAir() && !lpRaceCarPhysics->IsCrashing())
        {
            SetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW);
        }
        // Touching down after more than a second in the air (0x82001C98).
        else if (liNumberOfWheelsOnTheGround > 0 && liNumberOfWheelsOnTheGround < 4
                 && mfTimeInTheAirSoFar > 1.0f && !lpRaceCarPhysics->IsCrashing())
        {
            SetCurrentRaceCarState(E_CURRENT_CAR_STATE_LANDING);
        }
        else
        {
            UnSetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW);
            UnSetCurrentRaceCarState(E_CURRENT_CAR_STATE_LANDING);
            mvPositionAtTakeoff = BrnMath::Flatten(lpRaceCarPhysics->GetPosition());
        }

        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW))
        {
            mfTimeInTheAirSoFar += lfTimeStep;
            mfLastAirTime = mfTimeInTheAirSoFar;
            SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_IN_AIR);
            if (mfTimeInTheAirSoFar >= KF_MIN_TIME_IN_THE_AIR)
            {
                SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_JUMP_DISTANCE);
            }

            Vector2 lvCurrentPosition = BrnMath::Flatten(lpRaceCarPhysics->GetPosition());
            mfDistanceInAirSoFar = vpu::Magnitude(lvCurrentPosition - mvPositionAtTakeoff);
        }
        else
        {
            if (mfTimeInTheAirSoFar > 0.0f)
            {
                mfCompletedAir = mfTimeInTheAirSoFar;
                SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_AIR);
                if (mfDistanceInAirSoFar > mfDistanceOfLastJump)
                {
                    mfDistanceOfLastJump = mfDistanceInAirSoFar;
                }
            }
            mfTimeInTheAirSoFar  = 0.0f;
            mfDistanceInAirSoFar = 0.0f;
        }
    }

    // ============================================================================================
    // @0x825BB078  CheckForTakenOffLanding -- edge-detect takeoff / land transitions.
    // ============================================================================================
    void StuntOffencesManager::CheckForTakenOffLanding(Vehicle::RaceCarPhysics* lpRaceCarPhysics)
    {
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 367);

        // was-airborne(bit8) && !airborne-now(bit4)  -> JUST_LANDED(bit2)
        // DWARF: GetCurrentRaceCarState x2 / SetCurrentRaceCarState (cpp:52..54 of the dump); ARTIST
        // compares each materialised flag with true / false (cmplwi 1 / 0 at 0x825BB0C4..0x825BB0F4).
        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_LAST_FRAME) == true
            && GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW) == false)
        {
            SetCurrentRaceCarState(E_CURRENT_CAR_STATE_JUST_LANDED);
        }

        // !was-airborne(bit8) && airborne-now(bit4)  -> JUST_TAKEN_OFF(bit1); compute reverse-takeoff.
        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_LAST_FRAME) == false
            && GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW) == true)
        {
            SetCurrentRaceCarState(E_CURRENT_CAR_STATE_JUST_TAKEN_OFF);
            if (!mbKeepCheckingForCleanLanding)   // +0x80 == 0 (asm reads this byte here)
            {
                // dot(forward axis = transform.zAxis @+0x30, linear velocity @+0x50) < 0 -> took off reversed.
                Matrix44Affine lTransform = lpRaceCarPhysics->GetTransform();
                const f32 lfDot = vpu::Dot(lTransform.zAxis, lpRaceCarPhysics->GetLinearVelocity());
                mbTookOffInReverse = (lfDot < 0.0f);
            }
        }
    }

    // ============================================================================================
    // @0x825BB168  UpdateInAirRotations -- integrate body angular velocity (car-space) while airborne.
    // ============================================================================================
    void StuntOffencesManager::UpdateInAirRotations(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                                    BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                                    f32 lfTimeStep)
    {
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 414);
        CGS_ASSERT_AT(lpGameEventQueue != 0, "lpGameEventQueue != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 415);

        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW))
        {
            const Matrix44Affine lInverseCarTransform =
                vpu::InverseOfMatrixWithOrthonormal3x3(lpRaceCarPhysics->ExternallySimulatedBody::GetTransform());
            const Vector3 lAngularVelocityInCarSpace =
                vpu::TransformVector(lpRaceCarPhysics->GetAngularVelocity(), lInverseCarTransform);
            mvCurrentInAirRotations += lAngularVelocityInCarSpace * lfTimeStep;
        }
        else
        {
            mvCurrentInAirRotations.SetZero();
        }
    }

    // ============================================================================================
    // @0x8263B508  CheckForRollsAndSpins -- score AIR SPINS (.y axis) + BARREL ROLLS (.z axis).
    //   mvStuntRollInProgress (+0x10): .y(+0x14) = the car's yaw axis (air spin), .z(+0x18) = its
    //   long axis (barrel roll), both the running max of |car-space angle| in radians:
    //     .y * deg > KF_MIN_ANGLE_FOR_AIR_SPIN (30)                 ->  AIR_SPIN, in progress and completed
    //     .z * deg > KF_MIN_ANGLE_FOR_BARREL_ROLL_IN_PROGRESS (35)  ->  BARREL_ROLL in progress
    //     .z * deg > KF_MIN_ANGLE_FOR_BARREL_ROLL_COMPLETED (200)   ->  BARREL_ROLL completed + whole-roll count
    // ============================================================================================
    void StuntOffencesManager::CheckForRollsAndSpins(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                                     BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                                     f32 lfTimeStep)
    {
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 1182);
        CGS_ASSERT_AT(lpGameEventQueue != 0, "lpGameEventQueue != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 1183);

        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW) && !lpRaceCarPhysics->IsCrashing()
            && !GetCurrentRaceCarState(E_CURRENT_CAR_STATE_CAR_HAS_BEEN_RESET))
        {
            Vector3 lAbsCurrentRotation = vpu::Abs(mvCurrentInAirRotations);
            mvStuntRollInProgress = vpu::Max(lAbsCurrentRotation, mvStuntRollInProgress);

            // An air spin takes over from a handbrake turn.
            if (mvStuntRollInProgress.GetY().GetFloat() * rw::math::fpu::RADIANS_TO_DEGREES > KF_MIN_ANGLE_FOR_AIR_SPIN)
            {
                SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_AIR_SPIN);
                mfInProgressAirSpinAngle = mvStuntRollInProgress.GetY().GetFloat();
                ClearCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_HANDBREAK_TURN);
                mfHandBreakAngleSoFar = 0.0f;
                mbHandbreakTurnAttempting = false;
            }

            if (mvStuntRollInProgress.GetZ().GetFloat() * rw::math::fpu::RADIANS_TO_DEGREES > KF_MIN_ANGLE_FOR_BARREL_ROLL_IN_PROGRESS)
            {
                SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_BARREL_ROLL);
                mfInProgressBarrelRollAngle = mvStuntRollInProgress.GetZ().GetFloat();
            }
        }
        else
        {
            if (!lpRaceCarPhysics->IsCrashing() && !GetCurrentRaceCarState(E_CURRENT_CAR_STATE_CAR_HAS_BEEN_RESET)
                && GetCurrentRaceCarState(E_CURRENT_CAR_STATE_JUST_LANDED))
            {
                if (mvStuntRollInProgress.GetY().GetFloat() * rw::math::fpu::RADIANS_TO_DEGREES > KF_MIN_ANGLE_FOR_AIR_SPIN)
                {
                    SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_AIR_SPIN);
                    mfCompletedAirSpinAngle = mvStuntRollInProgress.GetY().GetFloat();
                }
                if (mvStuntRollInProgress.GetZ().GetFloat() * rw::math::fpu::RADIANS_TO_DEGREES > KF_MIN_ANGLE_FOR_BARREL_ROLL_COMPLETED)
                {
                    SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_BARREL_ROLL);

                    mfCompletedBarrelRollAngle = mvStuntRollInProgress.GetZ().GetFloat();
                    miCompletedBarrelRolls = static_cast<s32>(rw::math::fpu::Round(
                        (mfCompletedBarrelRollAngle * rw::math::fpu::RADIANS_TO_DEGREES) * (1.0f / 360.0f)));   // 1/360 at 0x82004920
                }
                // Not in the PS3 build: a barrel roll with a spin of 35 degrees or more also completes stunt 0x800
                // (0x8263B730..0x8263B764).
                if (miCompletedBarrelRolls >= 1
                    && mfCompletedAirSpinAngle * rw::math::fpu::RADIANS_TO_DEGREES >= KF_MIN_ANGLE_FOR_BARREL_ROLL_IN_PROGRESS)
                {
                    miCompletedAirSpinTurns = 1;
                    muStuntActionComplete |= 0x800u;
                }
            }

            // A roll cut short by a crash or a reset asks for the "barrel roll failed" tip.
            if ((lpRaceCarPhysics->IsCrashing() || GetCurrentRaceCarState(E_CURRENT_CAR_STATE_CAR_HAS_BEEN_RESET))
                && mvStuntRollInProgress.GetZ().GetFloat() * rw::math::fpu::RADIANS_TO_DEGREES > KF_MIN_ANGLE_FOR_BARREL_ROLL_IN_PROGRESS)
            {
                BrnGameState::GameStateModuleIO::RequestGameTrainingEvent lRequestTraining;
                lRequestTraining.meTrainingType = BrnProgression::E_TRAINING_TYPE_BARREL_ROLL_FAILED;
                lpGameEventQueue->AddGameEvent(lRequestTraining);
            }

            mvStuntRollInProgress.SetZero();
        }
    }

    // ============================================================================================
    // @0x825E3A38  CheckForHandBreakTurns -- accumulate heading change while the handbrake is active.
    // ============================================================================================
    void StuntOffencesManager::CheckForHandBreakTurns(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                                      BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                                      f32 lfTimeStep)
    {
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 1088);
        CGS_ASSERT_AT(lpGameEventQueue != 0, "lpGameEventQueue != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 1089);

        // Breaker @0x825E3ACC reads mPreviousControls.mfHandBrake (+0x1090+0x0C).
        // DWARF cpp:605/:606 lfAngleChange / lfBearing, cpp:624/:625 lvRaceCarPosition / lvRaceCarAtVector. ARTIST 0x825E3AB4..
        // 0x825E3C18: the wrap of the bearing change is an if / else on -PI and PI (0x82004964 / 0x8208F5FC, 2PI 0x82001C94),
        // and the position is stored after the angle (0x825E3B94).
        f32 lfAngleChange;
        f32 lfBearing;

        if (!mbHandbreakTurnAttempting)
        {
            if (lpRaceCarPhysics->GetPreviousControls()->mfHandBrake > 0.0f)
            {
                mvRaceCarPositionLastFrame.SetZero();
                mfBearingLastFrame       = 0.0f;
                mfHandBreakAngleSoFar    = 0.0f;
                mfHandBrakeStabiliseTime = 0.0f;
                mbHandbreakTurnAttempting = true;
            }
        }

        if (mbHandbreakTurnAttempting)
        {
            Vector3 lvRaceCarPosition = lpRaceCarPhysics->GetTransform().wAxis;
            Vector3 lvRaceCarAtVector = lpRaceCarPhysics->GetTransform().zAxis;
            lfBearing = static_cast<f32>(std::atan2(lvRaceCarAtVector.Z(), lvRaceCarAtVector.X()));

            if (mfBearingLastFrame != 0.0f)
            {
                lfAngleChange = lfBearing - mfBearingLastFrame;
            }
            else
            {
                lfAngleChange = 0.0f;
            }

            if (lfAngleChange <= -rw::math::fpu::PI)
            {
                lfAngleChange += 2.0f * rw::math::fpu::PI;
            }
            else if (lfAngleChange >= rw::math::fpu::PI)
            {
                lfAngleChange -= 2.0f * rw::math::fpu::PI;
            }

            mfHandBreakAngleSoFar += lfAngleChange * rw::math::fpu::RADIANS_TO_DEGREES;
            mfBearingLastFrame     = lfBearing;
            mvRaceCarPositionLastFrame = lvRaceCarPosition;

            if (rw::math::fpu::Abs(mfHandBreakAngleSoFar) > KF_MIN_FOR_HANDBREAK_TURN)
            {
                mfInProgressHandbreakTurnAngle = rw::math::fpu::Abs(mfHandBreakAngleSoFar);
                muStuntActionInProgress |= E_STUNT_ACTION_IN_PROGRESS_HANDBREAK_TURN;
            }

            if (!lpRaceCarPhysics->GetAllWheelsHaveTraction())
            {
                mfHandBrakeStabiliseTime = 0.0f;
            }
            else
            {
                mfHandBrakeStabiliseTime += lfTimeStep;
                if (mfHandBrakeStabiliseTime >= KF_HANDBRAKE_STABLE_END_TIME)
                {
                    mbHandbreakTurnAttempting = false;
                    if (muStuntActionInProgress & E_STUNT_ACTION_IN_PROGRESS_HANDBREAK_TURN)
                    {
                        mfCompletedHandbreakTurnAngle = rw::math::fpu::Abs(mfHandBreakAngleSoFar);
                        muStuntActionComplete |= E_STUNT_ACTION_COMPLETE_HANDBREAK_TURN;
                    }
                }
            }
        }
    }

    // ============================================================================================
    // @0x82614580  CheckForCleanLanding -- a "clean" landing keeps the takeoff heading within ~10deg.
    // ============================================================================================
    void StuntOffencesManager::CheckForCleanLanding(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                                    BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                                    f32 lfTimeStep)
    {
        if (lpRaceCarPhysics->IsCrashing())
        {
            return;
        }

        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_JUST_TAKEN_OFF))
        {
            mvTakeOffVector = lpRaceCarPhysics->GetTransform().zAxis;
            mbKeepCheckingForCleanLanding = false;
            mvLandingVector.SetZero();
            mfCleanLandingCheckTimeSoFar = 0.0f;
            return;
        }

        if (GetCurrentRaceCarState(E_CURRENT_CAR_STATE_LANDING) || mbKeepCheckingForCleanLanding)
        {
            // The heading of the first landing frame is kept (0x82614604..0x82614654).
            if (vpu::IsZero(mvLandingVector))
            {
                mvLandingVector = lpRaceCarPhysics->GetTransform().zAxis;
            }

            if (mfLastAirTime > KF_MIN_AMOUNT_AIR_TIME_FOR_CLEAN_LANDING)
            {
                mbKeepCheckingForCleanLanding = true;
            }
            else if (!mbKeepCheckingForCleanLanding)
            {
                return;
            }

            if (!GetCurrentRaceCarState(E_CURRENT_CAR_STATE_IN_THE_AIR_NOW))
            {
                Vector2 lv2TakeOffAtVector = BrnMath::Flatten(mvTakeOffVector);
                if (vpu::IsZero(lv2TakeOffAtVector))
                {
                    return;
                }
                lv2TakeOffAtVector = vpu::Normalize(lv2TakeOffAtVector);

                Vector2 lv2LandingAtVector = BrnMath::Flatten(mvLandingVector);
                if (vpu::IsZero(lv2LandingAtVector))
                {
                    return;
                }
                lv2LandingAtVector = vpu::Normalize(lv2LandingAtVector);

                f32 lfFinalLandingAngle = vpu::Dot(lv2LandingAtVector, lv2TakeOffAtVector);
                f32 lfLandingDifference = vpu::Cos(KF_MAX_ANGLE_FOR_CLEAN_LANDING * rw::math::fpu::DEGREES_TO_RADIANS);
                if (lfFinalLandingAngle > lfLandingDifference)
                {
                    SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_CLEANLANDING);
                    mbKeepCheckingForCleanLanding = false;
                    mvTakeOffVector.SetZero();
                    mvLandingVector.SetZero();
                }
            }

            if (mfCleanLandingCheckTimeSoFar > KF_MAX_TIME_FOR_CLEAN_LANDING_CHECK)
            {
                mbKeepCheckingForCleanLanding = false;
            }
            mfCleanLandingCheckTimeSoFar += lfTimeStep;
        }
    }

    // ============================================================================================
    // @0x825BB320  CheckForSuccessfulLanding -- a "successful" (big-air) landing scores AIR + lands clean.
    // ============================================================================================
    void StuntOffencesManager::CheckForSuccessfulLanding(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                                         f32 lfTimeStep)
    {
        if (!lpRaceCarPhysics->IsCrashing() && mfTimeInTheAirSoFar > KF_MIN_AMOUNT_AIR_TIME_FOR_SUCCESSFUL_LANDING
            && lpRaceCarPhysics->GetNumberOfWheelsOnTheGround() == 0)
        {
            mbKeepCheckingForSuccessfulLanding = true;
        }

        if (mbKeepCheckingForSuccessfulLanding)
        {
            if (lpRaceCarPhysics->IsCrashing() || GetCurrentRaceCarState(E_CURRENT_CAR_STATE_CAR_HAS_BEEN_RESET))
            {
                SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_SUCCESSFUL_LANDING);
                mbSuccessfulLanding = false;
                mbKeepCheckingForSuccessfulLanding = false;
                mfSuccesssfulLandingCheckTimeSoFar = -1.0f;
                mfDistanceOfLastJump = 0.0f;
                return;
            }

            if (lpRaceCarPhysics->GetNumberOfWheelsOnTheGround() > 0 && mfSuccesssfulLandingCheckTimeSoFar < 0.0f)
            {
                mfSuccesssfulLandingCheckTimeSoFar = KF_MAX_TIME_FOR_SUCCESSFUL_LANDING_CHECK;
            }

            if (mfSuccesssfulLandingCheckTimeSoFar >= 0.0f)
            {
                mfSuccesssfulLandingCheckTimeSoFar -= lfTimeStep;
                SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_JUMP_DISTANCE);

                if (mfSuccesssfulLandingCheckTimeSoFar < 0.0f)
                {
                    SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_SUCCESSFUL_LANDING);
                    mbSuccessfulLanding = true;
                    mfCompletedAirDistance = mfDistanceOfLastJump;
                    SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_JUMP_DISTANCE);
                    mbKeepCheckingForSuccessfulLanding = false;
                    mfSuccesssfulLandingCheckTimeSoFar = -1.0f;
                    mfDistanceOfLastJump = 0.0f;
                }
            }
        }
    }

    // ============================================================================================
    // @0x82613820  CheckForDrift -- score drift time + distance from the physics drift Z-speed.
    // ============================================================================================
    void StuntOffencesManager::CheckForDrift(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                             BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                             f32 lfTimeStep)
    {
        if (!lpRaceCarPhysics->IsCrashing())
        {
            mfTimeDriftingLastFrame = 0.0f;
            // 0x82613848..0x82613864: lvx128 +0x1010, vspltw lane 2 (GetTimeDrifting), vmaxfp against vspltisw 0.
            if (vpu::Max(lpRaceCarPhysics->GetTimeDrifting(), vpu::GetVecFloat_Zero()) > 0.0f)
            {
                mbWasDriftingLastFrame = true;
                mfTimeDriftingLastFrame = vpu::Max(lpRaceCarPhysics->GetTimeDrifting(), vpu::GetVecFloat_Zero());
                SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_DRIFT);
                mfInProgressDriftTime = mfTimeDriftingLastFrame;
                mfCompletedDriftTime = mfTimeDriftingLastFrame;
                SetCurrentStuntInProgress(E_STUNT_ACTION_IN_PROGRESS_DRIFT_DISTANCE);
                mfCompletedDriftDistance += lpRaceCarPhysics->GetSpeed() * lfTimeStep;
                mfInProgressDriftDistance = mfCompletedDriftDistance;
            }
            else if (mbWasDriftingLastFrame)
            {
                // drift ENDED cleanly this frame -> flag DRIFT + DRIFT_DISTANCE complete.
                mbWasDriftingLastFrame = false;
                SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_DRIFT);
                SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_DRIFT_DISTANCE);
            }
        }
        else
        {
            // crashing aborts a live drift (mark FAILED_DRIFT).
            if (mbWasDriftingLastFrame)
            {
                mbWasDriftingLastFrame = false;
                SetCurrentStuntCompleted(E_STUNT_ACTION_COMPLETE_FAILED_DRIFT);
            }
        }
    }

    // ============================================================================================
    // @0x825BB290  IsWithinTailgatingCone -- gap<=40 along + alignment within the cone.
    // ============================================================================================
    bool StuntOffencesManager::IsWithinTailgatingCone(const Vector3 lvForward,
                                                      const Vector3 lvFrom, const Vector3 lvTo)
    {
        const Vector3 lvDelta = lvTo - lvFrom;
        if (vpu::Dot(lvForward, lvDelta).GetFloat() > 40.0f) // 0x8208FBD0
            return false;
        if (vpu::Dot(vpu::Normalize(lvDelta), lvForward).GetFloat() < KF_TAILGATING_CONE_COS)
            return false;
        return true;
    }

    // ============================================================================================
    // @0x82613960 / @0x82613F68  GetTailgateeIndex / GetTailgaterIndex -- the nearest live car
    // directly ahead-of / behind the given car within the tailgating cone.
    //   These two are structurally identical (argmin over the live-car bitset, skipping self + cars
    //   whose driver-state @+0xD0 is not {0,2}, gated on the candidate's forward axis being ~aligned
    //   and within the cone). FLAG: the X360 inlines a CgsBitArray<8> first/next-set-bit scan; modelled
    //   here as a plain index loop over the bitset's IsBitSet. The cone "ahead vs behind" sense differs
    //   by which car supplies the forward axis (the candidate for tailgatee, the player for tailgater).
    // ============================================================================================
    s32 StuntOffencesManager::GetTailgateeIndex(EActiveRaceCarIndex leActiveRaceCarIndex,
                                                Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                                                Vehicle::VehicleDriver* lpaRaceCarDrivers,
                                                const CgsContainers::BitArray<8>* lpRaceCarsToCheck)
    {
        CGS_ASSERT_AT(lpRaceCarsToCheck != 0, "lpRaceCarsToCheck", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 639);
        CGS_ASSERT_AT(lpaRaceCarPhysics != 0, "lpaRaceCarPhysics", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 640);
        CGS_ASSERT_AT(lpaRaceCarDrivers != 0, "lpaRaceCarDrivers", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 641);
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                      "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 642);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                      "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 643);

        Vehicle::RaceCarPhysics* lpRaceCarPhysics = &lpaRaceCarPhysics[leActiveRaceCarIndex];
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 646);

        s32 liBest = -1;
        f32 lfBestDistSq = rw::math::fpu::MAX_FLOAT;   // 0x8208F5EC

        const Vector3 lvPosition = lpRaceCarPhysics->GetPosition();
        if (lpRaceCarPhysics->GetSpeedMPH() >= 30.0f)
        {

            for (s32 li = lpRaceCarsToCheck->GetFirstNonZeroBit(); li != CgsContainers::BitArray<8>::KI_INVALID_BITINDEX;
                 li = lpRaceCarsToCheck->GetNextNonZeroBit(li))
            {
                Vehicle::VehicleDriver* lpRaceCarDriver = &lpaRaceCarDrivers[li];
                CGS_ASSERT_AT(lpRaceCarDriver != 0, "lpRaceCarDriver", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 671);

                if (li != leActiveRaceCarIndex
                    && (lpRaceCarDriver->GetDriverType() == Vehicle::E_DRIVER_TYPE_NETWORK
                        || lpRaceCarDriver->GetDriverType() == Vehicle::E_DRIVER_TYPE_PLAYER))
                {
                    Vehicle::RaceCarPhysics* lpRaceCarToCheckPhysics = &lpaRaceCarPhysics[li];
                    CGS_ASSERT_AT(lpRaceCarToCheckPhysics != 0, "lpRaceCarToCheckPhysics", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 687);

                    if (lpRaceCarToCheckPhysics->GetSpeedMPH() < 30.0f)
                    {
                        continue;
                    }

                    // The direction must be a unit vector; the test point is two metres ahead of the candidate
                    // (0x82613C88..0x82613D48).
                    const Vector3 lvDirection = lpRaceCarToCheckPhysics->GetLinearVelocityDirection();
                    Vector3 lvToCheckPosition = lpRaceCarToCheckPhysics->GetPosition();
                    if (!rw::math::fpu::IsSimilar(vpu::Magnitude(lvDirection).GetFloat(), 1.0f, 0.01f))
                    {
                        return -1;
                    }

                    // ARTIST loads the 2.0 again on every pass (0x82613D14, its page held in r17) where it keeps the literals
                    // 30, 1 and 0.01 in registers: a named constant. Its name is ours, the PS3 build has no copy of this function.
                    static const f32 KF_TAILGATING_POINT_AHEAD = 2.0f;   // 0x82001D9C
                    lvToCheckPosition += lvDirection * KF_TAILGATING_POINT_AHEAD;
                    if (IsWithinTailgatingCone(-lvDirection, lvToCheckPosition, lvPosition))
                    {
                        const f32 lfDistSq = vpu::MagnitudeSquared(lvPosition - lvToCheckPosition);
                        if (liBest == -1 || lfDistSq < lfBestDistSq)
                        {
                            liBest = li;
                            lfBestDistSq = lfDistSq;
                        }
                    }
                }
            }
        }
        return liBest;
    }

    s32 StuntOffencesManager::GetTailgaterIndex(EActiveRaceCarIndex leActiveRaceCarIndex,
                                                Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                                                Vehicle::VehicleDriver* lpaRaceCarDrivers,
                                                const CgsContainers::BitArray<8>* lpRaceCarsToCheck)
    {
        CGS_ASSERT_AT(lpRaceCarsToCheck != 0, "lpRaceCarsToCheck", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 757);
        CGS_ASSERT_AT(lpaRaceCarPhysics != 0, "lpaRaceCarPhysics", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 758);
        CGS_ASSERT_AT(lpaRaceCarDrivers != 0, "lpaRaceCarDrivers", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 759);
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                      "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 760);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                      "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 761);

        Vehicle::RaceCarPhysics* lpRaceCarPhysics = &lpaRaceCarPhysics[leActiveRaceCarIndex];
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 764);

        s32 liBest = -1;
        f32 lfBestDistSq = rw::math::fpu::MAX_FLOAT;   // 0x8208F5EC

        if (lpRaceCarPhysics->GetSpeedMPH() >= 30.0f)
        {
            // The direction must be a unit vector; the test point is two metres ahead of the car (0x826140F4..0x826141D4).
            const Vector3 lvDirection = lpRaceCarPhysics->GetLinearVelocityDirection();
            Vector3 lvPosition = lpRaceCarPhysics->GetPosition();
            if (!rw::math::fpu::IsSimilar(vpu::Magnitude(lvDirection).GetFloat(), 1.0f, 0.01f))
            {
                return -1;
            }
            const Vector3 lvBackward = -lvDirection;
            lvPosition += lvDirection * 2.0f;

            for (s32 li = lpRaceCarsToCheck->GetFirstNonZeroBit(); li != CgsContainers::BitArray<8>::KI_INVALID_BITINDEX;
                 li = lpRaceCarsToCheck->GetNextNonZeroBit(li))
            {
                Vehicle::VehicleDriver* lpRaceCarDriver = &lpaRaceCarDrivers[li];
                CGS_ASSERT_AT(lpRaceCarDriver != 0, "lpRaceCarDriver", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 818);

                if (li != leActiveRaceCarIndex
                    && (lpRaceCarDriver->GetDriverType() == Vehicle::E_DRIVER_TYPE_NETWORK
                        || lpRaceCarDriver->GetDriverType() == Vehicle::E_DRIVER_TYPE_PLAYER))
                {
                    Vehicle::RaceCarPhysics* lpRaceCarToCheckPhysics = &lpaRaceCarPhysics[li];
                    CGS_ASSERT_AT(lpRaceCarToCheckPhysics != 0, "lpRaceCarToCheckPhysics", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 831);

                    if (lpRaceCarToCheckPhysics->GetSpeedMPH() >= 30.0f)
                    {
                        const Vector3 lvToCheckPosition = lpRaceCarToCheckPhysics->GetPosition();
                        if (IsWithinTailgatingCone(lvBackward, lvPosition, lvToCheckPosition))
                        {
                            const f32 lfDistSq = vpu::MagnitudeSquared(lvToCheckPosition - lvPosition);
                            if (liBest == -1 || lfDistSq < lfBestDistSq)
                            {
                                liBest = li;
                                lfBestDistSq = lfDistSq;
                            }
                        }
                    }
                }
            }
        }
        return liBest;
    }

    // ============================================================================================
    // @0x82628EC8  CheckForConvoy -- build the convoy chain centred on the player car.
    //   Walk forward (tailgatees the player is behind) and backward (tailgaters behind the player),
    //   collecting active-car indices into a local list, then per-link accumulate convoy timer +
    //   distance, flag the in-progress / complete convoy bits, and -- when the chain shrinks -- emit the
    //   completed-convoy slots.
    // ============================================================================================
    void StuntOffencesManager::CheckForConvoy(Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                                              Vehicle::VehicleDriver* lpaRaceCarDrivers,
                                              EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                              const CgsContainers::BitArray<8>* lpUsedRaceCars,
                                              f32 lfTimeStep)
    {
        CgsContainers::BitArray<8> lRaceCarsToCheck = *lpUsedRaceCars;
        s32 liActiveRaceCarIndex = lePlayerActiveRaceCarIndex;

        // The chain is built backwards from the end of the array, the player last, then moved to its start.
        s32 laConvoy[E_ACTIVE_RACE_CAR_INDEX_COUNT];
        laConvoy[E_ACTIVE_RACE_CAR_INDEX_COUNT - 1] = lePlayerActiveRaceCarIndex;
        s32 liConvoyCount = 1;
        if (lRaceCarsToCheck.IsBitSet(lePlayerActiveRaceCarIndex))
        {
            while (liConvoyCount < E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                lRaceCarsToCheck.UnSetBit(liActiveRaceCarIndex);
                liActiveRaceCarIndex = GetTailgateeIndex(static_cast<EActiveRaceCarIndex>(liActiveRaceCarIndex),
                                                         lpaRaceCarPhysics, lpaRaceCarDrivers, &lRaceCarsToCheck);
                if (liActiveRaceCarIndex == -1)
                {
                    break;
                }
                laConvoy[E_ACTIVE_RACE_CAR_INDEX_COUNT - 1 - liConvoyCount] = liActiveRaceCarIndex;
                ++liConvoyCount;
            }
        }
        std::memmove(laConvoy, &laConvoy[E_ACTIVE_RACE_CAR_INDEX_COUNT - liConvoyCount], liConvoyCount * sizeof(laConvoy[0]));

        lRaceCarsToCheck = *lpUsedRaceCars;
        liActiveRaceCarIndex = lePlayerActiveRaceCarIndex;
        if (lRaceCarsToCheck.IsBitSet(lePlayerActiveRaceCarIndex))
        {
            while (liConvoyCount < E_ACTIVE_RACE_CAR_INDEX_COUNT)
            {
                lRaceCarsToCheck.UnSetBit(liActiveRaceCarIndex);
                liActiveRaceCarIndex = GetTailgaterIndex(static_cast<EActiveRaceCarIndex>(liActiveRaceCarIndex),
                                                         lpaRaceCarPhysics, lpaRaceCarDrivers, &lRaceCarsToCheck);
                if (liActiveRaceCarIndex == -1)
                {
                    break;
                }
                laConvoy[liConvoyCount] = liActiveRaceCarIndex;
                ++liConvoyCount;
            }
        }

        mbConvoyComplete = false;
        if (liConvoyCount < miConvoyCount)
        {
            for (s32 li = miConvoyCount - 1; li > liConvoyCount - 1; --li)
            {
                maCompletedTailgateB[li]    = maConvoyTimer[li];
                maCompletedTailgateC[li]    = maConvoyDistance2[li];
                maCompletedTailgateFlag[li] = 1;
                maConvoyTimer[li]     = 0.0f;
                maConvoyDistance2[li] = 0.0f;
            }
            miCompletedConvoyCount = miConvoyCount;
            if (liConvoyCount <= 1)
            {
                mbConvoyComplete = true;
            }
            muStuntActionComplete |= 0x400u;   // the convoy bit, not in the PS3 enum
        }

        CgsCore::MemCpy(maConvoyDistance, laConvoy, sizeof(maConvoyDistance));
        miConvoyCount = liConvoyCount;

        for (s32 li = 1; li < miConvoyCount; ++li)
        {
            maConvoyTimer[li]     += lpaRaceCarPhysics[lePlayerActiveRaceCarIndex].GetSpeed() * lfTimeStep;
            maConvoyDistance2[li] += lfTimeStep;
            muStuntActionInProgress |= 0x80u;      // the convoy bit, not in the PS3 enum
        }
    }

    // ============================================================================================
    // @0x8263B278  OutputStuntsInProgress -- mirror live stunt scalars into the RaceCarState + push.
    // ============================================================================================
    void StuntOffencesManager::OutputStuntsInProgress(Vehicle::RaceCarState* lpRaceCarState,
                                                      BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue)
    {
        CGS_ASSERT_AT(lpRaceCarState != 0, "lpRaceCarState != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 166);

        lpRaceCarState->muStuntActionInProgress        = muStuntActionInProgress;
        lpRaceCarState->mfInProgressBarrelRollAngle    = mfInProgressBarrelRollAngle;
        lpRaceCarState->mfInProgressAirSpinAngle       = mfInProgressAirSpinAngle;
        lpRaceCarState->mfInProgressHandbreakTurnAngle = mfInProgressHandbreakTurnAngle;
        lpRaceCarState->mfInProgressDriftTime          = mfInProgressDriftTime;
        lpRaceCarState->mfInProgressDriftDistance      = mfInProgressDriftDistance;

        CGS_ASSERT_AT(lpGameEventQueue != 0, "lpGameEventQueue != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 177);

        if (muStuntActionInProgress != 0)
        {
            BrnGameState::GameStateModuleIO::InProgressStuntEvent lInProgressStuntEvent;
            lInProgressStuntEvent.muStuntActionInProgress        = muStuntActionInProgress;
            lInProgressStuntEvent.miConvoyMemberCount            = miConvoyCount;
            lInProgressStuntEvent.mfInProgressBarrelRollAngle    = mfInProgressBarrelRollAngle;
            lInProgressStuntEvent.mfInProgressAirSpinAngle       = mfInProgressAirSpinAngle;
            lInProgressStuntEvent.mfInProgressHandbreakTurnAngle = mfInProgressHandbreakTurnAngle;
            lInProgressStuntEvent.mfInProgressDriftTime          = mfInProgressDriftTime;
            lInProgressStuntEvent.mfInProgressDriftDistance      = mfInProgressDriftDistance;
            lInProgressStuntEvent.mfTimeInAir                    = mfTimeInTheAirSoFar;
            lInProgressStuntEvent.mbInReverse                    = mbTookOffInReverse;
            lInProgressStuntEvent.mfDistanceInAir                = rw::math::fpu::Max(mfDistanceOfLastJump, mfDistanceInAirSoFar);

            CgsCore::MemCpy(lInProgressStuntEvent.mafStuntRunScores, maConvoyTimer, sizeof(maConvoyTimer));
            CgsCore::MemCpy(lInProgressStuntEvent.maConvoyLegDistances, maConvoyDistance2, sizeof(maConvoyDistance2));
            CgsCore::MemCpy(lInProgressStuntEvent.maConvoyMemberARCIs, maConvoyDistance, sizeof(maConvoyDistance));
            lpGameEventQueue->AddGameEvent(lInProgressStuntEvent);
        }

        ResetInProrgessOutputValues();
    }

    // ============================================================================================
    // @0x8263B3E8  OutputStuntsCompleted -- pack + push the completed-stunt record, then reset.
    // ============================================================================================
    void StuntOffencesManager::OutputStuntsCompleted(BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue)
    {
        CGS_ASSERT_AT(lpGameEventQueue != 0, "lpGameEventQueue != NULL", CGS_ARTIST_STUNTOFFENCESMANAGER_CPP_FILE, 220);

        if (muStuntActionComplete != 0)
        {
            BrnGameState::GameStateModuleIO::CompletedStuntEvent lCompletedStuntEvent;
            lCompletedStuntEvent.muStuntActionComplete         = muStuntActionComplete;
            lCompletedStuntEvent.mfCompletedBarrelRollAngle    = mfCompletedBarrelRollAngle;
            lCompletedStuntEvent.mfCompletedAirSpinAngle       = mfCompletedAirSpinAngle;
            lCompletedStuntEvent.mfCompletedHandbreakTurnAngle = mfCompletedHandbreakTurnAngle;
            lCompletedStuntEvent.mfCompletedDriftTime          = mfCompletedDriftTime;
            lCompletedStuntEvent.mfCompletedDriftDistance      = mfCompletedDriftDistance;
            lCompletedStuntEvent.mfCompletedAirTime            = mfCompletedAir;
            lCompletedStuntEvent.mbSuccessfulLanding           = mbSuccessfulLanding;
            lCompletedStuntEvent.miCompletedBarrelRolls        = miCompletedBarrelRolls;
            lCompletedStuntEvent.mfCompletedAirDistance        = mfCompletedAirDistance;
            lCompletedStuntEvent.miCompletedSkill37Count       = miCompletedAirSpinTurns;
            lCompletedStuntEvent.miConvoyMemberCount           = miCompletedConvoyCount;
            lCompletedStuntEvent.mbInReverse                   = mbTookOffInReverse;
            lCompletedStuntEvent.mbStuntRunEnded               = mbConvoyComplete;
            CgsCore::MemCpy(lCompletedStuntEvent.mafStuntRunScores, maCompletedTailgateB, sizeof(maCompletedTailgateB));
            CgsCore::MemCpy(lCompletedStuntEvent.maConvoyMemberARCIs, maCompletedTailgateA, sizeof(maCompletedTailgateA));
            CgsCore::MemCpy(lCompletedStuntEvent.mabStuntRunScored, maCompletedTailgateFlag, sizeof(maCompletedTailgateFlag));
            lpGameEventQueue->AddGameEvent(lCompletedStuntEvent);

            ResetCompleteOutputValues();
        }
    }

    // ============================================================================================
    // Layout pin. Never called.
    // ============================================================================================
    void StuntOffencesManager::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mvCurrentInAirRotations)  == 0x000), "0x000");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mvStuntRollInProgress)    == 0x010), "0x010");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfTimeInTheAirSoFar)      == 0x020), "0x020");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfLastAirTime)            == 0x024), "0x024");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, muCurrentRaceCarState)    == 0x028), "0x028");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, muStuntActionInProgress)  == 0x02C), "0x02C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, muStuntActionComplete)    == 0x030), "0x030");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mvRaceCarPositionLastFrame) == 0x040), "0x040");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfBearingLastFrame)       == 0x050), "0x050");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfHandBreakAngleSoFar)    == 0x054), "0x054");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfHandBrakeStabiliseTime) == 0x058), "0x058");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbHandbreakTurnAttempting)== 0x05C), "0x05C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mvTakeOffVector)          == 0x060), "0x060");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mvLandingVector)          == 0x070), "0x070");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbKeepCheckingForCleanLanding) == 0x080), "0x080");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfCleanLandingCheckTimeSoFar)  == 0x084), "0x084");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mvPositionAtTakeoff)      == 0x090), "0x090");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfDistanceInAirSoFar)     == 0x0A0), "0x0A0");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfDistanceOfLastJump)     == 0x0A4), "0x0A4");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfSuccesssfulLandingCheckTimeSoFar) == 0x0A8), "0x0A8");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbKeepCheckingForSuccessfulLanding) == 0x0AC), "0x0AC");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbInAirLastFrame)         == 0x0AD), "0x0AD");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbSuccessfulLanding)      == 0x0AE), "0x0AE");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbTookOffInReverse)       == 0x0AF), "0x0AF");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mbWasDriftingLastFrame)   == 0x0B0), "0x0B0");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfTimeDriftingLastFrame)  == 0x0B4), "0x0B4");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maConvoyDistance)         == 0x0B8), "0x0B8");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maConvoyTimer)            == 0x0D8), "0x0D8");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maConvoyDistance2)        == 0x0F8), "0x0F8");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, miConvoyCount)            == 0x118), "0x118");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maCompletedTailgateA)     == 0x11C), "0x11C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maCompletedTailgateB)     == 0x13C), "0x13C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maCompletedTailgateC)     == 0x15C), "0x15C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, maCompletedTailgateFlag)  == 0x17C), "0x17C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, miCompletedConvoyCount)   == 0x184), "0x184");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfCompletedBarrelRollAngle) == 0x188), "0x188");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, miCompletedBarrelRolls)   == 0x19C), "0x19C");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfCompletedAir)           == 0x1A0), "0x1A0");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfCompletedAirDistance)   == 0x1A4), "0x1A4");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, miCompletedAirSpinTurns)  == 0x1AC), "0x1AC");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfInProgressBarrelRollAngle)  == 0x1B0), "0x1B0");
        CGS_STATIC_ASSERT((offsetof(StuntOffencesManager, mfInProgressDriftDistance)    == 0x1C0), "0x1C0");
        // X360 last member ends at 0x1C4; the embedded rw::math::vpu::Vector3/Vector2 are alignas(16),
        // so the host ABI rounds sizeof up to the next 16 (0x1D0 == 464). Every recovered offset is
        // pinned by the offsetof asserts below, so the rounded sizeof loses no fidelity.
        CGS_STATIC_ASSERT((sizeof(StuntOffencesManager) == 464), "sizeof StuntOffencesManager == 464 (0x1C4 rounded to 16-byte align)");
    }

}

// FOLDED FROM BrnStuntOffencesManager_Construct.cpp
#include "GameSource/Physics/VehicleManager/StuntOffences/BrnStuntOffencesManager.h"
#include <cstring>    // std::memset

// ==================================================================================================
// BrnPhysics::StuntOffencesManager::Construct (+ the ResetCompleteOutputValues it tail-calls)
// -- SPLIT OUT of BrnStuntOffencesManager.cpp on 2026-08-03 (task #116). BUILD-MECHANICS SPLIT
// ONLY: both bodies and their banner comments were MOVED verbatim, not retyped or re-derived.
//
// == WHY THE SPLIT ==
// VehicleManager::Construct @0x8263B7C8 calls StuntOffencesManager::Construct @0x825E8C08, and
// VehicleManager::Construct is now mounted (BrnVehicleManager_Construct.cpp) so that
// PhysicsModule::Construct could stop being a live empty stub. The original link blocker is now
// retired: the seven apparent RaceCarPhysics stunt accessors were project-only inventions, and the
// Update spine now uses the exact inherited/member APIs proven by Breaker + DecFIGS. The main TU is
// mounted alongside this split constructor; keeping the split avoids duplicating Construct.
//
// These two bodies call NOTHING outside the class: only member stores and std::memset. Zero new
// closure.
//
// This remains a build-mechanics split only; it may be merged back into the main TU later if the
// manifest is changed atomically.
// ==================================================================================================

namespace BrnPhysics
{
    // ============================================================================================
    // @0x825E8C08  Construct -- zero/seed all state.
    // ============================================================================================
    void StuntOffencesManager::Construct()
    {
        mfTimeInTheAirSoFar   = 0.0f;
        mvStuntRollInProgress.SetZero();
        mfLastAirTime         = 0.0f;
        muCurrentRaceCarState = 0;
        mfBearingLastFrame    = 0.0f;
        mbHandbreakTurnAttempting     = false;
        mbKeepCheckingForCleanLanding = false;
        mfHandBreakAngleSoFar = 0.0f;
        mbTookOffInReverse    = false;
        mfCleanLandingCheckTimeSoFar  = 0.0f;
        mfSuccesssfulLandingCheckTimeSoFar = -1.0f;
        mbInAirLastFrame      = false;
        mfTimeDriftingLastFrame = 0.0f;
        mbKeepCheckingForSuccessfulLanding = false;
        mvCurrentInAirRotations.SetZero();
        mbWasDriftingLastFrame  = false;
        mvRaceCarPositionLastFrame.SetZero();
        miConvoyCount = 0;
        mvTakeOffVector.SetZero();
        mvLandingVector.SetZero();
        for (s32 li = 0; li < 8; ++li)
        {
            maConvoyDistance[li]  = -1;
            maConvoyTimer[li]     = 0.0f;
            maConvoyDistance2[li] = 0.0f;
        }
        ResetCompleteOutputValues();
        ResetInProrgessOutputValues();
    }
}
