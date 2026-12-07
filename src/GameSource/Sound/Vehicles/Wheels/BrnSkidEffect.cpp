#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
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
const u32 KAU_SKID_PARAMETERS[26] =
{
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_pitch")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_vol_overall")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_vol_break")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_vol_peel")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_vol_lat")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_stereo_sep")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_surface_type_l")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_break_l")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_peel_l")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_lat_l")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_squall_l")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_surface_type_r")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_break_r")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_peel_r")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_lat_r")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_squall_r")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_speed")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_yaw")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_drift")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_reverse")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_filter_fx_lopass")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_filter_fx_hipass")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_filter_fx_dry")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_filter_fx_wet")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_car_type")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_lat_azimuth")),
};

// PROVISIONAL NAME: no DWARF/PS3/SDK name found; the skid voice's send names {Send01, ReverbSend}
// (ARTIST reads them as one pair, 0x83008388 / 0x8300838C, in ProcessUpdate 0x826E5234 / 0x826E524C).
const u32 KAU_SKID_SENDS[2] =
{
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01")),
    static_cast<u32>(CgsSound::Playback::Name::MakeHash("ReverbSend")),
};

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

bool SkidEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    CgsSound::Logic::Content* lpSkidsContent = 0;
    if (GetStateBase() && GetStateBase()->GetStateManager())
    {
        const CgsSound::Playback::Name lContentName("Skids.abi");
        lpSkidsContent = GetStateBase()->GetStateManager()->GetContent(lContentName);
    }
    CGS_ASSERT_AT(lpSkidsContent != 0, "lpSkidsContent", CGS_ARTIST_BRNSKIDEFFECT_FILE, 355);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = GetLogicModule();
    lParams.mpOnPostInit = &mSkidFunctorPointer;
    lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_Skids"));
    lParams.mpContent = lpSkidsContent;
    lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("AEMS_Slot"));
    lParams.mSendName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));  // ARTIST hashes it here (0x826F3DD8)
    lParams.mSubMixVoiceID = 1;
    lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170 (0x826F3E94)
    lParams.mReverbSubMixVoiceID = 2;
    lParams.miSendIndex = 0;
    mSkidsVoice.Create(lParams);
    mSkidsVoice.Play(0);

    // ARTIST performs this immediately as well as through OnPostInit.
    mSkidsVoice.SetParameter(1, 32767.0f, &KAU_SKID_PARAMETERS[1]);
    mfOverallMax = 0.0f;
    mfSkidAzimuth = 16384.0f;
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

    mSkidsVoice.SetParameter(17, lfYaw, &KAU_SKID_PARAMETERS[17]);
    mSkidsVoice.SetParameter(18, lfDrift, &KAU_SKID_PARAMETERS[18]);
    mSkidsVoice.SetParameter(19, lrWheels.mbReverse ? 1.0f : 0.0f,
                             &KAU_SKID_PARAMETERS[19]);
    mSkidsVoice.SetParameter(16, lfSpeed, &KAU_SKID_PARAMETERS[16]);
    mSkidsVoice.SetParameter(5, 16384.0f, &KAU_SKID_PARAMETERS[5]);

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
        mSkidsVoice.SetParameter(liBase + 1, lfBrake, &KAU_SKID_PARAMETERS[liBase + 1]);
        mSkidsVoice.SetParameter(liBase + 2, lfPeel, &KAU_SKID_PARAMETERS[liBase + 2]);
        mSkidsVoice.SetParameter(liBase + 3, lfLateral, &KAU_SKID_PARAMETERS[liBase + 3]);
        mSkidsVoice.SetParameter(liBase, lfSurface, &KAU_SKID_PARAMETERS[liBase]);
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
    const f32 lfLateralVolume = GetMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL);
    const f32 lfBrakeVolume = GetMixerOutputValue(1, Nicotine::DMixIO::DMX_VOL);
    const f32 lfPeelVolume = GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    const f32 lfPitch = GetMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH);
    const f32 lfReverbSend =
        GetMixerOutputValue(7, Nicotine::DMixIO::DMX_VOL) / 32767.0f;

    mSkidsVoice.SetParameter(2, lfBrakeVolume, &KAU_SKID_PARAMETERS[2]);
    mSkidsVoice.SetParameter(4, lfLateralVolume, &KAU_SKID_PARAMETERS[4]);
    mSkidsVoice.SetParameter(3, lfPeelVolume, &KAU_SKID_PARAMETERS[3]);
    mSkidsVoice.SetParameter(0, lfPitch, &KAU_SKID_PARAMETERS[0]);
    mSkidsVoice.SetParameter(25, mfSkidAzimuth, &KAU_SKID_PARAMETERS[25]);
    mSkidsVoice.SetGain(0, 1.0f, &KAU_SKID_SENDS[0]);
    mSkidsVoice.SetGain(1, lfReverbSend, &KAU_SKID_SENDS[1]);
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
    arVoice.SetParameter(24, 0.0f, &KAU_SKID_PARAMETERS[24]);
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
