// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourLooseAttachment.cpp
//
// Compilation home for the BrnDirector::Camera::BehaviourLooseAttachment slice this TU owns:
// the five transcribed virtuals (Construct, Prepare, GetCollisionPolicy, SetupTweaker, GetName)
// and the two reference binders (AttachTo / SetTarget). SetParameters and LockTargetVector are
// defined inline in the header. The rest of the behaviour (Update and the
// full rig) lands with its own TU.
//
// The loose-attachment Parameters field-walk visitor and its three explicit instantiations
// live in the sibling BrnBehaviourLooseAttachmentParameters.cpp, so this TU can be mounted
// without dragging in the camera-tunings serialiser types.
//
// The behaviour is installed by the new-car-joined moment, by the shutdown-takedown state (its
// lookback rig plus the three zoom beats) and by the arbitrator testbed.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourLooseAttachment.cpp"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourLooseAttachment.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Camera/Utils/BrnCameraTweaker.h"   // Utils::Tweaker::Construct (slot 6)
#define CGS_ARTIST_FILE_BRNVEHICLEREF "..\\..\\..\\GameSource\\Director/Utils/BrnVehicleRef.h"
#include <cstddef>   // offsetof
#include "rw/math/vpu/matrix44affine_operation.h"

namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourLooseAttachment::Parameters::Construct
//   The PS3 body (0x1B0F4) runs the base Construct and the type tag, then calls the three
//   sub-block Constructs out of line in this order -- PositionLag::Parameters (+0x08),
//   CameraImpactEffect::Parameters (+0x2C), CameraShake::Parameters (+0x1C) -- and finishes with
//   the byte flag and the six scalars in ascending slot order. ARTIST (0x821FA920) expands the
//   three Constructs inline; the sub-blocks' own Constructs are the calls here.
//   DWARF defines it in BrnBehaviourLooseAttachment.cpp:2 (not in the header), and ARTIST keeps a standalone copy at
//   0x821FA920, so it is an ordinary out-of-line member: its register footprint is then visible to callers in the unity.
// ----------------------------------------------------------------------------
void
BehaviourLooseAttachment::Parameters::Construct()
{
    Behaviour::Parameters::Construct();         // stw 0,  +0x04
    mType = eBehaviourLooseAttachment;          // stw 11, +0x00

    mPositionLagParams.Construct();             // +0x08: 1.0 / 1.0 / 1.0 / 0.5 into +0x0C..+0x18
    mImpact.Construct();                        // +0x2C: the shake seed, then 0.05 / 15.0 / 5.0
    mShakeParams.Construct();                   // +0x1C

    mbLookFromTarget   = false;                 // +0x60  (a byte store, the only non-f32 seed)
    mfPitch            = 5.0f;                  // +0x48
    mfHeight           = 1.0f;                  // +0x4C
    mfDistance         = 4.0f;                  // +0x50
    mfField54          = 90.0f;                 // +0x54
    mfDutch            = 0.0f;                  // +0x58
    mfDetachLerpAmount = 0.1f;                  // +0x5C
}

// ARTIST 82246738. The direction remains live until the target is locked;
// detachment then carries the previous eye with a decaying attachment velocity.
bool BehaviourLooseAttachment::Update(Camera& lrCamera, const BehaviourSharedInfo& lrInfo)
{
    using namespace rw::math::vpu;
    if (mTarget.mbSet && !mTarget.IsValid(*lrInfo.GetWorld())) Fail(lrCamera, ValidityAccount::E_FAILED_INVALID_VEHICLE_REF);
    if (!mAttachment.IsValid(*lrInfo.GetWorld())) Fail(lrCamera, ValidityAccount::E_FAILED_INVALID_VEHICLE_REF);
    mCollisionPolicy.SetVehicleRef(mAttachment);
    mCollisionPolicy.SetTestAgainstWorldOnly(true);
    mCollisionPolicy.SetUseFrustrumResolver(true);
    if (HasFailed()) return true;
    const VehicleInfo& attachment = *mAttachment.Get(lrInfo.GetWorld());
    if (!IsPrepared())
    {
        if (mTarget.mbSet)
        {
            CGS_ASSERT_AT(mTarget != mAttachment, "mTarget != mAttachment", CGS_ARTIST_FILE, 135);
            const rw::math::vpu::Vector3 target = mTarget.Get(lrInfo.GetWorld())->mRaceCarState.mTransform.Pos();
            mWorldSpaceOffsetFromCar = attachment.mRaceCarState.mTransform.Pos() - target;
            if (mpParameters->mbLookFromTarget) mWorldSpaceOffsetFromCar = -mWorldSpaceOffsetFromCar;
            mWorldSpaceOffsetFromCar.SetY(0.0f);
            CGS_ASSERT_AT(!IsZero(mWorldSpaceOffsetFromCar, 1.1920929e-7f), "!IsZero(mWorldSpaceOffsetFromCar)", CGS_ARTIST_FILE, 147);
            mWorldSpaceOffsetFromCar = Normalize(mWorldSpaceOffsetFromCar) * mpParameters->mfDistance;
            if (mbTargetVectorLock) SetPrepared();
        }
        else
        {
            mWorldSpaceOffsetFromCar = attachment.mRaceCarState.mTransform.zAxis * mpParameters->mfDistance;
            SetPrepared();
        }
        if (mbDetached) SetPrepared();
    }
    lrCamera.GetState().SetFlag(BrnDirector::Camera::CameraState::E_FLAG_VALID, true);
    const f32 dt = lrInfo.GetTimestep(GetTimestepType());
    if (mbDetached && !mbFirstFrame)
    {
        lrCamera.mTransform.Pos() = lrCamera.mTransform.Pos() + attachment.mRaceCarState.mLinearVelocity
            * ((1.0f - mfDetachedAmount) * lrInfo.GetTimestep(Timestep::E_WORLD_NO_SLOMO));
        mfDetachedAmount += (1.0f - mfDetachedAmount) * mpParameters->mfDetachLerpAmount;
    }
    else
    {
        rw::math::vpu::Matrix44Affine transform = attachment.mRaceCarState.mTransform;
        mPositionLag.Update(mpParameters->mPositionLagParams, dt, transform);
        const rw::math::vpu::Vector3 position = attachment.mRaceCarState.mTransform.Pos();
        transform = Utils::CreateLookAt(position + mWorldSpaceOffsetFromCar, position);
        transform.Pos().Y() += mpParameters->mfHeight;
        transform = Mult(MakeRotationZ(mpParameters->mfDutch * 0.017453292f), transform);
        transform = Mult(MakeRotationX(mpParameters->mfPitch * 0.017453292f), transform);
        mShake.Update(transform, mpParameters->mShakeParams, mRandom, dt, 1.0f);
        lrCamera.mTransform = transform;
        lrCamera.ValidateTransformWithDebugInfo();
        lrCamera.SetFOV(mpParameters->mfField54);
    }
    const Utils::CameraImpactEffect::Parameters& impact = mpParameters->mImpact;
    mImpact.GetCameraShake().Update(lrCamera.mTransform, impact.mShakeParams, mRandom,
        impact.mfShakeFrequencyScale * dt, impact.mfShakeMagnitude * mImpact.GetImpactFactor());
    mImpact.SetImpactFactor(mImpact.GetImpactFactor() * (1.0f - impact.mfShakeDecayFactor));
    mbFirstFrame = false;
    return true;
}

// The pool bucket this behaviour routes to. AllocateBehaviour<TBehaviour> bakes the choice from
// sizeof(TBehaviour): at or under the small pool's 1600-byte bucket it takes one of the twenty
// small slots, otherwise one of the eight large ones. The console record is 0x330 and this
// reconstruction measures 0x340 -- the base head, the embedded policy and the adopted-parameter
// pointer all widen on the host -- so it stays well inside the small bucket and routes exactly
// where the console routes it. That matters here: the shutdown-takedown arm holds up to four of
// these at once (the lookback rig plus the three zoom beats), and unlike the gyro rig (which the
// host widening pushed out of the small bucket onto the eight-slot large pool) this one costs the
// large pool nothing.
CGS_STATIC_ASSERT((sizeof(BehaviourLooseAttachment) <= 100u * 16u),
              "BehaviourLooseAttachment fits the small behaviour pool bucket");

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::Construct -- seed a freshly pooled instance.
//
//   li     r5, 0
//   stb    r5,  +0x008(r6)    ; \
//   stb    r5,  +0x009(r6)    ;  |
//   stb    r5,  +0x00A(r6)    ;  |- the base head: these seven stores ARE Behaviour::Construct,
//   stb    r5,  +0x00B(r6)    ;  |  inlined (meTimestepType, the five flag bytes and the debug
//   stb    r5,  +0x00C(r6)    ;  |  parameters name, all zero)
//   stw    r5,  +0x004(r6)    ;  |
//   stw    r5,  +0x010(r6)    ; /
//   stb    r8,  +0x2A0(r6)    ; lag +0x20 mbFirstFrame  = true   (r8 == 1)   \ PositionLag::
//   stb    r8,  +0x2A1(r6)    ; lag +0x21 mbConstructed = true               / Construct
//   stfs   f0,  +0x2F0(r6) .. +0x300(r6)   ; the five zeroed floats of the impact effect
//   stfs   f0,  +0x2E0(r6) .. +0x2EC(r6)   ; CameraShake::Construct (four wobble floats)
//   <the Random::Construct spine at +0x2B0: seed, eight ring draws, index bump>
//   stb    r5,  +0x310(r6)    ; mTarget     set-flag = false
//   stb    r5,  +0x320(r6)    ; mAttachment set-flag = false
//   addi   r3,  r6, 0x20 ; li r4, 0 ; bl CollisionPolicyAttachedToVehicle::Construct
//   stb    r5,  +0x32C(r6)    ; mbDetached         = false
//   stb    r5,  +0x32E(r6)    ; mbTargetVectorLock = false
//
// The one read-only constant is 0.0f (a big-endian 00000000 at the referenced slot); the two
// 64-bit literals the Random spine builds are the engine's default seed and LCG multiplier,
// which is what identifies the spine as Random::Construct rather than an open-coded draw.
//
// NOT written here, faithfully: mWorldSpaceOffsetFromCar, mpParameters (SetParameters adopts
// it), mfDetachedAmount and mbFirstFrame (Prepare arms the latch).
// ----------------------------------------------------------------------------
void BehaviourLooseAttachment::Construct()
{
    Behaviour::Construct();

    // The four rig sub-objects, each seeded by its own Construct -- which is what the console
    // does too, since every one of them is inlined here rather than called.
    mPositionLag.Construct();                   // the two flag bytes at the lag's +0x20 / +0x21
    mRandom.Construct();                        // the ring, the default seed and the index bump
    mShake.Construct();                         // the four wobble floats

    // The impact effect's own Construct is not homed, and the console does not call it either:
    // it emits the five zero stores directly. Written here through the effect's two named
    // handles so no byte of it is reached by displacement.
    mImpact.SetImpactFactor(0.0f);              // effect +0x00
    mImpact.GetCameraShake().Construct();       // effect +0x04 (the embedded 16-byte shake)

    // Both vehicle references start unbound. The console writes only the set-flag byte of each
    // (it does NOT run VehicleRef::Construct here), so only that byte is written.
    mTarget.mbSet     = false;                  // stb 0, +0x310
    mAttachment.mbSet = false;                  // stb 0, +0x320

    // The embedded vehicle-attached policy, with the literal false every loose-attachment site
    // passes (the vehicle-collision flag at the policy's own +0x24F).
    mCollisionPolicy.Construct(false);           // bl ..., r4 == 0

    mbDetached         = false;                 // stb 0, +0x32C
    mbTargetVectorLock = false;                 // stb 0, +0x32E
}

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::Prepare
//   lbz    r11, +0x320(r31)   ; mAttachment set-flag
//   cmplwi r11, 0
//   bne    ...                ; assert mAttachment.HasBeenSet()
//   li     r3,  1             ; the return value: it cannot fail
//   stb    r11, +0x008(r31)   ; SetNotPrepared()
//   stb    r10, +0x32D(r31)   ; mbFirstFrame = true   (r10 == 1)
//
// The shared prepare/release info block is not read. Dropping the prepared latch and arming the
// first-frame latch is the same first-frame idiom the road-runner and interpolate behaviours
// use -- Update re-seeds the rig on the frame after (it is mbFirstFrame that lets the position
// lag run on the first frame of a detached rig, and Update clears it again).
// ----------------------------------------------------------------------------
bool BehaviourLooseAttachment::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    CGS_ASSERT_AT(mAttachment.mbSet,
        "mAttachment.HasBeenSet()",
            CGS_ARTIST_FILE, 88 /* ARTIST 0x821FAA18 */);


    SetNotPrepared();                                       // stb 0, +0x08
    mbFirstFrame = true;                                    // stb 1, +0x32D

    return true;                                            // li r3, 1
}

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::GetCollisionPolicy
//   lbz    r11, +0x32C(r3)    ; mbDetached
//   addi   r3,  r3, 0x20      ; r3 = &this->mCollisionPolicy (the candidate return)
//   cmplwi r11, 0
//   beqlr                     ; flag clear -> return &mCollisionPolicy
//   li     r3, 0              ; flag set   -> return null
//   blr
//
// The `addi r3, r3, 0x20` is the derived-to-base adjustment folded into the return: on the
// console CollisionPolicyAttachedToVehicle's CollisionPolicy sub-object is at its own +0x00, so
// the policy's address and the interface pointer coincide. On the host the compiler emits
// whatever adjustment the real base sub-object needs; parity is by named member.
//
// This is the slot-5 virtual the retired slice modelled as a hand-written `Get()` returning an
// invented `SubObject*`.
// ----------------------------------------------------------------------------
CollisionPolicy* BehaviourLooseAttachment::GetCollisionPolicy()
{
    if (!mbDetached)                                        // lbz +0x32C; this + 0x20 computed first, beqlr
    {
        return &mCollisionPolicy;
    }
    return 0;
}

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::SetupTweaker
//   mr     r3, r4
//   b      Utils::Tweaker::Construct
//
// A tail call into Construct on the SUPPLIED tweaker: the loose-attachment rig resets the
// tweaker it is handed and exposes no tweakable of its own. (The image folds this body with
// BehaviourIceAnim::SetupTweaker, which is byte-identical.)
// ----------------------------------------------------------------------------
void BehaviourLooseAttachment::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    lrTweaker.Construct();
}

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::GetName -- returns the class's own literal.
// ----------------------------------------------------------------------------
const char* BehaviourLooseAttachment::GetName() const
{
    return "BehaviourLooseAttachment";
}

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::AttachTo
//   stw  r4,  +0x318(r3)     ; mAttachment.miRaceCarIndex = leRaceCarIndex
//   stb  1,   +0x320(r3)     ; mAttachment.mbSet          = true
//   stw  1,   +0x314(r3)     ; mAttachment.meType         = E_RACE_CAR
//   stw  0,   +0x31C(r3)     ; mAttachment.muRef          = 0
//   cmpwi r4, 8 ; blt skip   ; assert "meRaceCarIndex < ...ku8MaxNumRaceCars"
//
// All four stores precede the assert, and they are VehicleRef's own race-car binder inlined --
// which is why the assert cites the reference's header, not this one -- and why its text names
// the reference's own member meRaceCarIndex rather than this parameter. Do not "correct" the
// literal to the parameter spelling: it is the attested string. Written through the named
// reference rather than as a call: the binder has no body in this tree yet, and forwarding to a
// declaration-only method would emit an unresolved external at every link.
// ----------------------------------------------------------------------------
void BehaviourLooseAttachment::AttachTo(s32 leRaceCarIndex)
{
    mAttachment.miRaceCarIndex = leRaceCarIndex;            // stw r4, +0x318
    mAttachment.mbSet          = true;                      // stb 1,  +0x320
    mAttachment.meType         = BrnDirector::VehicleRef::E_RACE_CAR;   // stw 1, +0x314
    mAttachment.muRef          = 0;                         // stw 0,  +0x31C

    CGS_ASSERT_AT(leRaceCarIndex < KU_MAX_NUM_RACE_CARS,
        "meRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars",
            CGS_ARTIST_FILE_BRNVEHICLEREF, 222 /* ARTIST 0x821F448C */);

}

// ----------------------------------------------------------------------------
// BehaviourLooseAttachment::SetTarget -- the identical binder on the other reference.
//   stw  r4,  +0x308(r3)     ; mTarget.miRaceCarIndex = leRaceCarIndex
//   stb  1,   +0x310(r3)     ; mTarget.mbSet          = true
//   stw  1,   +0x304(r3)     ; mTarget.meType         = E_RACE_CAR
//   stw  0,   +0x30C(r3)     ; mTarget.muRef          = 0
//   cmpwi r4, 8 ; blt skip   ; assert "meRaceCarIndex < ...ku8MaxNumRaceCars"
// ----------------------------------------------------------------------------
void BehaviourLooseAttachment::SetTarget(s32 leRaceCarIndex)
{
    mTarget.miRaceCarIndex = leRaceCarIndex;                // stw r4, +0x308
    mTarget.mbSet          = true;                          // stb 1,  +0x310
    mTarget.meType         = BrnDirector::VehicleRef::E_RACE_CAR;       // stw 1, +0x304
    mTarget.muRef          = 0;                             // stw 0,  +0x30C

    CGS_ASSERT_AT(leRaceCarIndex < KU_MAX_NUM_RACE_CARS,
        "meRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars",
            CGS_ARTIST_FILE_BRNVEHICLEREF, 222 /* ARTIST 0x821F44EC */);

}

// Pin the field-walk offsets of the parameter block: the derived members start right after the
// Behaviour::Parameters head (8 bytes on the console, 16 on the host) and keep the console
// spacing among themselves -- the "Impact" sub-block at console +0x2C and the loose-attachment
// tunables at the +0x48..+0x60 offsets the write/read/menu assembly loads and stores.
typedef BehaviourLooseAttachment::Parameters LooseAttachmentParameters;
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mPositionLagParams) == sizeof(Behaviour::Parameters)), "position-lag block follows the head (console +0x08)");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mShakeParams)       - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x1C - 0x08), "shake block @ console +0x1C");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mImpact)            - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x2C - 0x08), "Impact block @ console +0x2C");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mfPitch)            - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x48 - 0x08), "Pitch @ console +0x48");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mfHeight)           - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x4C - 0x08), "Height @ console +0x4C");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mfDistance)         - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x50 - 0x08), "Distance @ console +0x50");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mfField54)          - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x54 - 0x08), "FOV @ console +0x54");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mfDutch)            - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x58 - 0x08), "Dutch @ console +0x58");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mfDetachLerpAmount) - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x5C - 0x08), "Detach Lerp Amount @ console +0x5C");
CGS_STATIC_ASSERT((offsetof(LooseAttachmentParameters, mbLookFromTarget)   - offsetof(LooseAttachmentParameters, mPositionLagParams) == 0x60 - 0x08), "Look from target @ console +0x60");

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNVEHICLEREF
