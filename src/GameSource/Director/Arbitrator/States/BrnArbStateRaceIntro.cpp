#include "GameSource/Director/Arbitrator/States/BrnArbStateRaceIntro.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateRaceIntro.cpp"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT (intro asserts)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                         // CgsCore::SPrintf
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorUtils.h"          // ArbUtils::ChangeToState
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer::EState
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"            // BrnDirector::GameState
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"                // AllVehicleData (nearest race car)
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"                  // Camera::VehicleInfo (the race-car record)
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"                 // Camera::EnsureEffectIsPlaying
#include "GameSource/Director/Camera/BrnSharedCameraContainer.h"                // SharedCameraContainer (gameplay cam)
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"          // Camera::BehaviourIceAnim
#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"                        // Camera::BehaviourManager (complete)
#include "rw/math/vpu/types.h"                                                  // Matrix44Affine / Vector3
#include "rw/math/vpu/vector3_operation.h"                                      // Dot / Normalize / operator-
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"                   // Attrib::StringToKey / shotgroup

// ============================================================================
// BrnDirector::ArbStateRaceIntro -- Construct / GetName / Prepare / Update / Release.
//
// The director's "race intro" arbitrator state. On Prepare it picks the event's intro
// shot-group (default group from the resource manager, or an event-specific group built by
// name), allocates an ICE-anim camera behaviour to play it, and configures that behaviour.
// Update walks the intro state machine, copying the behaviour's produced camera into the
// state's own camera each frame and forcing the live gameplay camera to finish so the intro
// can take over; once the take has finished it hands control back to the roaming state.
// All member access is BY NAME; the GameState snapshot it reacts to (lSharedInfo.mpGameState)
// is reached through the named BrnDirector::GameState members.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    namespace
    {
        // The vehicle-index selector GetNearestRaceCarIndexToPlayer is called with 1:
        // "race cars only" (vs. all tracked cars).
        const u32 KU_NEAREST_RACE_CARS_ONLY = 1u;

        // The event-specific-shot-group "none" sentinel (miEventSpecificShotGroup == -1 means
        // use the resource manager's default intro group).
        const s32 KI_NO_EVENT_SPECIFIC_SHOT_GROUP = -1;

        // The event mode the COUNTDOWN-state "Car_Reset" effect gates on (event type == 7).
        const s32 KI_EVENT_TYPE_CAR_RESET = 7;

        // The blend the COUNTDOWN-state "Car_Reset" camera effect plays at.
        // KF_CAR_RESET_BLEND: the literal at its uses: no DWARF name, ARTIST loads the value from the shared literal pool, and one name could not be defined in several unity members (0x82001C98)

        // The dirty-flag bit Update raises on the state's camera while an intro behaviour is
        // driving it (mCamera.mState_uFlags |= 2).
        // KI_CAMERA_DIRTY_BEHAVIOUR_DRIVEN: the camera-state bit of DWARF CameraState::E_FLAG_VALID (BrnCameraState.h:56) at its uses
    }

    // ------------------------------------------------------------------------
    // Construct -- build the camera, clear the base camera flags, and zero the
    // behaviour handle + state machine.
    // ------------------------------------------------------------------------
    void ArbStateRaceIntro::Construct()
    {
        GetNonConstCamera().Construct();   // the base camera at +0x10

        ResetBaseCameraFlags();            // clears the two flag bytes at +0x170 / +0x171

        meState = E_STATE_INACTIVE;        // +0x194 = 0

        // The behaviour handle starts unallocated (+0x180 block zeroed: mbAllocated,
        // muAllocationKey, mpHelperPool, mpManager, mpBehaviour).
        mRaceIntroBehaviourHandle.Construct();
    }

    // ------------------------------------------------------------------------
    // GetName
    // ------------------------------------------------------------------------
    const char* ArbStateRaceIntro::GetName() const
    {
        return "ArbStateRaceIntro";
    }

    // ------------------------------------------------------------------------
    // Prepare -- enter the race-intro state: pick the intro shot-group, allocate
    // and configure the ICE-anim behaviour. Only runs the setup when not already ACTIVE /
    // COUNTDOWN / CHANGING_TO_ROAMING and the behaviour is not already allocated.
    // ------------------------------------------------------------------------
    bool ArbStateRaceIntro::Prepare(ArbStateSharedInfo& lSharedInfo)
    {
        if (meState != E_STATE_ACTIVE_PRE_COUNTDOWN &&
            meState != E_STATE_ACTIVE_COUNTDOWN &&
            meState != E_STATE_CHANGING_TO_ROAMING)
        {
            meState = E_STATE_PREPARING;   // +0x194 = 1

            if (!mRaceIntroBehaviourHandle.IsAllocated())
            {
                // The nearest rival is "in front" when its direction is closer to the player's forward axis than to the
                // side axis; the event then gives its single-lane shot group.
                rw::math::vpu::Vector3 lPlayerToRivalNormalised =
                    lSharedInfo.mpAllVehicleData->GetNearestRaceCarToPlayer(KU_NEAREST_RACE_CARS_ONLY).mRaceCarState.mTransform.Pos();
                lPlayerToRivalNormalised -= lSharedInfo.mpPlayerCarTransform->Pos();
                lPlayerToRivalNormalised = rw::math::vpu::NormalizeFast(lPlayerToRivalNormalised);

                VecFloat lForwardDotToRival = rw::math::vpu::Dot(lPlayerToRivalNormalised, lSharedInfo.mpPlayerCarTransform->At());
                VecFloat lLeftDotToRival    = rw::math::vpu::Dot(lPlayerToRivalNormalised, lSharedInfo.mpPlayerCarTransform->Right());
                bool lbSingleLane = lForwardDotToRival > lLeftDotToRival;

                const Attrib::Gen::shotgroup& lRaceStartShotGroup =
                    lSharedInfo.mpDirectorResourceManager->GetEventIntroShots(lSharedInfo.mpGameState->meEventType, lbSingleLane);

                if (lSharedInfo.mpGameState->miEventSpecificShotGroup == KI_NO_EVENT_SPECIFIC_SHOT_GROUP)
                {
                    mpRaceStartShotGroup = &lRaceStartShotGroup;
                }
                else
                {
                    char lacShotID[32];
                    CgsCore::SPrintf(lacShotID, 32, "%i", lSharedInfo.mpGameState->miEventSpecificShotGroup);
                    mShotGroup = Attrib::Gen::shotgroup(Attrib::StringToKey(lacShotID), 0);
                    mpRaceStartShotGroup = &mShotGroup;
                }

                CGS_ASSERT_AT(mpRaceStartShotGroup->Num_ShotList() > 0,
                           "mpRaceStartShotGroup->Num_ShotList()>0", CGS_ARTIST_FILE, 84);

                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mRaceIntroBehaviourHandle, this, 0, 1);
                mRaceIntroBehaviourHandle.Get()->SetParameters(&mpRaceStartShotGroup->ShotList(0));
                mRaceIntroBehaviourHandle.Get()->SetForceLooseHeadingSpace(true);   // +0xE2A

                if (mpRaceStartShotGroup->Num_ShotList() > 1)
                {
                    mRaceIntroBehaviourHandle.Get()->SetTakeLooping(true);          // +0xDE4
                }
                else if (!BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(
                             static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lSharedInfo.mpGameState->meEventType)))
                {
                    mRaceIntroBehaviourHandle.Get()->SetTakePaused(true);           // +0xDE6
                }

                mRaceIntroBehaviourHandle.Get()->SetUseCollisionPolicy(true);       // +0xE28
                mRaceIntroBehaviourHandle.Get()->SetCollisionPolicyCanFail(false);  // policy +0x08 = 0
            }
        }

        return true;
    }

    // ------------------------------------------------------------------------
    // Update -- per-frame intro state machine.
    // ------------------------------------------------------------------------
    void ArbStateRaceIntro::Update(ArbStateSharedInfo& lSharedInfo)
    {
        GetNonConstCamera().Construct();   // the base camera at +0x10, at entry

        switch (meState)
        {
        case E_STATE_INACTIVE:
            break;

        case E_STATE_PREPARING:
        {
            // Run Prepare; on success force the live gameplay camera to finish so the intro
            // camera can take over, then advance to ACTIVE_PRE_COUNTDOWN.
            if (Prepare(lSharedInfo))
            {
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
                meState = E_STATE_ACTIVE_PRE_COUNTDOWN;   // +0x194 = 2
            }
            break;
        }

        case E_STATE_ACTIVE_PRE_COUNTDOWN:
        {
            // Drive the state camera from the behaviour and mark it behaviour-driven.
            GetNonConstCamera() = mRaceIntroBehaviourHandle.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_VALID, true);

            // Once the event reaches the countdown, either resume the single-shot take and
            // advance, or (for multi-shot groups) re-allocate the behaviour for the countdown
            // take before advancing.
            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_COUNTDOWN)
            {
                if (mpRaceStartShotGroup->Num_ShotList() > 1)
                {
                    lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                        mRaceIntroBehaviourHandle, this, 0, 1);

                    mRaceIntroBehaviourHandle.Get()->SetParameters(&mpRaceStartShotGroup->ShotList(1));
                    mRaceIntroBehaviourHandle.Get()->SetUseCollisionPolicy(true);       // +0xE28
                    mRaceIntroBehaviourHandle.Get()->ClearBaseFirstFrameGate(); // base +0x28 = 0
                    mRaceIntroBehaviourHandle.Get()->SetForceLooseHeadingSpace(true); // +0xE2A
                }
                else
                {
                    mRaceIntroBehaviourHandle.Get()->SetTakePaused(false);   // +0xDE6 = 0
                }
                meState = E_STATE_ACTIVE_COUNTDOWN;   // +0x194 = 3
            }
            break;
        }

        case E_STATE_ACTIVE_COUNTDOWN:
        {
            GetNonConstCamera() = mRaceIntroBehaviourHandle.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_VALID, true);

            // DWARF BrnArbStateRaceIntro.cpp:174 / :175: both are formed before the test (ARTIST 0x8226E78C..0x8226E7B4).
            const bool lbIsStuntIntro  = (lSharedInfo.mpGameState->meEventType == KI_EVENT_TYPE_CAR_RESET);
            const bool lbCountdownOver = (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_ACTIVE);
            if (lbIsStuntIntro)
            {
                if (lbCountdownOver)
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface,
                                                  "Car_Reset", 1.0f);
                }
                // Snap the live gameplay camera so the intro keeps control.
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
            }

            if (mRaceIntroBehaviourHandle.Get()->HasFinishedOrFailed())
            {
                CGS_ASSERT_AT(mRaceIntroBehaviourHandle.Release(), "mRaceIntroBehaviourHandle.Release()", CGS_ARTIST_FILE, 192);

                ArbUtils::ChangeToState<EState>(
                    this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                    meState, E_STATE_CHANGING_TO_ROAMING);
            }
            break;
        }

        case E_STATE_CHANGING_TO_ROAMING:
        {
            // Latch the currently-selected gameplay camera, then hand control back to roaming.
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            ArbUtils::ChangeToState<EState>(
                this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                meState, E_STATE_CHANGING_TO_ROAMING);
            break;
        }

        default:
            CGS_FAIL_AT("unhandled state", CGS_ARTIST_FILE, 213);
            break;
        }

        // After any state work: if we are not INACTIVE and the player just joined freeburn,
        // abort the intro back to roaming.
        if (meState != E_STATE_INACTIVE &&
            lSharedInfo.mpGameState->mbStartingFreeburnDueToPlayerJoinThisFrame)
        {
            ArbUtils::ChangeToState<EState>(
                this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                meState, E_STATE_CHANGING_TO_ROAMING);
        }
    }

    // ------------------------------------------------------------------------
    // Release -- leave the race-intro state: reset the state machine, release the
    // ICE-anim behaviour back to the manager, and assert no behaviours remain allocated.
    // ------------------------------------------------------------------------
    bool ArbStateRaceIntro::Release(ArbStateSharedInfo& lSharedInfo)
    {
        meState = E_STATE_INACTIVE;   // +0x194 = 0

        // The handle release the console inlines here is the shared handle's own Release():
        // when allocated, UnSetBehaviourUsedByHandle(muAllocationKey) on the owning manager,
        // then zero the five-word block (+0x180).
        mRaceIntroBehaviourHandle.Release();

        lSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }
}

#undef CGS_ARTIST_FILE
