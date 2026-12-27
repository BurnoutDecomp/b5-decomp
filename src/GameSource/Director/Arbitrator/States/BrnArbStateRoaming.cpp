#include "GameSource/Director/Arbitrator/States/BrnArbStateRoaming.h"

#include "types.hpp"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorUtils.h"     // ArbUtils::ChangeToStateWithoutRelease
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer::GetState
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"       // BrnDirector::GameState
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"           // AllVehicleData distance queries
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"           // VehicleTracker::GetRaceEndEffectAmount
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"            // Camera effect-hook free functions
#include "GameSource/Director/Camera/BrnSharedCameraContainer.h"           // SharedCameraContainer (Prepare camera select)
#include "GameSource/Director/MomentController/BrnMoment.h"                // Moment::EState / EType
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"                // BrnNetwork::EPaybackType
#include "GameShared/GameClasses/Core/CgsAssert.h"                         // CGS_ASSERT (Update's default arm)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // [DIAG] gpDebugPrint (bring-up only)

// ============================================================================
// BrnDirector::ArbStateRoaming -- reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity)
//   Construct                    @0x82259C00
//   GetName                      @0x821F6238
//   Prepare                      @0x82259D58
//   ProcessPossibleFX            @0x82234A00
//   ProcessPossibleStateChanges  @0x82219C58
//   Release                      @0x82234930
//
// The "free roam / driving" director state: it owns the establishing-shot MomentSelector, the
// per-event camera-PFX requests, and the transitions out to the other arbitrator states. All
// member access is BY NAME. The GameState snapshot it reacts to (lSharedInfo.mpGameState) is
// reached through the named BrnDirector::GameState members; several of its console offsets map
// to a member only by inference (the X360 4-byte-pointer layout vs. the host model) -- those
// are FLAGged inline for the reviewer.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    namespace
    {
        // DWARF BrnArbStateRoaming.cpp:40 / :41 (anonymous namespace, VecFloat, not const): the two 16-byte distance-squared
        // splats the picture-paradise arms 5 and 6 compare against (ProcessPossibleStateChanges reads unk_82FAAC00 /
        // unk_82FAAAC0). _cinit slots 0x82CD00E0 / 0x82CD00E4, thunks 0x82C48438 / 0x82C48460: lfs flt_8200D518 (160000 =
        // 400 m squared) and flt_8200D51C (122500 = 350 m squared), stored as splats.
        ::VecFloat KF_MAX_ROAMING_PIC_PARADISE_OUTER_DISTANCE_SQ(160000.0f);
        ::VecFloat KF_MAX_ROAMING_PIC_PARADISE_INNER_DISTANCE_SQ(122500.0f);

        // DWARF BrnArbStateRoaming.cpp:16..:22, writable tunables (ARTIST .data).
        static f32 KF_BLACK_BARS_SHOWTIME_INTRO_DURATION = 2.0f;   // 0x82CDA498
        static f32 KF_SHOWTIME_INTRO_BLUR_MAXIMUM        = 0.7f;   // 0x82CDA49C
        static f32 KF_SHOWTIME_INTRO_BLUR_RAMP_IN_SPEED  = 0.8f;   // 0x82CDA4A0
    }

    // DWARF BrnArbStateRoaming.h:50: the player-idle seconds before the picture-paradise camera starts.
    f32 ArbStateRoaming::KF_IDLE_TIME_BEFORE_PICTURE_PARADISE = 180.0f;

    // DWARF BrnArbStateRoaming.cpp:38: the same for the pad (ARTIST 0x820019D4).
    const f32 ArbStateRoaming::KF_PAD_IDLE_TIME_BEFORE_PICTURE_PARADISE = 13.0f;

    // ARTIST only (0x82001AB8 / 0x82001ABC, just before the payback names): the squared distances, 200 m and 100 m,
    // between which the team effects of ProcessPossibleFX fade. No build names them.
    const f32 KF_TEAM_EFFECT_FAR_DISTANCE_SQ  = 40000.0f;
    const f32 KF_TEAM_EFFECT_NEAR_DISTANCE_SQ = 10000.0f;

    // DWARF BrnArbStateRoaming.cpp:44, by EPaybackType; three entries in ARTIST (0x82001AC0..0x82001ACC).
    const char* const ArbStateRoaming::KAPC_PAYBACK_EFFECT_NAMES[] =
    {
        "Reverse",       // E_PAYBACK_TYPE_REVERSE_STEERING (0)
        "Boost_Lock",    // E_PAYBACK_TYPE_BOOST_LOCK       (1)
        "Boost_Steal"    // E_PAYBACK_TYPE_AGGRESSORS_CONTROLS_AFFECTS_VICTIM (2)
    };

    // DWARF BrnArbStateRoaming.cpp:57 (ARTIST 0x82001ACC, the word after the payback names): the seconds between two
    // flashes of the wrecked effect.
    const f32 KF_TIME_BETWEEN_STROBES = 1.0f;

    // ------------------------------------------------------------------------
    // Construct @0x82259C00 -- build the camera, zero the per-state flags/timers, and seed the
    // establishing-shot selector with the three candidate moments.
    // ------------------------------------------------------------------------
    void ArbStateRoaming::Construct()
    {
        ArbitratorState::Construct();

        meState             = E_STATE_PREPARING;
        mbHasReversed       = false;
        mbPlayRaceEndEffect = false;

        mInterpolater.Construct();
        mInterpolateParams.Construct();
        mInterpolateParams.meInterpolationMapping = Camera::BehaviourInterpolate::E_MAPPING_EXPONENTIAL_OUT_X_CUBED;
        mInterpolateParams.meInterpolationMethod  = Camera::BehaviourInterpolate::E_METHOD_SLERP;

        mRoadRunnerCam.Construct();
        mMomentSelector.Construct();

        mbDisablePictureParadise = false;

        MomentDescription lPlayerJumping = { Moment::E_MOMENT_PLAYER_JUMPING, MomentParameterBank::E_PARAM_NONE, 0.5f, false };
        mMomentSelector.AddMoment(lPlayerJumping);

        MomentDescription lPlayerStunt = { Moment::E_MOMENT_PLAYER_STUNT, MomentParameterBank::E_PARAM_NONE, 0.5f, false };
        mMomentSelector.AddMoment(lPlayerStunt);

        MomentDescription lNewRivalJoined = { Moment::E_MOMENT_NEW_CAR_JOINED, MomentParameterBank::E_PARAM_NONE, 0.5f, false };
        mMomentSelector.AddMoment(lNewRivalJoined);
    }

    // ------------------------------------------------------------------------
    // GetName @0x821F6238
    // ------------------------------------------------------------------------
    const char* ArbStateRoaming::GetName() const
    {
        return "ArbStateRoaming";
    }

    // ------------------------------------------------------------------------
    // Prepare @0x82259D58 -- enter the roaming state from INACTIVE/PREPARING/RELEASING.
    // ------------------------------------------------------------------------
    bool ArbStateRoaming::Prepare(ArbStateSharedInfo& lSharedInfo)
    {
        // Only (re)prepare from one of the entry states (X360: meState < 2 || meState == 16).
        if (meState != E_STATE_INACTIVE &&
            meState != E_STATE_PREPARING &&
            meState != E_STATE_RELEASING)
        {
            return true;
        }

        bool lbPrepared = true;
        mbStartedJumpEffect = false;       // +0x39D

        // Latch the currently-selected gameplay camera into mCamera (primary when active and
        // not suspended, otherwise the secondary).
        GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

        if (meState != E_STATE_PREPARING)  // X360 forces it back to PREPARING
        {
            meState = E_STATE_PREPARING;
        }

        if (mMomentSelector.HasSelectedMoment())   // drop any lingering selection
        {
            mMomentSelector.CancelSelection();
        }

        // @0x82259E40: r4 == sharedInfo+0x20 (mpMomentController), r5 == sharedInfo+0x18
        // (mpBehaviourManager). ⚠️ The previous transcription passed *mpGameState as the second
        // argument -- a type error that never compiled.
        if (!mMomentSelector.Prepare(*lSharedInfo.mpMomentController,
                                     *lSharedInfo.mpBehaviourManager))
        {
            lbPrepared = false;
        }

        // Reset the per-state timers / shake / strobe block (X360 stores 0.0f / 1.0f patterns).
        miStrobeCount         = 0;         // +0x3B8 cleared
        mfImpactShakeAmount   = 0.0f;      // +0x3AC
        mfTimeInShowtimeIntro = 0.0f;      // +0x3A4
        mfBordersTime         = 0.0f;      // +0x3A8
        mfTimeUntilNextStrobe = 0.0f;      // +0x3B4
        mfNormalShakeAmount   = 1.0f;   // +0x3B0 = 1.0
        mfWreckedEffectAmount = 1.0f;   // +0x3C8 = 1.0
        mu8ImpactShakeType    = 7;         // +0x3C4

        return lbPrepared;
    }

    // ------------------------------------------------------------------------
    // Update @0x822643A0 (DWARF BrnArbStateRoaming.cpp:182) -- driving, the picture-paradise idle camera and the
    // hand-offs to every other state.
    // ------------------------------------------------------------------------
    void ArbStateRoaming::Update(ArbStateSharedInfo& lSharedInfo)
    {
        static f32 sfBlendOutTime  = 1.0f;   // 0x82CDAD88, DWARF :185
        static f32 sfBlendBackTime = 1.0f;   // 0x82CDAD84, DWARF :186

        mfImpactShakeAmount -= lSharedInfo.mfTimestep / sfBlendOutTime;
        if (mfImpactShakeAmount < 0.0f)
        {
            mfImpactShakeAmount = 0.0f;

            mfNormalShakeAmount += lSharedInfo.mfTimestep / sfBlendBackTime;
            if (mfNormalShakeAmount > 1.0f)
            {
                mfNormalShakeAmount = 1.0f;
            }
        }

        switch (meState)
        {
        case E_STATE_INACTIVE:
            break;

        case E_STATE_PREPARING:
            if (!Prepare(lSharedInfo))
            {
                break;
            }
            meState      = E_STATE_DRIVING;
            mfStateTimer = 0.0f;
            // ARTIST drives on the same frame (0x822644B4 falls into 0x822644B8).


        case E_STATE_DRIVING:
        {
            mMomentSelector.Update(lSharedInfo.mfTimestep);

            if (!mMomentSelector.HasSelectedMoment() && mMomentSelector.GetNumValidMoments() > 0)
            {
                mMomentSelector.SelectBestMoment(*reinterpret_cast<CgsNumeric::Random*>(lSharedInfo.mpRandom));
            }
            else if (mMomentSelector.HasSelectedMoment() && !mMomentSelector.GetSelectedMoment()->IsValid())
            {
                mMomentSelector.CancelSelection();
                mfStateTimer = 0.0f;
            }

            const Camera::BehaviourParameterBank& lrBehaviourParameterBank =
                lSharedInfo.mpBehaviourManager->GetBehaviourParameterBank();
            lSharedInfo.mpSharedCameraContainer->mGameplayBumper.Get()->SetParameters(
                &lrBehaviourParameterBank.GetGameplayBumperCameraParamsForCar());
            lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SetParameters(
                &lrBehaviourParameterBank.GetGameplayExternalCameraParamsForCar());

            if (ShouldCycleCameraThisFrame() && !lSharedInfo.mpSharedCameraContainer->mbLookbackOverride)
            {
                lSharedInfo.mpSharedCameraContainer->mbUseGameplayExternal =
                    !lSharedInfo.mpSharedCameraContainer->mbUseGameplayExternal;
            }

            if (mMomentSelector.HasSelectedMoment() && mMomentSelector.GetSelectedMoment()->IsValid())
            {
                GetNonConstCamera() = mMomentSelector.GetSelectedMoment()->GetCamera();
            }
            else if (lSharedInfo.mpGameState->mShowTimeInfo.mbInIntro)
            {
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().GetCamera();
            }
            else
            {
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            }

            ProcessPossibleFX(lSharedInfo);
            ProcessPossiblePaybackEffects(lSharedInfo);
            ProcessPossibleStateChanges(lSharedInfo);

            // Leaving the driving state stops the effect, except in road rage.
            bool lbHasChangedState = meState != E_STATE_DRIVING;
            bool lbRoadRage        = lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE;
            if (lbHasChangedState && !lbRoadRage)
            {
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mbStartedJumpEffect = false;
            }

            mfStateTimer += lSharedInfo.mfTimestep;
            break;
        }

        case E_STATE_CHANGING_TO_IDLE_INTERPOLATE:
            if (mInterpolater.IsAllocated())
            {
                GetNonConstCamera() = mInterpolater.GetCamera();
            }
            else
            {
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            }

            if (!mRoadRunnerCam.IsAllocated())
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourRoadRunner>(mRoadRunnerCam, this, 0, 1);
                mRoadRunnerCam.Get()->SetFixationsAllowed(true);
            }
            else if (mRoadRunnerCam.Get()->HasFailed())
            {
                meState = E_STATE_DRIVING;
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
                break;
            }

            if (!mInterpolater.IsAllocated())
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourInterpolate>(mInterpolater, this, 0, 1);
                mInterpolater.Get()->SetParameters(&mInterpolateParams);
                mInterpolater.Get()->Setup(4.0f /* 0x82004EF4 */,
                                           lSharedInfo.mpSharedCameraContainer->GetGameplayCameraHelperIndex(),
                                           mRoadRunnerCam.GetBehaviourHelperIndex(), lSharedInfo.mpBehaviourManager);
                mInterpolater.Get()->SetUseCollisionPolicy(true);
            }

            if (mInterpolater.IsAllocated() && !mInterpolater.IsBehaviourWaitingToPrepare())
            {
                if (mInterpolater.Get()->HasFailed())
                {
                    GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_VALID, true);
                    meState = E_STATE_CHANGING_TO_IDLE_BLACKOUT;
                    mInterpolater.Release();
                    mbUsingInterpolator = false;
                    mfStateTimer        = 0.0f;
                }
                else
                {
                    GetNonConstCamera().GetEffects().SetStartHookNameString("Picture_Effect", 1.0f);
                    mInterpolater.Get()->SetUseCollisionPolicy(false);
                    mbUsingInterpolator = true;
                    meState             = E_STATE_IDLE;
                    mfStateTimer        = 0.0f;
                }
            }

            if (mRoadRunnerCam.Get()->IsColliding())
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In(No_B_W)", 1.0f);
            }
            break;

        case E_STATE_CHANGING_TO_IDLE_BLACKOUT:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            if (mfStateTimer < 0.1f /* 0x82004014 */)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In(No_B_W)", 1.0f);
            }

            if (!mRoadRunnerCam.IsAllocated())
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourRoadRunner>(mRoadRunnerCam, this, 0, 1);
                mRoadRunnerCam.Get()->SetFixationsAllowed(true);
            }
            else if (mRoadRunnerCam.Get()->HasFailed())
            {
                meState = E_STATE_DRIVING;
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
                break;
            }

            mfStateTimer += lSharedInfo.mfTimestep;
            ProcessPossibleStateChanges(lSharedInfo);

            if (meState != E_STATE_CHANGING_TO_IDLE_BLACKOUT)
            {
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
            }
            else if (!mRoadRunnerCam.IsBehaviourWaitingToPrepare() &&
                     mfStateTimer > 1.0f && mfStateTimer <= 1.1f /* 0x82004A1C */)
            {
                mfStateTimer = 0.0f;
                if (!mRoadRunnerCam.Get()->IsColliding())
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_Out_BW", 1.0f);
                }
                meState = E_STATE_IDLE;
            }
            break;

        case E_STATE_IDLE:
        {
            if (mRoadRunnerCam.Get()->HasFailed())
            {
                meState = E_STATE_DRIVING;
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
                break;
            }

            if (mInterpolater.IsAllocated())
            {
                GetNonConstCamera() = mInterpolater.GetCamera();
            }
            else
            {
                GetNonConstCamera() = mRoadRunnerCam.GetCamera();
            }

            mfStateTimer += lSharedInfo.mfTimestep;

            // The four hooks the picture camera itself plays may run on; anything else gives way to its own effect.
            bool lbAllowedEffectIsPlaying =
                lSharedInfo.mpEffectInterface->HasCurrentEffectName() &&
                (lSharedInfo.mpEffectInterface->GetCurrentEffectName() == "Black_In_BW" ||
                 lSharedInfo.mpEffectInterface->GetCurrentEffectName() == "Black_Out_BW" ||
                 lSharedInfo.mpEffectInterface->GetCurrentEffectName() == "Picture_Effect" ||
                 lSharedInfo.mpEffectInterface->GetCurrentEffectName() == "Black_In(No_B_W)");

            if (!lbAllowedEffectIsPlaying)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Picture_Effect", 1.0f);
            }

            if (mRoadRunnerCam.Get()->HasJustStartedColliding())
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In_BW", 1.0f);
            }

            if (mRoadRunnerCam.Get()->HasJustStoppedColliding())
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_Out_BW", 1.0f);
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IS_PICTURE_PARADISE, true);

            ProcessPossibleStateChanges(lSharedInfo);

            const VecFloat lfDistToPlayerSq = rw::math::vpu::MagnitudeSquared(
                GetCamera().mTransform.Pos() - lSharedInfo.mpPlayerCar->mRaceCarState.mTransform.Pos());

            if (meState != E_STATE_IDLE)
            {
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
                mfStateTimer = 0.0f;
            }
            else if (mfStateTimer > 2.0f && lfDistToPlayerSq > KF_MAX_ROAMING_PIC_PARADISE_OUTER_DISTANCE_SQ)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In_BW", 1.0f);
                meState       = E_STATE_IDLE_RESET;
                mfStateTimer  = 0.0f;
                mbHasReversed = false;
            }
            break;
        }

        case E_STATE_IDLE_RESET:
        {
            if (mRoadRunnerCam.Get()->HasFailed())
            {
                meState = E_STATE_DRIVING;
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
                break;
            }

            GetNonConstCamera() = mRoadRunnerCam.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IS_PICTURE_PARADISE, true);

            mfStateTimer += lSharedInfo.mfTimestep;
            ProcessPossibleStateChanges(lSharedInfo);

            if (meState != E_STATE_IDLE_RESET)
            {
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                mRoadRunnerCam.Release();
                mInterpolater.Release();
            }
            else if (mfStateTimer > 1.0f)
            {
                // Behind the black screen the camera turns round once and drives back to the player.
                if (!mbHasReversed)
                {
                    mRoadRunnerCam.Get()->ClearSmoothingForNextSample();
                    mRoadRunnerCam.Get()->Reverse();
                }
                mbHasReversed = true;

                if (!mRoadRunnerCam.Get()->IsColliding())
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_Out_BW", 1.0f);
                }

                const VecFloat lfDistToPlayerSq = rw::math::vpu::MagnitudeSquared(
                    GetCamera().mTransform.Pos() - lSharedInfo.mpPlayerCar->mRaceCarState.mTransform.Pos());

                if (lfDistToPlayerSq < KF_MAX_ROAMING_PIC_PARADISE_INNER_DISTANCE_SQ)
                {
                    meState      = E_STATE_IDLE;
                    mfStateTimer = 0.0f;
                }
            }
            break;
        }

        case E_STATE_CHANGING_TO_DRIVETHRU:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_DRIVETHRU,
                meState, E_STATE_CHANGING_TO_DRIVETHRU, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_CRASHING:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            if (lSharedInfo.mpStateContainer->mArbStateCrashing.CanRun(lSharedInfo))
            {
                ArbUtils::ChangeToStateWithoutRelease<EState>(
                    lSharedInfo, ArbitratorStateContainer::E_STATE_CRASHING,
                    meState, E_STATE_CHANGING_TO_CRASHING, E_STATE_INACTIVE);
            }
            else
            {
                meState = E_STATE_DRIVING;
                lSharedInfo.mpStateContainer->mArbStateCrashing.Release(lSharedInfo);
                ProcessPossibleStateChanges(lSharedInfo);
            }
            break;

        case E_STATE_CHANGING_TO_TAKEDOWN:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_TAKEDOWN,
                meState, E_STATE_CHANGING_TO_TAKEDOWN, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_RACE_INTRO:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_RACE_INTRO,
                meState, E_STATE_CHANGING_TO_RACE_INTRO, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_ONLINE_RACE_INTRO:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                meState, E_STATE_CHANGING_TO_ONLINE_RACE_INTRO, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_RACE_POST_EVENT:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_POST_EVENT,
                meState, E_STATE_CHANGING_TO_RACE_POST_EVENT, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_CAR_SELECT:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_CAR_SELECT,
                meState, E_STATE_CHANGING_TO_CAR_SELECT, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_RANK_UP:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_RANK_UP,
                meState, E_STATE_CHANGING_TO_RANK_UP, E_STATE_INACTIVE);
            break;

        case E_STATE_CHANGING_TO_ONLINE_CAR_SELECT:
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_CAR_SELECT,
                meState, E_STATE_CHANGING_TO_ONLINE_CAR_SELECT, E_STATE_INACTIVE);
            break;

        default:
            CGS_FAIL_AT("unhandled state", "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateRoaming.cpp", 643);
            break;
        }
    }

    // ------------------------------------------------------------------------
    // ProcessPossiblePaybackEffects @0x82208BA8 -- ⭐ NEW 2026-08-01.
    //
    // SIGNATURE FROM ASM: `mr r23, r4` / `mr r22, r3`, f1 never read, epilogue a bare
    // `b __restgprlr_22` -- void(ArbStateSharedInfo&). Hex-Rays' `float*(float*, int)` is noise.
    //
    // Called UNCONDITIONALLY from the DRIVING arm (0x82208BA8 <- 0x82264640), so it is on the
    // junkyard path by construction. It never writes meState, never touches a behaviour handle
    // and never calls ChangeTo* -- it only keeps the camera's effect-hook request in sync with
    // the game state's active payback.
    // ------------------------------------------------------------------------
    void ArbStateRoaming::ProcessPossiblePaybackEffects(ArbStateSharedInfo& lSharedInfo)
    {
        // Every access goes through lSharedInfo: ARTIST re-reads mpGameState (+0x24) and mpEffectInterface (+0x30) at each use
        // (0x82208BBC, 0x82208BD4, 0x82208C28, 0x82208C58, 0x82208C88, 0x82208C98); DWARF's only locals here are lSharedInfo and lePaybackType.

        if (lSharedInfo.mpGameState->mbPaybackActive)                        // lbz +0xF0
        {
            // Request the payback hook unless it is ALREADY the live effect.
            if (!(lSharedInfo.mpEffectInterface->HasCurrentEffectName()       // lbz +0xD37
                  && lSharedInfo.mpEffectInterface->GetCurrentEffectName() == KAPC_PAYBACK_EFFECT_NAMES[lSharedInfo.mpGameState->meActivePaybackType]))   // lwz +0xF4, 0x82208BFC loop
            {
                // :1094 -- the table only covers types 0..2; type 3 (E_PAYBACK_TYPE_COUNT, the 'none' value) has no
                // camera effect. Non-gating in the console: it indexes the table either way.
                CGS_ASSERT_AT(lSharedInfo.mpGameState->meActivePaybackType != BrnNetwork::E_PAYBACK_TYPE_COUNT,
                              "lSharedInfo.mpGameState->meActivePaybackType != BrnNetwork::E_PAYBACK_TYPE_COUNT",
                              "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateRoaming.cpp", 1094);
                GetNonConstCamera().GetEffects().SetStartHookNameString(
                    KAPC_PAYBACK_EFFECT_NAMES[lSharedInfo.mpGameState->meActivePaybackType], 1.0f);
            }
        }

        // 0x82208C88 -- the complement: payback is NOT active but something IS playing. Walk
        // the three names and stop the effect on the first match.
        if (!lSharedInfo.mpGameState->mbPaybackActive && lSharedInfo.mpEffectInterface->HasCurrentEffectName())
        {
            // The bound assert at 0x82208D34 (BrnNetworkSharedIO.h line 182) is EPaybackType's operator++.
            for (BrnNetwork::EPaybackType lePaybackType = BrnNetwork::E_PAYBACK_TYPE_START;
                 lePaybackType < BrnNetwork::E_PAYBACK_TYPE_COUNT; lePaybackType++)
            {
                if (lSharedInfo.mpEffectInterface->GetCurrentEffectName() == KAPC_PAYBACK_EFFECT_NAMES[lePaybackType])
                {
                    Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);   // 0x82208D70
                    return;
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // ProcessPossibleFX @0x82234A00 (DWARF BrnArbStateRoaming.cpp:677) -- the event's camera effect, the showtime intro's
    // blur and bars, and the impact shake.
    // ------------------------------------------------------------------------
    void ArbStateRoaming::ProcessPossibleFX(ArbStateSharedInfo& lSharedInfo)
    {
        GetNonConstCamera().GetState().ClearFlag(Camera::CameraState::E_FLAG_APPLYING_RACE_END_EFFECT);

        switch (lSharedInfo.mpGameState->meEventType)
        {
        case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE:
            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_ACTIVE &&
                lSharedInfo.mpPlayerTracker->GetRaceEndEffectAmount() > 0.0f)
            {
                if (mbPlayRaceEndEffect)
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Race_Day",
                                                  lSharedInfo.mpPlayerTracker->GetRaceEndEffectAmount());
                }
                else
                {
                    Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                }
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_APPLYING_RACE_END_EFFECT, true);
            }
            else
            {
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE:
        case BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN:
            if (lSharedInfo.mpGameState->mbRoadRageOneMoreCrashToWrecked)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Damage_Crit",
                                              0.75f /* 0x82004018 */);
            }
            else
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Damage_Crit",
                                              lSharedInfo.mpGameState->mfHowCloseToTotalled * 0.75f);
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK:
            Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
            if (lSharedInfo.mpGameState->mbPlayerPerformedStunt)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Smash_Effect", 1.0f);
                mfImpactShakeAmount = 1.0f;
                mu8ImpactShakeType  = 8;
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
            Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
            if (lSharedInfo.mpGameState->mbPlayerHitCheckpointThisFrame)
            {
                GetNonConstCamera().GetEffects().SetStartHookNameString("Checkpoint", 1.0f);
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            // ARTIST only: the second team's damage look fades with the nearest car, from 100 m out to 200 m.
            if (lSharedInfo.mpGameState->miPlayerTeam == 2)
            {
                Camera::EnsureEffectIsPlaying(
                    GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Damage_Crit",
                    1.0f - (rw::math::fpu::Clamp(lSharedInfo.mpAllVehicleData->GetSqDistanceOfNearestCarToPlayer(),
                                                 KF_TEAM_EFFECT_NEAR_DISTANCE_SQ, KF_TEAM_EFFECT_FAR_DISTANCE_SQ) -
                            KF_TEAM_EFFECT_NEAR_DISTANCE_SQ) /
                               (KF_TEAM_EFFECT_FAR_DISTANCE_SQ - KF_TEAM_EFFECT_NEAR_DISTANCE_SQ));
            }

            if (lSharedInfo.mpGameState->mbPlayerHitCheckpointThisFrame)
            {
                GetNonConstCamera().GetEffects().SetStartHookNameString("Checkpoint", 1.0f);
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
            // ARTIST only: eliminated, or out of time near an opposing car.
            if (lSharedInfo.mpGameState->mbPlayerEliminated)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Damage_Crit", 1.0f);
            }
            else if (lSharedInfo.mpGameState->mbModeTimeExpired)
            {
                if (lSharedInfo.mpAllVehicleData->SqDistanceOfNearestOpposingTeamMember(
                        lSharedInfo.mpGameState->miPlayerTeam) < KF_TEAM_EFFECT_NEAR_DISTANCE_SQ)
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Wrecked",
                                                  (KF_TIME_BETWEEN_STROBES - mfWreckedEffectAmount) *
                                                      (KF_TIME_BETWEEN_STROBES - mfWreckedEffectAmount));

                    mfWreckedEffectAmount -= lSharedInfo.mfTimestep;
                    if (mfWreckedEffectAmount < 0.0f)
                    {
                        mfWreckedEffectAmount = KF_TIME_BETWEEN_STROBES;
                    }
                }
                else
                {
                    mfWreckedEffectAmount = KF_TIME_BETWEEN_STROBES;
                }
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_NONE:
            if (!mMomentSelector.HasSelectedMoment() || !mMomentSelector.GetSelectedMoment()->IsValid())
            {
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);

                if (lSharedInfo.mpGameState->miThisFramesActionFlags & 0x10)
                {
                    GetNonConstCamera().GetEffects().SetStartHookNameString("Smash_Effect", 1.0f);
                }

                if (lSharedInfo.mpGameState->miThisFramesActionFlags & 0x04)
                {
                    GetNonConstCamera().GetEffects().SetStartHookNameString("Billboard_Effect", 1.0f);
                    mbStartedJumpEffect = true;
                }

                if (lSharedInfo.mpGameState->mShowTimeInfo.mbInIntro)
                {
                    mfTimeInShowtimeIntro += lSharedInfo.mfTimestep;

                    if (rw::math::fpu::IsZero(mfBordersTime))
                    {
                        mfBordersTime = KF_BLACK_BARS_SHOWTIME_INTRO_DURATION;
                    }

                    f32 lfBlurScale = rw::math::fpu::Min(mfTimeInShowtimeIntro * KF_SHOWTIME_INTRO_BLUR_RAMP_IN_SPEED,
                                                         KF_SHOWTIME_INTRO_BLUR_MAXIMUM);
                    GetNonConstCamera().GetEffects().mMotionBlurData.Set(true, true, lfBlurScale, lfBlurScale);
                }
                else
                {
                    mfTimeInShowtimeIntro = 0.0f;
                }

                if (!rw::math::fpu::IsZero(mfBordersTime))
                {
                    GetNonConstCamera().GetEffects().SetShowBlackBarsAmount(
                        1.0f - mfBordersTime / KF_BLACK_BARS_SHOWTIME_INTRO_DURATION);
                    mfBordersTime = rw::math::fpu::Max(mfBordersTime - lSharedInfo.mfSimTimestep, 0.0f);
                }
            }
            break;

        default:
            Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
            break;
        }

        if (lSharedInfo.mpGameState->mbPlayerAndRivalImpactOccured)
        {
            // ARTIST tests who won (0x82234EF8 / 0x82234F00) and shakes the same either way.
            if (lSharedInfo.mpGameState->mbPlayerWonImpactAgainstRival)
            {
                mfImpactShakeAmount = 1.25f /* 0x820092CC */;
                mu8ImpactShakeType  = 8;
            }
            else
            {
                mfImpactShakeAmount = 1.25f;
                mu8ImpactShakeType  = 8;
            }
        }
        else if (lSharedInfo.mpGameState->mbPlayerCheckedTraffic)
        {
            mfImpactShakeAmount = 1.0f;
            mu8ImpactShakeType  = 9;

        }

        if (mfImpactShakeAmount > 0.0f)
        {
            GetNonConstCamera().GetEffects().SetShakeType(mu8ImpactShakeType);
            // ARTIST stores the amplitude first (0x82234F3C / 0x82234F44).
            GetNonConstCamera().GetEffects().SetShakeAmplitude(mfImpactShakeAmount);
            GetNonConstCamera().GetEffects().SetShakeFrequency(1.0f);
        }
        else
        {
            GetNonConstCamera().GetEffects().SetShakeAmplitude(GetCamera().GetEffects().GetShakeAmplitude() * mfImpactShakeAmount);
        }
    }

    // ------------------------------------------------------------------------
    // ProcessPossibleStateChanges @0x82219C58 (DWARF BrnArbStateRoaming.cpp:854) -- the hand-over to another state this
    // frame's game state asks for.
    // ------------------------------------------------------------------------
    void ArbStateRoaming::ProcessPossibleStateChanges(ArbStateSharedInfo& lSharedInfo)
    {
        if (lSharedInfo.mpGameState->mbCrashActive &&
            !GetCamera().GetState().IsFlagSet(Camera::CameraState::E_FLAG_CRASH_STUNT) &&
            !((lSharedInfo.mpGameState->miThisFramesActionFlags & 0x20) > 0) &&
            lSharedInfo.mpStateContainer->mArbStateCrashing.CanRun(lSharedInfo))
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_CRASHING,
                meState, E_STATE_CHANGING_TO_CRASHING, E_STATE_INACTIVE);
        }
        else if (lSharedInfo.mpGameState->mbTakedownActive)
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_TAKEDOWN,
                meState, E_STATE_CHANGING_TO_TAKEDOWN, E_STATE_INACTIVE);
        }
        else if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_PRE_INTRO)
        {
            switch (lSharedInfo.mpGameState->meEventType)
            {
            case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE:
            case BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME:
            case BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE:
            case BrnGameState::GameStateModuleIO::E_MODE_BURNING_ROUTE:
            case BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK:
            case BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN:
                ArbUtils::ChangeToStateWithoutRelease<EState>(
                    lSharedInfo, ArbitratorStateContainer::E_STATE_RACE_INTRO,
                    meState, E_STATE_CHANGING_TO_RACE_INTRO, E_STATE_INACTIVE);
                break;

            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
                ArbUtils::ChangeToStateWithoutRelease<EState>(
                    lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                    meState, E_STATE_CHANGING_TO_ONLINE_RACE_INTRO, E_STATE_INACTIVE);
                break;

            default:
                break;
            }
        }
        else if (lSharedInfo.mpGameState->mEventState.GetPrevious(0) == GameState::E_EVENT_STATE_PRE_INTRO &&
                 lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_ACTIVE)
        {
            // The event began without its intro: drop what the intro state prepared.
            switch (lSharedInfo.mpGameState->meEventType)
            {
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
                lSharedInfo.mpStateContainer->mArbStateOnlineRaceIntro.Release(lSharedInfo);
                break;

            default:
                lSharedInfo.mpStateContainer->mArbStateRaceIntro.Release(lSharedInfo);
                break;
            }
        }
        else if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_INTRO)
        {
            switch (lSharedInfo.mpGameState->meEventType)
            {
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
            case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
                ArbUtils::ChangeToStateWithoutRelease<EState>(
                    lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                    meState, E_STATE_CHANGING_TO_ONLINE_RACE_INTRO, E_STATE_INACTIVE);
                break;

            default:
                ArbUtils::ChangeToStateWithoutRelease<EState>(
                    lSharedInfo, ArbitratorStateContainer::E_STATE_RACE_INTRO,
                    meState, E_STATE_CHANGING_TO_RACE_INTRO, E_STATE_INACTIVE);
                break;
            }
        }
        else if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_POST_EVENT)
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_POST_EVENT,
                meState, E_STATE_CHANGING_TO_RACE_POST_EVENT, E_STATE_INACTIVE);
        }
        else if (lSharedInfo.mpGameState->mbDriveThruActive)
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_DRIVETHRU,
                meState, E_STATE_CHANGING_TO_DRIVETHRU, E_STATE_INACTIVE);
        }
        else if (lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_INACTIVE)
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_CAR_SELECT,
                meState, E_STATE_CHANGING_TO_CAR_SELECT, E_STATE_INACTIVE);
        }
        else if (lSharedInfo.mpGameState->mfPlayerInactiveTime > KF_IDLE_TIME_BEFORE_PICTURE_PARADISE &&
                 lSharedInfo.mpGameState->mfPadInactiveTime > KF_PAD_IDLE_TIME_BEFORE_PICTURE_PARADISE &&
                 meState == E_STATE_DRIVING &&
                 lSharedInfo.mpGameState->mbPlayerBeenActive &&
                 lSharedInfo.mpGameState->mbCanUseSlomo &&
                 !lSharedInfo.mpGameState->mbShortCutMenuShown &&
                 !mbDisablePictureParadise)
        {
            meState      = E_STATE_CHANGING_TO_IDLE_INTERPOLATE;
            mfStateTimer = 0.0f;
        }
        else if ((meState == E_STATE_IDLE || meState == E_STATE_IDLE_RESET || meState == E_STATE_CHANGING_TO_IDLE_BLACKOUT) &&
                 (lSharedInfo.mpGameState->mfPlayerInactiveTime == 0.0f ||
                  !lSharedInfo.mpGameState->mbCanUseSlomo ||
                  mbDisablePictureParadise))
        {
            meState = E_STATE_DRIVING;
        }
        else if (lSharedInfo.mpGameState->mRankUpInfo.mbDoingRankUp)
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_RANK_UP,
                meState, E_STATE_CHANGING_TO_RANK_UP, E_STATE_INACTIVE);
        }
        else if (lSharedInfo.mpGameState->mbIsOnlineCarSelectActive)
        {
            ArbUtils::ChangeToStateWithoutRelease<EState>(
                lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_CAR_SELECT,
                meState, E_STATE_CHANGING_TO_ONLINE_CAR_SELECT, E_STATE_INACTIVE);
        }

        if (meState != E_STATE_DRIVING && mMomentSelector.HasSelectedMoment())
        {
            mMomentSelector.CancelSelection();
        }
    }

    // ------------------------------------------------------------------------
    // Release @0x82234930 -- leave the roaming state: drop the moment selection, release the two
    // camera behaviours back to the manager, and assert no behaviours remain allocated.
    // ------------------------------------------------------------------------
    bool ArbStateRoaming::Release(ArbStateSharedInfo& lSharedInfo)
    {
        if (mMomentSelector.HasSelectedMoment())
        {
            mMomentSelector.CancelSelection();
        }
        mMomentSelector.Release();

        mRoadRunnerCam.Release();
        mInterpolater.Release();

        meState = E_STATE_INACTIVE;             // +0x3BC = 0

        lSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }
}
