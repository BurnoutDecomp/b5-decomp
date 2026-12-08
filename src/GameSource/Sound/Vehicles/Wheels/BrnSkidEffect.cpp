#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameSource/Sound/Vehicles/BrnVehicleContentNames.h"   // K_SKIDS_CONTENT_NAME
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnSkidEffect.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Min / Max / Clamp
#include <cmath>
#define CGS_ARTIST_BRNSKIDEFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Wheels/BrnSkidEffect.cpp"
namespace BrnSound
{
namespace Vehicles
{
namespace Wheels
{

u32 KI_SKID_PRINT = 0; // dword_82FFB8B0; ARTIST reads in SkidEffect::UpdateParams

namespace
{
inline s32 MixerValue(f32 afValue)
{
    // ARTIST/DecFIGS use fctiwz after multiplying the AEMS-domain value by 32.
    return static_cast<s32>(afValue * 32.0f);
}
}

SkidEffect::SkidEffect()
    : BrnEffectObject()
    , mpWheelControl(0)
    , mpPhysicsControl(0)
    , mbSkidsLatched(false)
    , mSkidsVoice()
    , mSkidFunctorPointer()
{
    // ARTIST 0x826C8C78..0x826C8D40 stores the two control pointers (+0x40 / +0x44), the DataPoint<bool> bytes
    // (+0x50 / +0x51), runs the VoiceWrapper constructor and builds the functor (+0xA8..+0xB8); mDataHandle
    // (+0x38), mfOverallMax (+0x48) and mfSkidAzimuth (+0x4C) are not written.
    mSkidFunctorPointer.Construct(this, &SkidEffect::OnPostInit);
}

SkidEffect::~SkidEffect()
{
}

// ARTIST 0x82F2F6E0: {0x10040, "SkidEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> SkidEffect::sTypeInfo(
    0x10040, "SkidEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &SkidEffect::CreateObject);

CgsSound::Logic::EffectObject* SkidEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) SkidEffect();
    else
        return new (sTypeInfo.typeName, true) SkidEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SkidEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SkidEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* SkidEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 SkidEffect::GetController(s32 aiSlot)
{
    if (aiSlot == 0)
        return 1;
    if (aiSlot == 1)
        return 0;
    return -1;
}

void SkidEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        break;
    case 1:
        mpWheelControl = static_cast<WheelControl*>(apController);
        break;
    default:
        break;
    }
}

// DWARF BrnSkidEffect.cpp:343. The three names are function-local statics (K_VOICE / K_SLOT / K_SEND, :345..:347): ARTIST builds them
// on the first call behind a guard word (0x8300C770, bits 1 / 2 / 4) ahead of everything else; the skids bank name is the player
// state manager's K_SKIDS_CONTENT_NAME (0x82FFBF74) and neither the state nor its manager is tested.
bool SkidEffect::Attach()
{
    static const CgsSound::Playback::Name K_VOICE("AEMS_Skids");
    static const CgsSound::Playback::Name K_SLOT("AEMS_Slot");
    static const CgsSound::Playback::Name K_SEND("Send01");

    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    const CgsSound::Logic::Content* lpSkidsContent = GetStateBase()->GetStateManager()->GetContent(K_SKIDS_CONTENT_NAME);
    CGS_ASSERT_AT(lpSkidsContent != 0, "lpSkidsContent", CGS_ARTIST_BRNSKIDEFFECT_FILE, 355);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = GetLogicModule();
    lParams.mpOnPostInit = &mSkidFunctorPointer;
    lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(K_VOICE.GetValue());
    lParams.mpContent = lpSkidsContent;
    lParams.mSlotName = static_cast<u32>(K_SLOT.GetValue());
    lParams.mSendName = static_cast<u32>(K_SEND.GetValue());
    lParams.mSubMixVoiceID = 1;
    lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170 (0x826F3E94)
    lParams.mReverbSubMixVoiceID = 2;
    lParams.miSendIndex = 0;
    mSkidsVoice.Create(lParams);
    mSkidsVoice.Play(0);

    // ARTIST performs this immediately as well as through OnPostInit.
    mSkidsVoice.SetParameter(1, 32767.0f, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[1]);  // 0x820AD310 (0x826F3ED0)
    mfOverallMax = 0.0f;
    mfSkidAzimuth = 16384.0f;  // 0x820B1C30 (0x826F3EFC)
    return true;
}
void SkidEffect::UpdateParams(f32)
{
    CGS_ASSERT(mpPhysicsControl != 0, "mpPhysicsControl");
    CGS_ASSERT(mpWheelControl != 0, "mpWheelControl");
    if (!mpPhysicsControl || !mpWheelControl)
        return;

    const BrnSound::Vehicles::VehicleData* lpRaw = mpPhysicsControl->GetRawPhysicsData();
    CGS_ASSERT(lpRaw != 0, "mpVehiclePhysicsData");
    if (!lpRaw)
        return;

    const BrnSound::Vehicles::Engines::PhysicsControl::PhysicsData& lrPhysics =
        mpPhysicsControl->GetPhysicsData();
    const WheelControl::WheelData& lrWheels = mpWheelControl->GetWheelData();

    const f32 lfYaw = lrPhysics.mYaw.GetCurrent();
    const f32 lfDrift = lpRaw->mfAbsDriftScale * 1024.0f;
    const f32 lfSpeed = rw::math::fpu::Max(lpRaw->mfSpeedMPH - 256.0f, 0.0f);

    mSkidsVoice.SetParameter(17, lfYaw, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[17]);
    mSkidsVoice.SetParameter(18, lfDrift, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[18]);
    mSkidsVoice.SetParameter(19, lrWheels.mbReverse ? 1.0f : 0.0f,
                             ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[19]);
    mSkidsVoice.SetParameter(16, lfSpeed, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[16]);
    mSkidsVoice.SetParameter(5, 16384.0f, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[5]);  // 0x820B1C30 (0x826B5E2C)

    SetMixerInputValue(0, MixerValue(lfYaw));
    SetMixerInputValue(1, MixerValue(lfDrift));
    SetMixerInputValue(2, MixerValue(lfSpeed));

    f32 lfBrakeMax = 0.0f;
    f32 lfLateralMax = 0.0f;
    f32 lfPeelMax = 0.0f;
    f32 lfOverallMax = 0.0f;
    for (s32 liSide = 0; liSide < WheelControl::E_MAX_SIDES; ++liSide)
    {
        const WheelControl::WheelSide& lrSide = lrWheels.maSide[liSide];
        const f32 lfBrake = lrSide.mfBrakeNormalized * 1024.0f;
        const f32 lfPeel = lrSide.mfPeelNormalized * 1024.0f;
        const f32 lfLateral = lrSide.mfLateralNormalized * 1024.0f;
        const f32 lfSurface = static_cast<f32>(lrSide.muRoadnoiseLoop);

        // ARTIST 0x826B5EFC / 0x826B5F54..0x826B60E8: this is the original
        // per-side TTY diagnostic, using the same 1024-scaled values sent to AEMS.
        if (KI_SKID_PRINT != 0)
        {
            CgsDev::Log::LogCombined& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
            lrLog << "[Brk: " << lfBrake
                  << "[Pel: " << lfPeel
                  << "[Lat: " << lfLateral << "]\t";
        }

        lfBrakeMax = rw::math::fpu::Max(lfBrakeMax, lfBrake);
        lfPeelMax = rw::math::fpu::Max(lfPeelMax, lfPeel);
        lfLateralMax = rw::math::fpu::Max(lfLateralMax, lfLateral);
        lfOverallMax = rw::math::fpu::Max(lfOverallMax, rw::math::fpu::Max(lfBrake, rw::math::fpu::Max(lfPeel, lfLateral)));

        const s32 liBase = (liSide == WheelControl::E_LEFT_HAND_SIDE) ? 6 : 11;
        mSkidsVoice.SetParameter(liBase + 1, lfBrake, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[liBase + 1]);
        mSkidsVoice.SetParameter(liBase + 2, lfPeel, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[liBase + 2]);
        mSkidsVoice.SetParameter(liBase + 3, lfLateral, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[liBase + 3]);
        mSkidsVoice.SetParameter(liBase, lfSurface, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[liBase]);
    }

    // The console emits one line terminator after both side records.
    if (KI_SKID_PRINT != 0)
        BrnSound::Debug::DebugComponent::mLogCombined << "\n";

    mbSkidsLatched.Update(std::fabs(lfLateralMax) > 1.1920929e-7f);
    if (mbSkidsLatched.GetCurrent() && !mbSkidsLatched.GetPrevious())
    {
        if (lpRaw->mfSteering > 0.01f)
            mfSkidAzimuth = 16384.0f;
        else if (lpRaw->mfSteering < -0.01f)
            mfSkidAzimuth = 49152.0f;
    }

    const f32 lfDelta = lfOverallMax - mfOverallMax;
    if (std::fabs(lfDelta) > 100.0f)
        lfOverallMax = mfOverallMax + ((lfDelta < 0.0f) ? -100.0f : 100.0f);
    mfOverallMax = lfOverallMax;

    SetMixerInputValue(3, MixerValue(lfPeelMax));
    SetMixerInputValue(4, MixerValue(lfBrakeMax));
    SetMixerInputValue(5, MixerValue(lfLateralMax));
    SetMixerInputValue(6, 0);
    SetMixerInputValue(7, MixerValue(mfOverallMax));
}

void SkidEffect::ProcessUpdate()
{
    const f32 lf32LateralVol = GetMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL);
    const f32 lf32BreakVol = GetMixerOutputValue(1, Nicotine::DMixIO::DMX_VOL);
    const f32 lf32PeelVol = GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    const f32 lf32Pitch = GetMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH);
    const f32 lf32ReverbSend = GetRWACMixerOutputValue(7, Nicotine::DMixIO::DMX_VOL);

    mSkidsVoice.SetParameter(2, lf32BreakVol, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[2]);
    mSkidsVoice.SetParameter(4, lf32LateralVol, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[4]);
    mSkidsVoice.SetParameter(3, lf32PeelVol, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[3]);
    mSkidsVoice.SetParameter(0, lf32Pitch, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[0]);
    mSkidsVoice.SetParameter(25, mfSkidAzimuth, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[25]);
    mSkidsVoice.SetGain(0, 1.0f, SendIndexes::AEMS_Skids::gaAEMS_SkidsSendNames[0]);
    mSkidsVoice.SetGain(1, lf32ReverbSend, SendIndexes::AEMS_Skids::gaAEMS_SkidsSendNames[1]);
    mSkidsVoice.Update();
}

// ARTIST 0x826F3F10: the detach-state switch every BrnEffectObject leaf uses (InAirEffect::Detach,
// TrafficSkid::Detach), falling through the valid states; the base Detach's result is ignored
// (`li r3,1` after it) and an out-of-range state returns false (0x826F3FA0).
bool SkidEffect::Detach()
{
    switch (meDetachState)
    {
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN;
        mSkidsVoice.Release();
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED;
        BrnSound::Logic::BrnEffectObject::Detach();
        return true;
    default:
        return false;
    }
}

void SkidEffect::OnPostInit(CgsSound::Logic::VoiceWrapper& arVoice)
{
    arVoice.GetVoice().SetParameter(24, 0.0f, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[24]);
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
