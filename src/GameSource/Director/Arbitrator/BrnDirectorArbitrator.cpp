// rwcore before rwmath (CgsStrStream.h does the same for the units that parse it first): ARTIST's Director unit holds
// BASERESOURCE_BASERESOURCETYPENAMES at 0x82001720, ahead of the rwmath constants (MIN_FLOAT 0x82001738), and nothing
// between KF_ASPECTRATIO_WIDESCREEN 0x82001774 and KF_SUPER_SLO_MO_FACTOR 0x82001778.
#include "rw/rwcore_structs.h"
// The headers whose constants ARTIST's unit holds first, in the order of its block.
#include "GameShared/GameClasses/Graphics/CgsCamera.h"                                                                 // 0x82001774
#include "GameSource/Director/Camera/BrnCameraEffects.h"                                                               // 0x82001778
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"                                                    // 0x82001780
#include "GameShared/GameClasses/System/Resource/CgsSmallResourcePS3.h"                                                // 0x82001784
#include "rw/physics/rigidbody.h"                                                                                      // 0x82001790
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"                                    // 0x82001830
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"                                                     // 0x82001838
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"                                                                   // 0x82001840
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"                               // 0x82001964
#include "GameSource/Network/Parameters/BrnNetworkPlayerParams.h"                                                      // 0x82001970
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"                    // 0x82001974
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"                                                            // 0x82001978
#include "rw/audio/core/plugins/LowPassFir64.h"                                                                        // 0x8200197C
#include "rw/audio/core/util.h"                                                                                        // 0x82001984
#include "SDKs/Packages/ICE/ICEMath.hpp"                                                                               // 0x82001990
#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h"                                             // 0x820019A8
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"                               // 0x820019B0
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenu.hpp"                                                               // 0x820019D8
#include "GameSource/Director/Arbitrator/BrnDirectorArbitrator.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT (the fly-world handle tripwire)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorState.h"          // ArbitratorState (cycle request / camera)
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourDebugOrbitPlayer.h" // BehaviourDebugOrbitPlayer (NewBehaviour)
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourDebugFlyWorld.h"    // BehaviourDebugFlyWorld (WarpToLookAt)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"             // DirectorIO::ControlInput (the named camera-control bytes)
#include "GameSource/Director/SharedIO/BrnDirectorOutputInterface.h"            // DirectorOutputInterface (the training pause request)
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"                  // Camera::PlayerCrashInfo (the BlackFade_Water gate)
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"                 // Camera::EnsureEffectIsStopped
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                      // [diag] CgsDev::Log::gpDebugPrint
#include <cstdlib>                                                                // [diag] getenv

// ============================================================================
// BrnDirector::Arbitrator -- reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity)
//   Construct               @0x82254E90   [reconstructed]
//   Update                  @0x8226ADA0   [reconstructed; per-arm GATEs noted inline]
//   UpdateCameraCycleControl@0x821F5D28   [reconstructed]
//   Destruct                (no asm in this TU's function set)   [DECLARATION-ONLY]
//   UpdateDebugCameras      (no asm in this TU's function set)   [DECLARATION-ONLY]
//
// The Director camera ARBITRATOR. Construct stands the whole arbitrator up (the embedded
// state container, the shared-camera container, the three special-cam states, the
// final-elite + debug camera handles) and seeds the outer state machine to PREPARE.
// UpdateCameraCycleControl runs the "hold to slow-mo / tap to cycle" normal-camera control.
// Update -- the outer state-select spine -- is bodied; the handful of arms that still read
// bytes inside the un-homed MainDirector GameState / PlayerCrashInfo blocks, or that would
// dispatch a vtable through a not-yet-re-homed behaviour fork, carry their own inline GATE
// note with its consequence and DELETE-when rather than a fabricated condition.
//
// All member access is BY NAME (the project's x64-gate rule); the X360 offsets quoted in the
// header are provenance only.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    // ------------------------------------------------------------------------
    // Construct @0x82254E90 -- stand the arbitrator up.
    //
    // X360 order (the asm runs the embedded subobjects' init inline):
    //   1. mStateContainer.ConstructAll()                         (ConstructAll(this+0x310))
    //   2. seed the shared-camera container (its primary-active flag = 1, the rest cleared)
    //   3. mArbStateCrashNav.Construct()                          ((**(this+0x3910))(...))
    //   4. mArbStateAttractMode.Construct()                       ((**(this+0x41A0))(...))
    //   5. mArbStateRenderMetrics.Construct()                     ((**(this+0x4340))(...))
    //   6. clear mFinalEliteCam                                   (this+0x44E0 words zeroed)
    //   7. mArbStateTestbed.Construct()                           ((**(this+0x30))(...))
    //   8. clear the two debug-camera handles                     (this+0x00..+0x24 zeroed)
    //   9. seed the scalars + flags:
    //        mfSlomoFactor          = 1.0   (+0x4504)
    //        mfTimeCycleCameraHeld  = 0.0   (+0x44F4)
    //        mbUseDebugCameras      = 0     (+0x301)
    //        mbUseDebugFlyWorld     = 1     (+0x300)
    //        mbDoAttractMode        = 0     (+0x44FD)
    //        mbDoRenderMetrics      = 0     (+0x44FE)
    //        mbStartOfGame          = 1     (+0x44FC)
    //        mbWasDoingTrainingLastFrame = 0 (+0x4500)
    //        meState                = E_STATE_PREPARE (0)   (+0x44F8)
    // ------------------------------------------------------------------------
    void Arbitrator::Construct()
    {
        // 1. the embedded 11-state container.
        mStateContainer.ConstructAll();

        // 2. seed the shared-camera container. The X360 inlines its field init here: the
        //    external gameplay camera starts selected, with no lookback override and the
        //    handle book-keeping cleared: DWARF SharedCameraContainer::Construct (h:44), inlined.
        mSharedCameraContainer.Construct();

        // 3-5. the three special-cam states (vtable slot 0 == Construct).
        mArbStateCrashNav.Construct();
        mArbStateAttractMode.Construct();
        mArbStateRenderMetrics.Construct();

        // 6. clear the final-elite ICE-cam handle (all five words zeroed).
        mFinalEliteCam.Construct();

        // 7. the test-bed state (vtable slot 0 == Construct).
        mArbStateTestbed.Construct();

        // 8. clear the two debug-camera handles.
        mDebugCameraOrbitPlayer.Construct();
        mDebugCameraFlyWorld.Construct();

        // 9. scalars + flags.
        mfSlomoFactor               = 1.0f;
        mfTimeCycleCameraHeld       = 0.0f;
        mbUseDebugCameras           = false;
        mbUseDebugFlyWorld          = true;
        mbDoAttractMode             = false;
        mbDoRenderMetrics           = false;
        mbStartOfGame               = true;
        mbWasDoingTrainingLastFrame = false;
        meState                     = E_STATE_PREPARE;
    }

    // ------------------------------------------------------------------------
    // UpdateDebugCameras (DWARF BrnDirectorArbitrator.cpp:452, ARTIST 0x822347D0). Drive the fly-world / orbit-player
    // debug cameras: while debug cameras are on, a cycle request flips between the two (and counts as a change),
    // a change attaches the active one's tweaker, and the active one's camera becomes the output camera; with them
    // off a change detaches every tweaker.
    // ------------------------------------------------------------------------
    void Arbitrator::UpdateDebugCameras(Camera::Camera& lrCameraInOut, Camera::BehaviourManager& lrBehaviourManager,
                                        bool lbCycleCamera, bool lbChangedThisFrame)
    {
        if (mbUseDebugCameras)
        {
            if (lbCycleCamera)
            {
                mbUseDebugFlyWorld = !mbUseDebugFlyWorld;
                lbChangedThisFrame = true;
            }

            if (mbUseDebugFlyWorld)
            {
                if (lbChangedThisFrame)
                    mDebugCameraFlyWorld.AttachTweaker();
                lrCameraInOut = mDebugCameraFlyWorld.GetCamera();
            }
            else
            {
                if (lbChangedThisFrame)
                    mDebugCameraOrbitPlayer.AttachTweaker();
                lrCameraInOut = mDebugCameraOrbitPlayer.GetCamera();
            }
        }
        else if (lbChangedThisFrame)
        {
            lrBehaviourManager.DetachAllTweakers();
        }
    }

    // ------------------------------------------------------------------------
    // UpdateCameraCycleControl @0x821F5D28 -- the "hold to slow-mo / tap to cycle" control.
    //
    // Clears both out flags, then:
    //   * While the cycle button is HELD: accumulate the timestep into mfTimeCycleCameraHeld.
    //     The first frame the running total lands in the (1.0, 2.0) window, snap it to 2.0,
    //     FLIP the debug-camera switch (mbUseDebugCameras = !mbUseDebugCameras,
    //     the X360 (cntlzw(sel) & 0x20)!=0 idiom == "sel == 0"), and report "changed this
    //     frame".
    //   * On RELEASE: if the accumulated time was a short tap -- in (0.0, 1.0) -- report
    //     "cycle camera". Either way reset mfTimeCycleCameraHeld to 0.
    // ------------------------------------------------------------------------
    void Arbitrator::UpdateCameraCycleControl(f32 lfTimestep, bool lbCycleCameraHeld,
                                              bool& lrbCycleCameraOut, bool& lrbChangedThisFrameOut)
    {
        lrbCycleCameraOut      = false;   // *a5 = 0
        lrbChangedThisFrameOut = false;   // *a6 = 0

        // DWARF lists no locals: the member is read and written in place (0x821F5D44 fadds).
        if (lbCycleCameraHeld)
        {
            mfTimeCycleCameraHeld += lfTimestep;

            if (mfTimeCycleCameraHeld > 1.0f && mfTimeCycleCameraHeld < 2.0f)
            {
                mfTimeCycleCameraHeld  = 2.0f;
                mbUseDebugCameras      = !mbUseDebugCameras;   // +0x301 (0x821F5D6C)
                lrbChangedThisFrameOut = true;
            }
        }
        else
        {
            if (mfTimeCycleCameraHeld > 0.0f && mfTimeCycleCameraHeld < 1.0f)
            {
                lrbCycleCameraOut = true;
            }
            mfTimeCycleCameraHeld = 0.0f;
        }
    }

    // ------------------------------------------------------------------------
    // Update @0x8226ADA0 (PS3 BrnDirectorArbitrator.cpp:66..:389) -- run the outer state machine for this frame and hand
    // back the camera it chose.
    // ------------------------------------------------------------------------
    void Arbitrator::Update(bool lbPaused, Camera::Camera& lrCameraInOut,
                            ArbStateSharedInfo& lSharedInfo,
                            bool lbCycleCamera, bool lbCycleCameraHeld)
    {
        lSharedInfo.mpStateContainer        = &mStateContainer;
        lSharedInfo.mpSharedCameraContainer = &mSharedCameraContainer;

        if (lSharedInfo.mpGameState->mbShouldResetPlayerCameraThisFrame)
        {
            mSharedCameraContainer.mbUseGameplayExternal = true;
        }
        mSharedCameraContainer.mbLookbackOverride = false;

        switch (meState)
        {
        case E_STATE_PREPARE:
            mSharedCameraContainer.Prepare(lSharedInfo);
            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourDebugOrbitPlayer>(
                mDebugCameraOrbitPlayer, 0, 0, 1);
            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourDebugFlyWorld>(
                mDebugCameraFlyWorld, 0, 0, 1);
            mDebugCameraOrbitPlayer.SetUpdatesDuringPause(true);
            mDebugCameraFlyWorld.SetUpdatesDuringPause(true);
            meState = E_STATE_PRE_NORMAL;
            break;

        case E_STATE_PRE_NORMAL:
            mStateContainer.ChangeToState(ArbitratorStateContainer::E_STATE_ROAMING);
            meState = E_STATE_NORMAL;
            // fall through

        case E_STATE_NORMAL:
        {
            bool lbChangedThisFrame = false;
            if (!lbPaused)
            {
                UpdateCameraCycleControl(lSharedInfo.mfTimestep, lbCycleCameraHeld, lbCycleCamera, lbChangedThisFrame);
            }

            mSharedCameraContainer.mbLookbackOverride =
                reinterpret_cast<const DirectorIO::ControlInput*>(lSharedInfo.mpControllerInfo)->IsLookbackHeld();

            if (lbCycleCamera)
            {
                CycleNormalCamera();
            }

            if (!lbPaused)
            {
                mStateContainer.UpdateAll(lSharedInfo);
            }

            mArbStateTestbed.Update(lSharedInfo);
            mArbStateTestbed.ClearCycleCameraThisFrame();

            // The start of the game is over once the car select shows a valid camera.
            if (&mStateContainer.GetCurrentState() == &mStateContainer.mArbStateCarSelect &&
                GetNormalCamera().GetState().IsFlagSet(Camera::CameraState::E_FLAG_VALID))
            {
                mbStartOfGame = false;
            }

            lrCameraInOut = GetNormalCamera();

            if (lSharedInfo.mpPlayerCrashInfo->mbHitWater)
            {
                lrCameraInOut.GetState().ClearFlag(Camera::CameraState::E_FLAG_VALID);
                lrCameraInOut.GetEffects().SetStartHookNameString("BlackFade_Water", 1.0f);
                lrCameraInOut.GetEffects().ClearStopHookNameString();
                lrCameraInOut.GetEffects().SetRequestedPostFX(0);
                mSharedCameraContainer.GetGameplayExternal().Get()->SnapToCar(true);
            }
            else
            {
                Camera::EnsureEffectIsStopped(lrCameraInOut, *lSharedInfo.mpEffectInterface, "BlackFade_Water");
            }

            if (lbPaused && &mStateContainer.GetCurrentState() == &mStateContainer.mArbStateRoaming)
            {
                lrCameraInOut = mSharedCameraContainer.GetSelectedGameplayCamera();
            }

            UpdateDebugCameras(lrCameraInOut, *lSharedInfo.mpBehaviourManager, lbCycleCamera, lbChangedThisFrame);

            if (mbDoAttractMode)
            {
                meState = E_STATE_CHANGING_TO_ATTRACT_MODE;
            }

            if ((lSharedInfo.mpGameState->mbCrashNavShown || lSharedInfo.mpGameState->mbDoing100PercentSequence) &&
                !lSharedInfo.mpGameState->mbGameIntroFlybyActive)
            {
                mArbStateCrashNav.Prepare(lSharedInfo);
                mArbStateCrashNav.Update(lSharedInfo);
                meState = E_STATE_CRASH_NAV_ICE_CAMERAS;
            }

            if (mbDoRenderMetrics)
            {
                meState = E_STATE_RENDER_METRICS;
                mArbStateRenderMetrics.Prepare(lSharedInfo);
            }

            // While the training message shows, time runs down to a pause; it runs back up afterwards.
            {
                static const f32 kfBlurFactor   = 0.5f;    // 0x82001DA0, DWARF :199
                static const f32 kfSlowDownRate = 0.05f;   // 0x820047C8, DWARF :200

                if (lSharedInfo.mpGameState->mbTrainingPause)
                {
                    if (!mbWasDoingTrainingLastFrame)
                    {
                        mfSlomoFactor               = 1.0f;
                        mbWasDoingTrainingLastFrame = true;
                    }

                    mfSlomoFactor = rw::math::fpu::Lerp(mfSlomoFactor, 0.0f, kfSlowDownRate);
                    lrCameraInOut.GetEffects().SetSimTimeScale(mfSlomoFactor);
                    lrCameraInOut.GetEffects().SetStartHookNameString("Jump_Effect", 1.0f);
                    lrCameraInOut.GetDepthOfField().SetBlurriness((1.0f - mfSlomoFactor) * kfBlurFactor);

                    if (mfSlomoFactor < kfSlowDownRate)
                    {
                        mfSlomoFactor = 0.0f;
                        lSharedInfo.mpOutputInterface->SetPauseRequest(true);
                    }
                }
                else if (mbWasDoingTrainingLastFrame)
                {
                    mfSlomoFactor = rw::math::fpu::Lerp(mfSlomoFactor, 1.0f, kfSlowDownRate);
                    lrCameraInOut.GetEffects().SetSimTimeScale(mfSlomoFactor);
                    lrCameraInOut.GetEffects().SetStopHookNameString("Jump_Effect");
                    lrCameraInOut.GetDepthOfField().SetBlurriness((1.0f - mfSlomoFactor) * kfBlurFactor);
                    lSharedInfo.mpOutputInterface->SetPauseRequest(false);

                    if (mfSlomoFactor > 0.95f /* 0x82004FDC */)
                    {
                        mfSlomoFactor               = 1.0f;
                        mbWasDoingTrainingLastFrame = false;
                    }
                }
            }
            break;
        }

        case E_STATE_CHANGING_TO_ATTRACT_MODE:
            lrCameraInOut = GetNormalCamera();
            lrCameraInOut.GetEffects().SetStartHookNameString("Jump_Effect", 1.0f);

            if (mArbStateAttractMode.Prepare(lSharedInfo))
            {
                meState = E_STATE_ATTRACT_MODE;
            }
            else
            {
                mArbStateAttractMode.Update(lSharedInfo);
                break;
            }
            // fall through

        case E_STATE_ATTRACT_MODE:
        {
            mArbStateAttractMode.Update(lSharedInfo);
            lrCameraInOut = mArbStateAttractMode.GetCamera();

            bool lbChangedThisFrame = false;
            UpdateCameraCycleControl(lSharedInfo.mfTimestep, lbCycleCameraHeld, lbCycleCamera, lbChangedThisFrame);

            if (!mbDoAttractMode)
            {
                mArbStateAttractMode.Release(lSharedInfo);
                meState = E_STATE_NORMAL;
                lrCameraInOut.GetEffects().SetStopHookNameString("Jump_Effect");
            }
            break;
        }

        case E_STATE_CRASH_NAV_ICE_CAMERAS:
            CGS_ASSERT_AT(mArbStateCrashNav.IsActive(), "mArbStateCrashNav.IsActive()",
                          "..\\..\\..\\GameSource\\Director/Arbitrator/BrnDirectorArbitrator.cpp", 295);
            mArbStateCrashNav.Update(lSharedInfo);
            lrCameraInOut = mArbStateCrashNav.GetCamera();

            if (!mArbStateCrashNav.IsActive())
            {
                meState = E_STATE_NORMAL;
            }
            break;

        case E_STATE_CRASH_NAV:
            lrCameraInOut = mStateContainer.GetCurrentState().GetCamera();

            if (!lSharedInfo.mpGameState->mbCrashNavShown)
            {
                meState = E_STATE_NORMAL;
            }
            break;

        case E_STATE_FINAL_ELITE_SEQUENCE:
            if (!mFinalEliteCam.IsAllocated())
            {
                lrCameraInOut = mStateContainer.GetCurrentState().GetCamera();

                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mFinalEliteCam, 0, 0, 1);
                mFinalEliteCam.Get()->SetParameters(
                    &lSharedInfo.mpDirectorResourceManager->GetBurnoutLicense().ShotList(0));
                mFinalEliteCam.Get()->GetBystanderVehicleRef()->SetToPlayer();
                mFinalEliteCam.Get()->SetUseCollisionPolicy(true);
                mFinalEliteCam.Get()->SetCollisionPolicyCanFail(false);
                mFinalEliteCam.Get()->SetTimestepType(Timestep::E_GAME);
                mFinalEliteCam.Get()->SetTakeLooping(true);
                mFinalEliteCam.SetUpdatesDuringPause(true);
            }
            else
            {
                lrCameraInOut = mFinalEliteCam.GetCamera();
            }

            if (!lSharedInfo.mpGameState->mbDoing100PercentSequence)
            {
                mFinalEliteCam.Release();
                Camera::EnsureEffectIsPlaying(lrCameraInOut, *lSharedInfo.mpEffectInterface, "Car_Reset", 1.0f);
                mSharedCameraContainer.GetGameplayExternal().Get()->SnapToCar(true);
                meState = E_STATE_NORMAL;
            }
            break;

        case E_STATE_RENDER_METRICS:
            mArbStateRenderMetrics.Update(lSharedInfo);
            lrCameraInOut = mArbStateRenderMetrics.GetCamera();

            if (!mbDoRenderMetrics)
            {
                mArbStateRenderMetrics.Release(lSharedInfo);
                meState = E_STATE_NORMAL;
            }
            break;

        case E_STATE_RELEASE:
            mStateContainer.ReleaseAll(lSharedInfo);
            mArbStateCrashNav.Release(lSharedInfo);
            mArbStateTestbed.Release(lSharedInfo);
            mDebugCameraOrbitPlayer.Release();
            mDebugCameraFlyWorld.Release();
            mSharedCameraContainer.Release(lSharedInfo);
            break;

        default:
            break;
        }

        // Until the first car select camera is valid, the screen stays covered.
        if (mbStartOfGame)
        {
            lrCameraInOut.GetState().ClearFlag(Camera::CameraState::E_FLAG_VALID);
        }
    }

    // ------------------------------------------------------------------------
    // Destruct / UpdateDebugCameras -- DECLARATION-ONLY (no X360 asm in this TU's function set;
    // the dossier carries DWARF variable hints only). Their bodies land when their asm is
    // attested (or with the debug-camera / behaviour-tweaker TUs).
    // IsDebugCamera / GetDebugFlyWorldTransform remain declaration-only.
    // CycleNormalCamera / DebugCameraFlyWorldLookAt / GetNormalCamera are bodied below
    // (class:BrnDirector::Arbitrator, batch 12).
    // ------------------------------------------------------------------------

    // ------------------------------------------------------------------------
    // CycleNormalCamera @0x822087F0 -- request a camera cycle on whichever state is
    // driving the "normal" camera: the testbed state directly when the debug-camera
    // selector reads 2 (the X360 stb at arb +0x1A1 == mArbStateTestbed's +0x171
    // byte), else the container's current state (the inlined GetCurrentState carries
    // the StateContainer.h:131 "mpCurrentState != NULL" tripwire -- the committed
    // out-of-line GetCurrentState fires the same assert).
    // ------------------------------------------------------------------------
    void Arbitrator::CycleNormalCamera()
    {
        if (!mArbStateTestbed.IsActive())
        {
            mStateContainer.GetCurrentState().RequestCycleCameraThisFrame();
        }
        else
        {
            mArbStateTestbed.RequestCycleCameraThisFrame();
        }
    }

    // ------------------------------------------------------------------------
    // GetNormalCamera @0x821F5BD8 -- the camera currently driving the "normal" view:
    // the testbed state's camera (arb +0x40 == mArbStateTestbed's +0x10 Camera) when
    // the debug-camera selector reads 2, else the current state's camera (state +0x10;
    // the inlined GetCurrentState carries the StateContainer.h:140 tripwire).
    // ------------------------------------------------------------------------
    const Camera::Camera& Arbitrator::GetNormalCamera() const
    {
        if (mArbStateTestbed.IsActive())
        {
            return mArbStateTestbed.GetCamera();
        }
        return mStateContainer.GetCurrentState().GetCamera();
    }

    // ------------------------------------------------------------------------
    // DebugCameraFlyWorldLookAt @0x82234738 -- point the debug fly-world camera at
    // lLookAt from lEye (the GameTalk "CameraPos" landing spot). The X360 asserts the
    // fly-world handle is allocated (the BrnBehaviourManager.h:589 "IsAllocated()"
    // tripwire), re-resolves the behaviour slot through GetBehaviourSlotFromHandle
    // (== the handle's own cached mpBehaviour -- Prepare defines the cache as exactly
    // that slot's pointee; the committed GetBehaviour() accessor is the named
    // equivalent), and forwards both vectors (VMX registers v1/v2 saved across the
    // resolve) to BehaviourDebugFlyWorld::WarpToLookAt.
    // ------------------------------------------------------------------------
    void Arbitrator::DebugCameraFlyWorldLookAt(rw::math::vpu::Vector3 lEye,
                                               rw::math::vpu::Vector3 lLookAt)
    {
        // BehaviourHandle::Get (BrnBehaviourManager.h:589 assert, then the helper-pool lookup 0x82234798).
        mDebugCameraFlyWorld.Get()->WarpToLookAt(lEye, lLookAt);
    }
}
