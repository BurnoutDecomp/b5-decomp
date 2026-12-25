#include "GameSource/Director/Arbitrator/States/BrnArbStateOnlineRaceIntro.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateOnlineRaceIntro.cpp"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT (online-race-intro asserts)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorUtils.h"          // ArbUtils::ChangeToState
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer::EState
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"            // BrnDirector::GameState
#include "GameSource/Director/SharedIO/BrnDirectorOutputInterface.h"            // DirectorOutputInterface (the rival report)
#include "GameSource/Director/Camera/Camera.h"                                  // BrnDirector::Camera::Camera (mState)
#include "GameSource/Director/Camera/BrnSharedCameraContainer.h"                // SharedCameraContainer (gameplay cam / force-finish)
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"                 // Camera::StopCurrentEffect / EnsureEffectIsStopped
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"          // Camera::BehaviourIceAnim + DirectorResourceManager slice
#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"                        // Camera::BehaviourManager + Camera::BehaviourInterpolate (slice)
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"                   // Attrib::Gen::shotgroup + Attrib::DefaultDataArea

// ============================================================================
// BrnDirector::ArbStateOnlineRaceIntro -- Construct / GetName / Prepare / CalculateStateTimes /
// SetupRivalMovie / Update / Release.
//
// The director's ONLINE race-intro arbitrator state. It plays a pre-race camera fly-by: it
// shows each rival in turn (the three rival "show" ICE-anim takes, cycled through
// muRivalMovieOffset), blends between them with a camera interpolator, then shows the player and
// the start lights, before the countdown hands control back to the roaming state. CalculateState
// Times splits the event's intro time budget across the per-rival show/move segments. Update
// walks the state machine, each frame copying whichever behaviour's produced camera is in force
// into the state's own camera and driving the "BlackFadeIn_Quick" fade; once the event leaves
// the intro/countdown it changes to roaming.
//
// All member access is BY NAME. The GameState snapshot it reacts to (lSharedInfo.mpGameState)
// is reached through the named BrnDirector::GameState members.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    namespace
    {
        // The default attrib data-area size requested when a shot's parameter block is absent
        // (the console requests Attrib::DefaultDataArea(0x18)). Same as the sibling states.
        // KU_SHOT_DEFAULT_DATA_AREA_SIZE: the literal size at its uses (no DWARF name; one name could not be defined in several unity members)

        // The two trailing arguments the BehaviourManager::NewBehaviour<TBehaviour> allocation
        // request carries (owner null, reference limit 1). RETYPED 2026-07-29: the first is
        // NewBehaviour's OWNER slot -- a `const void*` (the arbitrator states pass null there; the
        // moments pass their Moment*) -- and the second the s32 reference LIMIT. Declaring the
        // owner as `const s32`
        // meant the call matched no overload at all: a `const s32` variable is not an integer
        // LITERAL, so it is not a null-pointer constant and will not convert to `const void*`.
        // (That is the Step-0 defect the previous wave recorded as "one of the two call sites'
        // arg lists is wrong" -- it was the TYPE, not the count.)
        // KPC_NEW_BEHAVIOUR_OWNER: NewBehaviour's DWARF lpDebugMomentOwner argument (BrnBehaviourManager.h:185), NULL at its uses
        // KI_NEW_BEHAVIOUR_REFLIMIT: NewBehaviour's DWARF liRefLimit argument (BrnBehaviourManager.h:185) at its uses

        // KF_ZERO: the pooled literal 0.0f at its uses (ARTIST __real 0x82001CC0; one name could not be defined in several unity members)

        // The hook the intro epilogue keeps in force / stops on the state camera.
        // KPC_HOOK_BLACK_FADE_IN_QUICK: the hook-name literal at its uses (no DWARF name; one name could not be defined in two unity members)

        // The minimum number of shots the online-race-start group must carry (the case-1 assert
        // "lOnlineRaceStartShotGroup.Num_ShotList() >= E_ICE_MOVIE_MIN_COUNT").
        const u32 KU_ICE_MOVIE_MIN_COUNT = 3;

        // muNumberOfCarsInIntro must be in [1, 3] (the case-1 assert).
        const u32 KU_MAX_CARS_IN_INTRO = 3;

        // The behaviour-internal "give up following" sentinel the console writes onto the forced-
        // finished gameplay behaviour (+0x290 == 0x7F7FFFFF == FLT_MAX bits); reproduced via the
        // named SharedCameraContainer operation, not poked by offset.
    }

    // ------------------------------------------------------------------------
    // GetName
    // ------------------------------------------------------------------------
    const char* ArbStateOnlineRaceIntro::GetName() const
    {
        return "ArbStateOnlineRaceIntro";
    }

    // ------------------------------------------------------------------------
    // Construct -- build the camera, clear the base camera flags, zero the state
    // machine + the rival-movie cursor, and zero every behaviour handle + the interpolator
    // parameter block.
    // ------------------------------------------------------------------------
    void ArbStateOnlineRaceIntro::Construct()
    {
        ArbitratorState::Construct();

        meState = E_STATE_INACTIVE;   // +0x220

        // Construct's default pair, then the pair this state blends with (0x8225AF30 / 0x8225AF34).
        mInterpolator.Construct();
        mInterpolatorParams.Construct();
        mInterpolatorParams.meInterpolationMapping = Camera::BehaviourInterpolate::E_MAPPING_EXPONENTIAL_SYMMETRICAL;   // +0x1A0
        mInterpolatorParams.meInterpolationMethod  = Camera::BehaviourInterpolate::E_METHOD_SLERP;                      // +0x19C

        mPlayerBehaviourHandle.Construct();
        mLightsBehaviourHandle.Construct();

        muRivalMovieOffset = 0;

        for (u32 luLoop = 0; luLoop < KU_NUM_RIVAL_BEHAVIOURS; ++luLoop)
        {
            maRivalBehaviourHandle[luLoop].Construct();
        }
    }

    // ------------------------------------------------------------------------
    // Prepare -- the small entry latch: unless already ACTIVE-or-later, force PREPARING and
    // reset the rival-movie cursor, then report ready (the console returns true unconditionally).
    //
    //   if (meState <= 1) { meState = 1; muRivalMovieOffset = 0; }   return true;
    //
    // (+0x220 == meState, +0x21C == muRivalMovieOffset on the console; both reached here BY NAME.)
    // ------------------------------------------------------------------------
    bool ArbStateOnlineRaceIntro::Prepare(ArbStateSharedInfo& lSharedInfo)
    {
        (void)lSharedInfo;   // the entry latch does not consult the shared info

        if (meState == E_STATE_INACTIVE || meState == E_STATE_PREPARING)
        {
            meState        = E_STATE_PREPARING;   // +0x220 = 1 (stw r10)
            muCurrentRival = 0;                   // +0x218 = 0 (stw r9) -- asm zeroes the rival cursor, not +0x21C
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // CalculateStateTimes -- split the event's intro time budget across the per-rival
    // "show" / "move" segments.
    //
    // luNumRivals == 0: put the whole (un-deducted) budget in the player "show" time and zero the
    // two per-rival times. Otherwise: deduct a fixed 0.25s, assert the remainder is > 0, then
    // weight the budget by (numRivals+1) shows plus 2*(numRivals+1) move segments. When the
    // budget covers the full weighted time, every show gets budget/totalWeight and every move
    // twice that; when it is short, every show is capped at 1.0 and the moves absorb the
    // remainder. (The console's int->double conversion of numRivals / numRivals+1 is reproduced
    // as plain f32 arithmetic; the four constants are attested.)
    // ------------------------------------------------------------------------
    // Rewritten on DWARF's locals (BrnDirectorUnity compile unit: BrnArbStateOnlineRaceIntro.cpp:78..:111) and
    // ARTIST 0x821F6370..0x821F6480. The values are read from the image: 0x82001C98 1.0, 0x82001D9C 2.0 (both
    // minimum durations), 0x82003F40 0.25, 0x82001CC0 0.0. The u32 splits of luNumInterpolations (:78 / :79) are not
    // observable apart from their sum (ARTIST converts n and n+1 to float); n + 1 is the split the names suggest.
    void ArbStateOnlineRaceIntro::CalculateStateTimes(u32 luNumRivalsToShow, f32 lfTotalIntroTime)
    {
        if (luNumRivalsToShow != 0)
        {
            const u32 luNumRivalToRivalInterpolations  = luNumRivalsToShow;                                  // :78
            const u32 luNumRivalToPlayerInterpolations = 1;                                                  // :79
            const u32 luNumInterpolations = luNumRivalToRivalInterpolations + luNumRivalToPlayerInterpolations; // :80

            const f32 lfPreferredSingleInterpolationDuration = 1.0f;   // :82, 0x82001C98
            const f32 lfPreferredMinPlayerDuration           = 2.0f;   // :83, 0x82001D9C
            const f32 lfPreferredMinSingleRivalDuration      = 2.0f;   // :84, 0x82001D9C
            const f32 lfEndPaddingTime                       = 0.25f;  // :85, 0x82003F40
            const f32 lfMaxTime                              = lfTotalIntroTime - lfEndPaddingTime;   // :86

            CGS_ASSERT_AT(lfMaxTime > 0.0f, "lfMaxTime > 0.0f", CGS_ARTIST_FILE, 89);

            const f32 lfPreferredMinTotalTimeSpentOnCars =
                (lfPreferredMinSingleRivalDuration * luNumRivalToRivalInterpolations) + lfPreferredMinPlayerDuration;   // :91

            const f32 lfPreferredTotalTimeSpentInterpolating =
                luNumInterpolations * lfPreferredSingleInterpolationDuration;                                          // :92
            const f32 lfPreferredTotalTime =
                lfPreferredMinTotalTimeSpentOnCars + lfPreferredTotalTimeSpentInterpolating;                           // :93

            if (lfPreferredTotalTime < lfMaxTime)
            {
                const f32 lfTimeLeftOver = lfMaxTime - lfPreferredTotalTime;                                           // :99
                const f32 lfPlayerShare  = lfPreferredMinPlayerDuration / lfPreferredMinTotalTimeSpentOnCars;          // :100
                const f32 lfRivalShare   = lfPreferredMinSingleRivalDuration / lfPreferredMinTotalTimeSpentOnCars;      // :101

                mfTimeToSpendInterpolating   = lfPreferredSingleInterpolationDuration;                                 // +0x208
                mfTimeToSpendLookingAtPlayer = lfPreferredMinPlayerDuration + lfPlayerShare * lfTimeLeftOver;           // +0x210
                mfTimeToSpendLookingAtRival  = lfPreferredMinSingleRivalDuration + lfRivalShare * lfTimeLeftOver;       // +0x20C
            }
            else
            {
                const f32 lfRequiredScale = lfMaxTime / lfPreferredTotalTime;                                          // :111

                mfTimeToSpendInterpolating   = lfRequiredScale * lfPreferredSingleInterpolationDuration;               // +0x208
                mfTimeToSpendLookingAtPlayer = lfRequiredScale * lfPreferredMinPlayerDuration;                         // +0x210
                mfTimeToSpendLookingAtRival  = lfRequiredScale * lfPreferredMinSingleRivalDuration;                    // +0x20C
            }
        }
        else
        {
            mfTimeToSpendLookingAtPlayer = lfTotalIntroTime;
            mfTimeToSpendInterpolating   = 0.0f;
            mfTimeToSpendLookingAtRival  = 0.0f;
        }
    }

    // ------------------------------------------------------------------------
    // SetupRivalMovie -- allocate + configure the rival "show" ICE-anim behaviour in the
    // handle of rival luRival.
    //
    // Picks the rival's shot from the online-race-start shot group (indexing
    // muRivalMovieOffset % luNumRivalMovies into the ShotList, after the two leading non-rival
    // shots), feeds its data block to a fresh ICE-anim behaviour, and configures the behaviour's
    // primary/secondary anchor vehicle references to the rival's tracked vehicle. Advances the
    // movie offset afterward.
    // ------------------------------------------------------------------------
    void ArbStateOnlineRaceIntro::SetupRivalMovie(ArbStateSharedInfo& lSharedInfo, u32 luRival)
    {
        const Attrib::Gen::shotgroup& lOnlineRaceStartShotGroup =
            lSharedInfo.mpDirectorResourceManager->GetOnlineRaceStart();

        // The number of RIVAL movies is the ShotList length minus the two leading non-rival
        // shots (the player + lights takes).
        const u32 luNumRivalMovies = lOnlineRaceStartShotGroup.Num_ShotList() - 2;
        CGS_ASSERT_AT(luNumRivalMovies > 0, "luNumRivalMovies > 0", CGS_ARTIST_FILE, 480);

        // The shot index for this rival: wrap the movie offset (+0x21C, ARTIST 0x8226ECA4 divwu on
        // [r31+0x21C]) into the rival range, then skip the two leading non-rival shots; the handle
        // slot is the current rival (+0x218, 0x8226EF38).
        const u32 luRivalMovieToPlay = muRivalMovieOffset % luNumRivalMovies;
        const u32 luMovieToPlay = luRivalMovieToPlay + 2;

        // Allocate the rival "show" behaviour into the handle of rival luRival (ARTIST 0x8226EC98..CC:
        // r4 = this + 0x1A4 + luRival * 0x14 off the parameter; both callers pass muCurrentRival).
        lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
            maRivalBehaviourHandle[luRival], this,
            NULL, 1);

        maRivalBehaviourHandle[muCurrentRival].Get()
            ->SetForceMotionBlurEverything(true);   // +0xE2B = 1

        maRivalBehaviourHandle[muCurrentRival].Get()->SetParameters(
            &lOnlineRaceStartShotGroup.ShotList(luMovieToPlay));

        // Anchor the take's eye + look vehicle references to this rival's intro race car (the
        // console reads the rival's race-car index from the GameState's per-intro-car id table
        // afresh for each reference and writes the same race-car ref into both mPrimaryVehicleRef
        // @+0xDF0 and mSecondaryVehicleRef @+0xE00; each VehicleRef::SetToRaceCar asserts the index
        // < ku8MaxNumRaceCars, BrnVehicleRef.h:222).
        maRivalBehaviourHandle[muCurrentRival].Get()->GetPrimaryVehicleRef()->SetToRaceCar(
            lSharedInfo.mpGameState->maeIntroCarID[luRival]);                 // +0xDF0 block
        maRivalBehaviourHandle[muCurrentRival].Get()->GetSecondaryVehicleRef()->SetToRaceCar(
            lSharedInfo.mpGameState->maeIntroCarID[luRival]);                 // +0xE00 block

        // Enable the take's collision policy (behaviour +0xE28).
        maRivalBehaviourHandle[muCurrentRival].Get()->SetUseCollisionPolicy(true);

        // Clear the base first-frame gate (behaviour +0x28 = 0).
        maRivalBehaviourHandle[muCurrentRival].Get()->SetCollisionPolicyCanFail(false);

        ++muRivalMovieOffset;
    }

    // ------------------------------------------------------------------------
    // Update -- per-frame online-race-intro state machine.
    // ------------------------------------------------------------------------
    void ArbStateOnlineRaceIntro::Update(ArbStateSharedInfo& lSharedInfo)
    {
        GetNonConstCamera().GetState().ClearFlag(Camera::CameraState::E_FLAG_VALID);

        switch (meState)
        {
        case E_STATE_INACTIVE:
            return;   // ARTIST's table entry 0 is the function's exit (0x82274060)

        case E_STATE_PREPARING:
            if (Prepare(lSharedInfo) &&
                lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_INTRO)
            {
                Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);

                if (lSharedInfo.mpGameState->muNumberOfCarsInIntro == 0)
                {
                    meState = E_STATE_WAITING_FOR_COUNTDOWN;
                }
                else
                {
                    CGS_ASSERT_AT(lSharedInfo.mpGameState->muNumberOfCarsInIntro >= 1 && lSharedInfo.mpGameState->muNumberOfCarsInIntro <= 3,
                               "lSharedInfo.mpGameState->muNumberOfCarsInIntro >= 1 && "
                               "lSharedInfo.mpGameState->muNumberOfCarsInIntro <= 3", CGS_ARTIST_FILE, 156);

                    const f32 lfTotalIntroTime  = lSharedInfo.mpGameState->mfStateTimeLeft;
                    const u32 luNumRivalsToShow = lSharedInfo.mpGameState->muNumberOfCarsInIntro;
                    CalculateStateTimes(luNumRivalsToShow, lfTotalIntroTime);

                    // ARTIST tests the current rival's handle (0x822735DC..0x822735F4), not the player's.
                    if (!maRivalBehaviourHandle[muCurrentRival].IsAllocated())
                    {
                        const Attrib::Gen::shotgroup& lOnlineRaceStartShotGroup =
                            lSharedInfo.mpDirectorResourceManager->GetEventIntroShots(
                        BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE, false);
                        CGS_ASSERT_AT(lOnlineRaceStartShotGroup.Num_ShotList() >= KU_ICE_MOVIE_MIN_COUNT,
                                   "lOnlineRaceStartShotGroup.Num_ShotList() >= E_ICE_MOVIE_MIN_COUNT", CGS_ARTIST_FILE, 169);

                        lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(false);

                        // The player's take (shot 1).
                        lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                            mPlayerBehaviourHandle, this, NULL, 1);
                        mPlayerBehaviourHandle.Get()->SetUseCollisionPolicy(true);
                        mPlayerBehaviourHandle.Get()->SetCollisionPolicyCanFail(false);
                        mPlayerBehaviourHandle.Get()->SetParameters(&lOnlineRaceStartShotGroup.ShotList(1));
                        mPlayerBehaviourHandle.Get()->GetPrimaryVehicleRef()->SetToPlayer();
                        mPlayerBehaviourHandle.Get()->GetSecondaryVehicleRef()->SetToPlayer();
                        mPlayerBehaviourHandle.Get()->SetForceMotionBlurEverything(true);
                        mPlayerBehaviourHandle.Get()->Reverse();

                        GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_NEW_THIS_FRAME, true);
                    }

                    mfTimeInState = 0.0f;
                    meState       = E_STATE_ACTIVE;
                }
            }
            break;

        case E_STATE_ACTIVE:
            mPlayerBehaviourHandle.Get()->Rewind();

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_NEW_THIS_FRAME, true);
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);

            mfTimeInState  = 0.0f;
            muCurrentRival = 0;
            meState        = E_STATE_SHOWING_PLAYER;
            break;

        case E_STATE_SHOWING_PLAYER:
            GetNonConstCamera() = mPlayerBehaviourHandle.GetCamera();

            if (mfTimeInState >= mfTimeToSpendLookingAtPlayer)
            {
                SetupRivalMovie(lSharedInfo, muCurrentRival);

                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourInterpolate>(
                    mInterpolator, this, NULL, 1);
                mInterpolator.Get()->SetParameters(&mInterpolatorParams);

                // From the player's take to the rival's (r5 = the player's helper, r6 = the rival's, 0x82273850..0x82273858).
                mInterpolator.Get()->Setup(mfTimeToSpendInterpolating,
                                           mPlayerBehaviourHandle.GetBehaviourHelperIndex(),
                                           maRivalBehaviourHandle[muCurrentRival].GetBehaviourHelperIndex(),
                                           lSharedInfo.mpBehaviourManager);

                mfTimeInState = 0.0f;
                meState       = E_STATE_MOVING_TO_RIVAL;
            }
            else
            {
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_ONLINE_RACE_INTRO_START, true);
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;

        case E_STATE_SHOWING_RIVAL:
            if (mInterpolator.IsAllocated())
            {
                GetNonConstCamera() = mInterpolator.GetCamera();
                mfTimeInState = 0.0f;
                meState       = E_STATE_MOVING_TO_RIVAL;
            }
            else
            {
                GetNonConstCamera() = maRivalBehaviourHandle[muCurrentRival].GetCamera();
            }

            if (!mInterpolator.IsAllocated() && mfTimeInState >= mfTimeToSpendLookingAtRival)
            {
                if (muCurrentRival + 1 < lSharedInfo.mpGameState->muNumberOfCarsInIntro)
                {
                    // On to the next rival, blending from the one just shown.
                    ++muCurrentRival;
                    mfTimeInState = 0.0f;
                    SetupRivalMovie(lSharedInfo, muCurrentRival);

                    lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourInterpolate>(
                        mInterpolator, this, NULL, 1);
                    mInterpolator.Get()->SetParameters(&mInterpolatorParams);
                    mInterpolator.Get()->Setup(mfTimeToSpendInterpolating,
                                               maRivalBehaviourHandle[muCurrentRival - 1].GetBehaviourHelperIndex(),
                                               maRivalBehaviourHandle[muCurrentRival].GetBehaviourHelperIndex(),
                                               lSharedInfo.mpBehaviourManager);

                    maRivalBehaviourHandle[muCurrentRival - 1].Release();
                }
                else
                {
                    // The last rival: back to the player's take (shot 1).
                    const Attrib::Gen::shotgroup& lOnlineRaceStartShotGroup =
                        lSharedInfo.mpDirectorResourceManager->GetEventIntroShots(
                        BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE, false);

                    lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                        mPlayerBehaviourHandle, this, NULL, 1);
                    mPlayerBehaviourHandle.Get()->SetParameters(&lOnlineRaceStartShotGroup.ShotList(1));
                    mPlayerBehaviourHandle.Get()->GetPrimaryVehicleRef()->SetToPlayer();
                    mPlayerBehaviourHandle.Get()->GetSecondaryVehicleRef()->SetToPlayer();
                    mPlayerBehaviourHandle.Get()->SetUseCollisionPolicy(true);
                    mPlayerBehaviourHandle.Get()->SetForceMotionBlurEverything(true);
                    mPlayerBehaviourHandle.Get()->SetCollisionPolicyCanFail(false);

                    lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourInterpolate>(
                        mInterpolator, this, NULL, 1);
                    mInterpolator.Get()->SetParameters(&mInterpolatorParams);
                    mInterpolator.Get()->Setup(mfTimeToSpendInterpolating,
                                               maRivalBehaviourHandle[muCurrentRival].GetBehaviourHelperIndex(),
                                               mPlayerBehaviourHandle.GetBehaviourHelperIndex(),
                                               lSharedInfo.mpBehaviourManager);

                    maRivalBehaviourHandle[muCurrentRival].Release();
                    meState = E_STATE_MOVING_TO_PLAYER;
                }
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;

        case E_STATE_MOVING_TO_RIVAL:
            GetNonConstCamera() = mInterpolator.GetCamera();

            if (mInterpolator.Get()->HasFinished())
            {
                lSharedInfo.mpOutputInterface->SetIntroCameraStartingToLookAtRival(muCurrentRival, mfTimeToSpendLookingAtRival);
                mInterpolator.Release();

                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_ONLINE_RACE_INTRO_RIVAL, true);
                mfTimeInState = 0.0f;
                meState       = E_STATE_SHOWING_RIVAL;
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;

        case E_STATE_MOVING_TO_PLAYER:
            GetNonConstCamera() = mInterpolator.GetCamera();

            if (mInterpolator.Get()->HasFinished())
            {
                meState = E_STATE_SHOWING_PLAYER_AGAIN;
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_ONLINE_RACE_INTRO_FINISHED, true);
                mfTimeInState = 0.0f;
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;

        case E_STATE_SHOWING_PLAYER_AGAIN:
            GetNonConstCamera() = mPlayerBehaviourHandle.GetCamera();

            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_COUNTDOWN)
            {
                // The start lights' take (shot 0).
                const Attrib::Gen::shotgroup& lOnlineRaceStartShotGroup =
                    lSharedInfo.mpDirectorResourceManager->GetEventIntroShots(
                        BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE, false);

                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mLightsBehaviourHandle, this, NULL, 1);
                mLightsBehaviourHandle.Get()->SetForceMotionBlurEverything(true);
                mLightsBehaviourHandle.Get()->SetParameters(&lOnlineRaceStartShotGroup.ShotList(0));
                meState = E_STATE_SHOWING_LIGHTS;
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;

        case E_STATE_WAITING_FOR_COUNTDOWN:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            if (lSharedInfo.mpGameState->mEventState.GetCurrent() == GameState::E_EVENT_STATE_COUNTDOWN)
            {
                const Attrib::Gen::shotgroup& lOnlineRaceStartShotGroup =
                    lSharedInfo.mpDirectorResourceManager->GetEventIntroShots(
                        BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE, false);

                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mLightsBehaviourHandle, this, NULL, 1);
                mLightsBehaviourHandle.Get()->SetForceMotionBlurEverything(true);
                mLightsBehaviourHandle.Get()->SetParameters(&lOnlineRaceStartShotGroup.ShotList(0));
                meState = E_STATE_SHOWING_LIGHTS;
            }

            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;

        case E_STATE_SHOWING_LIGHTS:
            GetNonConstCamera() = mLightsBehaviourHandle.GetCamera();

            if (lSharedInfo.mpGameState->mEventState.GetCurrent() != GameState::E_EVENT_STATE_COUNTDOWN)
            {
                ArbUtils::ChangeToState<EState>(
                    this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                    meState, E_STATE_CHANGING_TO_ROAMING);
            }
            break;

        case E_STATE_CHANGING_TO_ROAMING:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            ArbUtils::ChangeToState<EState>(
                this, lSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                meState, E_STATE_CHANGING_TO_ROAMING);
            break;

        default:
            CGS_FAIL_AT("unhandled state", CGS_ARTIST_FILE, 419);
            break;
        }

        if (meState != E_STATE_INACTIVE && meState != E_STATE_PREPARING)
        {
            lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(false);
        }

        // The intro ends when the event is neither in its countdown nor in its intro.
        if (meState != E_STATE_INACTIVE && meState != E_STATE_PREPARING &&
            lSharedInfo.mpGameState->mEventState.GetCurrent() != GameState::E_EVENT_STATE_COUNTDOWN &&
            lSharedInfo.mpGameState->mEventState.GetCurrent() != GameState::E_EVENT_STATE_INTRO)
        {
            meState = E_STATE_CHANGING_TO_ROAMING;
        }

        if (!lSharedInfo.mpGameState->mbOnlineRaceIntroCanUseBars)
        {
            if (!GetNonConstCamera().GetState().IsFlagSet(Camera::CameraState::E_FLAG_VALID))
            {
                GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

                GetNonConstCamera().GetEffects().ClearStartHookNameString();
                GetNonConstCamera().GetEffects().ClearStopHookNameString();
                GetNonConstCamera().GetEffects().SetRequestedPostFX(0);
                GetNonConstCamera().GetEffects().SetStartHookNameString("BlackFadeIn_Quick", 1.0f);
            }
        }
        else
        {
            Camera::EnsureEffectIsStopped(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "BlackFadeIn_Quick");
        }

        mfTimeInState += lSharedInfo.mfTimestep;
    }

    // ------------------------------------------------------------------------
    // Release -- leave the online race intro: reset the state machine, release every
    // camera behaviour back to the manager, and assert none remain allocated.
    //
    // The release ORDER is the console's and is not the member order: the start-lights handle
    // first, then the player handle, then the interpolator, and only then the three rival handles
    // in array order. Each release is the shared handle's own Release() (when allocated,
    // UnSetBehaviourUsedByHandle(muAllocationKey) on the owning manager, then zero the five-word
    // block) -- the console inlines exactly that body at each of the six sites.
    // ------------------------------------------------------------------------
    bool ArbStateOnlineRaceIntro::Release(ArbStateSharedInfo& lSharedInfo)
    {
        meState = E_STATE_INACTIVE;   // +0x220 = 0

        mLightsBehaviourHandle.Release();   // +0x1F4
        mPlayerBehaviourHandle.Release();   // +0x1E0
        mInterpolator.Release();            // +0x180

        for (u32 luRival = 0; luRival < KU_NUM_RIVAL_BEHAVIOURS; ++luRival)
        {
            maRivalBehaviourHandle[luRival].Release();   // +0x1A4 / +0x1B8 / +0x1CC
        }

        lSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }
}

#undef CGS_ARTIST_FILE
