#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/Engines/BrnWhineEffect.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Min / Max / Clamp
#include <cstdio>
#include <cstring>
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_WHINEEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnWhineEffect.cpp"

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

namespace
{
// PROVISIONAL NAME: no DWARF/PS3/SDK name found (per-effect AEMS parameter names).
// The names are Name objects ARTIST copies into a stack slot per call (VoiceWrapper::SetParameter / SetGain take the Name by
// value, DWARF CgsVoice.h:871 / :859), as in TurboEffect.
CgsSound::Playback::Name KAU_WHINE_PARAMETERS[5] =
{
    CgsSound::Playback::Name("AEMS_spoolFrequency"),
    CgsSound::Playback::Name("AEMS_pitch"),
    CgsSound::Playback::Name("AEMS_azimuth"),
    CgsSound::Playback::Name("AEMS_spoolVolume"),
    CgsSound::Playback::Name("AEMS_startSpool"),
};
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; the whine voice's own send name (ARTIST 0x8300835C).
CgsSound::Playback::Name KU_WHINE_SEND = CgsSound::Playback::Name("Send01");
}

WhineEffect::WhineEffect()
    : BrnSound::Logic::BrnEffectObject()
    , mWhineVoice()
    , mpPhysicsControl(0)
{
    // ARTIST 0x826CF170..0x826CF204 stores only mpPhysicsControl (+0x88) after the VoiceWrapper call:
    // mfWhineVolume (+0x8C) is left unwritten.
}

WhineEffect::~WhineEffect() {}

// ARTIST 0x82F2F658: {0x100C0, "WhineEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> WhineEffect::sTypeInfo(
    0x100C0, "WhineEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &WhineEffect::CreateObject);

CgsSound::Logic::EffectObject* WhineEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) WhineEffect();
    else
        return new (sTypeInfo.typeName, true) WhineEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* WhineEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* WhineEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* WhineEffect::GetTypeName() const {
    return sTypeInfo.typeName;
}

s32 WhineEffect::GetController(s32 aiSlot)
{
    return aiSlot == 0 ? 0 : -1;
}

void WhineEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685460: a switch whose default streams the controller id (cpp:161).
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<PhysicsControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_WHINEEFFECT_CPP_FILE, 161);
        break;
    }
}

// The sibling of TurboEffect::SetupLoadData / Attach (DWARF BrnWhineEffect.cpp:194 `lParams`, :200 `lacPath`): no guard and no
// assert; a null or empty whine asset name (the inline strcmp against 0x820046A7) disables the effect and parks it in the
// PREPARING attach state, any other name enables it and requests "sound\aems\<name>.bundle"; Attach fills lParams before lacPath.
void WhineEffect::SetupLoadData()
{
    char lacPath[64];
    if (mpPhysicsControl->GetVehicleEngineAttributes().WhineAssetName() != 0 &&
        std::strcmp(mpPhysicsControl->GetVehicleEngineAttributes().WhineAssetName(), "") != 0)
    {
        Enable();
        CgsCore::SPrintf(lacPath, sizeof(lacPath), "sound\\aems\\%s.bundle",
                         mpPhysicsControl->GetVehicleEngineAttributes().WhineAssetName());
        static_cast<BrnSound::Logic::IResourceRequester*>(this)->LoadAsset(
            lacPath, 0, BrnSound::Logic::ResourceRegistrar::E_DATA);
    }
    else
    {
        Disable();
        SetAttachState(CgsSound::Logic::EffectBase::E_ATTACH_STATE_PREPARING);
    }
}

bool WhineEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    if (!IsEnabled())
        return true;

    mfWhineVolume = 0.0f;

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = GetLogicModule();
    lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_GearWhineClass"));
    char lacPath[64];
    CgsCore::SPrintf(lacPath, sizeof(lacPath), "%s.abi", mpPhysicsControl->GetVehicleEngineAttributes().WhineAssetName());
    lParams.mContentSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash(lacPath));
    lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_Slot"));
    lParams.mSendName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));  // ARTIST hashes it here (0x826F2D2C)
    lParams.mSubMixVoiceID = 1;
    lParams.miSendIndex = 0;
    mWhineVoice.Create(lParams);
    mWhineVoice.Play(0);
    return true;
}

// 0x826E4B00 (PS3 0x8A2078): the voice runs only while the effect is enabled (lbz +0x2C,
// 0x826E4B00 (PS3 0x8A2078): the voice runs only while the effect is enabled (lbz +0x2C,
// EffectBase::mbEnabled through the DWARF IsEnabled(), CgsEffectBase.h:571).
void WhineEffect::UpdateParams(f32)
{
    if (IsEnabled())
        mWhineVoice.Update();
}

void WhineEffect::ProcessUpdate()
{
    if (!IsEnabled())
        return;

    mWhineVoice.SetParameter(3, mfWhineVolume * GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL), KAU_WHINE_PARAMETERS[3]);
    mWhineVoice.SetParameter(2, GetMixerOutputValue(1, Nicotine::DMixIO::DMX_AZIM), KAU_WHINE_PARAMETERS[2]);
    mWhineVoice.SetParameter(1, GetMixerOutputValue(2, Nicotine::DMixIO::DMX_PITCH), KAU_WHINE_PARAMETERS[1]);
    mWhineVoice.SetGain(0, 1.0f, KU_WHINE_SEND);
    mWhineVoice.SetParameter(4, 1.0f, KAU_WHINE_PARAMETERS[4]);

    // DWARF BrnWhineEffect.cpp:323 `const float32_t KF_MAX_SPEED`, :324 `float32_t lfWhineFreq`, call list rw::math::fpu::Min<float>.
    // ARTIST 0x826B535C..0x826B539C: the physics speed (+0x128) times the folded reciprocal of KF_MAX_SPEED (0x8202616C, 1/180),
    // clamped with Min(., 1.0f) (`fsubs f13,f0,f31 ; fsel f13,f13,f31,f0`, f31 = 1.0f from 0x82001C98), times 32767.0f
    // (0x820AD310). The PS3 body (scalar.h:157) divides by the same constant. The PC-era body subtracted one and clamped at zero.
    const f32 KF_MAX_SPEED = 180.0f;
    f32 lfWhineFreq = mpPhysicsControl->GetPhysicsData().mSpeedMPH.GetCurrent() / KF_MAX_SPEED;
    lfWhineFreq = rw::math::fpu::Min(lfWhineFreq, 1.0f);
    mWhineVoice.SetParameter(0, lfWhineFreq * 32767.0f /* ARTIST 0x820AD310 */, KAU_WHINE_PARAMETERS[0]);
}

bool WhineEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
        return false;
    mWhineVoice.Release();
    return true;
}

void WhineEffect::Notify(const CgsSound::Io::MessageHeader* apMessage)
{
    // ARTIST reads the message id directly (no null test of the message).
    if (apMessage->GetEventId() == E_SOUNDMESSAGE_FX_VOLUMES)
    {
        const CgsSound::Io::Message<FxVolumes>* lpVolumes =
            static_cast<const CgsSound::Io::Message<FxVolumes>*>(apMessage);
        mfWhineVolume = lpVolumes->mData.mfWhineVolume;
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
