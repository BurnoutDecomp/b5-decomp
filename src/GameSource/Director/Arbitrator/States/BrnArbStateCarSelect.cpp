#include "GameSource/Director/Arbitrator/States/BrnArbStateCarSelect.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT / the FireAssert tripwires
#include "GameShared/GameClasses/Development/CgsStrStream.h"                      // CgsDev::StrStream (the formatted asserts)
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"              // BrnDirector::GameState
#include "GameSource/Director/Camera/Camera.h"                                    // Camera::Camera (mEffects / mState)
#include "GameSource/Director/Camera/BrnSharedCameraContainer.h"                  // SharedCameraContainer
#include "GameSource/Director/Camera/BrnBehaviourParameterBank.h"                 // NamedParameters
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"                   // Camera::EnsureEffectIsPlaying
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"                  // VehicleTracker::GetImplicitAcceleration
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"                    // Camera::VehicleInfo
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"            // Camera::BehaviourIceAnim + the DirectorResourceManager slice
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourRotateAboutVehicle.h" // Camera::BehaviourRotateAboutVehicle
#include "GameSource/Director/Camera/Utils/CameraUtils.h"                         // Camera::Utils::Cycle
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"                     // Attrib::Gen::shotgroup
#include "GameSource/AttribSys/Generated/classes/iceanim.h"                       // Attrib::Gen::iceanim
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"                // Attrib::Gen::burnoutcarasset (StartCarUnlockCam)
#include "rw/math/vpu/types.h"                                                    // rw::math::vpu::Matrix44Affine / Vector3
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h" // the roaming hand-back

// ============================================================================
// BrnDirector::ArbStateCarSelect / BrnDirector::InterpolaterHelper
//   -- reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity)
//
//   ArbStateCarSelect::Construct              @0x8225AFB8
//   ArbStateCarSelect::GetName                @0x821F6490
//   ArbStateCarSelect::Prepare                @0x8226EFA0
//   ArbStateCarSelect::SetupJunkyardShotgroup @0x821F64A0
//   ArbStateCarSelect::StartCarUnlockCam      @0x8226F398
//   ArbStateCarSelect::Update                 @0x8226F5D0
//   ArbStateCarSelect::Release                @0x82236050   (restored 2026-09-27)
//   InterpolaterHelper::Prepare               @0x82266200
//
// The director's OFFLINE junkyard (car-select) arbitrator state -- and, through the
// GameState::mbNewProfileIntroActive branch of its PREPARING state, the retail
// NEW-PROFILE GAME-INTRO fly-by camera. See the header banner for the intro path.
//
// SCOPE NOTE. The X360 ledger's function set for this TU is the functions listed above plus
// InterpolaterHelper::Prepare; every one is reconstructed here, and every arm of Update's
// 14-way state machine is reproduced. `Destruct` (DWARF BrnArbStateCarSelect.cpp:1038) is not
// in this build's export set, so the base declaration stands. ⛔ `Release` (DWARF :1017) was
// read the same way and was WRONG: ARTIST has it at 0x82236050 (the export set files it under
// BrnBehaviourManager.h, whose handle-release bodies it inlines), and its absence here leaked
// the car-select's camera behaviours on every junkyard exit -- see the body.
//
// All member access is BY NAME (the x64 gate rule); the console byte offsets quoted in
// the header are provenance only.
//
// ✅ COMPILE STATUS (re-measured 2026-07-31). This .cpp COMPILES CLEAN. So do its siblings
// BrnArbStateOnlineCarSelect.cpp and BrnArbStateRaceIntro.cpp -- `cl /c` on all three emits
// ZERO errors and real objects (this one is ~118 KB of code). The banner that used to sit
// here claimed six C2011 redefinitions from Behaviours/BrnBehaviourIceAnim.h carrying its own
// forks of CollisionPolicy / VisibilityCollisionPolicy / CollisionPolicyAttachedToVehicle /
// Utils::{CameraShake, Looker, Tweaker}; that de-fork has since landed (the header now
// #includes all six canonical homes) and the claim was stale.
//
// ⛔ STILL NOT MOUNTED -- and the reason is now purely LINK closure, measured with dumpbin
// over the linked object set (2026-07-31): this TU alone raises 63 externals, 26 of which the
// linked set already provides and 10 of which the CRT supplies, leaving 27 REAL unresolved
// game symbols. Mounting it today therefore breaks the build outright. The breakdown:
//
//   14  DirectorResourceManager::GetCarSelect*Shots / GetCarUnlock / GetGameIntro.
//       These are DECLARATION-ONLY in Behaviours/BrnBehaviourIceAnim.h ("bodies in the
//       resource-manager TU"), and no body exists anywhere in the tree: the fourteen
//       mCarSelect*/mCarUnlock/mGameIntroGroup members appear only in the recon-map COMMENT
//       in BrnDirectorResourceManager.h, are not declared, and that TU is not mounted.
//    6  Camera::BehaviourInterpolate::{Setup, SetupDuration, SetupCameraAFromHelper,
//       SetupCameraBFromHelper, SetParameters, HasFinished} -- un-landed behaviour.
//    2  Camera::BehaviourRotateAboutVehicle::{BecomeSimilarTo, SetParameters} -- un-landed.
//    5  Camera::BehaviourIceAnim::ClearBaseFirstFrameGate, Camera::EnsureEffectIsPlaying,
//       SharedCameraContainer::{GetGameplayExternal,
//       GetSelectedGameplayCamera}, and CgsDev::StrStreamBase's vector-deleting destructor.
//
// All three siblings together: 81 referenced / 33 provided / 11 CRT / 37 unresolved.
// DELETE-WHEN: the DirectorResourceManager shot-group member set + the two behaviours land.
//
// ⚠️ AND BEFORE MOUNTING, fix the ShotReference decode. Behaviours/BrnBehaviourIceAnim.h
// typedefs `ShotReference` to Attrib::Gen::iceanim, but SetParameters is handed what is really
// the raw Attrib::RefSpec ShotList element. The console wraps that RefSpec in a TEMPORARY
// iceanim and reads the temporary's resolved LAYOUT block at +0xC; the committed C++ calls
// GetAnimGuid() straight on the RefSpec, which reads RefSpec+4 as if it were mpAttributeData.
// Latent only because this TU is unmounted. Full write-up at Attrib::Gen::iceanim::GetAnimGuid
// in AttribSys/Generated/classes/iceanim.h.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    // DWARF BrnArbStateCarSelect.h:168..:180 (class statics); ARTIST keeps the five in .data at 0x82CDA4E4..0x82CDA4F4.
    f32 ArbStateCarSelect::KF_MAX_EARLY_OUT_OF_TRANSITION_CAM_SECS = 3.0f;      // 0x82CDA4E4
    f32 ArbStateCarSelect::KF_TIME_BEFORE_ROTATE_ABOUT_CAR_SECS    = 1.0f;      // 0x82CDA4E8
    f32 ArbStateCarSelect::KF_CAR_STILLNESS_THRESHOLD              = 0.1f;      // 0x82CDA4EC
    f32 ArbStateCarSelect::KF_IMPACT_THRESHOLD                     = 1000.0f;   // 0x82CDA4F0
    f32 ArbStateCarSelect::KF_IMPACT_AMOUNT                        = 0.5f;      // 0x82CDA4F4

    namespace
    {
        // The two trailing selectors the NewBehaviour<TBehaviour> allocation request carries.
        // The state-machine behaviours are allocated with (0, 2), the car-unlock cam with
        // (0, 1) (X360 li r6,0 and li r7,2 / li r7,1).
        void* const KP_NEW_BEHAVIOUR_OWNER          = 0;
        const s32   KI_NEW_BEHAVIOUR_REF_LIMIT_STATE  = 2;
        const s32   KI_NEW_BEHAVIOUR_REF_LIMIT_UNLOCK = 1;

        // The junkyard shot group must carry at least this many ICE movies
        // (BrnArbStateCarSelect.cpp:111 / :140 assert "Not enough ice movies in junk yard
        // shot group"): shots 0..4 == the two intro movies, the two browse movies and the outro.
        const u32 KU_MIN_JUNKYARD_SHOTS = 5u;

        // The junkyard ShotList slots (the indices Prepare resolves).
        const u32 KU_JUNKYARD_SHOT_INTRO_NO_NEW_CARS = 0u;
        const u32 KU_JUNKYARD_SHOT_LEFT_TO_RIGHT     = 1u;
        const u32 KU_JUNKYARD_SHOT_RIGHT_TO_LEFT     = 2u;
        const u32 KU_JUNKYARD_SHOT_INTRO_NEW_CARS    = 3u;
        const u32 KU_JUNKYARD_SHOT_OUTRO             = 4u;

        // The interpolation the state runs onto / off the look-around-car camera
        // (InterpolaterHelper::Prepare's method / mapping selectors and its two durations).
        const s32 KI_INTERPOLATION_METHOD  = 1;
        const s32 KI_INTERPOLATION_MAPPING = 3;

#define CGS_ARTIST_FILE \
            "..\\..\\..\\GameSource\\Director/Arbitrator/States/BrnArbStateCarSelect.cpp"

        // The ShotList element accessor every junkyard / intro shot resolve goes through
        // (Attrib::Instance::GetAttributePointer(group, 0x15246B49, index), falling back to
        // Attrib::DefaultDataArea(0x18) when the element is absent -- the generated shotgroup
        // accessor already carries exactly that fallback).
        // (ShotReference is `const Attrib::RefSpec` since 2026-08-01, so the element no
        // longer has to be laundered through a const_cast to be handed back.)
        Camera::BehaviourIceAnim::ShotReference* GetShot(const Attrib::Gen::shotgroup& lrGroup,
                                                        u32 luIndex)
        {
            return static_cast<Camera::BehaviourIceAnim::ShotReference*>(
                lrGroup.GetShotListElement(luIndex));
        }
    }

    // ------------------------------------------------------------------------
    // InterpolaterHelper::Prepare @0x82266200
    //
    // Store the method/mapping into the helper's own parameter block, allocate the
    // interpolator behaviour through the manager (owned by the parent arbitrator state),
    // hand the behaviour those parameters, then set it running between the two helper slots
    // over the requested duration.
    // ------------------------------------------------------------------------
    void InterpolaterHelper::Prepare(f32 lfDuration,
                                     Camera::BehaviourHelperIndex lFromBehaviourHelperIndex,
                                     Camera::BehaviourHelperIndex lToBehaviourHelperIndex,
                                     Camera::BehaviourManager* lpBehaviourController,
                                     s32 leInterpolationMethod,
                                     s32 leInterpolationMapping)
    {
        // (The two selectors arrive as the raw ints the console passes in r8/r9; the params
        // record now carries them as the real BehaviourInterpolate enums -- see the ODR
        // reconcile note in Behaviours/BrnBehaviourInterpolate.h.)
        mInterpolaterParams.meInterpolationMethod =                            // helper +0x1C
            static_cast<Camera::BehaviourInterpolate::EInterpolationMethod>(leInterpolationMethod);
        mInterpolaterParams.meInterpolationMapping =                           // helper +0x20
            static_cast<Camera::BehaviourInterpolate::EInterpolationMapping>(leInterpolationMapping);

        lpBehaviourController->NewBehaviour<Camera::BehaviourInterpolate>(
            mInterpolater,
            const_cast<ArbitratorState*>(mpArbStateParent),
            0,
            1);

        // The X360 inlines BehaviourInterpolate::SetParameters here (the params pointer + the
        // parameters' debug name into the behaviour's own base slot); the handle's IsAllocated() assert
        // (BrnBehaviourManager.h:589, ARTIST 0x82266260 / 0x822662A4) is BehaviourHandle::Get's own.
        mInterpolater.Get()->SetParameters(&mInterpolaterParams);

        // The combined overload (DWARF BrnBehaviourInterpolate.h:238): blend the FROM helper's camera into
        // the TO helper's over lfDuration; ARTIST calls it out of line (0x822662DC).
        mInterpolater.Get()->Setup(lfDuration, lFromBehaviourHelperIndex, lToBehaviourHelperIndex,
                                   lpBehaviourController);
    }

    // ------------------------------------------------------------------------
    // Construct @0x8225AFB8
    // ------------------------------------------------------------------------
    void ArbStateCarSelect::Construct()
    {
        ArbitratorState::Construct();

        mTransitionCam.Construct();
        mCarUnlockCam.Construct();
        mIntroNoNewCars.Construct();
        mIntroNewCars.Construct();
        mGameIntro.Construct();

        mToCarSelectInterpolater.Construct(this);
        mToGameplayInterpolater.Construct(this);
        mFromGameplayInterpolater.Construct(this);

        mLookAroundCarCam.Construct();
        mImpactEffect.Construct();
        mIdleCam.Construct();

        mbWaitingToLookAtOriginalSelection     = false;
        mfTimeWaitingToLookAtOriginalSelection = 0.0f;
        muRivalUnlockMovie                     = 0u;
        muCarUnlockMovie                       = 0u;
        mbFadingOutCarUnlockMovie              = false;

        meState = E_STATE_INACTIVE;
    }

    // ------------------------------------------------------------------------
    // GetName @0x821F6490
    // ------------------------------------------------------------------------
    const char* ArbStateCarSelect::GetName() const
    {
        return "ArbStateCarSelect";
    }

    // ------------------------------------------------------------------------
    // Release @0x82236050
    //
    // Hand every camera behaviour the state still holds back to the manager and drop to
    // INACTIVE. The console, store for store:
    //     0x82236068  stw 0, 0x2D4(this)          meState = E_STATE_INACTIVE -- FIRST
    //     then nine inlined BehaviourHandle::Release bodies (`lbz` the allocated byte; if set,
    //     UnSetBehaviourUsedByHandle(handle.mpManager, handle key), clear pool / manager /
    //     behaviour, clear the byte), in this order:
    //         +0x180 mTransitionCam            +0x20C mToCarSelectInterpolater
    //         +0x25C mFromGameplayInterpolater +0x234 mToGameplayInterpolater
    //         +0x1A8 mIntroNoNewCars           +0x1BC mIntroNewCars
    //         +0x1F8 mLookAroundCarCam         +0x1E4 mIdleCam
    //         +0x1D0 mGameIntro
    //     0x822361D4  mr r4,this; lwz r3,0x18(info)   CheckNoBehavioursAreAllocatedByState(this)
    //     li r3,1                                      return true
    // mCarUnlockCam (+0x194) is the one handle it does NOT touch: Update's CAR_UNLOCK arm hands
    // it back itself.
    //
    // ⛔ THIS OVERRIDE WAS MISSING (restored 2026-09-27, owner's list L1 CAMPOOL). The old
    // banner read the function's absence from the export set as "no override", so the
    // CHANGING_TO_ROAMING hand-off's virtual Release dispatched to ArbitratorState::Release
    // (`return true`) and every junkyard exit LEFT the car-select's behaviours allocated: in all
    // three of the owner's crash dumps ArbStateCarSelect still owns two IceAnim takes (two of
    // the eight LARGE behaviour slots), the look-around-car RotateAboutVehicle and an
    // interpolator, in free roam. The DecFIGS DWARF declares this override
    // (`virtual bool Release(ArbStateSharedInfo&)`, defined at BrnArbStateCarSelect.cpp:1017)
    // and ARTIST has its body; it was a hole in the export set, not in the class.
    // ------------------------------------------------------------------------
    bool ArbStateCarSelect::Release(ArbStateSharedInfo& lSharedInfo)
    {
        meState = E_STATE_INACTIVE;

        mTransitionCam.Release();
        mToCarSelectInterpolater.Release();
        mFromGameplayInterpolater.Release();
        mToGameplayInterpolater.Release();
        mIntroNoNewCars.Release();
        mIntroNewCars.Release();
        mLookAroundCarCam.Release();
        mIdleCam.Release();
        mGameIntro.Release();

        lSharedInfo.mpBehaviourManager->CheckNoBehavioursAreAllocatedByState(this);
        return true;
    }

    // ------------------------------------------------------------------------
    // SetupJunkyardShotgroup @0x821F64A0
    //
    // Pick the junkyard nearest the player car out of the five staged pairs, latch that
    // junkyard's RIVAL-UNLOCK group into mpRivalUnlockShotGroup, and return its plain
    // car-select group. The X360 builds the five {position, carSelectShots, rivalUnlockShots}
    // records on the stack, then walks them keeping the smallest squared distance (the
    // vmsum3fp128 dot of the position delta).
    // ------------------------------------------------------------------------
    const Attrib::Gen::shotgroup*
    ArbStateCarSelect::SetupJunkyardShotgroup(ArbStateSharedInfo& lSharedInfo)
    {
        // DWARF BrnArbStateCarSelect.cpp:1060..:1064 (the function-local record), :1068 luJYArraySize,
        // :1069 laJunkyard, :1108 luLoop, :1109 luNearest, :1110 lPlayerPos. The five records are staged on
        // the stack (ARTIST 0x821F6510..0x821F6680): the two shot-group pointers (+0x00/+0x04), the position
        // (+0x10, from the pool floats 0x82003F70..0x82003FA8) and a zeroed distance (+0x20).
        struct Junkyard
        {
            const Attrib::Gen::shotgroup* mpShotGroup;
            const Attrib::Gen::shotgroup* mpRivalUnlockShotGroup;
            const rw::math::vpu::Vector3  mPos;
            VecFloat                      mDistance;
        };

        u32      luJYArraySize = 5;   // DWARF :1068 uint32_t (not const)
        Junkyard laJunkyard[5] =
        {
            { &lSharedInfo.mpDirectorResourceManager->GetCarSelect_MotorCity(),
              &lSharedInfo.mpDirectorResourceManager->GetCarSelect_MotorCity_RivalUnlock(),
              rw::math::vpu::Vector3(2978.0f /* 0x82003FA8 */, -2.7f /* 0x82003FA4 */, -2014.4f /* 0x82003F9C */),
              rw::math::vpu::GetVecFloat_Zero() },     // Motor City
            { &lSharedInfo.mpDirectorResourceManager->GetCarSelect_WestAcres(),
              &lSharedInfo.mpDirectorResourceManager->GetCarSelect_WestAcres_RivalUnlock(),
              rw::math::vpu::Vector3(1316.8f /* 0x82003F98 */, 14.5f /* 0x82003F94 */, -464.5f /* 0x82003F90 */),
              rw::math::vpu::GetVecFloat_Zero() },      // West Acres
            { &lSharedInfo.mpDirectorResourceManager->GetCarSelect_SouthBay(),
              &lSharedInfo.mpDirectorResourceManager->GetCarSelect_SouthBay_RivalUnlock(),
              rw::math::vpu::Vector3(-356.9f /* 0x82003F8C */, 10.1f /* 0x82003F88 */, 903.2f /* 0x82003F84 */),
              rw::math::vpu::GetVecFloat_Zero() },       // South Bay
            { &lSharedInfo.mpDirectorResourceManager->GetCarSelect_Heartbreak(),
              &lSharedInfo.mpDirectorResourceManager->GetCarSelect_Heartbreak_RivalUnlock(),
              rw::math::vpu::Vector3(-1046.2f /* 0x82003F80 */, 113.0f /* 0x82003F7C */, -1785.5f /* 0x82003F78 */),
              rw::math::vpu::GetVecFloat_Zero() },   // Heartbreak Hills
            { &lSharedInfo.mpDirectorResourceManager->GetCarSelect_LowerPeaks(),
              &lSharedInfo.mpDirectorResourceManager->GetCarSelect_LowerPeaks_RivalUnlock(),
              rw::math::vpu::Vector3(-2239.6f /* 0x82003F74 */, 102.1f /* 0x82003FA0 */, 438.9f /* 0x82003F70 */),
              rw::math::vpu::GetVecFloat_Zero() }     // Lower Peaks
        };

        // The player car's world position -- the transform's translation row (ARTIST 0x821F64D8
        // `lvx128 v13, playerCarTransform, 0x30`).
        rw::math::vpu::Vector3 lPlayerPos = lSharedInfo.mpPlayerCarTransform->Pos();

        u32 luNearest = 0;
        for (u32 luLoop = 0; luLoop < luJYArraySize; ++luLoop)
        {
            laJunkyard[luLoop].mDistance = rw::math::vpu::MagnitudeSquared(laJunkyard[luLoop].mPos - lPlayerPos);
            if (laJunkyard[luLoop].mDistance < laJunkyard[luNearest].mDistance)
            {
                luNearest = luLoop;
            }
        }

        mpRivalUnlockShotGroup = laJunkyard[luNearest].mpRivalUnlockShotGroup;
        return laJunkyard[luNearest].mpShotGroup;
    }

    // ------------------------------------------------------------------------
    // Prepare @0x8226EFA0
    //
    // Idempotent (returns immediately once the state machine has left INACTIVE). On the
    // first pass it resolves the nearest junkyard's shot group, binds the seven shot
    // references, and allocates the transition / intro / look-around-car behaviours. The
    // tail seeds the state's camera: from the shared gameplay camera while the transition
    // behaviour is still queued for its first Prepare, else from the behaviour's own
    // produced camera. Always reports "prepared".
    // ------------------------------------------------------------------------
    bool ArbStateCarSelect::Prepare(ArbStateSharedInfo& lSharedInfo)
    {
        if (meState != E_STATE_INACTIVE)
            return true;

        const bool lbTransitionCamAllocated = mTransitionCam.IsAllocated();
        meState = E_STATE_PREPARING;

        if (!lbTransitionCamAllocated)
        {
            const Attrib::Gen::shotgroup& lrJunkyardShots = *SetupJunkyardShotgroup(lSharedInfo);
            CGS_ASSERT_AT(lrJunkyardShots.Num_ShotList() >= KU_MIN_JUNKYARD_SHOTS,
                          "Not enough ice movies in junk yard shot group", CGS_ARTIST_FILE, 111);

            mpShotIntroNoNewCars = GetShot(lrJunkyardShots, KU_JUNKYARD_SHOT_INTRO_NO_NEW_CARS);
            mpLeftToRight        = GetShot(lrJunkyardShots, KU_JUNKYARD_SHOT_LEFT_TO_RIGHT);
            mpRightToLeft        = GetShot(lrJunkyardShots, KU_JUNKYARD_SHOT_RIGHT_TO_LEFT);

            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                mTransitionCam, this, KP_NEW_BEHAVIOUR_OWNER, KI_NEW_BEHAVIOUR_REF_LIMIT_STATE);
            mTransitionCam.Get()->ClearBaseFirstFrameGate();

            CGS_ASSERT_STREAM_AT(lSharedInfo.mpGameState->miJunkyardPosIndex >= 0 &&
                                     lSharedInfo.mpGameState->miJunkyardPosIndex <= 2,
                                 "Invalid junkyard pos: " << lSharedInfo.mpGameState->miJunkyardPosIndex,
                                 CGS_ARTIST_FILE, 119);

            // The junkyard opens on the right-to-left browse movie.
            mTransitionCam.Get()->SetParameters(mpRightToLeft);
            mbIsLeft = true;
        }

        mpIdle = GetShot(lSharedInfo.mpDirectorResourceManager->GetCarSelect_Idle(), 0u);

        if (!mIntroNoNewCars.IsAllocated())
        {
            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                mIntroNoNewCars, this, KP_NEW_BEHAVIOUR_OWNER, KI_NEW_BEHAVIOUR_REF_LIMIT_STATE);
            mIntroNoNewCars.Get()->ClearBaseFirstFrameGate();
            mIntroNoNewCars.Get()->SetParameters(mpShotIntroNoNewCars);
        }

        if (!mIntroNewCars.IsAllocated())
        {
            const Attrib::Gen::shotgroup& lrJunkyardShots = *SetupJunkyardShotgroup(lSharedInfo);
            CGS_ASSERT_AT(lrJunkyardShots.Num_ShotList() >= KU_MIN_JUNKYARD_SHOTS,
                          "Not enough ice movies in junk yard shot group", CGS_ARTIST_FILE, 140);

            mpIntroNewCarsShot = GetShot(lrJunkyardShots, KU_JUNKYARD_SHOT_INTRO_NEW_CARS);
            mpOutroShot        = GetShot(lrJunkyardShots, KU_JUNKYARD_SHOT_OUTRO);
            mpWaitForAudioShot = GetShot(lSharedInfo.mpDirectorResourceManager->GetCarSelect_Outro(), 0u);

            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                mIntroNewCars, this, KP_NEW_BEHAVIOUR_OWNER, KI_NEW_BEHAVIOUR_REF_LIMIT_STATE);
            mIntroNewCars.Get()->ClearBaseFirstFrameGate();
            mIntroNewCars.Get()->SetParameters(mpIntroNewCarsShot);
        }

        if (!mLookAroundCarCam.IsAllocated())
        {
            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourRotateAboutVehicle>(
                mLookAroundCarCam, this, KP_NEW_BEHAVIOUR_OWNER, KI_NEW_BEHAVIOUR_REF_LIMIT_STATE);
            mLookAroundCarCam.Get()->SetParameters(
                &lSharedInfo.mpNamedParameters->GetLookAroundCarCamParameters());
        }

        if (!mTransitionCam.IsBehaviourWaitingToPrepare())
        {
            GetNonConstCamera() = mTransitionCam.GetCamera();
            return true;
        }

        // Still queued: hold the live gameplay camera and drop its "follow" bit.
        GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
        GetNonConstCamera().GetState().ClearFlag(Camera::CameraState::E_FLAG_VALID);
        return true;
    }

    // ------------------------------------------------------------------------
    // StartCarUnlockCam @0x8226F398
    //
    // Start the car-unlock ICE movie on mCarUnlockCam. The X360 has three sources:
    //   * a RIVAL unlock -> the nearest junkyard's rival-unlock shot group, cycling
    //     muRivalUnlockMovie through its ShotList;
    //   * else the unlocked car's OWN burnoutcarasset movie, when the asset declares one;
    //   * else the shared mCarUnlock shot group, cycling muCarUnlockMovie.
    // ------------------------------------------------------------------------
    void ArbStateCarSelect::StartCarUnlockCam(ArbStateSharedInfo& lSharedInfo)
    {
        if (lSharedInfo.mpGameState->mbIsRivalUnlock)
        {
            const Attrib::RefSpec* lpUnlockShot = &mpRivalUnlockShotGroup->ShotList(muRivalUnlockMovie);

            lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
                mCarUnlockCam, this, KP_NEW_BEHAVIOUR_OWNER, KI_NEW_BEHAVIOUR_REF_LIMIT_UNLOCK);
            mCarUnlockCam.Get()->SetCollisionPolicyCanFail(false);
            mCarUnlockCam.Get()->SetParameters(lpUnlockShot);

            muRivalUnlockMovie = Camera::Utils::Cycle(muRivalUnlockMovie, 1u,
                                                     mpRivalUnlockShotGroup->Num_ShotList(), 1u);
            mbSafeToBeAttachedToCar      = false;
            mbFadingOutCarUnlockMovie    = false;
            mbWaitingForCarToSpawn       = true;
            mbWaitingForCarToTouchGround = true;
        }
        else
        {
        // The unlocked car's own unlock movie (ARTIST 0x8226F494..0x8226F574): the car's burnoutcarasset, built over the
        // GetVehicleInfoRef result with a null owner, names its CarUnlockShot RefSpec; a set RefSpec must be an iceanim
        // (the assert, ARTIST line 0xD8 = 216) and is played as it is, otherwise the shared car-unlock shot group's
        // next shot is. The asset temporary dies at the end of the declaration (`Instance::~Instance` at 0x8226F4C4).
        const Attrib::RefSpec lCarRef =
            lSharedInfo.mpDirectorResourceManager->GetVehicleInfoRef(lSharedInfo.mpGameState->mUnlockedVehicleType);
        const Attrib::RefSpec* lpUnlockShot = &Attrib::Gen::burnoutcarasset(lCarRef, 0).CarUnlockShot();
        if (lpUnlockShot->GetCollectionKey() == 0)
        {
            lpUnlockShot = &lSharedInfo.mpDirectorResourceManager->GetCarUnlock().ShotList(muCarUnlockMovie);
            muCarUnlockMovie = Camera::Utils::Cycle(muCarUnlockMovie, 0u,
                                                    lSharedInfo.mpDirectorResourceManager->GetCarUnlock().Num_ShotList(), 1u);
        }
        else
        {
            CGS_ASSERT_AT(lpUnlockShot->GetClassKey() == Attrib::Gen::iceanim::ClassKey(),
                          "lpUnlockShot->GetClassKey()==Attrib::Gen::iceanim::ClassKey()",
                          CGS_ARTIST_FILE, 216);
        }

        lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(
            mCarUnlockCam, this, KP_NEW_BEHAVIOUR_OWNER, KI_NEW_BEHAVIOUR_REF_LIMIT_UNLOCK);
        mCarUnlockCam.Get()->SetCollisionPolicyCanFail(false);
        mCarUnlockCam.Get()->SetParameters(lpUnlockShot);
        }
    }


    // ------------------------------------------------------------------------
    // Update @0x8226F5D0 (DWARF BrnArbStateCarSelect.cpp:228) -- the junkyard camera and the new-profile fly-by.
    // ------------------------------------------------------------------------
    void ArbStateCarSelect::Update(ArbStateSharedInfo& lSharedInfo)
    {
        const f32 kfToGameplayInterpolationTime = 1.0f;   // 0x82001C98, DWARF :232

        GetNonConstCamera().GetState().ClearFlag(Camera::CameraState::E_FLAG_JY_FLASH);

        bool lbCarJustCameToRest =
            lSharedInfo.mpPlayerTracker->GetImplicitAcceleration().GetY() > rw::math::vpu::GetVecFloat_Zero() &&
            rw::math::vpu::Abs(lSharedInfo.mpPlayerCar->mRaceCarState.mLinearVelocity.GetY()) < KF_CAR_STILLNESS_THRESHOLD;

        static f32 sfImpactAmount = 0.5f;   // 0x82CDADA8, DWARF :239

        // The dropped car's first wheel contact shakes the camera.
        if (mbWaitingForCarToTouchGround &&
            (lSharedInfo.mpPlayerCar->mRaceCarState.maWheels[0].mRoadContact.mbIsOnGround ||
             lSharedInfo.mpPlayerCar->mRaceCarState.maWheels[1].mRoadContact.mbIsOnGround ||
             lSharedInfo.mpPlayerCar->mRaceCarState.maWheels[2].mRoadContact.mbIsOnGround ||
             lSharedInfo.mpPlayerCar->mRaceCarState.maWheels[3].mRoadContact.mbIsOnGround))
        {
            mImpactEffect.RegisterImpact(sfImpactAmount);
            mbWaitingForCarToTouchGround = false;
        }

        if (lbCarJustCameToRest && !mbWaitingForCarToSpawn)
        {
            mbSafeToBeAttachedToCar = true;
        }

        if (lSharedInfo.mpGameState->mbJunkyardPlayerRespawnedThisFrame)
        {
            mbSafeToBeAttachedToCar = false;
            mbWaitingForCarToSpawn  = false;

            if (!lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                mbWaitingForCarToTouchGround = true;
            }
        }

        switch (meState)
        {
        case E_STATE_INACTIVE:
            return;   // ARTIST's table entry 0 is the function's exit (0x82270ED8)

        case E_STATE_PREPARING:
            if (Prepare(lSharedInfo) &&
                !mTransitionCam.IsBehaviourWaitingToPrepare() &&
                !mIntroNewCars.IsBehaviourWaitingToPrepare() &&
                !mLookAroundCarCam.IsBehaviourWaitingToPrepare())
            {
                mTransitionCam.Get()->SetControllerParametricTime0To1(1.0f);

                mfTimeBeforeFadeInAfterLiveryChange = 0.0f;
                mbIsFirstCarSelect                  = false;
                mbHasCarsToUnlock                   = false;
                mbSafeToBeAttachedToCar             = true;
                mbWaitingForCarToTouchGround        = false;
                mbWaitingForCarToSpawn              = false;
                mImpactEffect.Construct();

                if (lSharedInfo.mpGameState->mbNewProfileIntroActive)
                {
                    // The new-profile fly-by: shot 0 loops behind the GUI intro.
                    const Attrib::Gen::shotgroup* lpShotGroup = &lSharedInfo.mpDirectorResourceManager->GetGameIntro();
                    CGS_ASSERT_AT(lpShotGroup->Num_ShotList() >= 1, "Not enough ice movies in game intro group", CGS_ARTIST_FILE, 299);
                    Camera::Camera::ShotReference* lpShotGameIntro = &lpShotGroup->ShotList(0);

                    lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mGameIntro, this, 0, 2);
                    mGameIntro.Get()->SetCollisionPolicyCanFail(false);
                    mGameIntro.Get()->SetParameters(lpShotGameIntro);
                    mGameIntro.Get()->SetTakeLooping(true);

                    mToCarSelectInterpolater.Release();
                    mToGameplayInterpolater.Release();
                    mIntroNoNewCars.Release();
                    mIntroNewCars.Release();
                    mbIsFirstCarSelect = true;

                    // The three-part form needs exactly three shots.
                    if (lpShotGroup->Num_ShotList() == 3)
                    {
                        meState = E_STATE_GAME_INTRO_PART_ONE;
                    }
                    else
                    {
                        meState = E_STATE_GAME_INTRO_PART_THREE;
                    }
                    break;
                }

                switch (lSharedInfo.mpGameState->meJunkyardState)
                {
                case GameState::E_JY_INTRO_UNLOCKING_CARS:
                    mbHasCarsToUnlock = true;
                    meState           = E_STATE_INTRO;
                    break;
                case GameState::E_JY_INTRO_NO_CARS:
                    meState = E_STATE_INTRO;
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unhandled state: " << static_cast<s32>(lSharedInfo.mpGameState->meJunkyardState),
                                       CGS_ARTIST_FILE, 348);
                case GameState::E_JY_CAR_SELECT:
                    meState = E_STATE_ACTIVE;
                    break;
                }
                mfTimeInState = 0.0f;
            }
            // ARTIST runs the intro arm on the same frame, prepared or not (0x8226F9F8 falls into 0x8226F9FC).

        case E_STATE_INTRO:
            if (mbHasCarsToUnlock)
            {
                GetNonConstCamera() = mIntroNewCars.GetCamera();
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_NEW_CAR_INTRO, true);
            }
            else
            {
                GetNonConstCamera() = mIntroNoNewCars.GetCamera();
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);
            }
            mLookAroundCarCam.Get()->BecomeSimilarTo(GetNonConstCamera(), *lSharedInfo.mpAllVehicleData);

            CGS_ASSERT_AT(!lSharedInfo.mpGameState->mbGameIntroFlybyActive,
                          "!lSharedInfo.mpGameState->mbGameIntroFlybyActive", CGS_ARTIST_FILE, 381);

            if (lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_INTRO_NO_CARS &&
                lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_INTRO_UNLOCKING_CARS)
            {
                mfTimeInState = 0.0f;

                if (!mbHasCarsToUnlock && !mToGameplayInterpolater.IsPrepared())
                {
                    mToGameplayInterpolater.Prepare(kfToGameplayInterpolationTime, mIntroNoNewCars.GetBehaviourHelperIndex(),
                                                    mLookAroundCarCam.GetBehaviourHelperIndex(), lSharedInfo.mpBehaviourManager,
                                                    KI_INTERPOLATION_METHOD, KI_INTERPOLATION_MAPPING);
                }

                if (!mbHasCarsToUnlock && mToGameplayInterpolater.IsReady())
                {
                    GetNonConstCamera() = mToGameplayInterpolater.GetCamera();
                    GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);
                }

                if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_CAR_UNLOCK)
                {
                    CGS_ASSERT_AT(mbHasCarsToUnlock, "mbHasCarsToUnlock", CGS_ARTIST_FILE, 407);
                    mToCarSelectInterpolater.Release();
                    mToGameplayInterpolater.Release();
                    mIntroNewCars.Release();
                    meState = E_STATE_CAR_UNLOCK;
                    StartCarUnlockCam(lSharedInfo);
                }
                else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_INACTIVE)
                {
                    mToGameplayInterpolater.Release();
                    mIntroNewCars.Release();
                    mfTimeInState = 0.0f;
                    meState       = E_STATE_ACTIVE;
                }
                else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_CAR_SELECT &&
                         !mbHasCarsToUnlock && mToGameplayInterpolater.HasFinished())
                {
                    mToCarSelectInterpolater.Release();
                    mIntroNewCars.Release();
                    mfTimeInState = 0.0f;
                    meState       = E_STATE_ROTATE_ABOUT_CAR;
                }
                else
                {
                    CGS_ASSERT_STREAM_AT(lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_CAR_SELECT,
                                         "Unhandled state: " << static_cast<s32>(lSharedInfo.mpGameState->meJunkyardState),
                                         CGS_ARTIST_FILE, 435);
                }
            }
            break;

        case E_STATE_GAME_INTRO_PART_ONE:
            GetNonConstCamera() = mGameIntro.GetCamera();
            GetNonConstCamera().GetEffects().SetTimeOfDay(16.5f /* 0x8200CA28 */);

            if (lSharedInfo.mpGameState->mbGameIntroFlybyActive)
            {
                const Attrib::Gen::shotgroup* lpShotGroup = &lSharedInfo.mpDirectorResourceManager->GetGameIntro();
                CGS_ASSERT_AT(lpShotGroup->Num_ShotList() >= 2, "Not enough ice movies in game intro group", CGS_ARTIST_FILE, 451);
                Camera::Camera::ShotReference* lpShotGameIntro = &lpShotGroup->ShotList(1);
                mGameIntro.Get()->ChangeMovie(lpShotGameIntro, *lSharedInfo.mpDirectorResourceManager);
                mGameIntro.Get()->SetTakeLooping(false);
                meState = E_STATE_GAME_INTRO_PART_TWO;
            }
            break;

        case E_STATE_GAME_INTRO_PART_TWO:
            GetNonConstCamera() = mGameIntro.GetCamera();

            if (mGameIntro.Get()->HasFinishedOrFailed())
            {
                const Attrib::Gen::shotgroup* lpShotGroup = &lSharedInfo.mpDirectorResourceManager->GetGameIntro();
                CGS_ASSERT_AT(lpShotGroup->Num_ShotList() >= 2, "Not enough ice movies in game intro group", CGS_ARTIST_FILE, 469);
                Camera::Camera::ShotReference* lpShotGameIntro = &lpShotGroup->ShotList(2);
                mGameIntro.Get()->ChangeMovie(lpShotGameIntro, *lSharedInfo.mpDirectorResourceManager);
                mGameIntro.Get()->SetTakeLooping(false);
                meState = E_STATE_GAME_INTRO_PART_THREE;
            }
            break;

        case E_STATE_GAME_INTRO_PART_THREE:
            GetNonConstCamera() = mGameIntro.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);
            mLookAroundCarCam.Get()->BecomeSimilarTo(GetNonConstCamera(), *lSharedInfo.mpAllVehicleData);

            if (!lSharedInfo.mpGameState->mbGameIntroFlybyActive)
            {
                if (!mToGameplayInterpolater.IsPrepared())
                {
                    mToGameplayInterpolater.Prepare(kfToGameplayInterpolationTime, mGameIntro.GetBehaviourHelperIndex(),
                                                    mLookAroundCarCam.GetBehaviourHelperIndex(), lSharedInfo.mpBehaviourManager,
                                                    KI_INTERPOLATION_METHOD, KI_INTERPOLATION_MAPPING);
                }

                if (mToGameplayInterpolater.IsReady())
                {
                    GetNonConstCamera() = mToGameplayInterpolater.GetCamera();
                    GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);
                }

                if (mToGameplayInterpolater.HasFinished())
                {
                    mGameIntro.Release();
                    mfTimeInState = 0.0f;
                    meState       = E_STATE_ROTATE_ABOUT_CAR;
                }
            }
            break;

        case E_STATE_CAR_UNLOCK:
            GetNonConstCamera() = mCarUnlockCam.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);

            if (lSharedInfo.mpGameState->mbJunkyardCarUnlockTickedClosedThisFrame)
            {
                mbFadingOutCarUnlockMovie = true;
            }

            if (mbFadingOutCarUnlockMovie)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "FadeOutBlack_Junk", 1.0f);
            }

            if (lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_CAR_UNLOCK)
            {
                mImpactEffect.Construct();
                mbHasCarsToUnlock = false;
                mToGameplayInterpolater.Release();
                mCarUnlockCam.Release();
                mIntroNoNewCars.Get()->Rewind();
                mfTimeInState = 0.0f;
                meState       = E_STATE_INTRO;
            }
            else if (lSharedInfo.mpGameState->mbNewCarUnlockedThisFrame)
            {
                StartCarUnlockCam(lSharedInfo);
            }
            break;

        case E_STATE_ACTIVE:
            GetNonConstCamera() = mTransitionCam.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);

            if (lSharedInfo.mpGameState->mbJunkyardPosJustChanged)
            {
                if (mbIsLeft != lSharedInfo.mpGameState->mbJunkyardPosIsLeft)
                {
                    mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(lSharedInfo.mpGameState->mbJunkyardPosIsLeft), *lSharedInfo.mpDirectorResourceManager);
                }
                mbIsLeft      = lSharedInfo.mpGameState->mbJunkyardPosIsLeft;
                mfTimeInState = 0.0f;
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);
                mbWaitingForCarToSpawn       = true;
                mbWaitingForCarToTouchGround = false;
            }

            if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_WAITING_FOR_AUDIO)
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpWaitForAudioShot);
                mIntroNewCars.Get()->SetTakeLooping(false);
                meState = E_STATE_WAIT_FOR_AUDIO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_CAR_UNLOCK)
            {
                meState = E_STATE_CAR_UNLOCK;
                StartCarUnlockCam(lSharedInfo);
            }
            else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_INACTIVE)
            {
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpOutroShot);
                meState = E_STATE_OUTRO;
            }
            else if (lSharedInfo.mpGameState->mbJunkyardSelectionChangedMessageReceivedThisFrame && !lSharedInfo.mpGameState->mbJunkyardCarModActive &&
                     mTransitionCam.Get()->HasFinishedOrFailed())
            {
                mbIsLeft = !mbIsLeft;
                mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(mbIsLeft), *lSharedInfo.mpDirectorResourceManager);
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);

                mToGameplayInterpolater.Release();
                mfTimeInState                      = 0.0f;
                mbWaitingToLookAtOriginalSelection = false;
                mbWaitingForCarToSpawn             = true;
                meState = E_STATE_WAIT_FOR_CAR_DROP;
            }
            else if (mTransitionCam.Get()->GetTimeRemaining() < KF_MAX_EARLY_OUT_OF_TRANSITION_CAM_SECS &&
                     meState == E_STATE_ACTIVE &&
                     (mbSafeToBeAttachedToCar || lSharedInfo.mpGameState->mbJunkyardCarModActive))
            {
                mToGameplayInterpolater.Prepare(2.0f, mTransitionCam.GetBehaviourHelperIndex(),
                                                mLookAroundCarCam.GetBehaviourHelperIndex(), lSharedInfo.mpBehaviourManager,
                                                KI_INTERPOLATION_METHOD, KI_INTERPOLATION_MAPPING);
                mLookAroundCarCam.Get()->BecomeSimilarTo(mTransitionCam.GetCamera(), *lSharedInfo.mpAllVehicleData);
                mfTimeInState = 0.0f;
                meState       = E_STATE_ROTATE_ABOUT_CAR;
            }
            break;

        case E_STATE_ROTATE_ABOUT_CAR:
        {
            static f32 sfInactiveTime = 10.0f;   // 0x82CDADA4, DWARF :641

            GetNonConstCamera() = mToGameplayInterpolater.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);

            if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_INACTIVE)
            {
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpOutroShot);
                meState = E_STATE_OUTRO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_WAITING_FOR_AUDIO)
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpWaitForAudioShot);
                mIntroNewCars.Get()->SetTakeLooping(false);
                meState = E_STATE_WAIT_FOR_AUDIO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_CAR_SELECT)
            {
                mToGameplayInterpolater.Release();
                mfTimeInState = 0.0f;
                meState       = E_STATE_ACTIVE;
            }
            else if (lSharedInfo.mpGameState->mbJunkyardPosJustChanged && !lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                if (mbIsLeft != lSharedInfo.mpGameState->mbJunkyardPosIsLeft)
                {
                    mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(lSharedInfo.mpGameState->mbJunkyardPosIsLeft), *lSharedInfo.mpDirectorResourceManager);
                }
                mbIsLeft = lSharedInfo.mpGameState->mbJunkyardPosIsLeft;
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);
                mbSafeToBeAttachedToCar = false;
                mbWaitingForCarToSpawn  = true;

                mToGameplayInterpolater.Release();
                mfTimeInState = 0.0f;
                meState = E_STATE_ACTIVE;
            }
            else if (lSharedInfo.mpGameState->mbJunkyardSelectionChangedMessageReceivedThisFrame && !lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                mbIsLeft = !mbIsLeft;
                mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(mbIsLeft), *lSharedInfo.mpDirectorResourceManager);
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);

                mToGameplayInterpolater.Release();
                mfTimeInState                      = 0.0f;
                mbWaitingToLookAtOriginalSelection = false;
                mbWaitingForCarToSpawn             = true;
                mbWaitingForCarToTouchGround       = false;
                meState = E_STATE_WAIT_FOR_CAR_DROP;
            }
            else if (lSharedInfo.mpGameState->mfPadInactiveTime > sfInactiveTime && mfTimeInState > sfInactiveTime)
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIdleCam, this, 0, 2);
                mIdleCam.Get()->SetCollisionPolicyCanFail(false);
                mIdleCam.Get()->SetParameters(mpIdle);
                mIdleCam.Get()->SetTakeLooping(true);
                mfTimeInState = 0.0f;
                meState       = E_STATE_IDLE;
            }
            break;
        }

        case E_STATE_WAIT_FOR_CAR_DROP:
        {
            static f32 sfTimeToWaitToLookAtOriginalSelection = 2.0f;   // 0x82CDADA0, DWARF :727

            GetNonConstCamera() = mTransitionCam.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);

            if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_INACTIVE)
            {
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpOutroShot);
                meState = E_STATE_OUTRO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_WAITING_FOR_AUDIO)
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpWaitForAudioShot);
                mIntroNewCars.Get()->SetTakeLooping(false);
                meState = E_STATE_WAIT_FOR_AUDIO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_CAR_SELECT)
            {
                mToGameplayInterpolater.Release();
                mfTimeInState = 0.0f;
                meState       = E_STATE_ACTIVE;
            }
            else if (lSharedInfo.mpGameState->mbJunkyardPlayerRespawnedThisFrame)
            {
                if (mbIsLeft != lSharedInfo.mpGameState->mbJunkyardPosIsLeft)
                {
                    mbWaitingForCarToTouchGround = false;
                    if (!mbWaitingToLookAtOriginalSelection)
                    {
                        mbWaitingToLookAtOriginalSelection     = true;
                        mfTimeWaitingToLookAtOriginalSelection = 0.0f;
                    }
                }
                else
                {
                    mbSafeToBeAttachedToCar      = false;
                    mbWaitingForCarToTouchGround = true;
                    mbWaitingForCarToSpawn       = false;
                    mfTimeInState                = 0.0f;
                    meState                      = E_STATE_ACTIVE;
                }
            }
            else if (lSharedInfo.mpGameState->mbJunkyardSelectionChangedMessageReceivedThisFrame)
            {
                mbWaitingToLookAtOriginalSelection = false;
            }
            else if (mbWaitingToLookAtOriginalSelection &&
                     mfTimeWaitingToLookAtOriginalSelection >= sfTimeToWaitToLookAtOriginalSelection)
            {
                mbIsLeft = !mbIsLeft;
                mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(mbIsLeft), *lSharedInfo.mpDirectorResourceManager);
                mbWaitingForCarToSpawn       = false;
                mbSafeToBeAttachedToCar      = true;
                mbWaitingForCarToTouchGround = false;
                mfTimeInState                = 0.0f;
                meState                      = E_STATE_ACTIVE;
            }
            else if (mbWaitingToLookAtOriginalSelection)
            {
                mfTimeWaitingToLookAtOriginalSelection += lSharedInfo.mfTimestep;
            }
            break;
        }

        case E_STATE_IDLE:
            GetNonConstCamera() = mIdleCam.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);

            if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_INACTIVE)
            {
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpOutroShot);
                mIdleCam.Release();
                meState = E_STATE_OUTRO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_WAITING_FOR_AUDIO)
            {
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpWaitForAudioShot);
                mIntroNewCars.Get()->SetTakeLooping(false);
                mIdleCam.Release();
                meState = E_STATE_WAIT_FOR_AUDIO;
            }
            else if (lSharedInfo.mpGameState->meJunkyardState != GameState::E_JY_CAR_SELECT)
            {
                mToGameplayInterpolater.Release();
                mfTimeInState = 0.0f;
                mIdleCam.Release();
                meState = E_STATE_ACTIVE;
            }
            else if (lSharedInfo.mpGameState->mbJunkyardPosJustChanged && !lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                if (mbIsLeft != lSharedInfo.mpGameState->mbJunkyardPosIsLeft)
                {
                    mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(lSharedInfo.mpGameState->mbJunkyardPosIsLeft), *lSharedInfo.mpDirectorResourceManager);
                }
                mbIsLeft = lSharedInfo.mpGameState->mbJunkyardPosIsLeft;
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);
                mbSafeToBeAttachedToCar = false;
                mbWaitingForCarToSpawn  = true;

                mToGameplayInterpolater.Release();
                mfTimeInState = 0.0f;
                mIdleCam.Release();
                meState = E_STATE_ACTIVE;
            }
            else if (lSharedInfo.mpGameState->mbJunkyardSelectionChangedMessageReceivedThisFrame && !lSharedInfo.mpGameState->mbJunkyardCarModActive)
            {
                mbIsLeft = !mbIsLeft;
                mTransitionCam.Get()->ChangeMovie(GetTransitionMovie(mbIsLeft), *lSharedInfo.mpDirectorResourceManager);
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);

                mToGameplayInterpolater.Release();
                mfTimeInState                      = 0.0f;
                mbWaitingToLookAtOriginalSelection = false;
                mbWaitingForCarToSpawn             = true;
                mbWaitingForCarToTouchGround       = false;
                mIdleCam.Release();
                meState = E_STATE_WAIT_FOR_CAR_DROP;
            }
            else if (lSharedInfo.mpGameState->mfPadInactiveTime == 0.0f)
            {
                GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JY_FLASH, true);
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Junk_Car_Select", 1.0f);

                mToGameplayInterpolater.Prepare(2.0f, mTransitionCam.GetBehaviourHelperIndex(),
                                                mLookAroundCarCam.GetBehaviourHelperIndex(), lSharedInfo.mpBehaviourManager,
                                                KI_INTERPOLATION_METHOD, KI_INTERPOLATION_MAPPING);
                mLookAroundCarCam.Get()->BecomeSimilarTo(mTransitionCam.GetCamera(), *lSharedInfo.mpAllVehicleData);
                mIdleCam.Release();
                mfTimeInState = 0.0f;
                meState       = E_STATE_ROTATE_ABOUT_CAR;
            }
            break;

        case E_STATE_WAIT_FOR_AUDIO:
            GetNonConstCamera() = mIntroNewCars.GetCamera();
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_IN_JY_CAMERA, true);

            if (lSharedInfo.mpGameState->meJunkyardState == GameState::E_JY_INACTIVE)
            {
                lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
                lSharedInfo.mpBehaviourManager->NewBehaviour<Camera::BehaviourIceAnim>(mIntroNewCars, this, 0, 2);
                mIntroNewCars.Get()->SetCollisionPolicyCanFail(false);
                mIntroNewCars.Get()->SetParameters(mpOutroShot);

                GetNonConstCamera().GetState().ClearFlag(Camera::CameraState::E_FLAG_VALID);
                if (mbIsFirstCarSelect)
                {
                    GetNonConstCamera().GetEffects().SetTimeOfDay(12.5f /* 0x8200CA00 */);
                }
                meState = E_STATE_OUTRO;
            }
            break;

        case E_STATE_OUTRO:
            if (mbIsFirstCarSelect)
            {
                GetNonConstCamera().GetEffects().SetTimeOfDay(12.5f /* 0x8200CA00 */);
            }
            lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);
            GetNonConstCamera() = mIntroNewCars.GetCamera();

            if (mIntroNewCars.Get()->HasFinishedOrFailed())
            {
                mIntroNewCars.Release();
                mfTimeInState = 0.0f;
                meState       = E_STATE_CHANGING_TO_ROAMING;
            }
            break;

        case E_STATE_CHANGING_TO_ROAMING:
            GetNonConstCamera() = lSharedInfo.mpSharedCameraContainer->GetSelectedGameplayCamera();
            lSharedInfo.mpSharedCameraContainer->GetGameplayExternal().Get()->SnapToCar(true);

            if (lSharedInfo.mpStateContainer->mArbStateRoaming.Prepare(lSharedInfo))
            {
                lSharedInfo.mpStateContainer->ChangeToState(ArbitratorStateContainer::E_STATE_ROAMING);
                Release(lSharedInfo);
            }
            break;

        default:
            CGS_FAIL_AT("unhandled state", CGS_ARTIST_FILE, 965);
            break;
        }

        // The livery change fades out at once and back in once the new car stands there.
        if (lSharedInfo.mpGameState->mbJunkyardCarModActive && lSharedInfo.mpGameState->mbJunkyardPosJustChanged)
        {
            if (mfTimeBeforeFadeInAfterLiveryChange > 0.0f)
            {
                mfTimeBeforeFadeInAfterLiveryChange = 0.0f;
            }
            else
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Livery_In", 1.0f);
            }
        }

        if (lSharedInfo.mpGameState->mbJunkyardCarModActive && lSharedInfo.mpGameState->mbJunkyardPlayerRespawnedThisFrame)
        {
            mfTimeBeforeFadeInAfterLiveryChange = 0.5f;
        }

        if (mfTimeBeforeFadeInAfterLiveryChange > 0.0f)
        {
            mfTimeBeforeFadeInAfterLiveryChange -= lSharedInfo.mfTimestep;
            if (mfTimeBeforeFadeInAfterLiveryChange <= 0.0f)
            {
                Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "Livery_Out", 1.0f);
                mfTimeBeforeFadeInAfterLiveryChange = 0.0f;
            }
        }

        if (meState != E_STATE_INACTIVE)
        {
            Camera::Utils::CameraImpactEffect::Parameters lImpactParameters;
            lImpactParameters.Construct();
            mImpactEffect.Update(GetNonConstCamera(), lImpactParameters,
                                 *reinterpret_cast<CgsNumeric::Random*>(lSharedInfo.mpRandom), lSharedInfo.mfTimestep);
        }

        mfTimeInState += lSharedInfo.mfTimestep;
    }
}

#undef CGS_ARTIST_FILE
