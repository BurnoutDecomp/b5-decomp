// ============================================================================
// Cgs3dEffectControl.cpp -- CgsSound::Logic::Cgs3dEffectControl runtime bodies.
//
// Bodied from BURNOUT_X360_ARTIST.XEX:
//   Cgs3dEffectControl::Generate3DParams            @ 0x826EA7D8
//   Cgs3dEffectControl::SetMixerInputValueUnbound   @ 0x82682570
//   Cgs3dEffectControl::~Cgs3dEffectControl (scalar deleting dtor) @ 0x826C3E70
//
// The engine 3D-positional effect control: samples the sound-logic MicrophoneSystem
// each frame and drives the dynamic-mixer (Nicotine::DMixIO) panning/distance input
// slots. See Cgs3dEffectControl.h for the layout + offset map.
//
// The private EffectBase mpDynamicMixIo (+0x30) is reached BY NAME through the
// additive accessor EffectBase::GetDMixIOPtr(); the microphone-system listener
// positions inside CgsSound::Logic::Module are read at the X360-attested byte
// offsets (+0x29A0 for mMicrophoneSystem, +0x40/+0x180 for the two listener wAxes)
// and are FLAGGED -- those regions belong to the Module's own (not-fully-modelled)
// surface.
// ============================================================================

#include "GameShared/GameClasses/Sound/Logic/Cgs3dEffectControl.h"
#define KAC_CGS3DEFFECTCONTROL_H "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/Cgs3dEffectControl.h"  // ARTIST 0x820AB7E8
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"   // rw::math::vpu::ACos
#include "rw/math/vpu/vector2_operation.h"
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"

#include <vectorintrinsics.h>
#include <cmath>
#define CGS_ARTIST_CGS3DEFFECTCONTROL_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/Cgs3dEffectControl.cpp"
namespace CgsSound
{
namespace Logic
{

// DWARF Cgs3dEffectControl.cpp:30..32 -- the panning-angle tunables (each a splat the CRT stores, read as a vector).
const rw::math::vpu::VecFloat KVF_MINIMUM_DISTANCE_SQUARED(0.01f);     // 0x82002138
const rw::math::vpu::VecFloat KVF_FULL_SCALE_PAN(65535.0f);            // 0x8207AD4C
const rw::math::vpu::VecFloat KVF_PANNING_COEFFICIENT(10430.21875f);   // 0x820BA1F0

void (*Cgs3dEffectControl::spDebugRenderingFunction)(const Cgs3dEffectControl*) = 0;

Cgs3dEffectControl::Cgs3dEffectControl()
    : EffectControl()
    , mfDistanceToMic()
    , mfVelocityToMic()
    , mpEmitterPosition(0)
    , mpEmitterDirection(0)
    , mEmitterPosition()
    , mEmitterDirection()
    , mDebugRenderingMessageData()
{
}

ClassTypeInfo<EffectControl>* Cgs3dEffectControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST 0x82F2FA80: {0x0, "Cgs3dEffectControl", EffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> Cgs3dEffectControl::sTypeInfo(
    0x0, "Cgs3dEffectControl", &CgsSound::Logic::EffectControl::sTypeInfo, &Cgs3dEffectControl::CreateObject);

CgsSound::Logic::EffectControl* Cgs3dEffectControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) Cgs3dEffectControl();
    else
        return new (sTypeInfo.typeName, true) Cgs3dEffectControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Cgs3dEffectControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

const char* Cgs3dEffectControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

void Cgs3dEffectControl::AttachEmitterPosition(
    const rw::math::vpu::Vector3* apPosition)
{
    mpEmitterPosition = apPosition;
}

void Cgs3dEffectControl::AttachEmitterDirection(
    const rw::math::vpu::Vector3* apDirection)
{
    mpEmitterDirection = apDirection;
}

void Cgs3dEffectControl::Notify(const CgsSound::Io::MessageHeader* apMessageHeader)
{
    CGS_ASSERT_AT(apMessageHeader != 0, "lpMessageHeader", CGS_ARTIST_CGS3DEFFECTCONTROL_FILE, 293);
    // ARTIST 0x8268CF4C..0x8268CF68 copies the 12-byte record (three words) with no null guard after the assert.
    mDebugRenderingMessageData =
        static_cast<const CgsSound::Io::Message<DebugRendererMessage>*>(apMessageHeader)->mData;
}

bool Cgs3dEffectControl::Detach()
{
    EffectBase::Detach();
    if (GetDMixIOPtr())
    {
        SetMixerInputValueUnbound(3, 0);
        SetMixerInputValueUnbound(1, -1);
        SetMixerInputValueUnbound(2, 0);
        SetMixerInputValueUnbound(0, -1);
        const s32 nvar = GetMixerInputValue(15);   // DWARF block local (cpp:348)
        SetMixerInputValueUnbound(15, nvar & ~1);
    }
    return true;
}

void Cgs3dEffectControl::UpdateParams(f32 afDeltaTime)
{
    if (!mpEmitterPosition)
    {
        if (GetDMixIOPtr())
        {
            SetMixerInputValueUnbound(3, 0);
            SetMixerInputValueUnbound(1, -1);
            SetMixerInputValueUnbound(2, 0);
            SetMixerInputValueUnbound(0, -1);
            const s32 nvar = GetMixerInputValue(15);
            SetMixerInputValueUnbound(15, nvar & ~1);
        }
        return;
    }

    mEmitterPosition.Update(*mpEmitterPosition);
    if (mpEmitterDirection)
        mEmitterDirection.Update(*mpEmitterDirection);
    {   // DWARF block local nvar (cpp:95): read first, the latch tested afterwards (0x826FA980..0x826FA9A4)
        const s32 nvar = GetMixerInputValue(15) | 1;
        if (GetDMixIOPtr()) SetMixerInputValueUnbound(15, nvar); }
    Generate3DParams(0);
    UpdateDoppler(afDeltaTime, 0);

    // ARTIST 0x826FA9D4..0x826FA9FC: draw only after the emitter/Doppler update, and only
    // when the original DebugRendererMessage enable byte (+0xA8) and callback slot are set.
    if (mDebugRenderingMessageData.mbEnable && Cgs3dEffectControl::spDebugRenderingFunction)
        Cgs3dEffectControl::spDebugRenderingFunction(this);
}

s32 Cgs3dEffectControl::GetPanningAngle(
    MicrophoneSystem& lpMicrophoneSystem, MicrophoneSystem::EMicPositions leMicrophonePosition)
{
    const rw::math::vpu::Vector2 lEmitterPos = Flatten(*mpEmitterPosition);
    const rw::math::vpu::Vector2 lVectorBetween =
        lEmitterPos - lpMicrophoneSystem.GetMicrophone(leMicrophonePosition, MicrophoneSystem::E_PLAYER_1)->Get2dCurPosition();
    const rw::math::vpu::MaskScalar lvbTooSmall = rw::math::vpu::CompLessThan(rw::math::vpu::MagnitudeSquared(lVectorBetween), KVF_MINIMUM_DISTANCE_SQUARED);
    if (!lvbTooSmall.GetBool())
    {
        const rw::math::vpu::Vector2 lNormalizedVectorBetween = rw::math::vpu::NormalizeFast(lVectorBetween);
        const rw::math::vpu::Vector2 lNormalizedMicDirection =
            rw::math::vpu::Normalize(lpMicrophoneSystem.GetMicrophone(leMicrophonePosition, MicrophoneSystem::E_PLAYER_1)->Get2dDirection());
        const rw::math::vpu::VecFloat lvfDotProduct =
            rw::math::vpu::Dot(rw::math::vpu::Normalize(lpMicrophoneSystem.GetMicrophone(leMicrophonePosition, MicrophoneSystem::E_PLAYER_1)->Get2dDirection()),
                lNormalizedVectorBetween);
        rw::math::vpu::VecFloat lvfPanningAngle = KVF_PANNING_COEFFICIENT * rw::math::vpu::ACos(lvfDotProduct);
        const rw::math::vpu::MaskScalar lvbLeft = rw::math::vpu::CompGreaterThan(
            lNormalizedVectorBetween.X() * lNormalizedMicDirection.Y() - lNormalizedVectorBetween.Y() * lNormalizedMicDirection.X(),
            rw::math::vpu::VecFloat(__vspltisw(0)));
        lvfPanningAngle = rw::math::vpu::Select(lvbLeft, KVF_FULL_SCALE_PAN - lvfPanningAngle, lvfPanningAngle);
        return static_cast<s32>(static_cast<f32>(lvfPanningAngle));
    }
    return 0;
}

void Cgs3dEffectControl::UpdateDoppler(f32 lfFrameTime, s32 liPlayerNum)
{
    if (!mpEmitterPosition)
        return;

    MicrophoneSystem& lpMicrophoneSystem = GetLogicModule()->GetEnvironment().GetMicrophoneSystem();

    const rw::math::vpu::Vector3 lDistanceToPlayer = *mpEmitterPosition
        - lpMicrophoneSystem.GetMicrophone(MicrophoneSystem::E_MIC_PLAYER, liPlayerNum)->GetCurPosition();
    mfDistanceToMic[MicrophoneSystem::E_MIC_PLAYER].Update(rw::math::vpu::Magnitude(lDistanceToPlayer));
    f32 lVel = mfDistanceToMic[MicrophoneSystem::E_MIC_PLAYER].GetCurrent() - mfDistanceToMic[MicrophoneSystem::E_MIC_PLAYER].GetPrevious();
    mfVelocityToMic[MicrophoneSystem::E_MIC_PLAYER].Update(lVel / (lfFrameTime != 0.0f ? lfFrameTime : 1.0f));

    // The camera distance is taken from the player microphone too (li r4, 1 at 0x826A4FA4).
    const rw::math::vpu::Vector3 lDistanceToCamera = *mpEmitterPosition
        - lpMicrophoneSystem.GetMicrophone(MicrophoneSystem::E_MIC_PLAYER, liPlayerNum)->GetCurPosition();
    mfDistanceToMic[MicrophoneSystem::E_MIC_CAMERA].Update(rw::math::vpu::Magnitude(lDistanceToCamera));
    lVel = mfDistanceToMic[MicrophoneSystem::E_MIC_CAMERA].GetCurrent() - mfDistanceToMic[MicrophoneSystem::E_MIC_CAMERA].GetPrevious();
    mfVelocityToMic[MicrophoneSystem::E_MIC_CAMERA].Update(lVel / (lfFrameTime != 0.0f ? lfFrameTime : 1.0f));

    if (GetDMixIOPtr())
    {
        // A velocity that changed its sign since the last frame raises the crossing flag of its microphone.
        if ((mfVelocityToMic[MicrophoneSystem::E_MIC_PLAYER].GetCurrent() < 0.0f
             && mfVelocityToMic[MicrophoneSystem::E_MIC_PLAYER].GetPrevious() > 0.0f)
            || (mfVelocityToMic[MicrophoneSystem::E_MIC_PLAYER].GetCurrent() > 0.0f
                && mfVelocityToMic[MicrophoneSystem::E_MIC_PLAYER].GetPrevious() < 0.0f))
        {
            const s32 nvar = GetMixerInputValue(15);
            SetMixerInputValueUnbound(15, nvar | 0x80000000);
        }
        if ((mfVelocityToMic[MicrophoneSystem::E_MIC_CAMERA].GetCurrent() < 0.0f
             && mfVelocityToMic[MicrophoneSystem::E_MIC_CAMERA].GetPrevious() > 0.0f)
            || (mfVelocityToMic[MicrophoneSystem::E_MIC_CAMERA].GetCurrent() > 0.0f
                && mfVelocityToMic[MicrophoneSystem::E_MIC_CAMERA].GetPrevious() < 0.0f))
        {
            const s32 nvar = GetMixerInputValue(15);
            SetMixerInputValueUnbound(15, nvar | 0x40000000);
        }
        SetMixerInputValueUnbound(13, static_cast<s32>(mfVelocityToMic[MicrophoneSystem::E_MIC_PLAYER].GetCurrent() * 100.0f));
        SetMixerInputValueUnbound(14, static_cast<s32>(mfVelocityToMic[MicrophoneSystem::E_MIC_CAMERA].GetCurrent() * 100.0f));
    }
}

// ---------------------------------------------------------------------------
// Cgs3dEffectControl::SetMixerInputValueUnbound  @ 0x82682570
//
// Store a raw value directly into one dynamic-mixer INPUT slot, bypassing the
// bound-value path. mpDynamicMixIo (inherited EffectBase +0x30) is the Nicotine
// DMixIO handle; its input block (GetDMixInputPtr() == m_pDMixInputBlock @+0x08) is
// indexed by slot (int*, so 4*aiSlot bytes from the base). Both the handle and its
// input block are asserted non-null before the store (assert strings are the source
// local-variable spellings: "lpNicotineData").
// ---------------------------------------------------------------------------
void Cgs3dEffectControl::SetMixerInputValueUnbound(s32 aiSlot, s32 aiValue)
{
    Nicotine::DMixIO* lpNicotineData = GetDMixIOPtr();   // asserts: header path 0x820AB7E8, h:225/226
    CGS_ASSERT_AT(lpNicotineData, "lpNicotineData", KAC_CGS3DEFFECTCONTROL_H, 225);
    CGS_ASSERT_AT(lpNicotineData->GetDMixInputPtr(), "lpNicotineData->GetDMixInputPtr()", KAC_CGS3DEFFECTCONTROL_H, 226);

    lpNicotineData->GetDMixInputPtr()[aiSlot] = aiValue;
}

// ---------------------------------------------------------------------------
// Cgs3dEffectControl::Generate3DParams  @ 0x826EA7D8
//
// Recompute the mixer 3D input slots from the sound-logic microphone system.
// The int32_t param is present in the DWARF signature (Generate3DParams(int32_t))
// but the X360 body never reads r4 -- it operates entirely off `this`.
//
// Single-player path (miNumPlayers == 1): for each of the two mic slots, take the
// listener position out of the MicrophoneSystem, form (micPos - emitterPos), and
// push a panning angle (GetPanningAngle) and the emitter->mic DISTANCE (scaled by
// 100 and truncated to int) into the dynamic-mixer input slots:
//   slot 3 = pan angle  (mic 0 / E_MIC_CAMERA)
//   slot 1 = distance   (mic 0 : micSys+0x40  == current-matrix wAxis of cam mic)
//   slot 2 = pan angle  (mic 1 / E_MIC_PLAYER)
//   slot 0 = distance   (mic 1 : micSys+0x180 == current-matrix wAxis of player mic)
//
// The X360 SIMD block is the SDK normalize/magnitude idiom used as a length:
//   v0 = |delta|^2 (vmsum3fp); refined 1/sqrt (vrsqrtefp + Newton); |delta| =
//   |delta|^2 * (1/|delta|); vsel-against-0 for the degenerate case; then * 100.
// De-optimised here to Length()*100 (the corpus convention for the rsqrt idiom).
//
// FLAG (medium): the MicrophoneSystem listener-position fields at byte offsets
// +0x40 and +0x180 are read raw off the microphone-system sub-object (they are the
// per-mic current-matrix wAxis/translation per committed CgsMicrophone.h). GetPanningAngle
// is DEFERRED (sibling TU); only its call shape (this, MicrophoneSystem&, EMicPositions)
// is used here. FLAG: the two-player branch is an unconditional assert tripwire (not
// implemented in the shipped build).
// ---------------------------------------------------------------------------
void Cgs3dEffectControl::Generate3DParams(s32 /*lnPlayer*/)
{
    CGS_ASSERT_AT(mpEmitterPosition, "mpEmitterPosition", CGS_ARTIST_CGS3DEFFECTCONTROL_FILE, 127);

    MicrophoneSystem& lpMicrophoneSystem = GetLogicModule()->GetEnvironment().GetMicrophoneSystem();
    if (lpMicrophoneSystem.GetNumberOfPlayers() == 1)
    {
        if (GetDMixIOPtr())
        {
            SetMixerInputValueUnbound(3, GetPanningAngle(lpMicrophoneSystem, MicrophoneSystem::E_MIC_CAMERA));
            f32 fDistToObj = rw::math::vpu::Magnitude(
                lpMicrophoneSystem.GetMicrophone(MicrophoneSystem::E_MIC_CAMERA, MicrophoneSystem::E_PLAYER_1)->GetCurPosition()
                - *mpEmitterPosition) * 100.0f;
            SetMixerInputValueUnbound(1, static_cast<s32>(fDistToObj));

            SetMixerInputValueUnbound(2, GetPanningAngle(lpMicrophoneSystem, MicrophoneSystem::E_MIC_PLAYER));
            fDistToObj = rw::math::vpu::Magnitude(
                lpMicrophoneSystem.GetMicrophone(MicrophoneSystem::E_MIC_PLAYER, MicrophoneSystem::E_PLAYER_1)->GetCurPosition()
                - *mpEmitterPosition) * 100.0f;
            SetMixerInputValueUnbound(0, static_cast<s32>(fDistToObj));
        }
    }
    else if (lpMicrophoneSystem.GetNumberOfPlayers() != 0)
    {
        CGS_FAIL_AT("Two Player game not supported yet. Needs some work.", CGS_ARTIST_CGS3DEFFECTCONTROL_FILE, 157);
    }
}

// (~Cgs3dEffectControl is implicit: see the header.)

} // namespace Logic
} // namespace CgsSound
