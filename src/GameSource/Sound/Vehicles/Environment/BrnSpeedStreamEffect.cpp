#include "GameSource/Sound/Vehicles/Environment/BrnSpeedStreamEffect.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"
#include "GameSource/Sound/Vehicles/Environment/BrnSpeedStreamControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Clamp (UpdateDuckers)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModule.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)

#include <algorithm>
#include <cmath>

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_SPEEDSTREAMEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Environment/BrnSpeedStreamEffect.cpp"

// =============================================================================
// BrnSound::Vehicles::Environment::SpeedStreamEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Recon'd function set:
//   CreateObject(uint32_t)         @ 0x826D13D8  (IDA name truncated to "Create")
//   SpeedStreamEffect()            @ 0x826BA148  (implicit: DWARF gives it the class line h:152;
//                                                  mpSpeedStreamControl is left unset)
//   `scalar deleting destructor'   @ 0x826BA1F8  (-> ~SpeedStreamEffect anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Environment
{
// DecFIGS BrnSpeedStreamEffect.cpp:34..35 / ARTIST82F2CE14/18: plain float32_t, printed without `extern` (internal linkage),
// so the file owns them and ARTIST reaches both from one anchor register (0x8269BA54: lfs -4(r31), 0(r31)).
static f32 KF_SPEED_STREAM_THRESHOLD_MPH = 105.0f;
static f32 KF_SPEED_STREAM_CROSSFADE_WIDTH = 40.0f;
// DWARF `const float32_t` (both 0.5); ARTIST 0x820AA530 / 0x820AA534.
static const f32 KF_SPEED_STREAM_HIGH_TIME = 0.5f;
static const f32 KF_BOOST_STREAM_HIGH_TIME = 0.5f;

// SpeedStreamControl's members are defined in this file (DWARF BrnSoundUnity CU: UpdateParams at
// BrnSpeedStreamEffect.cpp:147, UpdateDuckers at :234); the tree had split them into BrnSpeedStreamControl.cpp.
//
// =============================================================================
// BrnSound::Vehicles::Environment::SpeedStreamControl — out-of-line deleting-
// destructor body.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnSpeedStreamControl.h for the
// inheritance rationale and the X360-32-bit-vs-host-64-bit offset note.
//
// ~SpeedStreamControl  @ 0x826BA0A0  (the X360 `vector deleting destructor')
//   stw  &off_820AEA6C, 0(this)        ; primary vptr settle
//   stw  &off_820AEA38, 4(this)        ; IResourceRequester sub-object vptr (intermediate)
//   stw  3,            0x28(this)      ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  &off_820AA820, 4(this)        ; IResourceRequester sub-object vptr (final settle)
//   stb  0,            0x31(this)      ; mbResourcesReady = false
//   stw  0,            0x24(this)      ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { deallocate via off_82FFB954 (the global sound allocator) }
//   return this
//
// The dual-vptr settle and the attach/detach/resources-ready member clears are the
// inherited BrnEffectObject teardown the compiler emits; this leaf destructor body
// adds nothing of its own.
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to free
// the object; that allocator is not homed here, so operator-delete dispatch is left
// to the host toolchain (the `delete` half of the X360 deleting destructor) rather
// than reproducing the raw allocator vtable call.
// =============================================================================


// ARTIST 0x82F2F7D8: {0x100F0, "SpeedStreamControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> SpeedStreamControl::sTypeInfo(
    0x100F0, "SpeedStreamControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &SpeedStreamControl::CreateObject);

CgsSound::Logic::EffectControl* SpeedStreamControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) SpeedStreamControl();
    else
        return new (sTypeInfo.typeName, true) SpeedStreamControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* SpeedStreamControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* SpeedStreamControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* SpeedStreamControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

SpeedStreamControl::SpeedStreamControl()
    // ARTIST 0x826D1278 writes only the two flags here; the pointer and the times stay unwritten until Attach.
    : BrnSound::Logic::BrnEffectControl()
    , mSpeedStreamOn(false)
    , mBoostStreamOn(false)
{
}

s32 SpeedStreamControl::GetController(s32 aiSlot)
{
    return aiSlot == 0 ? 0 : -1;
}

void SpeedStreamControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82686358: no null test; a switch whose default asserts.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 122);
        break;
    }
}

bool SpeedStreamControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    mfSpeedHighTime = 0.0f;
    mfBoostHighTime = 0.0f;
    mSpeedStreamOn.Flush(false);
    mBoostStreamOn.Flush(false);
    return true;
}

void SpeedStreamControl::UpdateParams(f32 afTimeStep)
{
    // DWARF BrnSpeedStreamEffect.cpp:147 lPhysicsData / :149 lbBoostStreamOn / :166 lbSpeedStreamOn. ARTIST 0x826BA2A0..0x826BA2B4
    // reads the physics control with no null test and re-reads IsCrashing at each use (0x826BA2C8, 0x826BA320).
    const BrnSound::Vehicles::Engines::PhysicsControl::PhysicsData& lPhysicsData =
        mpPhysicsControl->GetPhysicsData();

    bool lbBoostStreamOn = false;
    if (!lPhysicsData.IsBoosting.GetCurrent() || lPhysicsData.IsCrashing.GetCurrent())
        mfBoostHighTime = 0.0f;
    else
    {
        mfBoostHighTime += afTimeStep;
        if (mfBoostHighTime > KF_BOOST_STREAM_HIGH_TIME)
            lbBoostStreamOn = true;
    }

    bool lbSpeedStreamOn = false;
    // ARTIST 0x826BA30C..0x826BA314: threshold - width * 0.75 as fnmsubs (width loaded from 0(r10), threshold from -4(r10)); the read order is threshold, then width.
    if (!(lPhysicsData.mSpeedMPH.GetCurrent() > KF_SPEED_STREAM_THRESHOLD_MPH - KF_SPEED_STREAM_CROSSFADE_WIDTH * 0.75f) ||
        lPhysicsData.IsCrashing.GetCurrent())
        mfSpeedHighTime = 0.0f;
    else
    {
        mfSpeedHighTime += afTimeStep;
        if (mfSpeedHighTime > KF_SPEED_STREAM_HIGH_TIME)
            lbSpeedStreamOn = true;
    }

    mSpeedStreamOn.Update(lbSpeedStreamOn);
    mBoostStreamOn.Update(lbBoostStreamOn);
    UpdateDuckers();
}

// DWARF (BrnSoundUnity CU, BrnSpeedStreamEffect.cpp:234..:259): lfCarSpeed, lbCrashing, lfSpeedStartFade, lfSpeedEndFade,
// lfAmbienceDuck, lfSpeedDuck and lfBoostDuck; the two clamps are the scalar Clamp (ARTIST 0x8269BAA0..0x8269BAAC: fneg / fsel
// against 0, fsubs / fsel against 1), and the assert is not followed by a null test (ARTIST 0x8269BA4C re-reads
// mpPhysicsControl straight after it).
void SpeedStreamControl::UpdateDuckers()
{
    CGS_ASSERT_AT(mpPhysicsControl != 0, "mpPhysicsControl", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 233);

    const BrnSound::Vehicles::Engines::PhysicsControl::PhysicsData& lrPhysics =
        mpPhysicsControl->GetPhysicsData();
    const f32 lfCarSpeed = lrPhysics.mSpeedMPH.GetCurrent();                // :234
    const bool lbCrashing = lrPhysics.IsCrashing.GetCurrent();              // :235

    const f32 lfSpeedStartFade = KF_SPEED_STREAM_THRESHOLD_MPH - KF_SPEED_STREAM_CROSSFADE_WIDTH * 0.5f;   // :238
    const f32 lfSpeedEndFade = KF_SPEED_STREAM_CROSSFADE_WIDTH * 0.5f + KF_SPEED_STREAM_THRESHOLD_MPH;     // :239

    f32 lfAmbienceDuck = 0.0f;                                              // :241
    if (!lbCrashing)
        lfAmbienceDuck = rw::math::fpu::Clamp((lfCarSpeed - lfSpeedStartFade) / KF_SPEED_STREAM_CROSSFADE_WIDTH, 0.0f, 1.0f);
    SetMixerInputValue(0, static_cast<s32>(lfAmbienceDuck * 32767.0f));

    f32 lfSpeedDuck = 1.0f;                                                 // :248
    if (!lbCrashing)
    {
        lfSpeedDuck = 0.0f;
        if (lfCarSpeed < lfSpeedEndFade)
            lfSpeedDuck = rw::math::fpu::Clamp((lfSpeedEndFade - lfCarSpeed) / KF_SPEED_STREAM_CROSSFADE_WIDTH, 0.0f, 1.0f);
    }
    SetMixerInputValue(1, static_cast<s32>(lfSpeedDuck * 32767.0f));

    f32 lfBoostDuck = 1.0f;                                                 // :259
    if (!lbCrashing)
        lfBoostDuck = 0.0f;
    SetMixerInputValue(2, static_cast<s32>(lfBoostDuck * 32767.0f));
    SetMixerInputValue(3, mBoostStreamOn.GetCurrent() ? 0x7FFF : 0);
}

// (~SpeedStreamControl is implicit: see the header.)


// ---------------------------------------------------------------------------
// ARTIST 0x82F2F7E8: {0x10070, "SpeedStreamEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> SpeedStreamEffect::sTypeInfo(
    0x10070, "SpeedStreamEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &SpeedStreamEffect::CreateObject);

CgsSound::Logic::EffectObject* SpeedStreamEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) SpeedStreamEffect();
    else
        return new (sTypeInfo.typeName, true) SpeedStreamEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SpeedStreamEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SpeedStreamEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* SpeedStreamEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 SpeedStreamEffect::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 15 : -1;
}

void SpeedStreamEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x826863D8: no null test; a switch whose default asserts.
    switch (apController->GetEffectID())
    {
    case 15:
        mpSpeedStreamControl = static_cast<SpeedStreamControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 324);
        break;
    }
}

// ---------------------------------------------------------------------------
// SpeedStreamEffect::UpdateParams
//
// Follows the speed-stream control's on/off edge. On the rising edge the stream voice
// parameters are rebuilt (the "SpeedUrban" content through MusicVoiceSpec on the player
// slot, send 0 on the logic submix) and a play request goes to the streaming state
// manager (priority 1, lag tolerance 0.1 s); on the falling edge a stop request with no
// fade-out is posted. Both asserts are non-gating on the console.
// ---------------------------------------------------------------------------
void SpeedStreamEffect::UpdateParams(f32 /*lf32TimeStep*/)
{
    CGS_ASSERT_AT(mpSpeedStreamControl != 0, "mpSpeedStreamControl", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 350);
    const CgsSound::Utils::DataPoint<bool>& lSpeedStream = mpSpeedStreamControl->GetSpeedStreamStatus();   // :351
    if (lSpeedStream.HasChanged())
    {
        if (lSpeedStream.GetCurrent())
        {
            mParams.mpLogicModule = GetLogicModule();
            mParams.mFactoryName = static_cast<u32>(
                CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
            mParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name("MusicVoiceSpec").GetValue());
            mParams.mSlotName = static_cast<u32>(
                CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
            mParams.mContentSpecName = static_cast<u32>(CgsSound::Playback::Name("SpeedUrban").GetValue());
            mParams.mSendName = static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue());
            mParams.miSendIndex = 0;
            mParams.mSubMixVoiceID = 1;

            BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =        // :370
                static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
                    static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)->GetEnvironment().GetStateManager(6));
            BrnSound::Logic::Streaming::StreamRequest lRequest(this, 1, 0.1f);              // :373, 0x820ABB14
            CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 375);
            lpStreamingStateMan->PostStreamRequest(lRequest);
        }
        else
        {
            BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =        // :380
                static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
                    static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)->GetEnvironment().GetStateManager(6));
            BrnSound::Logic::Streaming::StreamStopRequest lRequest(this, 0.0f);             // :384
            CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 386);
            lpStreamingStateMan->PostStreamRequest(lRequest);
        }
    }
}

// ---------------------------------------------------------------------------
// SpeedStreamEffect::Detach
//
// After the base detach succeeds, a stop request with a 0.25 s fade-out is posted
// unconditionally (the null manager asserts, it does not skip).
// ---------------------------------------------------------------------------
bool SpeedStreamEffect::Detach()
{
    if (!BrnEffectObject::Detach())
        return false;

    BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =
        static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
            static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)
                ->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_SPEEDSTREAMEFFECT_CPP_FILE, 415);
    lpStreamingStateMan->PostStreamRequest(
        BrnSound::Logic::Streaming::StreamStopRequest(this, 0.25f));
    return true;
}

const CgsSound::Logic::VoiceWrapper::CreateParams&
SpeedStreamEffect::GetCreateParams() const
{
    return mParams;
}

void SpeedStreamEffect::UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& lVoice,
                                           f32 lfStreamGain, f32 /*lfElapsedTime*/)
{
    const f32 lfMixerVolume = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);

    // ARTIST 0x826BA3F4 and 0x826BA42C load the generated MusicVoiceSpec names.
    lVoice.SetParameter(BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl, 0.0f,
        BrnSound::ParameterIndexes::MusicVoiceSpec::gaMusicVoiceSpecParameterNames[BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl]);
    lVoice.SetGain(0, lfMixerVolume * lfStreamGain, BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames[0]);
}

// ---------------------------------------------------------------------------
// ~SpeedStreamEffect  @ 0x826BA1F8   (anchor for the X360 `scalar deleting destructor').
// The dual-vptr settle (+0/+4) and the attach/detach/resources-ready member clears are
// the inherited BrnEffectObject teardown the compiler emits (the IStreamUser third-base
// teardown is likewise compiler-synthesised from the MI base list); this leaf body adds
// nothing. The (a2 & 1) allocator-free tail is left to the host toolchain (off_82FFB954
// not homed here).
// ---------------------------------------------------------------------------
// (~SpeedStreamEffect is implicit: see the header.)

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound
