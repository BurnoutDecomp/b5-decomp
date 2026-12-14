#include "GameSource/Director/Arbitrator/States/BrnArbStateOnlineRaceIntro.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateOnlineRaceIntro.cpp"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT (online-race-intro asserts)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorUtils.h"          // ArbUtils::ChangeToState
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer::EState
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"            // BrnDirector::GameState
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
// All member access is BY NAME. The GameState snapshot it reacts to (lrSharedInfo.mpGameState)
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
        const f32 KF_FULL_SHOW_TIME       = 1.0f;    // flt_82001C98: the clamped per-show time cap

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
        GetNonConstCamera().Construct();   // the embedded camera @+0x10

        ResetBaseCameraFlags();            // the two base flag bytes @+0x170 / +0x171

        meState            = E_STATE_INACTIVE;   // +0x220 = 0
        muRivalMovieOffset = 0;                  // +0x21C = 0

        // The interpolator handle starts unallocated (+0x180 block zeroed).
        mInterpolator.Construct();

        // The interpolator parameter block seed (+0x194: {+0x00:0, +0x04:8, +0x08:0, +0x0C:2}).
        mInterpolatorParams           = InterpolatorParameters();
        mInterpolatorParams.muField04 = 8;
        mInterpolatorParams.muField0C = 2;

        // Every ICE-anim handle starts unallocated (rival[0..2] @+0x1A4/+0x1B8/+0x1CC,
        // mPlayer @+0x1E0, mLights @+0x1F4 blocks zeroed).
        for (u32 luRival = 0; luRival < KU_NUM_RIVAL_BEHAVIOURS; ++luRival)
        {
            maRivalBehaviourHandle[luRival].Construct();
        }
        mPlayerBehaviourHandle.Construct();
        mLightsBehaviourHandle.Construct();
    }

    // ------------------------------------------------------------------------
    // Prepare -- the small entry latch: unless already ACTIVE-or-later, force PREPARING and
    // reset the rival-movie cursor, then report ready (the console returns true unconditionally).
    //
    //   if (meState <= 1) { meState = 1; muRivalMovieOffset = 0; }   return true;
    //
    // (+0x220 == meState, +0x21C == muRivalMovieOffset on the console; both reached here BY NAME.)
    // ------------------------------------------------------------------------
    bool ArbStateOnlineRaceIntro::Prepare(ArbStateSharedInfo& lrSharedInfo)
    {
        (void)lrSharedInfo;   // the entry latch does not consult the shared info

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
                lfPreferredMinSingleRivalDuration * luNumRivalToRivalInterpolations + lfPreferredMinPlayerDuration;   // :91
            const f32 lfPreferredTotalTimeSpentInterpolating =
                lfPreferredSingleInterpolationDuration * luNumInterpolations;                                          // :92
            const f32 lfPreferredTotalTime =
                lfPreferredTotalTimeSpentInterpolating + lfPreferredMinTotalTimeSpentOnCars;                           // :93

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
    // SetupRivalMovie -- allocate + configure the rival "show" ICE-anim behaviour at
    // the current rival-movie cursor (muRivalMovieOffset) for rival luRivalIndex.
    //
    // Picks the rival's shot from the online-race-start shot group (indexing
    // muCurrentRival % luNumRivalMovies into the ShotList, after the two leading non-rival
    // shots), feeds its data block to a fresh ICE-anim behaviour, and configures the behaviour's
    // primary/secondary anchor vehicle references to the rival's tracked vehicle. Advances the
    // cursor afterward.
    // ------------------------------------------------------------------------
    void ArbStateOnlineRaceIntro::SetupRivalMovie(ArbStateSharedInfo& lrSharedInfo, u32 luRivalIndex)
    {
        const Attrib::Gen::shotgroup& lrOnlineRaceStartShotGroup =
            lrSharedInfo.mpDirectorResourceManager->GetOnlineRaceStart();

        // The number of RIVAL movies is the ShotList length minus the two leading non-rival
        // shots (the player + lights takes).
        const u32 luNumRivalMovies = lrOnlineRaceStartShotGroup.Num_ShotList() - 2;
        CGS_ASSERT_AT(luNumRivalMovies > 0, "luNumRivalMovies > 0", CGS_ARTIST_FILE, 480);

        // The shot index for this rival: wrap the rival counter into the rival range, then skip
        // the two leading non-rival shots.
        const u32 luShotIndex = muCurrentRival % luNumRivalMovies + 2;

        // Allocate the rival "show" behaviour into the handle at the current cursor.
        lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
            maRivalBehaviourHandle[muRivalMovieOffset], this,
            NULL, 1);

        maRivalBehaviourHandle[muRivalMovieOffset].Get()
            ->SetForceMotionBlurEverything(true);   // +0xE2B = 1

        const void* lpShotData = const_cast<Attrib::Gen::shotgroup&>(lrOnlineRaceStartShotGroup)
                                     .GetShotListData(static_cast<s32>(luShotIndex));
        if (!lpShotData)
            lpShotData = Attrib::DefaultDataArea(0x18u);

        Camera::BehaviourIceAnim* lpBehaviour = maRivalBehaviourHandle[muRivalMovieOffset].Get();
        lpBehaviour->SetParameters(
            static_cast<Camera::BehaviourIceAnim::ShotReference*>(const_cast<void*>(lpShotData)));

        // Anchor the take's eye + look vehicle references to this rival's intro race car (the
        // console reads the rival's race-car index from the GameState's per-intro-car id table and
        // writes the same race-car ref into both mPrimaryVehicleRef @+0xDF0 and
        // mSecondaryVehicleRef @+0xE00, asserting the index < ku8MaxNumRaceCars inside each
        // setter).
        const s32 liRivalRaceCar =
            static_cast<s32>(lrSharedInfo.mpGameState->maeIntroCarID[luRivalIndex]);

        lpBehaviour->SetPrimaryVehicleRefToRaceCarIndex(liRivalRaceCar);     // +0xDF0 block
        maRivalBehaviourHandle[muRivalMovieOffset].Get()
            ->SetSecondaryVehicleRefToRaceCarIndex(liRivalRaceCar);          // +0xE00 block

        // Enable the take's collision policy (behaviour +0xE28).
        maRivalBehaviourHandle[muRivalMovieOffset].Get()->SetUseCollisionPolicy(true);

        // Clear the base first-frame gate (behaviour +0x28 = 0).
        maRivalBehaviourHandle[muRivalMovieOffset].Get()->ClearBaseFirstFrameGate();

        ++muRivalMovieOffset;
    }

    // ------------------------------------------------------------------------
    // SetupInterpolator -- allocate the take-to-take blend behaviour and latch it to blend
    // lrFromCamera -> lrToCamera over mfTimeToSpendInterpolating, seeded from mInterpolatorParams.
    // De-inlines the console's interpolator-setup sequence the MOVING_TO_* edges share.
    // ------------------------------------------------------------------------
    void ArbStateOnlineRaceIntro::SetupInterpolator(ArbStateSharedInfo& lrSharedInfo,
                                                    const Camera::Camera& lrFromCamera,
                                                    const Camera::Camera& lrToCamera)
    {
        lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourInterpolate>(
            mInterpolator, this, NULL, 1);

        Camera::BehaviourInterpolate* lpInterpolator = mInterpolator.Get();

        // Seed the interpolation mode + the per-take parameters (the console writes the mode word
        // at the behaviour base's +0x04 == meTimestepType, and points the params pointer at the
        // state's InterpolatorParameters block). The InterpolatorParameters POD stands in for the
        // slice's opaque Parameters here -- cast to the slice type the named setter takes.
        lpInterpolator->SetInterpolationMode(static_cast<s32>(mInterpolatorParams.muField0C));
        lpInterpolator->SetParameters(
            reinterpret_cast<const Camera::BehaviourInterpolate::Parameters*>(&mInterpolatorParams));

        // The two camera references are SNAPSHOTS: each setter caches the camera it is handed
        // (meType = E_TYPE_CACHED) rather than recording where it came from.
        lpInterpolator->SetupCameraAFromCamera(lrFromCamera);
        lpInterpolator->SetupCameraBFromCamera(lrToCamera);
        lpInterpolator->SetupDuration(mfTimeToSpendInterpolating);
        lpInterpolator->Setup();
    }

    // ------------------------------------------------------------------------
    // Update -- per-frame online-race-intro state machine.
    //
    // FLAG (scope of faithful reconstruction): the per-state camera drive, the GameState event-
    // state reads, the ChangeToState hand-offs, the behaviour allocation + ICE-anim configuration
    // and the epilogue fade are reproduced BY NAME from the shipped build. The take-to-take
    // interpolator SETUP (cases MOVING_TO_RIVAL / MOVING_TO_PLAYER) goes through an unrecovered
    // multi-stage camera-reference pipeline (the console builds a CameraReference from a
    // BehaviourHandle, then latches the interpolator over the two refs); those steps are
    // expressed through the BehaviourInterpolate named-setup API (declaration-only) rather than
    // paraphrased to per-field stores. The camera-state dirty-flag word writes the console ORs into
    // mCamera.mState_uFlags each frame are reproduced as the named flag OR.
    // ------------------------------------------------------------------------
    void ArbStateOnlineRaceIntro::Update(ArbStateSharedInfo& lrSharedInfo)
    {
        Camera::Camera& lrCamera    = GetNonConstCamera();
        GameState&      lrGameState = *lrSharedInfo.mpGameState;

        // The console clears the camera's "behaviour-driven" dirty bit at entry
        // (mCamera.mState_uFlags &= ~2).
        lrCamera.GetState().ClearFlag(BrnDirector::Camera::CameraState::E_FLAG_VALID);

        if (meState == E_STATE_INACTIVE)
        {
            return;   // case 0 jumps straight to the epilogue-skip (LABEL_79)
        }

        switch (meState)
        {
        case E_STATE_PREPARING:
        {
            // Run Prepare; on success and once the event reaches the INTRO event-state, stop any
            // live effect, split the time budget across the cars in the intro, allocate + config
            // the player "show" behaviour, and advance to ACTIVE (or to WAITING_FOR_COUNTDOWN
            // when there are no cars to show).
            if (Prepare(lrSharedInfo) &&
                lrGameState.mEventState.GetCurrent() == GameState::E_EVENT_STATE_INTRO)
            {
                Camera::StopCurrentEffect(lrCamera, *lrSharedInfo.mpEffectInterface);

                const u32 luCarsInIntro = lrGameState.muNumberOfCarsInIntro;
                if (luCarsInIntro != 0)
                {
                    CGS_ASSERT_AT(luCarsInIntro >= 1 && luCarsInIntro <= KU_MAX_CARS_IN_INTRO,
                               "lSharedInfo.mpGameState->muNumberOfCarsInIntro >= 1 && "
                               "lSharedInfo.mpGameState->muNumberOfCarsInIntro <= 3", CGS_ARTIST_FILE, 156);

                    CalculateStateTimes(luCarsInIntro, lrGameState.mfStateTimeLeft);

                    if (!mPlayerBehaviourHandle.IsAllocated())
                    {
                        const Attrib::Gen::shotgroup& lrOnlineRaceStartShotGroup =
                            lrSharedInfo.mpDirectorResourceManager->GetOnlineRaceStart();
                        CGS_ASSERT_AT(lrOnlineRaceStartShotGroup.Num_ShotList() >= KU_ICE_MOVIE_MIN_COUNT,
                                   "lOnlineRaceStartShotGroup.Num_ShotList() >= E_ICE_MOVIE_MIN_COUNT", CGS_ARTIST_FILE, 169);

                        // Force the primary gameplay behaviour to finish so the intro camera can
                        // take over (the console resolves the primary gameplay behaviour and sets its
                        // remaining-time to FLT_MAX + raises its finished flags).
                        lrSharedInfo.mpSharedCameraContainer->ForcePrimaryGameplayBehaviourToFinish();

                        // Allocate + configure the player "show" behaviour (shot index 1).
                        lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                            mPlayerBehaviourHandle, this, NULL, 1);

                        mPlayerBehaviourHandle.Get()->SetUseCollisionPolicy(true);   // +0xE28 = 1
                        mPlayerBehaviourHandle.Get()->ClearBaseFirstFrameGate();     // +0x28 = 0

                        const void* lpShotData =
                            const_cast<Attrib::Gen::shotgroup&>(lrOnlineRaceStartShotGroup)
                                .GetShotListData(/*liShotIndex*/ 1);
                        if (!lpShotData)
                            lpShotData = Attrib::DefaultDataArea(0x18u);

                        Camera::BehaviourIceAnim* lpBehaviour = mPlayerBehaviourHandle.Get();
                        lpBehaviour->SetParameters(
                            static_cast<Camera::BehaviourIceAnim::ShotReference*>(
                                const_cast<void*>(lpShotData)));

                        // Anchor the player take's eye + look references to the player (the
                        // console writes {kind 0, index -1, 0, valid 1} into both refs).
                        lpBehaviour->GetPrimaryVehicleRef()->SetToPlayer();     // +0xDF0
                        lpBehaviour->GetSecondaryVehicleRef()->SetToPlayer();   // +0xE00

                        mPlayerBehaviourHandle.Get()->SetForceMotionBlurEverything(true); // +0xE2B = 1

                        // The player "show" take plays REVERSED (behaviour +0xDE7 == the
                        // embedded KeyAnimController's mbReversed; RESOLVED 2026-08-05).
                        // FLAG: the cntlzw-derived value is a 0/1 boolean of an un-recovered
                        // condition; reproduced as the attested 0/1 result.
                        mPlayerBehaviourHandle.Get()->SetTakeReversed(true);   // +0xDE7

                        // Mark the state camera behaviour-driven (mState_uFlags |= 0x40).
                        lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_NEW_THIS_FRAME, true);
                    }

                    mfTimeInState = 0.0f;        // +0x214 = 0
                    meState       = E_STATE_ACTIVE;   // +0x220 = 2
                }
                else
                {
                    meState = E_STATE_WAITING_FOR_COUNTDOWN;   // +0x220 = 8
                }
            }
            break;
        }

        case E_STATE_ACTIVE:
        {
            // Rewind the player "show" controller to its take start, then mark the camera
            // behaviour-driven (mState_uFlags |= 0x40 and |= 0x10000000), reset the timers and
            // advance to SHOWING_PLAYER.
            mPlayerBehaviourHandle.Get()->RewindControllerToStart();   // controller += 0.0

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_NEW_THIS_FRAME, true);
            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);

            mfTimeInState  = 0.0f;   // +0x214 = 0
            muCurrentRival = 0;      // +0x218 = 0
            meState        = E_STATE_SHOWING_PLAYER;   // +0x220 = 3
            break;
        }

        case E_STATE_SHOWING_PLAYER:
        {
            // Drive the camera from the player "show" produced camera. When the show time has
            // elapsed, set up the rival movie + interpolate to it (MOVING_TO_RIVAL); otherwise
            // keep the camera behaviour-driven.
            lrCamera = mPlayerBehaviourHandle.GetCamera();

            if (mfTimeInState < mfTimeToSpendLookingAtPlayer)
            {
                lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_ONLINE_RACE_INTRO_START, true);
            }
            else
            {
                SetupRivalMovie(lrSharedInfo, muCurrentRival);

                // Allocate the interpolator and seed it from the InterpolatorParameters block,
                // then blend FROM the rival "show" produced camera TO the player "show" produced
                // camera over the per-move time. (The console builds the two CameraReferences from
                // the rival + player handles and latches Setup over them; expressed
                // here through the BehaviourInterpolate named-setup API.)
                SetupInterpolator(lrSharedInfo,
                    maRivalBehaviourHandle[muRivalMovieOffset - 1].GetCamera(),
                    mPlayerBehaviourHandle.GetCamera());

                mfTimeInState = 0.0f;   // +0x214 = 0
                meState       = E_STATE_MOVING_TO_RIVAL;   // +0x220 = 5
            }

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;
        }

        case E_STATE_SHOWING_RIVAL:
        {
            // Drive the camera from the interpolator while it runs, else from the current rival's
            // produced camera. Once the show time has elapsed and the interpolator is done, either
            // start the next rival (re-setup + interpolate) or, after the last rival, interpolate
            // back to the player (MOVING_TO_PLAYER).
            const bool lbInterpolatorActive = mInterpolator.IsAllocated();

            if (lbInterpolatorActive)
            {
                lrCamera = mInterpolator.GetCamera();
                mfTimeInState = 0.0f;   // +0x214 = 0
                meState = E_STATE_MOVING_TO_RIVAL;   // re-enter the move (+0x220 = 5)
            }
            else
            {
                lrCamera = maRivalBehaviourHandle[muRivalMovieOffset - 1].GetCamera();
            }

            if (lbInterpolatorActive || mfTimeInState < mfTimeToSpendLookingAtRival)
            {
                lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
                break;
            }

            const u32 luNextRival = muCurrentRival + 1;
            if (luNextRival >= lrGameState.muNumberOfCarsInIntro)
            {
                // Last rival: interpolate back to the player "show".
                lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mPlayerBehaviourHandle, this, NULL, 1);

                const Attrib::Gen::shotgroup& lrOnlineRaceStartShotGroup =
                    lrSharedInfo.mpDirectorResourceManager->GetOnlineRaceStart();
                const void* lpShotData =
                    const_cast<Attrib::Gen::shotgroup&>(lrOnlineRaceStartShotGroup)
                        .GetShotListData(/*liShotIndex*/ 1);
                if (!lpShotData)
                    lpShotData = Attrib::DefaultDataArea(0x18u);

                Camera::BehaviourIceAnim* lpBehaviour = mPlayerBehaviourHandle.Get();
                lpBehaviour->SetParameters(
                    static_cast<Camera::BehaviourIceAnim::ShotReference*>(const_cast<void*>(lpShotData)));
                lpBehaviour->GetPrimaryVehicleRef()->SetToPlayer();     // +0xDF0
                lpBehaviour->GetSecondaryVehicleRef()->SetToPlayer();   // +0xE00
                mPlayerBehaviourHandle.Get()->SetForceMotionBlurEverything(true); // +0xE2B
                mPlayerBehaviourHandle.Get()->ClearBaseFirstFrameGate();          // +0x28 = 0

                // Blend from the player "show" back over the last rival "show".
                SetupInterpolator(lrSharedInfo,
                    mPlayerBehaviourHandle.GetCamera(),
                    maRivalBehaviourHandle[muRivalMovieOffset - 1].GetCamera());

                // Release the rival behaviour.
                maRivalBehaviourHandle[muRivalMovieOffset - 1].Release();
                meState = E_STATE_MOVING_TO_PLAYER;   // +0x220 = 6
            }
            else
            {
                // Next rival: re-setup + interpolate from the player "show" to it.
                mfTimeInState  = 0.0f;
                muCurrentRival = luNextRival;
                SetupRivalMovie(lrSharedInfo, muCurrentRival);

                // Blend from the newly-set-up rival "show" over the previous one.
                SetupInterpolator(lrSharedInfo,
                    maRivalBehaviourHandle[muRivalMovieOffset - 1].GetCamera(),
                    maRivalBehaviourHandle[muRivalMovieOffset - 2].GetCamera());

                // Release the previous rival behaviour.
                maRivalBehaviourHandle[muRivalMovieOffset - 2].Release();
            }

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;
        }

        case E_STATE_MOVING_TO_RIVAL:
        {
            // Drive the camera from the interpolator. When the interpolator finishes, latch the
            // rival being shown + its show time on the shared info, release the interpolator and
            // advance to SHOWING_RIVAL.
            lrCamera = mInterpolator.GetCamera();

            if (mInterpolator.Get()->HasFinished())
            {
                // Report the rival now being shown to the director output interface (the console writes
                // {requested 1, rival index, show time} into mpOutputInterface @+0x00/+0x04/+0x08
                // == ArbStateSharedInfo +0x10). FLAG: DirectorOutputInterface is forward-declared
                // only in this cone; the three fields are written by attested offset (opaque
                // external by documented offset, the accepted sibling pattern) -- replace with the
                // named accessors when the DirectorOutputInterface TU lands.
                s32* lpRivalReportSlot = reinterpret_cast<s32*>(lrSharedInfo.mpOutputInterface);
                lpRivalReportSlot[0] = 1;
                lpRivalReportSlot[1] = static_cast<s32>(muCurrentRival);
                *reinterpret_cast<f32*>(&lpRivalReportSlot[2]) = mfTimeToSpendLookingAtRival;

                mInterpolator.Release();

                lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_ONLINE_RACE_INTRO_RIVAL, true);
                mfTimeInState = 0.0f;   // +0x214 = 0
                meState       = E_STATE_SHOWING_RIVAL;   // +0x220 = 4
            }

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;
        }

        case E_STATE_MOVING_TO_PLAYER:
        {
            // Drive the camera from the interpolator. When it finishes, advance to
            // SHOWING_PLAYER_AGAIN.
            lrCamera = mInterpolator.GetCamera();

            if (mInterpolator.Get()->HasFinished())
            {
                meState = E_STATE_SHOWING_PLAYER_AGAIN;   // +0x220 = 7
                lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_ONLINE_RACE_INTRO_FINISHED, true);
                mfTimeInState = 0.0f;   // +0x214 = 0
            }

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;
        }

        case E_STATE_SHOWING_PLAYER_AGAIN:
        {
            // Drive the camera from the player "show" produced camera. Once the event reaches the
            // countdown, allocate + configure the start-lights behaviour and advance to
            // SHOWING_LIGHTS.
            lrCamera = mPlayerBehaviourHandle.GetCamera();

            if (lrGameState.mEventState.GetCurrent() == GameState::E_EVENT_STATE_COUNTDOWN)
            {
                const Attrib::Gen::shotgroup& lrOnlineRaceStartShotGroup =
                    lrSharedInfo.mpDirectorResourceManager->GetOnlineRaceStart();

                lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mLightsBehaviourHandle, this, NULL, 1);
                mLightsBehaviourHandle.Get()->SetForceMotionBlurEverything(true);   // +0xE2B = 1

                const void* lpShotData =
                    const_cast<Attrib::Gen::shotgroup&>(lrOnlineRaceStartShotGroup)
                        .GetShotListData(/*liShotIndex*/ 0);
                if (!lpShotData)
                    lpShotData = Attrib::DefaultDataArea(0x18u);

                mLightsBehaviourHandle.Get()->SetParameters(
                    static_cast<Camera::BehaviourIceAnim::ShotReference*>(const_cast<void*>(lpShotData)));

                meState = E_STATE_SHOWING_LIGHTS;   // +0x220 = 9
            }

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;
        }

        case E_STATE_WAITING_FOR_COUNTDOWN:
        {
            // No cars to show: drive the camera from the selected gameplay camera. Once the event
            // reaches the countdown, allocate + configure the start-lights behaviour and advance
            // to SHOWING_LIGHTS.
            lrCamera = lrSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            if (lrGameState.mEventState.GetCurrent() == GameState::E_EVENT_STATE_COUNTDOWN)
            {
                const Attrib::Gen::shotgroup& lrOnlineRaceStartShotGroup =
                    lrSharedInfo.mpDirectorResourceManager->GetOnlineRaceStart();

                lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                    mLightsBehaviourHandle, this, NULL, 1);
                mLightsBehaviourHandle.Get()->SetForceMotionBlurEverything(true);   // +0xE2B = 1

                const void* lpShotData =
                    const_cast<Attrib::Gen::shotgroup&>(lrOnlineRaceStartShotGroup)
                        .GetShotListData(/*liShotIndex*/ 0);
                if (!lpShotData)
                    lpShotData = Attrib::DefaultDataArea(0x18u);

                mLightsBehaviourHandle.Get()->SetParameters(
                    static_cast<Camera::BehaviourIceAnim::ShotReference*>(const_cast<void*>(lpShotData)));

                meState = E_STATE_SHOWING_LIGHTS;   // +0x220 = 9
            }

            lrCamera.GetState().SetFlag(Camera::CameraState::E_FLAG_SHOWING_ONLINE_INTRO, true);
            break;
        }

        case E_STATE_SHOWING_LIGHTS:
        {
            // Drive the camera from the start-lights produced camera. Once the event leaves the
            // countdown, hand control back to the roaming state.
            lrCamera = mLightsBehaviourHandle.GetCamera();

            if (lrGameState.mEventState.GetCurrent() != GameState::E_EVENT_STATE_COUNTDOWN)
            {
                ArbUtils::ChangeToState<EState>(
                    this, lrSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                    meState, E_STATE_CHANGING_TO_ROAMING);
            }
            break;
        }

        case E_STATE_CHANGING_TO_ROAMING:
        {
            // Latch the selected gameplay camera, then hand control back to roaming.
            lrCamera = lrSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();

            ArbUtils::ChangeToState<EState>(
                this, lrSharedInfo, ArbitratorStateContainer::E_STATE_ROAMING,
                meState, E_STATE_CHANGING_TO_ROAMING);
            break;
        }

        default:
            CGS_FAIL_AT("unhandled state", CGS_ARTIST_FILE, 419);
            break;
        }

        // ---- epilogue (runs for every non-INACTIVE state) ----------------------------------
        // While ACTIVE-or-later, force the primary gameplay behaviour to finish so the intro keeps
        // control, and end the intro back to roaming once the event leaves the intro/countdown.
        if (meState >= E_STATE_ACTIVE)
        {
            lrSharedInfo.mpSharedCameraContainer->ForcePrimaryGameplayBehaviourToFinish();
        }

        if (meState >= E_STATE_ACTIVE)
        {
            const GameState::EEventState leEventState = lrGameState.mEventState.GetCurrent();
            if (leEventState != GameState::E_EVENT_STATE_COUNTDOWN &&
                leEventState != GameState::E_EVENT_STATE_INTRO)
            {
                meState = E_STATE_CHANGING_TO_ROAMING;   // +0x220 = 10
            }
        }

        // The fade: while the game says the intro may use the result bars, keep "BlackFadeIn_
        // Quick" stopped; otherwise, unless the camera is already behaviour-driven, copy the
        // selected gameplay camera and re-arm the quick black fade-in.
        if (lrGameState.mbOnlineRaceIntroCanUseBars)
        {
            Camera::EnsureEffectIsStopped(lrCamera, *lrSharedInfo.mpEffectInterface,
                                          "BlackFadeIn_Quick");
        }
        else if (!lrCamera.GetState().IsFlagSet(Camera::CameraState::E_FLAG_VALID))
        {
            lrCamera = lrSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            Camera::RequestStartEffectHookReset(lrCamera, "BlackFadeIn_Quick",
                                                KF_FULL_SHOW_TIME);
        }

        mfTimeInState += lrSharedInfo.mfSimTimestep;   // +0x214 += mfSimTimestep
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
    bool ArbStateOnlineRaceIntro::Release(ArbStateSharedInfo& lrSharedInfo)
    {
        meState = E_STATE_INACTIVE;   // +0x220 = 0

        mLightsBehaviourHandle.Release();   // +0x1F4
        mPlayerBehaviourHandle.Release();   // +0x1E0
        mInterpolator.Release();            // +0x180

        for (u32 luRival = 0; luRival < KU_NUM_RIVAL_BEHAVIOURS; ++luRival)
        {
            maRivalBehaviourHandle[luRival].Release();   // +0x1A4 / +0x1B8 / +0x1CC
        }

        lrSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }
}

#undef CGS_ARTIST_FILE
