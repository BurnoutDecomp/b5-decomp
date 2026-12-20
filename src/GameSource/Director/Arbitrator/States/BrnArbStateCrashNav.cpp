#include "GameSource/Director/Arbitrator/States/BrnArbStateCrashNav.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT (unhandled-state assert)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"        // BrnDirector::GameState
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"             // Camera effect-hook free functions
#include "GameSource/Director/BrnDirectorICEWrapper.h"                      // ICEWrapper::PlayMovie / ICEPlayingMovie
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourRoadRunner.h"   // Camera::BehaviourRoadRunner (slice)
#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"                    // Camera::BehaviourManager (complete)
#include "GameSource/Director/Camera/Camera.h"                              // Camera::Camera (operator= / mState)
#include "rw/math/vpu/types.h"                                              // rw::math::vpu::Vector3
#include "rw/math/vpu/vector3_operation.h"                                  // MagnitudeSquared / operator-
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"          // Camera::VehicleInfo (mpPlayerCar, by name)
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // ArbitratorStateContainer::GetSharedPlaylists (Prepare)
#include "GameSource/Director/Camera/BrnSharedCameraContainer.h"        // SharedCameraContainer::GetGameplayCameraHelperIndex
#include "GameSource/Director/Utils/BrnDirectorTimestep.h"              // BrnDirector::Timestep::E_GAME (the fly-by's clock)
#include "GameSource/Director/Camera/Utils/BrnConsoleVpu.h"             // ConsoleVpu::Dot3 (the vmsum3fp128 model, rule 1)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"              // [diag] CgsDev::Log::gpDebugPrint
#include <cstdlib>                                                        // [diag] getenv (BRN_CRASHCAM_DIAG)
#include <cmath>                                                          // [diag] std::sqrt (the sample line's carDist)

// ============================================================================
// BrnDirector::ArbStateCrashNav -- reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity)
//   Construct  @0x82266010
//   GetName    @0x821F6300
//   Release    @0x8224FAA0
//   Update     @0x8226DC98
//
// The crash-nav (picture-paradise) director state: it drives the road-runner fly-by camera after a
// crash, plays an ICE movie alongside it, fades in/out of black between the fly-by segments, can
// turn the take about to show the way back, and hands control back to gameplay once the take has
// finished or the game stops requesting crash-nav. All member access is BY NAME; the camera copy /
// fade hooks go through named Camera setters + the effect-trigger free functions, the road-runner
// behaviour is driven through its handle's named accessors, and the ICE playback goes through the
// ICEMoviePlayer / ICEWrapper. The GameState / player-car snapshot it reacts to is read by named
// members.
// ============================================================================

// File-scope variables, DWARF BrnArbStateCrashNav.cpp:21..:23: global namespace, printed without `extern` (internal
// linkage), so global `static`s with DWARF's names and types. Non-const: ARTIST loads SF_CRASHNAV_BLURRINESS from .data
// (0x82CDA4E0, value 1.0f, read from the image) and the two gates from .bss (0x82FAAAF0 / 0x82FAA990), which CRT
// dynamic initialisers fill (see the findinit notes below); a const f32 would have been folded.
static f32 SF_CRASHNAV_BLURRINESS = 1.0f;                                                       // :21, 0x82CDA4E0

// The two squared-distance gates the fly-by turnabout / re-entry tests the player's distance from the crash-nav camera
// against (ARTIST: vmsum3fp128 squared length compared by vcmpgtfp against these splats). DWARF types them VecFloat.
//   OUTER (case 3, unk_82FAAAF0 @0x8226DE5C): squaredDist > OUTER -> fade and turn about (-> 4).
//   INNER (case 4, unk_82FAA990 @0x8226E038): INNER > squaredDist -> come back in (-> 3).
// Both are .bss dynamic-init objects: the image reads 0 at both addresses by definition. tools/re/findinit.py names
// their CRT-init thunks, which splat one .rdata float into all four lanes (lfs / lvlx / vspltw / stvx128):
//   0x82C48488..0x82C484AC: lfs flt_8200D518 (481C4000 == 160000.0 == 400 m squared) -> stvx128 unk_82FAAAF0
//   0x82C484B0..0x82C484D4: lfs flt_8200D51C (47EF4200 == 122500.0 == 350 m squared) -> stvx128 unk_82FAA990
static ::VecFloat KF_MAX_CRASH_NAV_PIC_PARADISE_OUTER_DISTANCE_SQ = ::VecFloat(160000.0f);     // :22, 0x82FAAAF0
static ::VecFloat KF_MAX_CRASH_NAV_PIC_PARADISE_INNER_DISTANCE_SQ = ::VecFloat(122500.0f);     // :23, 0x82FAA990

namespace BrnDirector
{
        // ---- shared .rdata literals the X360 loads (IEEE-754 patterns the asm references) ----
        // KF_UNIT: the pooled literal 1.0f at its uses (ARTIST __real 0x82001C98; one name could not be defined in several unity members)
        // KF_ZERO: the pooled literal 0.0f at its uses (ARTIST __real 0x82001CC0; one name could not be defined in several unity members)

        // ---- Prepare @0x822660A8's blend timings ------------------------------------------
        // ⭐ VALUES READ OUT OF THE IMAGE, not off the pseudocode (tools/re/x360rd.py):
        //   flt_82003F40 = 3E800000 = 0.25   (the lfs into f1 for InterpolateFrom @0x82266150)
        //   flt_82001DA0 = 3F000000 = 0.5    (the lfs into f0 stored to BOTH out-blend floats)
        // Both also render as 0.25 / 0.5 in Hex-Rays, so each has two independent derivations.
        // ARTIST loads both from the shared literal pool (flt_82003F40 = 0.25, flt_82001DA0 = 0.5,
        // each reloaded at its use, 0x82266150 / 0x82266174), so Prepare writes them as literals:
        // named const objects make the XDK emit and address their own storage.


        // BehaviourManager::NewBehaviour's owner / ref-limit slots (X360 r6 = 0, r7 = 1). Same
        // pair the other arbitrator states pass; named identically to BrnArbStateOnlineRaceIntro.
        // KPC_NEW_BEHAVIOUR_OWNER: NewBehaviour's DWARF lpDebugMomentOwner argument (BrnBehaviourManager.h:185), NULL at its uses
        // KI_NEW_BEHAVIOUR_REFLIMIT: NewBehaviour's DWARF liRefLimit argument (BrnBehaviourManager.h:185) at its uses


    // ------------------------------------------------------------------------
    // Construct @0x82266010 -- build the camera + ICE movie player, clear the base camera flags, and
    // zero the behaviour handles / interpolation params / state machine.
    // ------------------------------------------------------------------------
    void ArbStateCrashNav::Construct()
    {
        GetNonConstCamera().Construct();   // X360 Camera::Construct(this+0x10)

        ResetBaseCameraFlags();            // X360 stb 0, +0x171 / +0x170

        meState = E_STATE_INACTIVE;        // +0x878 = 0

        mICEMoviePlayer.Construct();       // X360 ICEMoviePlayer::Construct(this+0x190)

        // The behaviour handles start unallocated (+0x840 / +0x864 blocks zeroed: a byte store
        // for mbAllocated then four word stores for the rest of the five-word handle).
        mInterpolater.Construct();

        // ⭐ THE INTERPOLATION PARAMS ARE NO LONGER FOUR OPAQUE WORDS (2026-08-29).
        // The X360 store sequence at 0x82266048..0x82266078 writes +0x854..+0x860 TWICE over,
        // and the doubled write is the tell -- it is the inlined default
        // BehaviourInterpolate::Parameters::Construct() followed by two explicit assignments:
        //     stw 8,   0x854   ; mType = 8 (the interpolate behaviour-type tag)
        //     stw 0,   0x858   ; SetDebugName(0)
        //     stw 0,   0x85C   ; meInterpolationMethod  = E_METHOD_SLERP        <- Construct()
        //     stw 1,   0x860   ; meInterpolationMapping = E_MAPPING_SINUSOIDAL  <- Construct()
        //     stw 1,   0x860   ; meInterpolationMapping = E_MAPPING_SINUSOIDAL  <- explicit
        //     stw 1,   0x85C   ; meInterpolationMethod  = ...ROTATE_ABOUT_PLAYER_CAR <- explicit
        // i.e. the final pair is {method = 1, mapping = 1}. Recovering the type turns the old
        // "[+0x08]=1" note into a MEANING: the crash-nav / pause blend ORBITS THE PLAYER CAR
        // rather than slerping between two framings, which is what the retail pause camera does.
        mInterpolateParams.Construct();
        // (ARTIST stores mapping before method in both pairs: 0x82266070 / 0x82266078.)
        mInterpolateParams.meInterpolationMapping =
            Camera::BehaviourInterpolate::E_MAPPING_SINUSOIDAL;               // +0x860
        mInterpolateParams.meInterpolationMethod  =
            Camera::BehaviourInterpolate::E_METHOD_ROTATE_ABOUT_PLAYER_CAR;   // +0x85C

        // +0x864 (member order: handle, params, handle; ARTIST 0x8226607C stores it after the params)
        mRoadRunnerCam.Construct();

        // NOTE: Construct does NOT seed muCurrentIceMovie (+0x87C), mfTimeInState (+0x880) or
        // mbHasReversed (+0x884) -- the X360 store range ends at +0x874. They are set on entry to
        // the active states (mfTimeInState on the PREPARING success edge; mbHasReversed in the
        // turnabout).
    }

    // ------------------------------------------------------------------------
    // ⭐⭐⭐ Prepare @0x822660A8 -- THE ENTRY POINT OF THE MOVING PAUSE CAMERA.
    //
    // Enter crash-nav: snapshot whatever ICE take was playing, load the SHARED PAUSE PLAYLIST
    // into this state's own movie player, blend into it from the live gameplay camera, latch the
    // blend back out for when it ends, and LOOP it; then allocate the road-runner fly-by
    // behaviour and mark it "keeps updating while the sim is paused". Returns whether the fly-by
    // behaviour has finished waiting to be prepared (i.e. whether the state may go ACTIVE).
    //
    // ⭐ WHY THIS IS THE WHOLE "camera still moving" HALF OF THE PAUSE LOOK. Verified against the
    //    ARTIST xref table: this function is the ONLY caller of ICEMoviePlayer::Prepare
    //    (@0x821F7CC8), ICEMoviePlayer::Loop (@0x82251340) and ICEMoviePlayer::InterpolateFrom
    //    (@0x82263A48) in the entire image. Nothing else in the game drives an ICEMoviePlayer.
    //    So "the pause world's camera keeps moving" is not a property of the pause SCREEN at all
    //    -- it is this one function looping SharedPlaylists::GetPausePlaylist through a movie
    //    player whose behaviours are flagged to tick through the pause.
    //
    // ⭐ THE THREE INDEPENDENT "KEEP GOING WHILE PAUSED" SWITCHES, all asm-attested here:
    //      1. InterpolateFrom(..., lbUpdatesDuringPause = true)      (r8 = 1 @0x82266140)
    //      2. WhenFinishedInterpolateTo(..., lbUpdatesDuringPause = true)
    //                                                    (stb 1, player+0x6A2 @0x8226618C)
    //      3. mRoadRunnerCam.SetUpdatesDuringPause(true) (sub_82212B28(handle, 1) @0x822661C4)
    //    plus the fly-by behaviour's timestep flavour being switched off world time (below).
    //
    // The X360 pseudocode renders InterpolateFrom with an INVENTED extra parameter (`v8`): the
    // f32 duration takes f1 and EATS the r6 integer slot, so Hex-Rays sees an unset r6 and
    // renumbers everything after it. The argument list below is taken from the ASM
    // (r3=this, r4=manager, r5=fromHelper, [r6 skipped], r7=params, r8=flag, f1=0.25).
    // ------------------------------------------------------------------------
    bool ArbStateCrashNav::Prepare(ArbStateSharedInfo& lrSharedInfo)
    {
        // Already entered -- Prepare is idempotent (the arbitrator calls it on the trigger edge
        // and Update's PREPARING case calls it again on the next tick). ARTIST tests meState and
        // branches past the whole body to the shared `return true` (0x822660C4 -> 0x822661F4),
        // so the body is the then-block.
        if (meState == E_STATE_INACTIVE)
        {
            meState = E_STATE_PREPARING;   // +0x878 = 1

            // [diag] BRN_CRASHCAM_DIAG -- NOT IN THE X360 BINARY. One line per entry edge.

            // The movie player is only set up once; a re-entry while it is still playing keeps the
            // take that is already running (X360 `lbz r11, 0x830` -> mICEMoviePlayer.IsPlaying()).
            if (!mICEMoviePlayer.IsPlaying())
            {
                // DWARF BrnArbStateCrashNav.cpp:61. Both blends keep running while the simulation
                // is paused: r8 = 1 into InterpolateFrom, stb 1 -> player +0x6A2.
                bool lbUpdateDuringPause = true;

                // Remember the take the ICE wrapper was playing, so the exit paths in Update() can
                // put it back (mICEPlayingMovie is read there by mID / mfPlaybackPositionParameter /
                // mbIsValid). X360 copies the 16-byte return value with two ld/std pairs.
                mICEPlayingMovie = lrSharedInfo.mpICEWrapper->GetCurrentMovie();

                // ⭐ THE PAUSE PLAYLIST. X360 emits `memcpy(this+0x2F0, GetPausePlaylist(), 0x4E8)`,
                // which is the by-value ICEMoviePlaylist assignment inside SetPlaylist. The source
                // pointer is shared-info +0x14 -- the ArbitratorStateContainer -- because
                // SharedPlaylists is that container's FIRST member (DWARF
                // BrnDirectorArbitratorStateContainer.h:50), so the console's inlined
                // GetSharedPlaylists() is a no-op cast. Reached BY NAME here.
                mICEMoviePlayer.SetPlaylist(
                    lrSharedInfo.mpStateContainer->GetSharedPlaylists().GetPausePlaylist());

                mICEMoviePlayer.Prepare(lrSharedInfo.mpICEWrapper);

                // Blend INTO the playlist from whatever gameplay camera is live, over 0.25 s, using
                // this state's orbit-the-car curve, ticking through the pause.
                mICEMoviePlayer.InterpolateFrom(
                    *lrSharedInfo.mpBehaviourManager,
                    lrSharedInfo.mpSharedCameraContainer->GetGameplayCameraHelperIndex(),
                    0.25f,          // flt_82003F40
                    &mInterpolateParams,
                    lbUpdateDuringPause);

                // ...and latch the blend BACK OUT to that same gameplay camera for when the playlist
                // ends (0.5 s, may overlap the last take by 0.5 s). The X360 inlines this as six
                // stores into the player; the second GetGameplayCameraHelperIndex() call is the
                // console's, not a duplication introduced here.
                mICEMoviePlayer.WhenFinishedInterpolateTo(
                    lrSharedInfo.mpSharedCameraContainer->GetGameplayCameraHelperIndex(),
                    0.5f,           // flt_82001DA0
                    0.5f,
                    &mInterpolateParams,
                    lbUpdateDuringPause);

                // ⭐ AND LOOP IT. Loop() asserts the wrapper is set and that nothing is playing,
                // calls Play(), and raises mbIsLooping -- so the pause take list runs for as long as
                // the screen is up instead of ending on one take.
                mICEMoviePlayer.Loop();
            }

            // The road-runner fly-by behaviour is likewise allocated once.
            if (!mRoadRunnerCam.IsAllocated())
            {
                lrSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourRoadRunner>(
                    mRoadRunnerCam, this, NULL, 1);

                // ⭐ Keep the fly-by ticking while the simulation is frozen. X360 sub_82212B28 is
                // BehaviourHandle<T>::SetUpdatesDuringPause (identified by its own assert:
                // "IsAllocated()", BrnBehaviourManager.h:676, then
                // BehaviourManager::SetBehaviourUpdatesDuringPause(mpManager, muAllocationKey, arg)).
                mRoadRunnerCam.SetUpdatesDuringPause(true);

                // ...and drive it off the GAME timestep rather than the world one. X360:
                //     bl BehaviourManager::BehaviourHandle(handle)   ; == handle.GetBehaviour(),
                //                                                    ;    assert @ BrnBehaviourManager.h:589
                //     li  r11, 2 ; stw r11, 4(r3)                    ; behaviour +0x04
                // and Camera::Behaviour +0x04 is meTimestepType (Timestep::EType), whose value 2 is
                // E_GAME. That is the fourth "ignore the paused world clock" switch.
                mRoadRunnerCam.Get()->SetTimestepType(BrnDirector::Timestep::E_GAME);
            }

            // Ready once the fly-by behaviour is no longer queued for its first Prepare. X360:
            // `result = BehaviourRoadRun(handle) == 0`, where the truncated symbol @0x82212AC8 is
            // BehaviourHandle<BehaviourRoadRunner>::IsBehaviourWaitingToPrepare (assert "mbIsAllocated",
            // BrnBehaviourManager.h:517, then manager IsBehaviourWaitingToPrepare).
            return !mRoadRunnerCam.IsBehaviourWaitingToPrepare();
        }

        return true;
    }

    // ------------------------------------------------------------------------
    // GetName @0x821F6300
    // ------------------------------------------------------------------------
    const char* ArbStateCrashNav::GetName() const
    {
        return "ArbStateCrashNav";
    }

    // ------------------------------------------------------------------------
    // Release @0x8224FAA0 -- leave crash nav: drop to INACTIVE, stop the ICE movie if one is
    // playing, release both behaviour handles back to the manager, and assert no behaviours remain
    // allocated by this state.
    // ------------------------------------------------------------------------
    bool ArbStateCrashNav::Release(ArbStateSharedInfo& lrSharedInfo)
    {
        // X360 reads mICEMoviePlayer.mbIsPlaying (the byte at +0x830) BEFORE clearing meState.
        const bool lbWasPlaying = mICEMoviePlayer.IsPlaying();

        meState = E_STATE_INACTIVE;        // +0x878 = 0

        if (lbWasPlaying)
        {
            mICEMoviePlayer.Stop();        // X360 ICEMoviePlayer::Stop(this+0x190)
        }

        // Both handles go back to the manager (road-runner first, matching the X360 store
        // order). BehaviourHandle::Release @0x8222DD00 is exactly the guarded
        // UnSetBehaviourUsedByHandle + five-word clear this used to spell out inline.
        mRoadRunnerCam.Release();          // +0x864 block (released first)
        mInterpolater.Release();           // +0x840 block

        lrSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }

    // ------------------------------------------------------------------------
    // Update @0x8226DC98 -- the crash-nav per-frame tick. Dispatches on meState. Only the X360 jump-table cases
    // 0/1/3/4/6 are walked here (cases 2/5/7 hit the default "unhandled state" assert -- they are driven by the other
    // crash-nav TUs). After the switch, the time-in-state is accumulated and the camera's "small near clip" bit is
    // raised.
    // Shape: DWARF lists two locals only, lbUsePicParadise (:124 ACTIVE, :242 WAITING_TO_STOP) and lfDistToPlayerSq
    // (:152 ACTIVE, :213 TURNABOUT); the original has no camera alias, no fade-hook local and no helper functions
    // (the PS3 line table runs :98..:284 with the gate tests inline), so every camera access is GetNonConstCamera().
    // ------------------------------------------------------------------------
    void ArbStateCrashNav::Update(ArbStateSharedInfo& lrSharedInfo)
    {
        switch (meState)
        {
        case E_STATE_INACTIVE:
            break;   // fall through to the shared exit

        case E_STATE_PREPARING:
            // Run Prepare (X360 virtual call (*(*this+4))(this, info)); on success seed the
            // time-in-state, enter ACTIVE, and run the ACTIVE body this same frame.
            if (Prepare(lrSharedInfo))
            {
                mfTimeInState = 0.0f;          // +0x880 = 0.0  (0x82001CC0)
                meState       = E_STATE_ACTIVE; // +0x878 = 3
                // falls into the ACTIVE body on the frame Prepare succeeds
            }
            else
            {
                break;
            }
            // fall through

        case E_STATE_ACTIVE:
        {
            // The take has NOT finished AND the game still wants crash-nav: the player car's mbStartedDeforming byte
            // (+0x44D) or the 100% sequence (ARTIST 0x8226DD34..0x8226DD6C, behaviour +9 == mbHasFinished).
            bool lbUsePicParadise = !mRoadRunnerCam.Get()->HasFinished() &&
                                    (lrSharedInfo.mpPlayerCar->mRaceCarState.mbStartedDeforming ||
                                     lrSharedInfo.mpGameState->mbDoing100PercentSequence);

            mICEMoviePlayer.Update(*lrSharedInfo.mpBehaviourManager);

            if (lbUsePicParadise)
            {
                // Drive the state camera from the road-runner behaviour and request the crash-nav
                // depth-of-field blurriness (DOF blurriness lane + border post-FX cleared).
                GetNonConstCamera() = mRoadRunnerCam.GetCamera();
                GetNonConstCamera().GetDepthOfField().SetBlurriness(SF_CRASHNAV_BLURRINESS);  // camera +0x134
                GetNonConstCamera().SetRequestedBorderPostFX(0.0f);                        // camera +0x110
            }
            else
            {
                // The fly-by is not driving: take the ICE movie player's camera instead.
                GetNonConstCamera() = mICEMoviePlayer.GetCamera();
            }

            // Fade IN of black while the take wants it, OUT otherwise.
            // Two complete calls: PS3 BrnArbStateCrashNav.cpp:140 (test), :142 and :146.
            if (mRoadRunnerCam.Get()->ShouldFadeBlackIn())
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface, "Black_In_BW", 1.0f);
            }
            else
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface, "Black_Out_BW", 1.0f);
            }

            // Once the fly-by has spent long enough (2.0, 0x82001D9C) AND the player has flown past the OUTER
            // distance gate, fade to black and turn the take about (-> ACTIVE_TURNABOUT).
            if (lbUsePicParadise)
            {
                // camera - player, then vmsum3fp128: ARTIST lvx128 player +0x220 and camera +0x30 (this +0x40).
                const ::VecFloat lfDistToPlayerSq = rw::math::vpu::MagnitudeSquared(
                    GetNonConstCamera().GetTransform().Pos() -
                    lrSharedInfo.mpPlayerCar->mRaceCarState.mTransform.Pos());
                if (mfTimeInState > 2.0f && lfDistToPlayerSq > KF_MAX_CRASH_NAV_PIC_PARADISE_OUTER_DISTANCE_SQ)
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface,
                                                  "Black_In_BW", 1.0f);
                    mfTimeInState = 0.0f;          // +0x880 = 0.0
                    mbHasReversed = false;         // +0x884 = 0
                    meState       = E_STATE_ACTIVE_TURNABOUT;  // +0x878 = 4
                }
            }

            // If the game has stopped requesting crash-nav, hand off to the gameplay camera.
            if (!lrSharedInfo.mpGameState->mbCrashNavShown &&
                !lrSharedInfo.mpGameState->mbDoing100PercentSequence)
            {
                meState = E_STATE_WAITING_TO_STOP;   // +0x878 = 6
                mICEMoviePlayer.CutToInterpolateOut();
                GetNonConstCamera().ClearCrashNavEffectGate();  // stb 0, camera +0x11F (effects gate byte)
                Camera::StopCurrentEffect(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface);

                if (lbUsePicParadise)
                {
                    if (mICEPlayingMovie.mbIsValid)
                    {
                        lrSharedInfo.mpICEWrapper->PlayMovie(
                            mICEPlayingMovie.mID, mICEPlayingMovie.mfPlaybackPositionParameter,
                            static_cast<VehicleRef::EType>(0),
                            static_cast<EActiveRaceCarIndex>(0));
                    }
                    Release(lrSharedInfo);   // X360 LABEL_50: tail virtual Release call (vtable +0xC)
                }
            }
            break;
        }

        case E_STATE_ACTIVE_TURNABOUT:
        {
            mICEMoviePlayer.Update(*lrSharedInfo.mpBehaviourManager);

            // While turning about, the road-runner fly-by always drives the camera (with the
            // crash-nav blurriness).
            GetNonConstCamera() = mRoadRunnerCam.GetCamera();
            GetNonConstCamera().GetDepthOfField().SetBlurriness(SF_CRASHNAV_BLURRINESS);  // camera +0x134
            GetNonConstCamera().SetRequestedBorderPostFX(0.0f);                        // camera +0x110

            // Once past the turnabout time threshold (1.0, 0x82001C98): flip the take's travel direction (one shot,
            // latched by mbHasReversed) and, unless the take wants the IN fade, start the OUT fade.
            if (mfTimeInState > 1.0f)
            {
                if (!mbHasReversed)
                {
                    mRoadRunnerCam.Get()->ClearSmoothingForNextSample();   // stb 0, behaviour +0x08
                    mRoadRunnerCam.Get()->ReverseTravelDirection();        // negate behaviour +0x29C/+0x294/+0xA0
                }
                mbHasReversed = true;   // +0x884 = 1

                if (!mRoadRunnerCam.Get()->ShouldFadeBlackIn())
                {
                    Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface,
                                                  "Black_Out_BW", 1.0f);
                }
            }

            // Once the player has come back inside the INNER distance gate (and enough time has
            // passed), drop back into the forward fly-by (-> ACTIVE).
            const ::VecFloat lfDistToPlayerSq = rw::math::vpu::MagnitudeSquared(
                GetNonConstCamera().GetTransform().Pos() -
                lrSharedInfo.mpPlayerCar->mRaceCarState.mTransform.Pos());
            if (mfTimeInState > 2.0f && KF_MAX_CRASH_NAV_PIC_PARADISE_INNER_DISTANCE_SQ > lfDistToPlayerSq)
            {
                mfTimeInState = 0.0f;          // +0x880 = 0.0
                meState       = E_STATE_ACTIVE; // +0x878 = 3
            }

            // If the game has stopped requesting crash-nav, hand off to the gameplay camera.
            if (!lrSharedInfo.mpGameState->mbCrashNavShown &&
                !lrSharedInfo.mpGameState->mbDoing100PercentSequence)
            {
                meState = E_STATE_WAITING_TO_STOP;   // +0x878 = 6
                mICEMoviePlayer.CutToInterpolateOut();
                Camera::StopCurrentEffect(GetNonConstCamera(), *lrSharedInfo.mpEffectInterface);
                if (mICEPlayingMovie.mbIsValid)
                {
                    lrSharedInfo.mpICEWrapper->PlayMovie(
                        mICEPlayingMovie.mID, mICEPlayingMovie.mfPlaybackPositionParameter,
                        static_cast<VehicleRef::EType>(0),
                        static_cast<EActiveRaceCarIndex>(0));
                }
                Release(lrSharedInfo);   // X360 LABEL_50: tail virtual Release call
            }
            break;
        }

        case E_STATE_WAITING_TO_STOP:
        {
            // Keep driving the camera while the ICE movie interpolates out, then -- once the movie
            // has reached its end or the fly-by has finished -- replay the snapshot movie and hand
            // off to the gameplay camera.
            bool lbUsePicParadise = !mRoadRunnerCam.Get()->HasFinished() &&
                                    (lrSharedInfo.mpPlayerCar->mRaceCarState.mbStartedDeforming ||
                                     lrSharedInfo.mpGameState->mbDoing100PercentSequence);

            mICEMoviePlayer.Update(*lrSharedInfo.mpBehaviourManager);

            if (lbUsePicParadise)
            {
                GetNonConstCamera() = mRoadRunnerCam.GetCamera();
                GetNonConstCamera().GetDepthOfField().SetBlurriness(SF_CRASHNAV_BLURRINESS);  // camera +0x134
                GetNonConstCamera().SetRequestedBorderPostFX(0.0f);                        // camera +0x110
            }
            else
            {
                GetNonConstCamera() = mICEMoviePlayer.GetCamera();
            }

            // X360 case-6 exit condition: the ICE movie has reached its end, OR the fly-by has
            // finished.
            if (mICEMoviePlayer.HasReachedEnd() ||
                !mRoadRunnerCam.Get()->HasFinished())
            {
                if (mICEPlayingMovie.mbIsValid)
                {
                    lrSharedInfo.mpICEWrapper->PlayMovie(
                        mICEPlayingMovie.mID, mICEPlayingMovie.mfPlaybackPositionParameter,
                        static_cast<VehicleRef::EType>(0),
                        static_cast<EActiveRaceCarIndex>(0));
                }
                Release(lrSharedInfo);   // X360 LABEL_50: tail virtual Release call
            }
            break;
        }

        default:
            CGS_FAIL_AT("unhandled state", "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateCrashNav.cpp", 274);
            break;
        }

        // Shared exit (X360 LABEL after the switch): accumulate the time-in-state by the frame
        // timestep, then raise the camera's "small near clip" dirty bit.
        mfTimeInState += lrSharedInfo.mfTimestep;                       // +0x880 += *(a2+0x5C)
        GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_SMALL_NEAR_CLIP, true);  // oris +0x150, 1
    }
}
