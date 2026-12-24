#include "GameSource/Director/MomentController/Moments/BrnMomentPlayerStunt.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/MomentController/Moments/BrnMomentPlayerStunt.cpp"
#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"                      // MakeCGSId
#include "SDKs/Packages/ICE/ICEData.hpp"                                    // ICE::ICETakeData
#include "GameSource/Director/MomentController/BrnMomentSharedInfo.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                            // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                       // CgsCore::SPrintf
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"             // CgsResource::ID::HashString
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"   // Attrib::StringToKey
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"               // Camera::EnsureEffectIsPlaying / StopCurrentEffect

// BrnDirector::MomentPlayerStunt -- reconstructed from the console executable
// (home file BrnMomentPlayerStunt.cpp; member names verbatim from
// the declarations).
//
// Bodied here (6 ledger functions):
//   Construct   Update   Release
//   SetParameters   GetName   GetInstanceType

namespace BrnDirector
{

// The inlined base Moment::Construct, the handle clear,
// the parameter reset and the land-time zero.
void MomentPlayerStunt::Construct()
{
    Moment::Construct();   // inlined in the console build (state/type/inhibit/camera)
    mpParameters = 0;
    mIceCam.Construct();       // the console build zeroes the five handle fields inline
    mfLandTime = 0.0f;
}

// The inlined guarded handle Release, the gate clears,
// the searching head bit, back to SEARCHING. Returns true.
bool MomentPlayerStunt::Release()
{
    mIceCam.Release();
    SetConditionsNotMet();
    SetCanSwitchToMeNow(false);
    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
    SetState(E_STATE_INVALID_SEARCHING);
    return true;
}

// Adopt the tuning record (no type assert in the console build).
void MomentPlayerStunt::SetParameters(const Moment::Parameters* lpParameters)
{
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

const char* MomentPlayerStunt::GetName() const
{
    return "MomentPlayerStunt";
}

Moment::EType MomentPlayerStunt::GetInstanceType()
{
    return E_MOMENT_PLAYER_STUNT;
}

// The per-frame stunt state machine:
//   SEARCHING        the abort trio (dynamics +1098 / crash flag 39 / player
//                    493) or a clear stunt-active bit -> not met. Otherwise,
//                    once a take is staged (count > 0, the +1317 enable, the
//                    crash camera active): allocate the ICE cam on the staged
//                    "World_Signature_<index>" take (the stack shot reference),
//                    raise its collision policy, clear its base first-frame
//                    gate, latch the stunt's first-frame bit, and enter
//                    FOUND_PREPARING.
//   FOUND_PREPARING  failed -> Release (the virtual); not yet switchable
//                    hold (bit 20); else VALID (clearing the stopped-effect
//                    latch) and run the valid body this frame.
//   VALID            mirror the produced camera; force the 0.15 race-end
//                    effect; publish the stunt current flags (7/15 by the
//                    crash-stunt latch, 19, and the 2dFlash mirror on flag 20);
//                    play the 2dFlash on non-first frames / raise the
//                    Jump_Effect hook in a fresh stunt's first 0.1s; integrate
//                    the land timer while grounded; run the two-phase release
//                    (stop the effect one frame, release the next) when the rig
//                    releases, the car stays landed past 0.5s, the crash camera
//                    drops, or the abort trio fires (latching mbHasCrashed);
//                    and swap to the newly staged take mid-flight when the
//                    stunt chain continues (bits 1/0/5 of the stunt flags).
void MomentPlayerStunt::Update(f32 lfTimeStep, Camera::BehaviourManager& lBehaviourManager,
                               const MomentSharedInfo& lSharedInfo)
{
    switch (GetState())
    {
    case E_STATE_INVALID_SEARCHING:
    {
        bool lbPlayerIsCrashing =   // DWARF :76
            lSharedInfo.mpPlayerCar->mRaceCarState.mbCrashing
            || lSharedInfo.mpPlayerCrashInfo->mbHitWater
            || lSharedInfo.mpGameState->mShowTimeInfo.mbInIntro;
        bool lbFirstTimeStunt = (lSharedInfo.mpGameState->miThisFramesActionFlags & 2) > 0;   // :77
        bool lbRepeatedStunt  = (lSharedInfo.mpGameState->miThisFramesActionFlags & 1) > 0;   // :78

        if (!lbPlayerIsCrashing && (lbRepeatedStunt || lbFirstTimeStunt))
        {
            if (lSharedInfo.mpGameState->miActionRequestedCamera > 0
                && lSharedInfo.mbAllowStuntMoment
                && lSharedInfo.mpGameState->mbCanUseSlomo)
            {
                if (!IsInhibited())
                {
                    const ICE::ICETakeData* lpIceTake =   // :88
                        lSharedInfo.mpDirectorResourceManager->GetKeyAnim(
                            MakeCGSId(IceMovie::E_ICE_GROUP_WORLD_SIGNATURE, static_cast<u32>(lSharedInfo.mpGameState->miActionRequestedCamera)));
                    CGS_ASSERT_AT(lpIceTake != 0, "lpIceTake != NULL", CGS_ARTIST_FILE, 90);

                    const s32 kiMessageLength = 8;   // :94
                    char lacKeyString[kiMessageLength];
                    CgsCore::SPrintf(lacKeyString, kiMessageLength, "%i", lpIceTake->GetGuid());
                    Attrib::RefSpec lSignatureShot;   // :97
                    lSignatureShot = Attrib::RefSpec(Attrib::Gen::iceanim::ClassKey(), Attrib::StringToKey(lacKeyString));

                    lBehaviourManager.NewBehaviour<Camera::BehaviourIceAnim>(mIceCam, 0, this, 1);
                    mIceCam.Get()->SetParameters(
                        reinterpret_cast<Camera::BehaviourIceAnim::ShotReference*>(&lSignatureShot));
                    mIceCam.Get()->SetUseCollisionPolicy(true);
                    mIceCam.Get()->SetCollisionPolicyCanFail(false);

                    mbHasCrashed            = false;
                    mbFirstTimeForThisStunt = lbFirstTimeStunt;
                    mfTimeInState           = 0.0f;
                    mfLandTime              = 0.0f;
                    SetState(E_STATE_INVALID_FOUND_PREPARING);
                }
                else
                {
                    SetCanSwitchToMeNow(false);
                    GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_INHIBITED);
                }
            }
        }
        else
        {
            SetConditionsNotMet();
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_MOMENT_CONDITIONS_NOT_MET);
        }
        break;
    }

    case E_STATE_INVALID_FOUND_PREPARING:
        if (mIceCam.Get()->HasFailed())
        {
            Release();   // the live-vtable call (slot 4)
            break;
        }
        if (mIceCam.Get()->CanSwitchToMeNow())
        {
            SetState(E_STATE_VALID);
            mbStoppedEffect = false;
        }
        else
        {
            SetCanSwitchToMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTTO_WAITING_TO_CUT_TO_BEHAVIOUR);
            break;
        }
        // fall through: the VALID body runs the same frame

    case E_STATE_VALID:
    {
        SetCamera(mIceCam.GetCamera());
        GetNonConstCamera().GetEffects().SetShowBlackBars(true);   // CameraEffects::KF_BLACK_BAR_SIZE, 0x82CDA5E0

        if (mbIsCrashStunt)
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_CRASH_STUNT, true);
        else
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JUMP_CAMERA, true);

        const u32 luJumpPhoto = 575791u;   // DWARF :172; the requested post effect of the jump photo (0x82272854 / 0x82272860: 0x8C92F)
        if (GetNonConstCamera().GetEffects().muRequestedPostFxId == luJumpPhoto)
            GetNonConstCamera().GetState().SetFlag(Camera::CameraState::E_FLAG_JUMP_PHOTO, true);
        else
            GetNonConstCamera().GetState().ClearFlag(Camera::CameraState::E_FLAG_JUMP_PHOTO);

        if (!mbFirstTimeForThisStunt && GetNonConstCamera().GetEffects().muRequestedPostFxId == luJumpPhoto)
        {
            Camera::EnsureEffectIsPlaying(GetNonConstCamera(), *lSharedInfo.mpEffectInterface, "2dFlash", 1.0f);
        }

        if (mfTimeInState < 0.1f /* 0x82004014 */ && mbFirstTimeForThisStunt)
        {
            GetNonConstCamera().GetEffects().SetStartHookNameString("Jump_Effect", 1.0f);
            mbStoppedEffect = false;
        }

        // The land timer: integrate while grounded, reset while airborne.
        if (lSharedInfo.mpPlayerCar->mRaceCarState.mfTimeInAir == 0.0f)
            mfLandTime += lSharedInfo.mfTimestep;
        else
            mfLandTime = 0.0f;

        bool lbEndNormalStuntCamera =   // :204
            mIceCam.Get()->CanSwitchFromMeNow()
            || mfLandTime > 0.5f /* 0x82001DA0 */
            || !lSharedInfo.mpGameState->mbCanUseSlomo;
        bool lbEndCrashStuntCamera;   // :205; never read, neither build has code for it
        bool lbPlayerIsCrashing =   // :206
            lSharedInfo.mpPlayerCar->mRaceCarState.mbCrashing
            || lSharedInfo.mpPlayerCrashInfo->mbHitWater
            || lSharedInfo.mpGameState->mShowTimeInfo.mbInIntro;
        if (!mbHasCrashed && lbPlayerIsCrashing)
            mbHasCrashed = true;

        if (lbEndNormalStuntCamera || lbPlayerIsCrashing)
        {
            Camera::StopCurrentEffect(GetNonConstCamera(), *lSharedInfo.mpEffectInterface);
            if (mbStoppedEffect)
            {
                mIceCam.Release();
                SetState(E_STATE_INVALID_SEARCHING);
            }
            mbStoppedEffect = true;
        }
        else
        {
            SetCanSwitchFromMeNow(false);
            GetNonConstCamera().GetState().GetValidityAccount().SetFlag(Camera::ValidityAccount::E_NOCUTFROM_ICE_MOVIE_NOT_FINISHED);
        }

        // The mid-flight take swap: a stunt that starts, repeats or crashes this frame.
        bool lbFirstTimeStunt = (lSharedInfo.mpGameState->miThisFramesActionFlags & 2) > 0;      // :234
        bool lbRepeatedStunt  = (lSharedInfo.mpGameState->miThisFramesActionFlags & 1) > 0;      // :235
        bool lbCrashStunt     = (lSharedInfo.mpGameState->miThisFramesActionFlags & 0x20) > 0;   // :236
        if (lbFirstTimeStunt || lbRepeatedStunt || lbCrashStunt)
        {
            mbFirstTimeForThisStunt = lbFirstTimeStunt;
            if (lSharedInfo.mpGameState->miActionRequestedCamera > 0)
            {
                mIceCam.Release();

                const ICE::ICETakeData* lpIceTake =   // :246
                    lSharedInfo.mpDirectorResourceManager->GetKeyAnim(
                        MakeCGSId(IceMovie::E_ICE_GROUP_WORLD_SIGNATURE, static_cast<u32>(lSharedInfo.mpGameState->miActionRequestedCamera)));
                CGS_ASSERT_AT(lpIceTake != 0, "lpIceTake != NULL", CGS_ARTIST_FILE, 248);

                const s32 kiMessageLength = 8;   // :252
                char lacKeyString[kiMessageLength];
                CgsCore::SPrintf(lacKeyString, kiMessageLength, "%i", lpIceTake->GetGuid());
                Attrib::RefSpec lSignatureShot;   // :255; ARTIST builds it and never hands it to the behaviour
                lSignatureShot = Attrib::RefSpec(Attrib::Gen::iceanim::ClassKey(), Attrib::StringToKey(lacKeyString));

                // ARTIST resolves the handle it has just released (0x82272BB0, 0x82272BC0), as written here.
                mIceCam.Get()->SetUseCollisionPolicy(true);
                mIceCam.Get()->SetCollisionPolicyCanFail(false);
                mfTimeInState = 0.0f;
                SetState(E_STATE_VALID);
            }
        }

        mfTimeInState += lSharedInfo.mfTimestep;
        break;
    }

    default:
        CGS_FAIL_AT("unhandled case in switch", CGS_ARTIST_FILE, 275);   //  (non-gating)
        break;
    }
}

}

// ---- [FX-DIRECTOR 2026-09-24] the vtable one-liners the moment factory needs --------------------
// MomentController::NewMoment's AllocateVoid<MomentPlayerStunt> placement-constructs the moment, which emits its
// vftable, so every slot needs a body. Read off the console vftable off_820074AC (AllocateVoid<MomentPlayerStunt>
// @0x8222EA98 stores it at +0) and the ICF-folded slot bodies it points at:
//   slot 1 Prepare          0x821F7560  meState = E_STATE_INVALID_SEARCHING, return true (the shared
//                                       body the export names MomentBystanderSeesAction::Prepare)
//   slot 5 Destruct         0x8284CB38  `blr` (the one empty body all twelve moments share)
namespace BrnDirector
{
bool MomentPlayerStunt::Prepare(Camera::BehaviourManager& /*lrBehaviourController*/)
{
    SetState(E_STATE_INVALID_SEARCHING);   // li r10, 1 ; stw r10, 0x174(r3)
    return true;                           // li r3, 1
}

void MomentPlayerStunt::Destruct()
{
    // 0x8284CB38 is a lone `blr`: nothing to tear down.
}
}

#undef CGS_ARTIST_FILE
