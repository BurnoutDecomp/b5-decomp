// ============================================================================
// GameSource/Director/Camera/Utils/BrnCameraShakeICEController.cpp
//
// Compilation home for BrnDirector::Camera::Utils::CameraShakeICEController:
//   ::Construct @0x8223EBF0  (186 asm lines)  -- COMPLETE
//   ::Update    @0x8223EEC8  (~590 asm lines) -- HEAD + THE THREE GATES; the ICE take arm
//                                                is a documented, LOUD partial (see below)
// (::GetMatrix is a one-line accessor and lives inline in BrnCameraShake.h, which is where
//  both console builds put it -- it has no standalone symbol on either.)
//
// ⭐⭐ WHY THIS FILE EXISTS -- IT IS A LINK-CLOSURE SPLIT, exactly like the sibling
// BrnCameraShakeUpdate.cpp. The DWARF home of this class is BrnCameraShake.cpp, and that TU
// also carries the three `CameraShake::Parameters::Serialise<S>` explicit instantiations,
// whose DebugMenuSerialiser / TextFileWriteSerialiser / TextFileReadSerialiser bodies are all
// out-of-line in TUs that are not on the build list. Mounting the whole file would open three
// unresolved externals to close two. Same precedent as BrnCameraShakeUpdate.cpp and
// BrnCameraTweakerConstruct.cpp.
//
// ⚠️⚠️ WHY ::Construct IS NOT COSMETIC. Its real job is to set mMatrix to the IDENTITY.
// The pools placement-new every behaviour with `new (slot) T()`, so without it mMatrix is the
// ALL-ZERO matrix, and BehaviourGameplayExternal::Update multiplies GetMatrix()'s result into
// the camera transform. An all-zero matrix does not "do nothing" -- it ANNIHILATES the
// transform, collapsing the chase camera to the origin with an empty basis.
// BehaviourGameplayExternal::Prepare calls mBoostShake.Construct().
// ============================================================================

#include "GameSource/Director/Camera/Utils/BrnCameraShake.h"      // THE home for this class
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/AttribSys/Generated/classes/iceanim.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/quaternion_operation_platform_inline.h"   // SLerp(Quaternion)
#include "SDKs/Packages/ICE/ICEMath.hpp"                          // ICE::ICEMath::SignedMod
#include "GameSource/Director/BrnDirectorResourceManager.h"       // GetShakeAnimGroup() (+0x518)
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"     // Attrib::Gen::shotgroup::Num_ShotList
#include "GameShared/GameClasses/Numeric/CgsRandom.h"             // Random::Construct / ::RandomFloat

#include "rw/math/vpu/types.h"                                    // Matrix44Affine (complete)
#include "rw/math/fpu/scalar_operation.h"                         // Clamp -- the console's fsel pair

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{
    typedef rw::math::vpu::Vector3 Vector3;

// ============================================================================
// CameraShakeICEController::Construct @0x8223EBF0 (DWARF BrnCameraShake.cpp:203; the statement order is the PS3 line table's)
//
// The take (+0x60..+0x797) is not touched: it keeps the pool's zeroed storage until the first SetDataPointers.
// ============================================================================
void CameraShakeICEController::Construct()
{
    mu8ActiveShake    = 0;              // :206
    mfBumpValue       = 0.0f;           // :207, stored first (0x8223EC28)
    mfShotRunningTime = 0.0f;           // :209
    mProceduralShake.Construct();       // :211
    mProceduralShakeParams.Construct();
    mRandom.Construct();                // :213
    mMatrix.SetIdentity();              // :216
}

// ============================================================================
// CameraShakeICEController::Update @0x8223EEC8 (DWARF BrnCameraShake.cpp:233, whose locals these are)
//
// A random walk of the pitch, and the rotation keys of the authored shake take: the two keys around the running time, each a
// quaternion's vector part scaled by the amplitude, are interpolated into the shake matrix. The camera is lowered by what the
// pitch raises the point ten metres ahead. The take's position (:310) is read and not used.
// ============================================================================
void CameraShakeICEController::Update(const BrnDirector::DirectorResourceManager* lpDirectorResourceManager,
                                      f32 lfTimestep, u8 lu8ShakeType,
                                      f32 lfShakeAmplitude, f32 lfShakeFrequency)
{
    using namespace rw::math::vpu;

    static f32 kfShakeFocalDistance   = 10.0f;   // :235, 0x82CDAD48
    static f32 kfShakeVibrationAmount = 0.07f;   // :236, 0x82CDAD4C

    mfShotRunningTime += lfTimestep;             // :238

    f32 lfRandomValue = mRandom.RandomFloat(-1.0f, 1.0f);   // :240
    mfBumpValue += rw::math::fpu::Clamp(lfRandomValue * lfRandomValue * lfRandomValue - mfBumpValue,
                                        -kfShakeVibrationAmount, kfShakeVibrationAmount);

    Vector3 lTargetCameraAnglesRandom;           // :244
    lTargetCameraAnglesRandom.Y() = GetVecFloat_Zero();
    lTargetCameraAnglesRandom.Z() = GetVecFloat_Zero();
    lTargetCameraAnglesRandom.X() = lfShakeAmplitude * ((1.0f / kfShakeFocalDistance) * (0.01f * mfBumpValue));   // :247, 0x82002138

    if (lfShakeAmplitude != 0.0f && lu8ShakeType != 0
        && lu8ShakeType <= lpDirectorResourceManager->GetShakeAnimGroup().Num_ShotList())   // :251
    {
        Attrib::RefSpec lShakeParams = lpDirectorResourceManager->GetShakeAnimGroup().ShotList(lu8ShakeType - 1);   // :259
        CGS_ASSERT_AT(lShakeParams.GetClassKey() == Attrib::Gen::iceanim::ClassKey(),
                      "lShakeParams.GetClassKey() == Attrib::Gen::iceanim::ClassKey()",
                      "..\\..\\..\\GameSource\\Director/Camera/Utils/BrnCameraShake.cpp", 261);

        if (mu8ActiveShake != lu8ShakeType)      // :263
        {
            Attrib::Gen::iceanim lShakeAnim(lShakeParams, 0);
            const ICE::ICETakeData* lpShakeTake = lpDirectorResourceManager->GetKeyAnimFromGuid(lShakeAnim.GetAnimGuid());
            mShakeTake.SetDataPointers(const_cast<ICE::ICETakeData*>(lpShakeTake), false);
        }

        f32 lfFrame = lfShakeFrequency * mfShotRunningTime * 30.0f;                     // :275, 0x82004F5C
        s32 liFrame = (s32)lfFrame;
        s32 liShakeKey = ICE::ICEMath::SignedMod(liFrame, mShakeTake.GetNumKeys(11));
        s32 liInterpKey = ICE::ICEMath::SignedMod(liFrame + 1, mShakeTake.GetNumKeys(11));
        VecFloat lvfInterp(lfFrame - (f32)liFrame);                                     // :281

        Vector3 lvRotation(mShakeTake.GetValueFloat(22, liShakeKey), mShakeTake.GetValueFloat(23, liShakeKey),
                           mShakeTake.GetValueFloat(24, liShakeKey));                   // :284
        Vector3 lvRotation2(mShakeTake.GetValueFloat(22, liInterpKey), mShakeTake.GetValueFloat(23, liInterpKey),
                            mShakeTake.GetValueFloat(24, liInterpKey));                 // :288
        lvRotation *= (1.0f / kfShakeFocalDistance) * lfShakeAmplitude;                 // :292
        lvRotation2 *= (1.0f / kfShakeFocalDistance) * lfShakeAmplitude;

        Quaternion lRotationQuat(lvRotation.X(), lvRotation.Y(), lvRotation.Z(), Sqrt(1.0f - Magnitude(lvRotation)));       // :295
        Quaternion lRotationQuat2(lvRotation2.X(), lvRotation2.Y(), lvRotation2.Z(), Sqrt(1.0f - Magnitude(lvRotation2)));
        Quaternion lRotationQuatInterped = SLerp(lRotationQuat, lRotationQuat2, lvfInterp);

        mMatrix = Matrix44AffineFromQuaternion(lRotationQuatInterped);
        Vector3 lTargetCameraAngles = EulerAnglesZXYFromMatrix44Affine(mMatrix, 0, 0.01f) + lTargetCameraAnglesRandom;      // :301

        mMatrix.SetIdentity();
        RotateMatrix44AffineByEulerAnglesZXY(mMatrix, lTargetCameraAngles);             // :307
        Vector3 lvPosition(mShakeTake.GetValueFloat(25, liShakeKey), mShakeTake.GetValueFloat(26, liShakeKey),
                           mShakeTake.GetValueFloat(27, liShakeKey));                   // :310
        mMatrix.wAxis.Y() -= Tan(lTargetCameraAngles.X()) * kfShakeFocalDistance;

        mu8ActiveShake = lu8ShakeType;           // :318
    }
}
}
}
}
