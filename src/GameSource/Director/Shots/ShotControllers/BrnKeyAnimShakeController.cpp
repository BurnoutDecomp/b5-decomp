// ============================================================================
// GameSource/Director/Shots/ShotControllers/BrnKeyAnimShakeController.cpp
//
// BrnDirector::KeyAnimShakeController -- reconstructed from BURNOUT_X360_ARTIST.XEX,
// semantic parity (not byte-matching). See the header for why this class matters: it is the
// ONLY consumer of Camera::mEffects' shake request in the whole image.
//
// Bodied here (2 ledger functions):
//   KeyAnimShakeController::Construct @0x8223D240
//   KeyAnimShakeController::Update    @0x8223D488   -- BOTH arms, ICEANIM and PROCEDURAL
//
// The X360 source path its assert quotes is
// "..\..\..\GameSource\Director/Shots/ShotControllers/BrnKeyAnimShakeController.cpp", which
// is what puts this file here.
// ============================================================================

#include "GameSource/Director/Shots/ShotControllers/BrnKeyAnimShakeController.h"

#include "GameSource/Director/Shots/ShotControllers/BrnPerlinShakeController.h" // the PROCEDURAL arm's method 1
#include "GameSource/Director/Camera/Camera.h"                                  // Camera::Camera / CameraEffects / CameraState
#include "GameSource/Director/BrnDirectorResourceManager.h"                     // GetShakeAnimGroup / GetKeyAnimFromGuid
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"                   // Attrib::Gen::shotgroup
#include "GameSource/AttribSys/Generated/classes/proceduralshake.h"             // Attrib::Gen::proceduralshake
#include "GameSource/AttribSys/Generated/classes/iceanim.h"                     // Attrib::Gen::iceanim (the ICEANIM arm's shot record)
#include "SDKs/Packages/ICE/ICEData.hpp"                                        // ICE::ICETake / ICE::ICETakeData
#include "rw/math/vpu/types.h"                                                  // Vector3 / Quaternion / Matrix44Affine
#include "rw/math/vpu/vector3_operation.h"                                      // Magnitude, operator*(Vector3, VecFloat)
#include "rw/math/vpu/matrix44affine_operation.h"                               // Mult(Matrix44Affine, Matrix44Affine)
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                      // the opt-in witnesses

#include "SDKs/EATech/include/rw/math/vpu/scalar.h"                             // Sqrt(VecFloat)
#include "SDKs/Packages/ICE/ICEMath.hpp"                                        // ICE::ICEMath::SignedMod

namespace BrnDirector
{
// ----------------------------------------------------------------------------
// Construct @0x8223D240
//
// Store map, in the asm's own order:
//   stw   r4, 0x758(r3)                     mpDirectorResourceManager = the argument
//   stfs  0.0, 0x790(r3)                    mfShotRunningTime = 0
//   stfs  0.0, 0(r3) / 4 / 8 / 12           mProceduralShake.Construct()  (the four wobble words)
//   stb   0,   0x75C(r3)                    mu8ActiveShake    = 0
//   stfs  0.06 / 0.0 / 1.15 / 0.11 @0x10..  mProceduralShakeParams.Construct() (the seed
//                                           defaults -- the SAME four rodata literals nineteen
//                                           other shake-block seeds load, already committed as
//                                           CameraShake::Parameters::Construct)
//   the +0x760 block                        mRandom.Construct()     (default seed, ring slot 0
//                                           = 1.0f, seven refill draws, index += 1 & 7)
// Every one of those is an already-committed inline Construct on this build, so the body is
// the five named calls rather than a transcription of the flattened stores.
//
// NOTHING WRITES INSIDE mShakeTake. The console leaves the take at whatever the pool's
// placement-new left there until ::Update's first SetDataPointers; on the host the embedded
// ICE::ICETake's own default constructor (ICEDataICETake.cpp) runs first, which is strictly
// more defined than the console and is the same treatment the sibling
// CameraShakeICEController::Construct already documents for its identical member.
// ----------------------------------------------------------------------------
void KeyAnimShakeController::Construct(const DirectorResourceManager* lpDirectorResourceManager)
{
    mpDirectorResourceManager = lpDirectorResourceManager;
    mfShotRunningTime = 0.0f;
    mProceduralShake.Construct();
    mu8ActiveShake    = 0;
    mProceduralShakeParams.Construct();
    mRandom.Construct();
}

// ----------------------------------------------------------------------------
// Update @0x8223D488 (DWARF BrnKeyAnimShakeController.cpp:67, whose locals these are)
//
// The camera's requested shake: entry `type - 1` of the director's shake group. An iceanim entry plays the rotation and
// position keys of its take on top of the camera; a proceduralshake entry runs the Perlin shake (method 1) or the wobble.
// ----------------------------------------------------------------------------
void KeyAnimShakeController::Update(f32 lfTimeStep, Camera::Camera* lpCamera)
{
    using namespace rw::math::vpu;
    using rw::math::vpu::Vector3;          // BrnCommonTypes.h has global aliases of these two
    using rw::math::vpu::Matrix44Affine;

    u8 lu8ShakeType = lpCamera->GetEffects().GetShakeType();                            // :69
    if (lpCamera->GetEffects().GetShakeAmplitude() != 0.0f && lu8ShakeType != 0
        && lu8ShakeType <= mpDirectorResourceManager->GetShakeAnimGroup().Num_ShotList())   // :73
    {
        if (lpCamera->GetState().IsFlagSet(Camera::CameraState::E_FLAG_NEW_THIS_FRAME))     // :81
        {
            mfShotRunningTime = 0.0f;
        }
        else
        {
            mfShotRunningTime += lfTimeStep;
        }

        Attrib::RefSpec lShakeParams = mpDirectorResourceManager->GetShakeAnimGroup().ShotList(lu8ShakeType - 1);   // :91
        if (lShakeParams.GetClassKey() == Attrib::Gen::iceanim::ClassKey())             // :93
        {
            if (mu8ActiveShake != lu8ShakeType)
            {
                Attrib::Gen::iceanim lShakeAnim(lShakeParams, 0);                       // :98
                const ICE::ICETakeData* lpShakeTake = mpDirectorResourceManager->GetKeyAnimFromGuid(lShakeAnim.GetAnimGuid());
                mShakeTake.SetDataPointers(const_cast<ICE::ICETakeData*>(lpShakeTake), false);
            }

            s32 liFrame = (s32)(lpCamera->GetEffects().GetShakeFrequency() * mfShotRunningTime * 30.0f);   // :107, 0x82004F5C
            s32 liShakeKey = ICE::ICEMath::SignedMod(liFrame, mShakeTake.GetNumKeys(11));

            Vector3 lvRotation(mShakeTake.GetValueFloat(22, liShakeKey), mShakeTake.GetValueFloat(23, liShakeKey),
                               mShakeTake.GetValueFloat(24, liShakeKey));               // :111
            lvRotation *= lpCamera->GetEffects().GetShakeAmplitude();
            Quaternion lRotationQuat(lvRotation.X(), lvRotation.Y(), lvRotation.Z(), Sqrt(1.0f - Magnitude(lvRotation)));   // :117
            Matrix44Affine lShakeMatrix = Matrix44AffineFromQuaternion(lRotationQuat);

            Vector3 lvPosition(mShakeTake.GetValueFloat(25, liShakeKey), mShakeTake.GetValueFloat(26, liShakeKey),
                               mShakeTake.GetValueFloat(27, liShakeKey));               // :121
            lShakeMatrix.wAxis = lvPosition * lpCamera->GetEffects().GetShakeAmplitude();
            lpCamera->SetTransform(lShakeMatrix * lpCamera->GetTransform());
            lpCamera->ValidateTransformWithDebugInfo();
        }
        else if (lShakeParams.GetClassKey() == Attrib::Gen::proceduralshake::ClassKey())   // :132
        {
            Attrib::Gen::proceduralshake lProceduralShake(lShakeParams, 0);             // :134
            if (lProceduralShake.ShakeMethod() == 1)
            {
                PerlinShakeController::Update(lpCamera, mfShotRunningTime,
                                              lProceduralShake.RollScale(), lProceduralShake.PitchScale(), lProceduralShake.YawScale(),
                                              lProceduralShake.RollFrequency(), lProceduralShake.PitchFrequency(),
                                              lProceduralShake.YawFrequency());
            }
            else
            {
                mProceduralShake.Update(lpCamera->mTransform, mProceduralShakeParams, mRandom,
                                        lpCamera->GetEffects().GetShakeFrequency() * lfTimeStep,
                                        lpCamera->GetEffects().GetShakeAmplitude());
            }
        }
        else
        {
            CGS_FAIL_AT("Unsupported ShakeType found in ShakeGroup",
                        "..\\..\\..\\GameSource\\Director/Shots/ShotControllers/BrnKeyAnimShakeController.cpp", 151);
        }

        mu8ActiveShake = lu8ShakeType;                                                  // :155
    }
}
}
