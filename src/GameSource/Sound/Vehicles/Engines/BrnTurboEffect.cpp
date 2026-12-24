#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/Engines/BrnTurboEffect.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnHybridExhaustControl.h"

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Min / Max / Clamp
#include <cstdio>
#include <cstring>
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_TURBOEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnTurboEffect.cpp"

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// DWARF BrnTurboEffect.cpp:39 / :41 / :45 / :46 / :47: five external (no `static`) float32_t tunables. ARTIST holds them
// in .data in this order (0x82F2CD2C..0x82F2CD3C: 30000, 1, 0.2, 32000, 10000) and reads each from memory.
f32 KF_TURBO_SPOOL_TIME = 30000.0f;          // ARTIST 0x82F2CD2C
f32 KF_TURBO_SUSTAIN_TIME = 1.0f;            // ARTIST 0x82F2CD30
f32 KF_MIN_TORQUE_FOR_BLOWOFF = 0.2f;        // ARTIST 0x82F2CD34
f32 KF_SPOOL_PERCENT_BIAS = 32000.0f;        // ARTIST 0x82F2CD38
f32 KF_SPOOL_PERCENT_MIN_BIAS = 10000.0f;    // ARTIST 0x82F2CD3C

TurboEffect::TurboEffect()
    : BrnSound::Logic::BrnEffectObject()
    , mTurboVoice()
    , mTurboState(E_TURBO_NONE)
    // ARTIST 0x826CF040..0x826CF0CC stores only the voice, mTurboState (+0x88/+0x8C) and the two control
    // pointers (+0xA4/+0xA8); +0x90..+0xA0 (volume, spool, spool scale, blowoff, time at peak) are not written.
    , mpEngineControl(0)
    , mpHybridControl(0)
{
}

TurboEffect::~TurboEffect() {}

// ARTIST 0x82F2F648: {0x100B0, "TurboEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> TurboEffect::sTypeInfo(
    0x100B0, "TurboEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &TurboEffect::CreateObject);

CgsSound::Logic::EffectObject* TurboEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) TurboEffect();
    else
        return new (sTypeInfo.typeName, true) TurboEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TurboEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TurboEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* TurboEffect::GetTypeName() const {
    return sTypeInfo.typeName;
}

s32 TurboEffect::GetController(s32 aiSlot)
{
    // ARTIST 0x82685330: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 4;
    case 1:
        return 5;
    default:
        return -1;
    }
}

void TurboEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685370: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 4:
        mpEngineControl = static_cast<EngineControl*>(apController);
        break;
    case 5:
        mpHybridControl = static_cast<HybridExhaustControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_TURBOEFFECT_CPP_FILE, 176);
        break;
    }
}

// DWARF BrnTurboEffect.cpp:202 (local `char lacPath[64]`; calls GetVehicleEngineAttributes, Enable, Disable). ARTIST 0x826E46A0
// has no guard and no assert: an engine whose turbo asset name is null (0x826E46C0) or the empty string (the inline strcmp loop
// against 0x820046A7) disables the effect and parks it in the PREPARING attach state (`stb 0, 0x2C ; stw 2, 0x20`); any other name enables it
// (`stb 1, 0x2C`) and requests "sound\aems\<name>.bundle". The enabled byte is EffectBase::mbEnabled (+0x2C), which
// ProcessUpdate / UpdateParams test.
void TurboEffect::SetupLoadData()
{
    char lacPath[64];
    if (mpHybridControl->GetVehicleEngineAttributes().TurboAssetName() != 0 &&
        std::strcmp(mpHybridControl->GetVehicleEngineAttributes().TurboAssetName(), "") != 0)
    {
        Enable();
        CgsCore::SPrintf(lacPath, sizeof(lacPath), "sound\\aems\\%s.bundle",
                         mpHybridControl->GetVehicleEngineAttributes().TurboAssetName());
        static_cast<BrnSound::Logic::IResourceRequester*>(this)->LoadAsset(
            lacPath, 0, BrnSound::Logic::ResourceRegistrar::E_DATA);
    }
    else
    {
        Disable();
        SetAttachState(CgsSound::Logic::EffectBase::E_ATTACH_STATE_PREPARING);
    }
}

// DWARF BrnTurboEffect.cpp:247 `lParams`, :253 `lacPath`; the call list is DataPoint::Flush, CreateParams::CreateParams and
// Name::Name. ARTIST 0x826F2AE0 has no guard and no assert and does not touch mfTimeAtPeak: the enabled byte (+0x2C,
// EffectBase::mbEnabled) gates the whole body, the members reset (0x826F2B1C..0x826F2B4C), then lParams is filled in the
// order of its DWARF lines (module, factory, the voice-spec name hashed at 0x826F2B64) BEFORE lacPath is formatted and the
// content name hashed from it (0x826F2B90), then the slot and send names.
bool TurboEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    if (!IsEnabled())
        return true;

    mu8TurboBlowoff = 0;
    mfTurboSpool = 0.0f;
    mfTurboSpoolScale = 0.0f;
    mTurboState.Flush(E_TURBO_NONE);
    mfTurboVolume = 0.0f;

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = GetLogicModule();
    lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_TurboClass"));
    char lacPath[64];
    CgsCore::SPrintf(lacPath, sizeof(lacPath), "%s.abi", mpHybridControl->GetVehicleEngineAttributes().TurboAssetName());
    lParams.mContentSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash(lacPath));
    lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_Slot"));
    lParams.mSendName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));  // ARTIST hashes it here (0x826F2BB8)
    lParams.mSubMixVoiceID = 1;
    lParams.miSendIndex = 0;
    mTurboVoice.Create(lParams);
    mTurboVoice.Play(0);
    return true;
}

void TurboEffect::UpdateParams(f32 lfTimeStep)
{
    if (!IsEnabled())
        return;

    SetMixerInputValue(0, 0);
    SetMixerInputValue(1, 0);
    SetMixerInputValue(2, 0);

    switch (mTurboState.GetCurrent())
    {
    case E_TURBO_NONE:
        mfTurboSpool = 0.0f;
        if (mpEngineControl->GetAudioThrottle().GetCurrent() >= KF_MIN_TORQUE_FOR_BLOWOFF)
            mTurboState.Update(E_TURBO_SPOOLING);
        break;

    case E_TURBO_SPOOLING:
        SetMixerInputValue(2, 0x7FFF);
        // PS3 :319 / :320 are two statements: the spool advances (ARTIST stores it, 0x826E4878), then it is clamped.
        mfTurboSpool += mpEngineControl->GetAudioThrottle().GetCurrent() * KF_TURBO_SPOOL_TIME * lfTimeStep;
        mfTurboSpool = rw::math::fpu::Min(mfTurboSpool, 32767.0f);
        if (mfTurboSpool > 32766.0f)
        {
            mfTimeAtPeak += lfTimeStep;
            if (mfTimeAtPeak > KF_TURBO_SUSTAIN_TIME)
                SetMixerInputValue(1, 0x7FFF);
        }
        else
        {
            mfTimeAtPeak = 0.0f;
        }
        if (mpEngineControl->GetAudioThrottle().GetCurrent() < KF_MIN_TORQUE_FOR_BLOWOFF)
            mTurboState.Update(E_TURBO_PLAY_BLOWOFF);
        break;

    case E_TURBO_PLAY_BLOWOFF:
        SetMixerInputValue(0, 0x7FFF);
        // PS3 :351..:361: the zero arm comes first (`if (spool < MIN_BIAS) 0; else if (spool < BIAS) 1; else 2`), which is
        // ARTIST's layout (0x826E4800: the zero arm falls through, the others branch past it).
        if (mfTurboSpool < KF_SPOOL_PERCENT_MIN_BIAS)
            mu8TurboBlowoff = 0;
        else if (mfTurboSpool < KF_SPOOL_PERCENT_BIAS)
            mu8TurboBlowoff = 1;
        else
            mu8TurboBlowoff = 2;
        mTurboState.Update(E_TURBO_NONE);
        break;
    }

    mTurboVoice.Update();
}

void TurboEffect::ProcessUpdate()
{
    // ARTIST 0x826B4E18 tests the byte at +0x2C (EffectBase::mbEnabled through IsEnabled()), not mbHasLoadedData (+0x2D).
    if (!IsEnabled())
        return;

    mTurboVoice.SetParameter(3, mfTurboVolume * GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL), BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[3]);
    mTurboVoice.SetParameter(8, GetMixerOutputValue(3, Nicotine::DMixIO::DMX_VOL), BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[8]);
    mTurboVoice.SetParameter(7, mfTurboVolume * GetMixerOutputValue(3, Nicotine::DMixIO::DMX_VOL), BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[7]);
    mTurboVoice.SetParameter(5, mfTurboVolume * GetMixerOutputValue(3, Nicotine::DMixIO::DMX_VOL), BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[5]);
    mTurboVoice.SetParameter(2, GetMixerOutputValue(1, Nicotine::DMixIO::DMX_AZIM), BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[2]);
    mTurboVoice.SetParameter(1, GetMixerOutputValue(2, Nicotine::DMixIO::DMX_PITCH), BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[1]);
    mTurboVoice.SetParameter(0, mfTurboSpool, BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[0]);
    mTurboVoice.SetGain(0, 1.0f, BrnSound::SendIndexes::AEMS_TurboClass::gaAEMS_TurboClassSendNames[0]);
    mTurboVoice.SetParameter(4, 1.0f, BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[4]);

    // PS3 BrnTurboEffect.cpp:434..:444: a pending blow-off (1 heavy, 2 light) starts its parameter and the request is cleared
    // by one store after the two arms (ARTIST 0x826B50F4..0x826B5140 shares the clear); with none pending both are zeroed.
    if (mu8TurboBlowoff != 0)
    {
        if (mu8TurboBlowoff == 1)
        {
            mTurboVoice.SetParameter(8, 1.0f, BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[8]);
        }
        else if (mu8TurboBlowoff == 2)
        {
            mTurboVoice.SetParameter(6, 1.0f, BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[6]);
        }
        mu8TurboBlowoff = 0;
    }
    else
    {
        mTurboVoice.SetParameter(6, 0.0f, BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[6]);
        mTurboVoice.SetParameter(8, 0.0f, BrnSound::ParameterIndexes::AEMS_TurboClass::gaAEMS_TurboClassParameterNames[8]);
    }
}

bool TurboEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
        return false;
    mTurboVoice.Release();
    return true;
}

void TurboEffect::Notify(const CgsSound::Io::MessageHeader* apMessage)
{
    // ARTIST reads the message id directly (no null test of the message).
    if (apMessage->GetEventId() == E_SOUNDMESSAGE_FX_VOLUMES)
    {
        const CgsSound::Io::Message<FxVolumes>* lpVolumes =
            static_cast<const CgsSound::Io::Message<FxVolumes>*>(apMessage);
        mfTurboVolume = lpVolumes->mData.mfTurboVolume;
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
