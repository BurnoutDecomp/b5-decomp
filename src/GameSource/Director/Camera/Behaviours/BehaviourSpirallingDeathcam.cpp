// ============================================================================
// GameSource/Director/Camera/Behaviours/BehaviourSpirallingDeathcam.cpp
//
// Compilation home for BrnDirector::Camera::BehaviourSpirallingDeathcam:
//   - Construct             @0x8222C088
//   - Prepare(info)         @0x821FB3F8  (clears the base's prepared byte, returns true)
//   - Update                @0x8224A528  (the orbit, the looker, the shake, the hook)
//   - GetCollisionPolicy    (DWARF cpp:225; ICF-folded on the X360 -- `addi r3, r3, 0x20`)
//   - GetName               @0x821FB600
//   - SetParameters         @0x821F5680
//   - Start                 @0x821F5620  (latches mbStarted)
//   - Parameters::Construct @0x821FB498
//
// Prepare is run when the behaviour is installed (BehaviourHelper::Prepare); Start is run by
// the crashing/testbed arbitrator states (ArbStateCrashing::Update / ArbStateTestbed::Update)
// when the spiralling deathcam first goes active; Update runs every director frame the
// behaviour is installed.
//
// ⭐ REBUILT 2026-09-17 (see the header banner): the class was a hollow shell without its
//   Behaviour base and crashed at the first wreck once the director's action-205 arm made
//   mbRoadRageTotalled reachable.
// ============================================================================
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourSpirallingDeathcam.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourSpirallingDeathCam.cpp"
#include "GameSource/Director/Camera/Camera.h"                     // Camera (mTransform / mState / effects / DoF)
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"     // VehicleInfo (mRaceCarState / mAABB)
#include "GameSource/Director/Utils/BrnDirectorEffectTrigger.h"    // EnsureEffectIsPlaying / EffectInterface
#include "GameSource/Director/Utils/BrnDirectorTimestep.h"         // Timestep::Get / GetVecFloat
#include "GameShared/GameClasses/Numeric/CgsRandom.h"              // CgsNumeric::Random (by value into the Looker)
#define CGS_ARTIST_BRNBEHAVIOURSPIRALLINGDEATHCAM_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourSpirallingDeathcam.h"
#include "rw/math/fpu/scalar_operation.h"                          // fpu::Max / Clamp
#include "rw/math/vpu/vector3_operation.h"                         // Magnitude / Lerp
#include "rw/math/vpu/matrix44affine_operation.h"                  // Matrix44AffineFromYRotationAngle / TransformVector

namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourSpirallingDeathcam::Construct @0x8222C088
//
//   stw 0, 4/8..0x10(this)                       ; Behaviour::Construct, inlined
//   bl  CollisionPolicyAttachedToVehicle::Construct(this+0x20, 0)
//   stb 0, +0x268 ; stb 1, +0x269 ; stb 1, +0x26C ; stb 1, +0x26D   ; the four policy switches
//   lvx/vrlimi128/stvx on +0x270 / +0x280       ; lanes X and Z of both orbit vectors <- 0.0
//                                                 (the three zero stack vectors var_40/var_30/
//                                                  var_20, splat of flt_82001CC0)
//   stfs 0.0, +0x2A0 ; stfs 0.2, +0x2B0 ; stb 1,1,1,0 @+0x2BC..+0x2BF   ; Looker::Construct
//   stfs 0.0 x4 @+0x2C0..+0x2CC                  ; CameraShake::Construct
//   stw 0, +0x2D0                                ; mpParameters
//   stw 0, +0x2D4 ; stw -1, +0x2D8 ; stw 0, +0x2DC ; stb 1, +0x2E0   ; VehicleRef = player car
//   stfs 0.0 @+0x2E4 / +0x2E8 / +0x2EC / +0x2F0  ; the four amounts
//   stb 0, +0x2F4                                ; mbStarted
// ----------------------------------------------------------------------------
void BehaviourSpirallingDeathcam::Construct()
{
    Behaviour::Construct();

    mCollisionPolicy.Construct(false);                  // bl ..., r4 == 0
    mCollisionPolicy.SetAutoElevate(false);             // policy +0x248
    mAttachment.Construct();                            // its cleared flag (0x8222C0D0) stands before the next three stores
    mCollisionPolicy.SetUseFrustrumResolver(true);      // policy +0x24D
    mCollisionPolicy.SetTestAgainstWorldOnly(true);     // policy +0x24C
    mCollisionPolicy.SetSmoothRadiusChanges(true);      // policy +0x249

    mAttachment.SetToPlayer();

    mVectorData.Height()           = 0.0f;
    mVectorData.YRotationDegs()    = 0.0f;
    mVectorData.Radius()           = 0.0f;
    mVectorData.LookOffsetAmount() = 0.0f;
    // mAttachmentPos (+0x290) is not written by Construct; the first Update seeds it from the car.

    mLooker.Construct();                                // +0x2A0: 0.0 / 0.2 / 1,1,1,0
    mShake.Construct();                                 // +0x2C0..+0x2CC: 0.0 x4

    mfBlurAmount       = 0.0f;                          // stfs +0x2E4
    mfShakeAmount      = 0.0f;                          // stfs +0x2E8
    mfLookOffsetFactor = 0.0f;                          // stfs +0x2EC
    mfRunningTime      = 0.0f;                          // stfs +0x2F0
    mbStarted          = false;                         // stb 0, +0x2F4

    mpParameters = 0;                                   // stw 0, +0x2D0
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourSpirallingDeathcam::Prepare @0x821FB3F8
//   stb 0, 8(this)      ; the base's mbIsPrepared -- Update's first-frame seed reads it
//   li  r3, 1
// (The prepare/release info is not touched.)
// ----------------------------------------------------------------------------
bool BehaviourSpirallingDeathcam::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    SetNotPrepared();            // stb 0, 8(this)
    return true;
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourSpirallingDeathcam::Update @0x8224A528 (DWARF cpp:127, statement order from the PS3 lines)
//
// The orbit position turns about a lagged attachment point; the looker is given the pure translation to that point, not the car's
// own matrix (0x8224AA3C..0x8224AA78), while the velocity and the box are the car's.
// ----------------------------------------------------------------------------
bool BehaviourSpirallingDeathcam::Update(Camera& lrCamera, const BehaviourSharedInfo& lrInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 129);

    mCollisionPolicy.SetVehicleRef(mAttachment);

    if (!HasFailed())
    {
        lrCamera.GetState().SetFlag(BrnDirector::Camera::CameraState::E_FLAG_VALID, true);
    }

    if (!IsPrepared())
    {
        mVectorData.HeightIncreaseSpeed()  = mpParameters->mfHeightIncreaseSpeed;
        mVectorData.YRotationSpeedDegsPS() = mpParameters->mfRotationSpeedDegs;
        mVectorData.RadiusIncreaseSpeed()  = mpParameters->mfRadiusIncreaseSpeed;
        mVectorData.Height() = mAttachment.GetVehicle(lrInfo).mRaceCarState.mHalfExtent.Y() * mpParameters->mfInitialHeight;
        mVectorData.Radius() = Magnitude(mAttachment.GetVehicle(lrInfo).mRaceCarState.mHalfExtent) * mpParameters->mfInitialRadius;
        mAttachmentPos       = mAttachment.GetTransform(lrInfo).GetW();
        SetPrepared();
    }

    f32 lfReverseBlendAmount     = 1.0f - mfBlurAmount;
    f32 lfReverseBlendAmountPow5 = lfReverseBlendAmount * lfReverseBlendAmount * lfReverseBlendAmount
                                       * lfReverseBlendAmount * lfReverseBlendAmount;
    f32 lfAttachAmount           = rw::math::fpu::Max(mpParameters->mfMinAttachAmount, lfReverseBlendAmountPow5);
    mAttachmentPos = rw::math::vpu::Lerp(mAttachmentPos, mAttachment.GetTransform(lrInfo).GetW(), lfAttachAmount);

    Vector3 lPosition(rw::math::vpu::GetVecFloat_Zero(), mVectorData.Height(), mVectorData.Radius());
    lPosition = rw::math::vpu::TransformVector(
        lPosition, rw::math::vpu::Matrix44AffineFromYRotationAngle(mVectorData.YRotationDegs() * rw::math::fpu::DEGREES_TO_RADIANS));
    lPosition += mAttachmentPos;
    lrCamera.mTransform.wAxis = lPosition;

    mLooker.Update(lrInfo.mTimestep.GetVecFloat(GetTimestepType()), *lrInfo.mpRandom, mpParameters->mLookerParams, lrCamera,
                   rw::math::vpu::Matrix44AffineFromTranslation(mAttachmentPos),
                   mAttachment.GetVehicle(lrInfo).mRaceCarState.mLinearVelocity, mAttachment.GetVehicle(lrInfo).mAABB);

    mShake.Update(lrCamera.mTransform, mpParameters->mShakeParams, *lrInfo.mpRandom, lrInfo.mTimestep.Get(GetTimestepType()),
                  mfShakeAmount);

    lrCamera.GetDepthOfField().SetBlurriness(mfBlurAmount);

    if (mbStarted)
    {
        if (mfRunningTime < mpParameters->mfHeightIncreaseDuration)
        {
            mVectorData.Height() += mVectorData.HeightIncreaseSpeed() * lrInfo.mTimestep.GetVecFloat(GetTimestepType());
        }
        mVectorData.Radius()        += mVectorData.RadiusIncreaseSpeed() * lrInfo.mTimestep.GetVecFloat(GetTimestepType());
        mVectorData.YRotationDegs() += mVectorData.YRotationSpeedDegsPS() * lrInfo.mTimestep.GetVecFloat(GetTimestepType());
        mVectorData.LookOffsetAmount() += lrInfo.mTimestep.Get(GetTimestepType()) * mpParameters->mfLookOffsetSpeed * mfLookOffsetFactor;

        mVectorData.YRotationSpeedDegsPS() -= lrInfo.mTimestep.Get(GetTimestepType()) * mpParameters->mfRotationSpeedDecreaseRate;
        mVectorData.YRotationSpeedDegsPS() = rw::math::vpu::Max(VecFloat(mVectorData.YRotationSpeedDegsPS()),
                                                                VecFloat(mpParameters->mfMinRotationSpeed));

        mfLookOffsetFactor += lrInfo.mTimestep.Get(GetTimestepType()) / mpParameters->mfTimeBeforeFullLookOffsetSpeed;
        mfBlurAmount       += lrInfo.mTimestep.Get(GetTimestepType()) / mpParameters->mfBlurTime;
        mfShakeAmount      += lrInfo.mTimestep.Get(GetTimestepType()) / mpParameters->mfShakeTime;
    }

    mfBlurAmount       = rw::math::fpu::Clamp(mfBlurAmount, 0.0f, 1.0f);
    mfShakeAmount      = rw::math::fpu::Clamp(mfShakeAmount, 0.0f, 1.0f);
    mfLookOffsetFactor = rw::math::fpu::Clamp(mfLookOffsetFactor, 0.0f, 1.0f);

    lrCamera.GetEffects().mMotionBlurData.Set(true, true, 1.0f - lfAttachAmount, MotionBlurData::KF_DEFAULT_WORLD_BLEND_AMOUNT);

    CGS_ASSERT_AT(lrInfo.mpEffectInterface != 0, "lrSharedInfo.mpEffectInterface", CGS_ARTIST_FILE, 210);
    EnsureEffectIsPlaying(lrCamera, *lrInfo.mpEffectInterface, "Player_Shutdown", 1.0f);

    mfRunningTime += lrInfo.mTimestep.Get(GetTimestepType());
    return true;
}

// ----------------------------------------------------------------------------
// GetCollisionPolicy (DWARF cpp:225). No X360 export of its own: the body is the same
// `addi r3, r3, 0x20 ; blr` every sibling with its policy at +0x20 folds into.
// ----------------------------------------------------------------------------
CollisionPolicy* BehaviourSpirallingDeathcam::GetCollisionPolicy()
{
    return &mCollisionPolicy;
}

// @0x821FB600
const char* BehaviourSpirallingDeathcam::GetName() const
{
    return "BehaviourSpirallingDeathcam";
}

// SetupTweaker (DWARF cpp:266): [FLAG] no X360 export carries this override (folded or
// stripped), so the base's empty default stands; nothing is invented for it.

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourSpirallingDeathcam::Start @0x821F5620
//   lbz  r11, 0x2F4(this)      ; mbStarted
//   cmplwi r11, 0              ; assert it is clear (!mbStarted)
//   ... on failure: Begin/Fire/End assert ...
//   li   r11, 1
//   stb  r11, 0x2F4(this)      ; mbStarted = 1
// ----------------------------------------------------------------------------
void BehaviourSpirallingDeathcam::Start()
{
    CGS_ASSERT_AT(!mbStarted,
        "!mbStarted",
            CGS_ARTIST_BRNBEHAVIOURSPIRALLINGDEATHCAM_FILE, 99 /* ARTIST 0x821F5648 */);   // lbz 0x2F4; assert clear

    mbStarted = true;                       // stb 1, 0x2F4(this)
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourSpirallingDeathcam::SetParameters @0x821F5680
//
// ArbStateCrashing::Prepare @0x822655E8 allocates the deathcam and immediately hands it the
// NamedParameters bank's deathcam block.
//   lwz    r11, 0(params)      ; lpParameters->GetType()
//   cmplwi r11, 0x13           ; == eBehaviourSpirallingDeathcam
//   ... assert "lpParameters->GetType() == eBehaviourSpirallingDeathcam" (h:193) ...
//   stw    r31, 0x2D0(this)    ; mpParameters = lpParameters
// The assert is a non-gating tripwire: the console stores the block either way.
// ----------------------------------------------------------------------------
void BehaviourSpirallingDeathcam::SetParameters(const Parameters* lpParameters)
{
    CGS_ASSERT_AT(lpParameters->GetType() == eBehaviourSpirallingDeathcam,
        "lpParameters->GetType() == eBehaviourSpirallingDeathcam",
            CGS_ARTIST_BRNBEHAVIOURSPIRALLINGDEATHCAM_FILE, 193 /* ARTIST 0x821F56B0 */);   // h:193

    mpParameters = lpParameters;   // stw 0x2D0(this)
}

// ----------------------------------------------------------------------------
// SetParameters(const Behaviour::Parameters*) -- this class's own virtual slot 8. The tag-19
// tripwire (quoting this .cpp, line 254), then the store into mpParameters (+0x2D0). The same
// shape as the typed overload above, but a separate function with its own assert site.
// ----------------------------------------------------------------------------
void BehaviourSpirallingDeathcam::SetParameters(const Behaviour::Parameters* lpParameters)
{
    CGS_ASSERT_AT(lpParameters->GetType() == eBehaviourSpirallingDeathcam,
                  "lpParameters->GetType() == eBehaviourSpirallingDeathcam",
                  "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourSpirallingDeathCam.cpp", 254 /* ARTIST 0x821FB5C8 */);
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

// ----------------------------------------------------------------------------
// GetParameters -- this class's own virtual slot 9: one load of mpParameters (+0x2D0), returned.
// ----------------------------------------------------------------------------
const Behaviour::Parameters* BehaviourSpirallingDeathcam::GetParameters() const
{
    return mpParameters;
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourSpirallingDeathcam::Parameters::Construct @0x821FB498
//
// Seed the authored block to its defaults in the order attested at 0x821FB498.
// The Looker sub-block is seeded by its own Construct (asm: the one `bl` in this function,
// on this+0x08); the shake quad is the project-wide 0.06 / 0.0 / 1.15 / 0.11 seed.
// ----------------------------------------------------------------------------
void BehaviourSpirallingDeathcam::Parameters::Construct()
{
    Behaviour::Parameters::Construct();             // stw 0,    4(this)
    mLookerParams.Construct();                      // bl Looker::Parameters::Construct(this+8)
    mShakeParams.Construct();                       // stfs 0.06 / 0.0 / 1.15 / 0.11 @+0x6C..+0x78
    mType = eBehaviourSpirallingDeathcam;           // stw 0x13, 0(this)

    mfHeightIncreaseSpeed           =  0.5f;   // stfs flt_82001DA0, 0x80(this)
    mfRadiusIncreaseSpeed           =  0.0f;   // stfs flt_82001CC0, 0x84(this)
    mfInitialHeight                 =  0.5f;   // stfs flt_82001DA0, 0x88(this)
    mfRotationSpeedDegs             = 60.0f;   // stfs flt_82004C6C, 0x7C(this)
    mfInitialRadius                 =  1.5f;   // stfs flt_82004D04, 0x8C(this)
    mfTimeBeforeFullLookOffsetSpeed =  4.0f;   // stfs flt_82004EF4, 0x90(this)
    mfLookOffsetSpeed               =  1.0f;   // stfs flt_82001C98, 0x94(this)
    mfShakeTime                     =  7.0f;   // stfs flt_820054D0, 0xAC(this)
    mfBlurTime                      =  7.0f;   // stfs flt_820054D0, 0xA8(this)
    mfRotationSpeedDecreaseRate     =  5.0f;   // stfs flt_8200426C, 0x9C(this)
    mfMinRotationSpeed              = 20.0f;   // stfs flt_820054CC, 0xA0(this)
    mfHeightIncreaseDuration        = 15.0f;   // stfs flt_820047C4, 0x98(this)
    mfMinAttachAmount               =  0.8f;   // stfs flt_820054C8, 0xA4(this)
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNBEHAVIOURSPIRALLINGDEATHCAM_FILE
