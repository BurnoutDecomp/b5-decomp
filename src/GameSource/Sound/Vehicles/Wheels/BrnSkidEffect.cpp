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

// DWARF BrnSkidEffect.cpp:38 / :45: both file-scope variables have external linkage (the dump prints `extern`).
// ARTIST holds them at 0x82FFB8B0 (read by SkidEffect::UpdateParams) and 0x82FFB8B4 (no reader in this unit), both zero.
u32 KI_SKID_PRINT = 0;
s32 KI_SMOOTH_AZIMUTH = 0;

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
// DWARF BrnSkidEffect.cpp:144 (_compile/BrnSoundUnity.cpp:38632). The statement sequence is the PS3 line table's:
// :151..:155 the player-car readings, :166..:172 the voice parameters and mixer inputs, :174..:179 the maxima, the
// two-side loop :180 (:182..:185 the side's values, :192 the diagnostic print, :201 the per-side voice parameters,
// then the overall maximum), :233 the print's line end, :242 / :246 the skid latch, :250..:256 the azimuth,
// :263 the overall-maximum clamp and :265..:269 the mixer inputs. There are no null guards: ARTIST reads
// mpPhysicsControl and mpWheelControl straight, and only the four header-inline GetRawPhysicsData asserts
// (BrnPhysicsControl.h:475, ARTIST 0x826B5CD8 / 0x826B5D20 / 0x826B6300 / 0x826B6348) fire.
// The mixer inputs are the int overload fed `(s32)value << 5` (fctiwz + slwi 5 at 0x826B5E54..0x826B5E68).
void SkidEffect::UpdateParams(f32 lf32TimeStep)
{
    f32 lfDriftScale = mpPhysicsControl->GetRawPhysicsData()->mfAbsDriftScale;
    const WheelControl::WheelData& lWheelData = mpWheelControl->GetWheelData();
    f32 lf32Yaw = mpPhysicsControl->GetPhysicsData().mYaw.GetCurrent();
    f32 lf32Drift = lfDriftScale * 1024.0f;  // 0x820B1B68
    f32 lf32Speed = rw::math::vpu::Min(mpPhysicsControl->GetRawPhysicsData()->mfSpeedMPH, 256.0f);  // 0x820ADBFC

    mSkidsVoice.SetParameter(17, lf32Yaw, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[17]);
    mSkidsVoice.SetParameter(18, lf32Drift, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[18]);
    mSkidsVoice.SetParameter(19, lWheelData.mbReverse ? 1.0f : 0.0f,
                             ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[19]);
    mSkidsVoice.SetParameter(16, lf32Speed, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[16]);
    mSkidsVoice.SetParameter(5, 16384.0f, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[5]);  // 0x820B1C30

    SetMixerInputValue(0, static_cast<s32>(lf32Yaw) << 5);
    SetMixerInputValue(1, static_cast<s32>(lf32Drift) << 5);
    SetMixerInputValue(2, static_cast<s32>(lf32Speed) << 5);

    f32 lf32LateralMax = 0.0f;
    f32 lf32BreakMax = 0.0f;
    f32 lf32PeelMax = 0.0f;
    f32 lf32SqualMax = 0.0f;
    f32 lfOverallMax = 0.0f;
    for (s32 i = 0; i < WheelControl::E_MAX_SIDES; ++i)
    {
        f32 lf32Lateral = lWheelData.maSide[i].mfLateralNormalized * 1024.0f;  // 0x820B1B68
        f32 lf32Break = lWheelData.maSide[i].mfBrakeNormalized * 1024.0f;  // 0x820B1B68
        f32 lf32Peel = lWheelData.maSide[i].mfPeelNormalized * 1024.0f;  // 0x820B1B68
        f32 lf32SurfaceId = static_cast<f32>(lWheelData.maSide[i].muRoadnoiseLoop);

        lf32LateralMax = rw::math::fpu::Max(lf32LateralMax, lf32Lateral);
        lf32PeelMax = rw::math::fpu::Max(lf32PeelMax, lf32Peel);
        lf32BreakMax = rw::math::fpu::Max(lf32BreakMax, lf32Break);

        if (KI_SKID_PRINT != 0)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "[Brk: " << lf32Break << "]\t"
                                                          << "[Pel: " << lf32Peel << "]\t"
                                                          << "[Lat: " << lf32Lateral << "]\t";
        }

        switch (i)
        {
        case WheelControl::E_LEFT_HAND_SIDE:
            mSkidsVoice.SetParameter(7, lf32Break, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[7]);
            mSkidsVoice.SetParameter(8, lf32Peel, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[8]);
            mSkidsVoice.SetParameter(9, lf32Lateral, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[9]);
            mSkidsVoice.SetParameter(6, lf32SurfaceId, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[6]);
            break;
        case WheelControl::E_RIGHT_HAND_SIDE:
            mSkidsVoice.SetParameter(12, lf32Break, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[12]);
            mSkidsVoice.SetParameter(13, lf32Peel, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[13]);
            mSkidsVoice.SetParameter(14, lf32Lateral, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[14]);
            mSkidsVoice.SetParameter(11, lf32SurfaceId, ParameterIndexes::AEMS_Skids::gaAEMS_SkidsParameterNames[11]);
            break;
        }

        lfOverallMax = rw::math::fpu::Max(lfOverallMax, lf32Break);
        lfOverallMax = rw::math::fpu::Max(lfOverallMax, lf32Peel);
        lfOverallMax = rw::math::fpu::Max(lfOverallMax, lf32Lateral);
    }

    if (KI_SKID_PRINT != 0)
        BrnSound::Debug::DebugComponent::mLogCombined << "\n";

    if (rw::math::fpu::IsZero(lf32LateralMax))
    {
        mbSkidsLatched = false;
    }
    else
    {
        mbSkidsLatched = true;
        if (mbSkidsLatched.HasChangedTo(true))
        {
            if (mpPhysicsControl->GetRawPhysicsData()->mfSteering > 0.01f)  // 0x82002138
                mfSkidAzimuth = 16384.0f;
            else if (mpPhysicsControl->GetRawPhysicsData()->mfSteering < -0.01f)  // 0x8201FDB8
                mfSkidAzimuth = 49152.0f;  // 0x820B1C14
        }
    }

    mfOverallMax = (rw::math::vpu::Abs(lfOverallMax - mfOverallMax) > 100.0f)  // 0x820049E0
        ? mfOverallMax + rw::math::fpu::Sgn(lfOverallMax - mfOverallMax) * 100.0f  // 0x820049E0
        : lfOverallMax;

    SetMixerInputValue(3, static_cast<s32>(lf32PeelMax) << 5);
    SetMixerInputValue(4, static_cast<s32>(lf32BreakMax) << 5);
    SetMixerInputValue(5, static_cast<s32>(lf32LateralMax) << 5);
    SetMixerInputValue(6, static_cast<s32>(lf32SqualMax) << 5);
    SetMixerInputValue(7, static_cast<s32>(mfOverallMax) << 5);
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
