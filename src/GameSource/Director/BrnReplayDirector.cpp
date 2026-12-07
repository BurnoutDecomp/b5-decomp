// ============================================================================
// GameSource/Director/BrnReplayDirector.cpp
// ============================================================================
// BrnDirector::ReplayDirector -- the replay camera director. No DWARF declares it (the FIGS build holds no
// ReplayDirector), so its three frame methods are recovered from ARTIST's assembly and their asserts:
//   FillInSharedInfo     0x82250558   builds the BehaviourSharedInfo / CollisionPolicySharedInfo pair of one frame
//   PreSceneQueryUpdate  0x8225BD28   (re)starts the two behaviours when a replay begins, then runs them up to the
//                                     scene-query request stage
//   Update               0x8225C298   runs them from the scene-query results to the finished camera
// The assert texts name the parameters: lpDirectorSerialiserFrame (the recorded frame; its mCarBaseAssetAttribsKey)
// and lDirectorSharedInfo (the input / output / resource manager / world map / scene-query bundle, which the tree
// spells DirectorInputOutput).
#include "GameSource/Director/BrnReplayDirector.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/BrnReplayDirector.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"
#include "GameSource/AttribSys/Generated/classes/camerabumperbehaviour.h"
#include "GameSource/AttribSys/Generated/classes/cameraexternalbehaviour.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp"

namespace BrnDirector
{
// The real member constructors emit ARTIST827E2020's behaviour/collision-policy
// vptrs, two ICETake constructors, AllVehicleData array sentinel, CarScoreData
// constructor and DebugLog index sentinel. Remaining storage stays untouched.
ReplayDirector::ReplayDirector()
{
}

// ----------------------------------------------------------------------------
// FillInSharedInfo (ARTIST 0x82250558)
// ----------------------------------------------------------------------------
// The replay director rebuilds its own state from the recorded frame every frame: the two rotation controllers are
// constructed, the scene spaces take the frame camera's transform, the vehicle snapshot, game state, vehicle tracker,
// random generator, debug log and debug printer are constructed and updated, and the frame's timer steps and the
// camera spaces are staged; then the behaviours' shared info and the collision policies' shared info are filled in.
void ReplayDirector::FillInSharedInfo(Camera::BehaviourSharedInfo& lrSharedInfo,
                                      Camera::CollisionPolicySharedInfo& lrPolicyInfo,
                                      const DirectorSerialiserFrame* lpDirectorSerialiserFrame,
                                      const DirectorInputOutput* lpIO)
{
    const EActiveRaceCarIndex lePlayerCarIndex = lpIO->mpInputBuffer->GetPlayerCarIndex();

    mRotationController.Construct();
    mSphericalRotationController.Construct();
    mSceneSpace       = lpDirectorSerialiserFrame->mCamera.mTransform;
    mCameraSceneSpace = lpDirectorSerialiserFrame->mCamera.mTransform;

    mAllVehicleData.Construct();
    mAllVehicleData.Update(*lpIO->mpInputBuffer->GetUsedRaceCars(), lpIO->mpInputBuffer->GetRaceCarInfo(),
                           lePlayerCarIndex,
                           &lpIO->mpInputBuffer->GetTrafficOutputInterface()->GetTrafficDirectorEntityArray(),
                           lpIO->mpInputBuffer->GetVehicleInfoArray());

    mGameState.Clear();
    mVehicleTracker.Update(&mGameState, lpIO->mpInputBuffer, lePlayerCarIndex, false);

    mRandom.Construct();
    mDebugLog.Construct();
    mDebugPrinter.Construct();

    // The game timer must be running (h:266).
    CGS_ASSERT_AT(lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->IsRunning(),
                  "lDirectorSharedInfo.mpInput->GetTimerStatusInterface()->GetGameTimerStatus()->IsRunning()",
                  CGS_ARTIST_FILE, 266);
    const f32 lfGameTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetGameTimerStatus()->GetCurrentTimeStep();
    f32 lfWorldTimestep;
    f32 lfWorldNoSlomoTimestep;
    if (!lpIO->mpInputBuffer->IsSimPaused())
    {
        lfWorldTimestep        = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetCurrentTimeStep();
        lfWorldNoSlomoTimestep = lpIO->mpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetBaseTimeStep();
    }
    else
    {
        lfWorldTimestep        = 0.0f;
        lfWorldNoSlomoTimestep = 0.0f;
    }
    BrnDirector::Timestep lTimestep;
    const BrnDirector::VecFloat lvGameTimestep(lfGameTimestep);
    const BrnDirector::VecFloat lvWorldTimestep(lfWorldTimestep);
    const BrnDirector::VecFloat lvWorldNoSlomoTimestep(lfWorldNoSlomoTimestep);
    lTimestep.Set(lvGameTimestep, lvWorldTimestep, lvWorldNoSlomoTimestep, lvGameTimestep.GetFloat(),
                  lvWorldTimestep.GetFloat(), lvWorldNoSlomoTimestep.GetFloat());

    const Matrix44Affine& lrCar2ToWorld =
        mAllVehicleData.GetRaceCar(mAllVehicleData.GetNearestRaceCarIndexToPlayer(1u)).mRaceCarState.mTransform;
    mCameraSpaceHandler.Construct(mAllVehicleData.GetPlayer().mRaceCarState.mTransform, lrCar2ToWorld,
                                  mCameraSceneSpace, mSceneSpace,
                                  mAllVehicleData.GetPlayerImpactSpace(),
                                  mAllVehicleData.GetPlayerHeadingSpace(),
                                  mAllVehicleData.GetPlayerLooseHeadingSpace(),
                                  mAllVehicleData.GetRaceCar(mAllVehicleData.GetNearestRaceCarIndexToPlayer(1u)).mRaceCarState.mTransform,
                                  0);

    const DirectorIO::ControllerInfo* lpController = lpIO->mpInputBuffer->GetControllerInfo();

    lrSharedInfo.mpEffectInterface         = 0;
    lrSharedInfo.mpDebugLog                = &mDebugLog;
    lrSharedInfo.mfCrashTimeRemaining      = 3.0f;
    lrSharedInfo.mpDirectorResourceManager = lpIO->mpResourceManager;
    lrSharedInfo.mpDebugPrinter            = &mDebugPrinter;
    lrSharedInfo.mUsedRaceCars             = *lpIO->mpInputBuffer->GetUsedRaceCars();
    const Camera::VehicleInfo* lpRaceCars  = lpIO->mpInputBuffer->GetRaceCarInfo();
    lrSharedInfo.mePlayerCarIndex          = lePlayerCarIndex;
    lrSharedInfo.mpAllVehicleData          = &mAllVehicleData;
    lrSharedInfo.mpRaceCars                = lpRaceCars;
    lrSharedInfo.mPlayerInfo               = lpRaceCars[lePlayerCarIndex];
    lrSharedInfo.mTimestep                 = lTimestep;
    lrSharedInfo.mpWorldMap                = lpIO->mpWorldMap;
    lrSharedInfo.mpPlayerTracker           = &mVehicleTracker;
    lrSharedInfo.mpSceneQueryInterface     = lpIO->mpSceneQueryInterface;
    lrSharedInfo.mpCameraSpaceHandler      = &mCameraSpaceHandler;
    lrSharedInfo.mpRandom                  = &mRandom;
    lrSharedInfo.mRotationController       = mRotationController;
    lrSharedInfo.mSphericalRotationController = mSphericalRotationController;
    lrSharedInfo.mbAllStreamed             = lpIO->mpInputBuffer->GetWorldStatusInterface()->GetAllStreamed();
    lrSharedInfo.mbIceDataBeingEdited      = false;
    lrSharedInfo.mCameraModifier           = lpController->mCameraModifier;
    lrSharedInfo.mbUseControlPauseBehaviour = true;
    lrSharedInfo.mpBehaviourManager        = 0;
    lrSharedInfo.mbLookback                = lpController->mbLookback;
    lrSharedInfo.mCarModifier              = Vector2(-lpController->mCarModifier.GetX(), lpController->mCarModifier.GetY());
    lrSharedInfo.mRotationController       = mRotationController;
    lrSharedInfo.mSphericalRotationController = mSphericalRotationController;
    lrSharedInfo.mfTempFOVBoostAmount      = Camera::Utils::SineLerp(0.0f, 1.0f, lpDirectorSerialiserFrame->mfTempBoostParametricTime);
    lrSharedInfo.mfSpeedRatio              = lpDirectorSerialiserFrame->mfSpeedRatio;
    lrSharedInfo.muRenderMetricsActivationID = 0;
    lrSharedInfo.mfLastHandbrakeTime       = lpDirectorSerialiserFrame->mfLastHandbrakeTime;

    lrPolicyInfo.mpRequestInterface   = lpIO->mpSceneQueryInterface;
    lrPolicyInfo.mpAllVehicleData     = &mAllVehicleData;
    lrPolicyInfo.mUsedRaceCars        = *lpIO->mpInputBuffer->GetUsedRaceCars();
    const Camera::VehicleInfo* lpRaceCars2 = lpIO->mpInputBuffer->GetRaceCarInfo();
    lrPolicyInfo.mePlayerCarIndex     = lePlayerCarIndex;
    lrPolicyInfo.mpRandom             = &mRandom;
    lrPolicyInfo.mpRaceCars           = lpRaceCars2;
    lrPolicyInfo.mpPlayerCar          = &lpRaceCars2[lePlayerCarIndex];
    lrPolicyInfo.mpPlayerCarTransform = &lrPolicyInfo.mpPlayerCar->mRaceCarState.mTransform;
    lrPolicyInfo.mTimestep            = lTimestep;
    lrPolicyInfo.mpDebugPrinter       = &mDebugPrinter;
}

// ----------------------------------------------------------------------------
// PreSceneQueryUpdate (ARTIST 0x8225BD28)
// ----------------------------------------------------------------------------
// The frame that starts a replay (mbStartedThisFrame) first resolves the recorded car's camera assets by its
// attribute key (every lookup asserts, naming the key and the car's name), seeds the two behaviours' parameter blocks
// from them, constructs and prepares the two cameras and behaviours, and resets the game state and vehicle tracker.
// Every frame then fills in the shared info and lets each behaviour update and its collision policy request its scene
// queries (external camera first, then the bumper camera).
void ReplayDirector::PreSceneQueryUpdate(const DirectorSerialiserFrame* lpDirectorSerialiserFrame,
                                         const DirectorInputOutput* lpIO)
{
    const EActiveRaceCarIndex lePlayerCarIndex = lpIO->mpInputBuffer->GetPlayerCarIndex();
    if (lePlayerCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        const CgsContainers::BitArray<8u>* lpUsedRaceCars = lpIO->mpInputBuffer->GetUsedRaceCars();
        if (lpUsedRaceCars->IsBitSet(lePlayerCarIndex))
        {
            if (mbStartedThisFrame)
            {
                CGS_ASSERT_AT(lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey != 0,
                              "lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey!=0", CGS_ARTIST_FILE, 62);
                Attrib::Gen::burnoutcarasset lBaseAsset(lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey, 0);
                CGS_ASSERT_STREAM_AT(lBaseAsset.IsValid(),
                                     "Invalid car asset, key:" << lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey,
                                     CGS_ARTIST_FILE, 64);
                Attrib::Gen::camerabumperbehaviour lBumperAsset(
                    const_cast<Attrib::Collection*>(lBaseAsset.CameraBumperBehaviourAsset().GetCollection()), 0);
                Attrib::Gen::cameraexternalbehaviour lExternalAsset(
                    const_cast<Attrib::Collection*>(lBaseAsset.CameraExternalBehaviourAsset().GetCollection()), 0);
                const char* lpName = lBaseAsset.InGameName();

                CGS_ASSERT_STREAM_AT(lBumperAsset.IsValid(),
                                     "Invalid bumpercam asset, key:" << lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey
                                         << " name:" << lpName,
                                     CGS_ARTIST_FILE, 72);
                CGS_ASSERT_STREAM_AT(*reinterpret_cast<const f32*>(static_cast<const u8*>(lBumperAsset.GetLayoutPointer()) + 0x18) > 0.0f,
                                     "Invalid bumpercam Boost FOV, key:" << lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey
                                         << " name:" << lpName,
                                     CGS_ARTIST_FILE, 73);
                CGS_ASSERT_STREAM_AT(lExternalAsset.IsValid(),
                                     "Invalid externalcam asset, key:" << lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey
                                         << " name:" << lpName,
                                     CGS_ARTIST_FILE, 74);
                CGS_ASSERT_STREAM_AT(*reinterpret_cast<const f32*>(static_cast<const u8*>(lExternalAsset.GetLayoutPointer()) + 0x40) > 0.0f,
                                     "Invalid externalcam Boost FOV, key:" << lpDirectorSerialiserFrame->mCarBaseAssetAttribsKey
                                         << " name:" << lpName,
                                     CGS_ARTIST_FILE, 75);

                mExternalParameters.Set(reinterpret_cast<const Camera::BehaviourGameplayExternal::Parameters::Source*>(&lExternalAsset));
                mBumperParameters.Set(reinterpret_cast<const Camera::BehaviourGameplayBumper::Parameters::Source*>(&lBumperAsset));

                Camera::BehaviourSharedPrepareReleaseInfo lPrepareInfo;
                lPrepareInfo.mpInterpolateLockInterface = 0;
                lPrepareInfo.mpDirectorResourceManager  = lpIO->mpResourceManager;

                mExternalCamera.Construct();
                mExternalBehaviour.Construct();
                mExternalBehaviour.SetParameters(&mExternalParameters);
                mExternalBehaviour.Prepare(lPrepareInfo);
                mExternalBehaviour.mbReplayCamera = true;

                mBumperCamera.Construct();
                mBumperBehaviour.Construct();
                mBumperBehaviour.SetParameters(&mBumperParameters);
                mBumperBehaviour.Prepare(lPrepareInfo);

                mGameState.Clear();
                mVehicleTracker.Construct();
                mVehicleTracker.SetVehicleIndex(lePlayerCarIndex);
                mVehicleTracker.Update(&mGameState, lpIO->mpInputBuffer, lePlayerCarIndex, false);
            }

            Camera::BehaviourSharedInfo lSharedInfo;
            Camera::CollisionPolicySharedInfo lPolicyInfo;
            FillInSharedInfo(lSharedInfo, lPolicyInfo, lpDirectorSerialiserFrame, lpIO);

            mExternalBehaviour.Update(mExternalCamera, lSharedInfo);
            Camera::CollisionPolicy* lpExternalPolicy = mExternalBehaviour.GetCollisionPolicy();
            if (lpExternalPolicy != 0)
            {
                lpExternalPolicy->GenerateSceneQueries(lPolicyInfo, mExternalCamera);
            }

            mBumperBehaviour.Update(mBumperCamera, lSharedInfo);
            Camera::CollisionPolicy* lpBumperPolicy = mBumperBehaviour.GetCollisionPolicy();
            if (lpBumperPolicy != 0)
            {
                lpBumperPolicy->GenerateSceneQueries(lPolicyInfo, mBumperCamera);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Update (ARTIST 0x8225C298)
// ----------------------------------------------------------------------------
// Runs after the scene queries: both behaviours' collision policies take the results and the behaviours' post-collision
// updates finish the two cameras (the policy first, then the behaviour, for the external camera and then the bumper
// camera). The frame's camera becomes the output camera unless the frame is a racing gameplay camera that is not in
// a crash, in which case the live external or bumper camera (miCameraType) does, and the cycle-camera button flips
// the type. A replay that has just started clears the hook-name flags and requests post-FX 0x7BEC6.
void ReplayDirector::Update(const DirectorSerialiserFrame* lpDirectorSerialiserFrame,
                            const DirectorInputOutput* lpIO)
{
    const EActiveRaceCarIndex lePlayerCarIndex = lpIO->mpInputBuffer->GetPlayerCarIndex();
    if (lePlayerCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        const CgsContainers::BitArray<8u>* lpUsedRaceCars = lpIO->mpInputBuffer->GetUsedRaceCars();
        if (lpUsedRaceCars->IsBitSet(lePlayerCarIndex))
        {
            Camera::BehaviourSharedInfo lSharedInfo;
            Camera::CollisionPolicySharedInfo lPolicyInfo;
            FillInSharedInfo(lSharedInfo, lPolicyInfo, lpDirectorSerialiserFrame, lpIO);

            Camera::CollisionPolicy* lpExternalPolicy = mExternalBehaviour.GetCollisionPolicy();
            if (lpExternalPolicy != 0)
            {
                lpExternalPolicy->ProcessSceneQueryResults(lPolicyInfo, mExternalCamera);
            }
            mExternalBehaviour.PostCollisionUpdate(mExternalCamera, lSharedInfo);

            Camera::CollisionPolicy* lpBumperPolicy = mBumperBehaviour.GetCollisionPolicy();
            if (lpBumperPolicy != 0)
            {
                lpBumperPolicy->ProcessSceneQueryResults(lPolicyInfo, mBumperCamera);
            }
            mBumperBehaviour.PostCollisionUpdate(mBumperCamera, lSharedInfo);

            Camera::Camera lCamera;
            lCamera.Construct();
            if (lpDirectorSerialiserFrame->mCamera.mState.IsFlagSet(Camera::CameraState::E_FLAG_RACING_GAMEPLAY_CAMERA) &&
                !lpDirectorSerialiserFrame->mCamera.mState.IsFlagSet(Camera::CameraState::E_FLAG_CRASH_CAMERA))
            {
                lCamera = (miCameraType != 0) ? mBumperCamera : mExternalCamera;
                if (lpIO->mpInputBuffer->GetControllerInfo()->IsCycleCameraPressed())
                {
                    miCameraType = (miCameraType + 1) % 2;
                }
            }
            else
            {
                lCamera = lpDirectorSerialiserFrame->mCamera;
            }

            if (mbStartedThisFrame)
            {
                lCamera.GetEffects().ClearStartHookNameString();
                lCamera.GetEffects().ClearStopHookNameString();
                lCamera.GetEffects().SetRequestedPostFX(0x7BEC6);
            }

            lCamera.mState.CopyFlagsToPrevious(mLastCamera.mState);
            mLastCamera = lCamera;
            lCamera.CopyToCgsCamera(&mGraphicsCamera);
            lpIO->mpOutputBuffer->SetCameraOutput(lCamera);
            lpIO->mpOutputBuffer->SetCgsCamera(mGraphicsCamera);
            mbStartedThisFrame = 0;
        }
    }
}

}

#undef CGS_ARTIST_FILE
