#include "GameSource/Director/Arbitrator/States/BrnArbStateOnlineCarSelect.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT (online car-select asserts)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorUtils.h"          // ArbUtils::ChangeToState
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer::EState
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"            // BrnDirector::GameState
#include "GameSource/Director/Camera/Camera.h"                                  // BrnDirector::Camera::Camera (mTransform clamp)
#include "GameSource/Director/Camera/BrnBehaviourParameterBank.h"               // NamedParameters (look-around-car params)
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"                 // Camera::EnsureEffectIsPlaying / StopCurrentEffect
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"          // Camera::BehaviourIceAnim + DirectorResourceManager slice
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourRotateAboutVehicle.h" // Camera::BehaviourRotateAboutVehicle
#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"                        // Camera::BehaviourManager (complete)
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"                   // Attrib::Gen::shotgroup + Attrib::DefaultDataArea
#include "rw/math/vpu/types.h"                                                  // rw::math::vpu::Vector3 (player-car clamp)
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"          // Camera::VehicleInfo (mpPlayerCar, by name)

// ============================================================================
// BrnDirector::ArbStateOnlineCarSelect -- Construct / GetName / Prepare / Update / Release.
//
// The director's ONLINE car-select / livery arbitrator state. On Prepare it allocates two
// camera behaviours -- an ICE-anim "reveal" cam (the black-and-white car reveal) and a
// rotate-about-vehicle "look around car" cam -- and configures each from its parameter block.
// Update walks the car-select state machine, each frame copying one behaviour's produced
// camera into the state's own camera and driving the "Black_Out_BW" / "Black_In_BW" /
// "Black_*(No_B_W)" / "BlackFadeIn_Quick" screen-fade hooks, then either holds, advances, or
// hands control to the online race-intro state (when the player is ready and the game mode can
// start a race intro) or back to the roaming state (when the car-select is aborted). After any
// state work, while the game asks the car-select to clamp to the car, it snaps the state
// camera's position onto the player car.
//
// All member access is BY NAME. The GameState snapshot it reacts to (lSharedInfo.mpGameState)
// is reached through the named BrnDirector::GameState members.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    namespace
    {
        // The default attrib data-area size requested when a shot's parameter block is absent
        // (the console requests Attrib::DefaultDataArea(0x18)). Same as the race-intro/rank-up states.
        // KU_SHOT_DEFAULT_DATA_AREA_SIZE: the literal size at its uses (no DWARF name; one name could not be defined in several unity members)

        // The two trailing selectors the BehaviourManager::NewBehaviour<TBehaviour> allocation
        // request carries (owner null, reference limit 1). Same as the sibling arbitrator states.
        // The owner is the manager's `const void* lpOwner` slot (null here -- the arbitrator states
        // own their behaviours through lpOwningState), so it must be typed as a POINTER: a `const s32`
        // whose value is 0 stopped being a null-pointer constant in C++11, so the old `s32` form
        // matched no NewBehaviour overload under /std:c++17 /permissive-. ArbStateDriveThru
        // already spells it `const void* const`; matched here.
        // KI_NEW_BEHAVIOUR_ARG_A: NewBehaviour's DWARF lpDebugMomentOwner argument (BrnBehaviourManager.h:185), NULL at its uses
        // KI_NEW_BEHAVIOUR_ARG_B: NewBehaviour's DWARF liRefLimit argument (BrnBehaviourManager.h:185) at its uses

        // The reveal take LOOPS. RESOLVED 2026-08-05: the flag the console raises at behaviour
        // +0xDE4 is the embedded KeyAnimController's own mbIsLooping (+0x764), not a "reset byte".
        // KB_TAKE_LOOPS: the literal at its uses (no DWARF name)
    }

    // ------------------------------------------------------------------------
    // Construct -- build the camera, clear the base camera flags, zero the state machine, and
    // zero both behaviour handles. (mbWasCarModScreen is left for Update to seed; the console's
    // Construct does not write +0x1A8.)
    // ------------------------------------------------------------------------
    void ArbStateOnlineCarSelect::Construct()
    {
        GetNonConstCamera().Construct();   // the embedded camera @+0x10

        ResetBaseCameraFlags();            // the two base flag bytes @+0x170 / +0x171

        meState = E_STATE_INACTIVE;        // +0x1AC = 0

        // Both behaviour handles start unallocated (+0x180 / +0x194 blocks zeroed: mbAllocated,
        // muAllocationKey, the helper-pool pointer, mpManager, mpBehaviour).
        mIceCam.Construct();
        mLookAroundCarCam.Construct();
    }

    // ------------------------------------------------------------------------
    // GetName
    // ------------------------------------------------------------------------
    const char* ArbStateOnlineCarSelect::GetName() const
    {
        return "ArbStateOnlineCarSelect";
    }

    // ------------------------------------------------------------------------
    // Prepare -- enter the car-select state: allocate and configure both camera
    // behaviours (the ICE-anim reveal cam and the rotate-about-vehicle look-around cam). Does
    // nothing once already PREPARING-or-later (meState != 0, i.e. mbPreparing latch +0x1AC).
    // Returns whether the ICE-anim reveal behaviour is still waiting to prepare.
    // ------------------------------------------------------------------------
    bool ArbStateOnlineCarSelect::Prepare(ArbStateSharedInfo& lSharedInfo)
    {
        // The console latches meState (+0x1AC) as a "have we prepared this cycle" gate: when it is
        // already non-zero, do nothing and report ready (return 1). Otherwise set it and run the
        // allocation.
        // ARTIST branches past the whole body to the shared `return true` (0x8227103C ->
        // 0x82271114), so the body is the then-block.
        if (meState == E_STATE_INACTIVE)
        {
            meState = E_STATE_PREPARING;   // +0x1AC = 1

            if (!mIceCam.IsAllocated())
            {
                // ---- the ICE-anim "reveal" cam --------------------------------------------------
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mIceCam, this, NULL, 1);

                // DWARF call list: the generated shotgroup::ShotList(0) accessor (GetAttributePointer
                // with the 24-byte DefaultDataArea fallback, 0x82271090..0x822710A0).
                mIceCam.Get()->SetParameters(
                    &lSharedInfo.mpDirectorResourceManager->GetOnlineCarSelect().ShotList(0));
                mIceCam.Get()->SetTakeLooping(true);   // +0xDE4 = 1
            }

            if (!mLookAroundCarCam.IsAllocated())
            {
                // ---- the rotate-about-vehicle "look around car" cam -----------------------------
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourRotateAboutVehicle>(
                    mLookAroundCarCam, this, NULL, 1);

                // Configure it from the "look around car" named-parameter block (NamedParameters
                // +0x2334).
                const NamedParameters::LookAroundCarCamParameters& lrParams =
                    lSharedInfo.mpNamedParameters->GetLookAroundCarCamParameters();
                mLookAroundCarCam.Get()->SetParameters(&lrParams);
            }

            // The console tail-returns the reveal behaviour's "still waiting to prepare?" query
            // directly (no negation, unlike the rank-up state).
            return mIceCam.IsBehaviourWaitingToPrepare();
        }

        return true;
    }

    // ------------------------------------------------------------------------
    // Update -- per-frame car-select state machine.
    //
    // mbWasCarModScreen selects, in the later states, which behaviour's produced camera to copy
    // and which fade-hook variant to play: when set (the car-mod / livery screen was entered)
    // the look-around-car cam + the "(No_B_W)" hooks; when clear the ICE reveal cam + the "_BW"
    // hooks.
    // ------------------------------------------------------------------------
    void ArbStateOnlineCarSelect::Update(ArbStateSharedInfo& lSharedInfo)
    {
        switch (meState)
        {
        case E_STATE_INACTIVE:
            return;

        case E_STATE_PREPARING:
            if (!Prepare(lSharedInfo))
            {
                break;
            }
            meState = E_STATE_SELECTING_CAR;   // +0x1AC = 2

        case E_STATE_SELECTING_CAR:
        {
            GetNonConstCamera() = mIceCam.GetCamera();
            Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_Out_BW", 1.0f);

            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_INTRO &&
                lSharedInfo.mpGameState->mbOnlineCarSelectCanStartRaceIntro)
            {
                if (lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN ||
                    lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE ||
                    lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE ||
                    BrnGameState::GameStateModuleIO::IsOnlineStuntRun(
                        static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lSharedInfo.mpGameState->meEventType)))
                {
                    ArbUtils::ChangeToState<EState>(
                        this, lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                        meState, E_STATE_CHANGING_TO_INTRO);
                }
            }
            else if (lSharedInfo.mpGameState->mbHasOnlineCarSelectBeenAborted)
            {
                mbWasCarModScreen = true;   // +0x1A8 = 1
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                ArbUtils::ChangeToState<EState>(
                    this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                    meState, E_STATE_CHANGING_TO_ROAMING);
            }
            else if (!lSharedInfo.mpGameState->mbIsOnlineCarSelectActive)
            {
                meState = E_STATE_WAIT_TO_CHANGE_TO_INTRO;   // +0x1AC = 4
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In_BW", 1.0f);
                mbWasCarModScreen = false;   // +0x1A8 = 0
            }
            else if (lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                meState = E_STATE_SELECTING_LIVERY;   // +0x1AC = 3
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_Out(No_B_W)", 1.0f);
            }
            break;
        }

        case E_STATE_SELECTING_LIVERY:
        {
            GetNonConstCamera() = mLookAroundCarCam.GetCamera();
            Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);

            if (!lSharedInfo.mpGameState->mbOnlineCarSelectCarIsShowable)
            {
                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                GetNonConstCamera().GetEffects().ClearStopHookNameString();
                GetNonConstCamera().GetEffects().SetRequestedPostFX(0);
                GetNonConstCamera().GetEffects().SetStartHookNameString("BlackFadeIn_Quick", 1.0f);
            }

            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_INTRO &&
                lSharedInfo.mpGameState->mbOnlineCarSelectCanStartRaceIntro)
            {
                if (lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN ||
                    lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE ||
                    lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE ||
                    BrnGameState::GameStateModuleIO::IsOnlineStuntRun(
                        static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lSharedInfo.mpGameState->meEventType)))
                {
                    Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                    ArbUtils::ChangeToState<EState>(
                        this, lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                        meState, E_STATE_CHANGING_TO_INTRO);
                }
            }
            else if (lSharedInfo.mpGameState->mbHasOnlineCarSelectBeenAborted)
            {
                mbWasCarModScreen = true;   // +0x1A8 = 1
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                ArbUtils::ChangeToState<EState>(
                    this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                    meState, E_STATE_CHANGING_TO_ROAMING);
            }
            else if (!lSharedInfo.mpGameState->mbIsOnlineCarSelectActive)
            {
                meState = E_STATE_WAIT_TO_CHANGE_TO_INTRO;   // +0x1AC = 4
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In(No_B_W)", 1.0f);
                mbWasCarModScreen = true;   // +0x1A8 = 1
            }
            else if (!lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                meState = E_STATE_SELECTING_CAR;   // +0x1AC = 2
                mIceCam.Get()->Rewind();
            }
            break;
        }

        case E_STATE_WAIT_TO_CHANGE_TO_INTRO:
        {
            if (mbWasCarModScreen)
            {
                GetNonConstCamera() = mLookAroundCarCam.GetCamera();
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In(No_B_W)", 1.0f);
            }
            else
            {
                GetNonConstCamera() = mIceCam.GetCamera();
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In_BW", 1.0f);
            }

            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_INTRO &&
                lSharedInfo.mpGameState->mbOnlineCarSelectCanStartRaceIntro)
            {
                if (lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN ||
                    lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE ||
                    lSharedInfo.mpGameState->meEventType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE ||
                    BrnGameState::GameStateModuleIO::IsOnlineStuntRun(
                        static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lSharedInfo.mpGameState->meEventType)))
                {
                    ArbUtils::ChangeToState<EState>(
                        this, lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                        meState, E_STATE_CHANGING_TO_INTRO);
                }
            }
            else if (lSharedInfo.mpGameState->mbHasOnlineCarSelectBeenAborted)
            {
                mbWasCarModScreen = true;   // +0x1A8 = 1
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
                ArbUtils::ChangeToState<EState>(
                    this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                    meState, E_STATE_CHANGING_TO_ROAMING);
            }
            break;
        }

        case E_STATE_CHANGING_TO_INTRO:
        {
            if (mbWasCarModScreen)
            {
                GetNonConstCamera() = mLookAroundCarCam.GetCamera();
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In(No_B_W)", 1.0f);
            }
            else
            {
                GetNonConstCamera() = mIceCam.GetCamera();
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Black_In_BW", 1.0f);
            }

            ArbUtils::ChangeToState<EState>(
                this, lSharedInfo, ArbitratorStateContainer::E_STATE_ONLINE_RACE_INTRO,
                meState, E_STATE_CHANGING_TO_INTRO);
            break;
        }

        case E_STATE_CHANGING_TO_ROAMING:
        {
            if (mbWasCarModScreen)
            {
                GetNonConstCamera() = mLookAroundCarCam.GetCamera();
            }
            else
            {
                GetNonConstCamera() = mIceCam.GetCamera();
            }
            Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);

            ArbUtils::ChangeToState<EState>(
                this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                meState, E_STATE_CHANGING_TO_ROAMING);
            break;
        }

        default:
            CGS_FAIL_AT("unhandled state", "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateOnlineCarSelect.cpp", 269);
            break;
        }

        if (lSharedInfo.mpGameState->mbOnlineCarSelectMustClampToCar)   // GameState +0x1A8
        {
            GetNonConstCamera().mTransform.Pos() = lSharedInfo.mpPlayerCar->mRaceCarState.mTransform.Pos();   // state +0x40 == mCamera.mTransform +0x30
        }
    }

    // ------------------------------------------------------------------------
    // Release -- leave the car-select state: reset the state machine, release both
    // camera behaviours back to the manager, and assert no behaviours remain allocated.
    // ------------------------------------------------------------------------
    bool ArbStateOnlineCarSelect::Release(ArbStateSharedInfo& lSharedInfo)
    {
        meState = E_STATE_INACTIVE;   // +0x1AC = 0

        // The two handle releases the console inlines here are the shared handle's own Release():
        // when allocated, UnSetBehaviourUsedByHandle(muAllocationKey) on the owning manager, then
        // zero the five-word block.
        mIceCam.Release();            // +0x180 block
        mLookAroundCarCam.Release();  // +0x194 block

        lSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }
}
