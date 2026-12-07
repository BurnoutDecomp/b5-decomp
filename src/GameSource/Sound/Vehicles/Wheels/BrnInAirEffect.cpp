#include "GameSource/Sound/Vehicles/Wheels/BrnInAirEffect.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameSource/Director/Camera/Camera.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameSource/Sound/Collision/BrnCollisionStateManager.h"
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Traffic/BrnTrafficState.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficSkid.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Min / Max / Clamp
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#define CGS_ARTIST_BRNINAIREFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Wheels/BrnInAirEffect.cpp"
namespace BrnSound
{
namespace Vehicles
{
namespace Wheels
{
// Original menu storage (82FFB8BC,82F2CD88,82F2F720..72C). ARTIST's CRT
// 82C62790 copies the four authored slope values into a distinct Slope object;
// editing this parameter block must not silently rebuild that copied object.
bool KB_DEBUG_SPEW_RAMP_LAUNCH = false;
f32 gfFORCE_RAMP_LUNCH = -1.0f;
CgsSound::Utils::SlopeParams K_RAMP_LAUNCH_PARAMS(30.0f, 180.0f, 500.0f, 150.0f);

namespace
{
const f32 KF_TIME_IN_AIR_FOR_JUMP = 0.15f;
const f32 KF_JUMP_CAMERA_LANDING_WINDOW = 0.5f;
const f32 KF_COMPRESSION_MIN_RATE = 0.05f;
const f32 KF_COMPRESSION_MAX_RATE = 0.15f;
const f32 KF_COMPRESSION_MAX_VOLUME = 2.0f;
const f32 KF_MIN_TIME_SINCE_RESET = 0.5f;

// PROVISIONAL NAME: no DWARF/PS3/SDK name found; the in-air voices' send name.
const u32 KU_INAIR_SEND = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("Send01"));
const u32 KU_SPLICE_PITCH = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Pitch~"));
const u32 KU_SPLICE_AZIMUTH = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Azimuth~"));
const u32 KU_AEMS_VOLUME = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("AEMS_volume"));
const u32 KU_AEMS_PITCH = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("AEMS_pitch"));
const u32 KU_AEMS_AZIMUTH = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("AEMS_azimuth"));
const u32 KU_AEMS_TIME_IN_AIR = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("AEMS_timeinair"));
const u32 KU_AEMS_SPEED = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("AEMS_speed"));
const u32 KU_AEMS_HEIGHT = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("AEMS_height"));

u32 guSmallLandingRoundRobin = 0;
u32 guSuspensionRoundRobin = 0;
u32 guCrashLandingRoundRobin = 0;
u32 guJunkyardLandingRoundRobin = 0;
u32 guJumpCamLandingRoundRobin = 0;

CgsSound::Logic::VoiceWrapper::CreateParams MakeSplicerParams(
    CgsSound::Logic::Module* apModule,
    const CgsSound::Logic::Content* apContent)
{
    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = apModule;
    lParams.mFactoryName = static_cast<u32>(
        CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec"));
    lParams.mpContent = apContent;
    lParams.mSlotName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~"));
    lParams.mSendName = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());
    lParams.mSubMixVoiceID = 1;
    lParams.miSendIndex = 0;
    return lParams;
}

void SetSplicerVoiceParams(CgsSound::Logic::VoiceWrapper& arVoice,
                           f32 afGain, f32 afPitch, f32 afAzimuth)
{
    if (!arVoice.IsPlaying())
        return;

    arVoice.SetGain(0, afGain, &KU_INAIR_SEND);
    arVoice.SetParameter(0, afPitch, &KU_SPLICE_PITCH);
    arVoice.SetParameter(1, afAzimuth, &KU_SPLICE_AZIMUTH);
}
}

void InAirEffect::SuspensionStatus::Clear()
{
    mfSuspensionHeight = 0.0f;
    meSuspensionLatchedState = E_NONE;
    mSuspensionDelta.Flush(0.0f);
}

InAirEffect::InAirPhysicsData::InAirPhysicsData()
    : mIsOnGround(false)
    , mfTimeInAir(0.0f)
    , mfTimeSinceReset(0.0f)
    , mbIsCrashing(false)
{
    for (u32 luWheel = 0; luWheel < 4; ++luWheel)
    {
        maWheelOnGround[luWheel].Flush(false);
        mafSuspensionHeights[luWheel] = 0.0f;
    }
}

InAirEffect::InAirEffect()
    : BrnSound::Logic::BrnEffectObject()
    , mpWheelControl(0)
    , mpPhysicsControl(0)
    , mInAirVoice()
    , mLandingVoices()
    , mHardLandingVoice()
    , mJunkyardLandingSweetnerVoice()
    , mJumpCamLandingVoice()
    , mLaunchFunctionPointer()
    , mBin()
    , muRoundRobin(0)
    , mpCollisionMgr(0)
    , mfTimeSinceJumpCamera(0.0f)
    , mPhysicsData()
{
}

InAirEffect::~InAirEffect()
{
}

// ARTIST 0x82F2F6F0: {0x10090, "InAirEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> InAirEffect::sTypeInfo(
    0x10090, "InAirEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &InAirEffect::CreateObject);

CgsSound::Logic::EffectObject* InAirEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) InAirEffect();
    else
        return new (sTypeInfo.typeName, true) InAirEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* InAirEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* InAirEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* InAirEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 InAirEffect::GetController(s32 aiSlot)
{
    if (aiSlot == 0)
        return 1;
    if (aiSlot == 1)
        return 0;
    return -1;
}

void InAirEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    if (!apController)
        return;

    if (apController->GetEffectID() == 0)
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
    else if (apController->GetEffectID() == 1)
        mpWheelControl = static_cast<WheelControl*>(apController);
}

void InAirEffect::SetupLoadData()
{
    LoadAsset("sound\\aems\\InAir.bundle", 0,
              BrnSound::Logic::ResourceRegistrar::E_DATA);
}

bool InAirEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    mfTimeSinceJumpCamera = 0.0f;
    // The player/non-player splits below test the owning state manager's id
    // (1 = player vehicle), not the state's instance number: a traffic or AI
    // state's instance 1 must not take the player path.
    if (GetStateId() == 1)
    {
        mfSuspensionSensitivity = 0.05f;
        mfSuspensionThreshold = 0.15f;
    }
    else
    {
        mfSuspensionSensitivity = 0.01f;
        mfSuspensionThreshold = 0.05f;
    }

    mLandingVoices.Prepare(GetLogicModule());

    if (GetStateId() == 1)
    {
        // The bank comes from the player state manager (mapStateManagers[1]),
        // which owns inair.abi.
        CgsSound::Logic::Content* lpContent = 0;
        CgsSound::Logic::StateManager* lpPlayerStateMan =
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
                ->GetEnvironment().GetStateManager(1);
        if (lpPlayerStateMan)
        {
            lpContent = lpPlayerStateMan->GetContent(
                CgsSound::Playback::Name("inair.abi"));
        }
        CGS_ASSERT(lpContent != 0, "lpContent");

        CgsSound::Logic::VoiceWrapper::CreateParams lParams;
        lParams.mpLogicModule = GetLogicModule();
        lParams.mFactoryName = static_cast<u32>(
            CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
        lParams.mVoiceSpecName = static_cast<u32>(
            CgsSound::Playback::Name::MakeHash("AEMS_PlayInAir"));
        lParams.mpContent = lpContent;
        lParams.mSlotName = static_cast<u32>(
            CgsSound::Playback::Name::MakeHash("AEMS_Slot"));
        lParams.mSendName = static_cast<u32>(
            CgsSound::Playback::K_DefaultSendName.GetValue());
        lParams.mSubMixVoiceID = 1;
        lParams.miSendIndex = 0;
        mInAirVoice.Create(lParams);
        mInAirVoice.Play(0);
        mInAirVoice.SetParameter(5, 0.0f, &KU_AEMS_HEIGHT);
    }

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    CGS_ASSERT(lpModule != 0, "lpLogicModule");
    if (lpModule)
    {
        mpCollisionMgr = static_cast<BrnSound::Logic::Collision::CollisionStateManager*>(
            lpModule->GetEnvironment().GetStateManager(5));
        mBin.ChangeWithDefault(lpModule->GetGlobalData().InAirCrashBin());
    }
    CGS_ASSERT_AT(mpCollisionMgr != 0, "mpCollisionMgr", CGS_ARTIST_BRNINAIREFFECT_FILE, 815);
    CGS_ASSERT_AT(mBin.mNumCollisionsMedium() > 0,
               "mBin.mNumCollisionsMedium() > 0", CGS_ARTIST_BRNINAIREFFECT_FILE, 818);

    for (u32 luWheel = 0; luWheel < 4; ++luWheel)
        mSuspensionStatus[luWheel].Clear();
    return true;
}

bool InAirEffect::Detach()
{
    // ARTIST @0x826F47D0 receives the EffectObject subobject view (+4 from the
    // complete object). Its detach-state switch falls through all valid states;
    // preserve the resource release order, including VoicePoolBase at adjusted +0x90.
    switch (meDetachState)
    {
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN;
        mInAirVoice.Release();
        mLandingVoices.Release();
        mJunkyardLandingSweetnerVoice.Release();
        mJumpCamLandingVoice.Release();
        mHardLandingVoice.Release();
        mpCollisionMgr = 0;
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

void InAirEffect::ProcessUpdate()
{
    const f32 lfLandingGain =
        GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL) / 32767.0f;
    const f32 lfPitch =
        GetMixerOutputValue(1, Nicotine::DMixIO::DMX_PITCH) / 4096.0f;
    const f32 lfAzimuth =
        GetMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL) / 32767.0f;

    mLandingVoices.SetGain(0, lfLandingGain, CgsSound::Playback::Name(static_cast<uintptr_t>(KU_INAIR_SEND)));
    mLandingVoices.SetParameter(0, lfPitch, CgsSound::Playback::Name(static_cast<uintptr_t>(KU_SPLICE_PITCH)));
    mLandingVoices.SetParameter(1, lfAzimuth, CgsSound::Playback::Name(static_cast<uintptr_t>(KU_SPLICE_AZIMUTH)));

    SetSplicerVoiceParams(
        mJumpCamLandingVoice,
        GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL) *
            mfJumpCamLandingVoiceSecondGain,
        lfPitch, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL));
    SetSplicerVoiceParams(
        mHardLandingVoice,
        GetRWACMixerOutputValue(12, Nicotine::DMixIO::DMX_VOL) *
            mfHardLandingVoiceSecondGain,
        lfPitch, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL));
    SetSplicerVoiceParams(
        mJunkyardLandingSweetnerVoice,
        GetRWACMixerOutputValue(12, Nicotine::DMixIO::DMX_VOL) *
            mfJunkyardLandingSweetnerVoiceSecondGain,
        lfPitch, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL));

    if (mInAirVoice.IsPlaying())
    {
        mInAirVoice.SetParameter(
            0, GetMixerOutputValue(3, Nicotine::DMixIO::DMX_VOL), &KU_AEMS_VOLUME);
        mInAirVoice.SetParameter(
            1, GetMixerOutputValue(4, Nicotine::DMixIO::DMX_PITCH), &KU_AEMS_PITCH);
        mInAirVoice.SetParameter(
            2, GetMixerOutputValue(5, Nicotine::DMixIO::DMX_VOL), &KU_AEMS_AZIMUTH);
        mInAirVoice.SetParameter(
            3, mPhysicsData.mfTimeInAir.GetCurrent() * 1000.0f, &KU_AEMS_TIME_IN_AIR);
        if (mpPhysicsControl && mpPhysicsControl->GetRawPhysicsData())
        {
            mInAirVoice.SetParameter(
                4, mpPhysicsControl->GetRawPhysicsData()->mfSpeedMPH, &KU_AEMS_SPEED);
        }
    }
}

void InAirEffect::UpdateParams(f32 afTimeStep)
{
    SetMixerInputValue(0, 0);
    SetMixerInputValue(2, 0);
    SetMixerInputValue(1, 0);
    SetMixerInputValue(0, 0);

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    BrnSound::Module::Io::LogicInputBuffer* lpInput =
        lpModule ? lpModule->GetBrnInputStructure() : 0;
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_BRNINAIREFFECT_FILE, 205);
    if (GetStateId() == 1 && lpInput && lpInput->GetDirectorCamera() &&
        (lpInput->GetDirectorCamera()->mState_uFlags & 0x80) != 0)
    {
        mfTimeSinceJumpCamera = 0.0f;
    }
    else
    {
        mfTimeSinceJumpCamera += afTimeStep;
    }

    UpdatePhysicsData(afTimeStep);
    UpdateWheelLandings(afTimeStep);
    if (GetStateId() == 0 || GetStateId() == 1)
        UpdateSuspensionSqueeks(afTimeStep);

    mInAirVoice.Update();
    mJunkyardLandingSweetnerVoice.Update();
    mJumpCamLandingVoice.Update();
    mLandingVoices.Update();
    mHardLandingVoice.Update();
}

void InAirEffect::UpdatePhysicsData(f32 afTimeStep)
{
    CGS_ASSERT(mpWheelControl != 0, "mpWheelControl");
    CGS_ASSERT(mpPhysicsControl != 0, "mpPhysicsControl");
    if (!mpWheelControl || !mpPhysicsControl)
        return;

    mPhysicsData.mIsOnGround = mpWheelControl->IsOnGround();
    const BrnSound::Vehicles::VehicleData* lpRaw =
        mpPhysicsControl->GetRawPhysicsData();
    CGS_ASSERT(lpRaw != 0, "mpVehiclePhysicsData");
    if (!lpRaw)
        return;

    for (s32 liWheel = 0; liWheel < 4; ++liWheel)
    {
        mPhysicsData.maWheelOnGround[liWheel] =
            mpWheelControl->GetSingleWheelStatus(liWheel).mIsOnGround;
        mPhysicsData.mafSuspensionHeights[liWheel] =
            lpRaw->maWheels[liWheel].mfSuspensionHeight;
    }

    const f32 lfPreviousTime = mPhysicsData.mfTimeInAir.GetCurrent();
    mPhysicsData.mfTimeInAir.Update(
        mPhysicsData.mIsOnGround.GetCurrent() ? 0.0f : lfPreviousTime + afTimeStep);
    mPhysicsData.mfTimeSinceReset =
        mpPhysicsControl->GetPhysicsData().mfTimeSinceRespawn;
    mPhysicsData.mbIsCrashing = lpRaw->mbCrashing;
}

void InAirEffect::UpdateWheelLandings(f32)
{
    bool lbWheelJustLanded = false;
    for (u32 luWheel = 0; luWheel < 4; ++luWheel)
    {
        const CgsSound::Utils::DataPoint<bool>& lrWheel =
            mPhysicsData.maWheelOnGround[luWheel];
        if (lrWheel.GetCurrent() && !lrWheel.GetPrevious())
        {
            lbWheelJustLanded = true;
            break;
        }
    }

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());

    if (lbWheelJustLanded)
    {
        PlayLanding(mPhysicsData.mbIsCrashing
                        ? BrnSound::Logic::Collision::E_COLLISION_SPLICE_CRASH_LANDINGS
                        : BrnSound::Logic::Collision::E_COLLISION_SPLICE_SMALL_LANDINGS,
                    1.0f);
        SetMixerInputValue(0, 0x7FFF);

        if (GetStateId() == 1 && lpModule)
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(14, 0, 0, 2,
                CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = false;
            lpModule->PostMessage(lMessage);
        }
    }

    if (mPhysicsData.mIsOnGround.GetCurrent())
    {
        if (mPhysicsData.mfTimeInAir.GetPrevious() > KF_TIME_IN_AIR_FOR_JUMP)
        {
            PlayLanding(
                BrnSound::Logic::Collision::E_COLLISION_SPLICE_HARD_LANDINGS, 1.0f);
            SetMixerInputValue(1, 0x7FFF);

            if (GetStateId() == 0)
            {
                PlayLanding(
                    BrnSound::Logic::Collision::E_COLLISION_SPLICE_JUNKYARD_LANDING_SWEETNER,
                    1.0f);
                SetMixerInputValue(0, 0x7FFF);
            }

            if (GetStateId() != 0 &&
                mfTimeSinceJumpCamera < KF_JUMP_CAMERA_LANDING_WINDOW)
            {
                PlayJumpCamLanding();
            }
        }
    }
    else if (mPhysicsData.mfTimeInAir.GetCurrent() > KF_TIME_IN_AIR_FOR_JUMP)
    {
        SetMixerInputValue(2, 0x7FFF);
        if (GetStateId() == 1 && lpModule)
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(14, 0, 0, 2,
                CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = true;
            lpModule->PostMessage(lMessage);
        }
    }
}

void InAirEffect::UpdateSuspensionSqueeks(f32)
{
    for (u32 luWheel = 0; luWheel < 4; ++luWheel)
    {
        SuspensionStatus& lrStatus = mSuspensionStatus[luWheel];
        const f32 lfPreviousHeight = lrStatus.mfSuspensionHeight;
        const f32 lfCurrentHeight = mPhysicsData.mafSuspensionHeights[luWheel];
        lrStatus.mfSuspensionHeight = lfCurrentHeight;
        lrStatus.mSuspensionDelta.Record(lfCurrentHeight - lfPreviousHeight);

        if (lfCurrentHeight <= mfSuspensionThreshold)
        {
            lrStatus.meSuspensionLatchedState = SuspensionStatus::E_NONE;
            continue;
        }

        const f32 lfAverage = lrStatus.mSuspensionDelta.GetAverage();
        if (lrStatus.meSuspensionLatchedState == SuspensionStatus::E_NONE &&
            lfAverage > mfSuspensionSensitivity)
        {
            const f32 lfClamped = rw::math::fpu::Max(
                KF_COMPRESSION_MIN_RATE,
                rw::math::fpu::Min(KF_COMPRESSION_MAX_RATE, lfAverage));
            const f32 lfFraction =
                (lfClamped - KF_COMPRESSION_MIN_RATE) /
                (KF_COMPRESSION_MAX_RATE - KF_COMPRESSION_MIN_RATE);
            PlayLanding(
                BrnSound::Logic::Collision::E_COLLISION_SPLICE_SUSPENSION,
                1.0f + lfFraction * (KF_COMPRESSION_MAX_VOLUME - 1.0f));
        }
        lrStatus.meSuspensionLatchedState = SuspensionStatus::E_COMPRESSED;
    }
}

BrnSound::Logic::BrnEffectObject::SampleTag InAirEffect::GetSampleLandingId(
    BrnSound::Logic::Collision::ECollisionSpliceTags aeTag)
{
    BrnSound::Logic::BrnEffectObject::SampleTag lTag;
    lTag.Construct();

    switch (aeTag)
    {
    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_SUSPENSION:
        GetSampleTag(1, 1, guSuspensionRoundRobin++, lTag);
        break;

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_HARD_LANDINGS:
    {
        u16 lauSamples[32];
        BrnSound::Logic::Collision::CrashBinUtils<Attrib::Gen::crashbin> lUtils;
        const u32 luCount = lUtils.GetSampleIds(
            &mBin, &Attrib::Gen::crashbin::mNumCollisionsMedium,
            &Attrib::Gen::crashbin::mCollisionsMedium, lauSamples, 32);
        if (luCount)
        {
            lTag.miSampleIndex = static_cast<s16>(lauSamples[muRoundRobin % luCount]);
            ++muRoundRobin;
            lTag.mfVolume = 1.0f;
        }
        break;
    }

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_CRASH_LANDINGS:
        GetSampleTag(1, 3, guCrashLandingRoundRobin++, lTag);
        break;

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_JUNKYARD_LANDING_SWEETNER:
        GetSampleTag(1, 4, guJunkyardLandingRoundRobin++, lTag);
        break;

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_SMALL_LANDINGS:
    default:
        GetSampleTag(1, 0, guSmallLandingRoundRobin++, lTag);
        break;
    }
    return lTag;
}

void InAirEffect::PlayLanding(
    BrnSound::Logic::Collision::ECollisionSpliceTags aeTag,
    f32 afVolumeModifier)
{
    if (mPhysicsData.mfTimeSinceReset <= KF_MIN_TIME_SINCE_RESET || !mpCollisionMgr)
        return;

    const BrnSound::Logic::BrnEffectObject::SampleTag lTag =
        GetSampleLandingId(aeTag);
    if (lTag.miSampleIndex < 0)
        return;

    const CgsSound::Logic::VoiceWrapper::CreateParams lParams = MakeSplicerParams(
        GetLogicModule(),
        &mpCollisionMgr->GetSplicerBank(
            BrnSound::Logic::Collision::E_COLLISION_SPLICE_BANK_COLLISION));

    if (aeTag == BrnSound::Logic::Collision::E_COLLISION_SPLICE_HARD_LANDINGS)
    {
        if (mHardLandingVoice.IsAlive())
            mHardLandingVoice.Release();
        mHardLandingVoice.Create(lParams);
        mHardLandingVoice.Play(static_cast<u16>(lTag.miSampleIndex));
        mfHardLandingVoiceSecondGain = lTag.mfVolume * afVolumeModifier;
    }
    else if (aeTag ==
             BrnSound::Logic::Collision::E_COLLISION_SPLICE_JUNKYARD_LANDING_SWEETNER)
    {
        if (mJunkyardLandingSweetnerVoice.IsAlive())
            mJunkyardLandingSweetnerVoice.Release();
        mJunkyardLandingSweetnerVoice.Create(lParams);
        mJunkyardLandingSweetnerVoice.Play(static_cast<u16>(lTag.miSampleIndex));
        mfJunkyardLandingSweetnerVoiceSecondGain =
            lTag.mfVolume * afVolumeModifier;
    }
    else
    {
        // DWARF BrnInAirEffect.cpp:609 `lPooledVoice` (the pool hands back a reference).
        CgsSound::Logic::PooledVoice& lPooledVoice = mLandingVoices.GetFreeVoice();
        lPooledVoice.mfSecondaryGain = 1.0f;
        lPooledVoice.mWrapper.Create(lParams);
        lPooledVoice.muAge = 0;
        lPooledVoice.mbInUse = 1;
        lPooledVoice.mWrapper.Play(static_cast<u16>(lTag.miSampleIndex));
        lPooledVoice.SetSecondaryGain(lTag.mfVolume * afVolumeModifier);
    }
}

void InAirEffect::PlayJumpCamLanding()
{
    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    BrnSound::Logic::GlobalStateManager* lpGlobal = lpModule
        ? static_cast<BrnSound::Logic::GlobalStateManager*>(
              lpModule->GetEnvironment().GetStateManager(0))
        : 0;
    CGS_ASSERT_AT(lpGlobal != 0, "lpGlobalStateMgr", CGS_ARTIST_BRNINAIREFFECT_FILE, 640);
    if (!lpGlobal || mPhysicsData.mfTimeSinceReset <= KF_MIN_TIME_SINCE_RESET)
        return;

    if (mJumpCamLandingVoice.IsAlive())
        mJumpCamLandingVoice.Release();

    BrnSound::Logic::BrnEffectObject::SampleTag lTag;
    lTag.Construct();
    if (!GetSampleTag(4, 3, guJumpCamLandingRoundRobin++, lTag) ||
        lTag.miSampleIndex < 0)
        return;

    const CgsSound::Logic::VoiceWrapper::CreateParams lParams = MakeSplicerParams(
        GetLogicModule(), &lpGlobal->GetPresentationSpliceBank());
    mJumpCamLandingVoice.Create(lParams);
    mJumpCamLandingVoice.Play(static_cast<u16>(lTag.miSampleIndex));
    mfJumpCamLandingVoiceSecondGain = lTag.mfVolume;
}

// Descriptor {0x30030, "TrafficInAir", InAirEffect's descriptor, &CreateObject}.
// FLAG: InAirEffect's descriptor is registered in BrnVehicleAudioRegistration.cpp
// and not reachable from here, so the chain starts at EffectObject's (the
// JunkyardInAirEffect precedent). TrafficInAir is the only effect-3 descriptor of
// the traffic state, so the base chain never arbitrates its lookup.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
TrafficInAir::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
TrafficInAir::GetTypeInfo() const
{
    return &sTypeInfo;
}

// MemBase::operator new(0x3F8, "TrafficInAir", flavour) + the constructor; returns
// the EffectObject view (+0x04).
CgsSound::Logic::EffectObject* TrafficInAir::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) TrafficInAir();
    else
        return new (sTypeInfo.typeName, true) TrafficInAir();
}

TrafficInAir::TrafficInAir()
    : InAirEffect()
    , mpTrafficEntity(0)
{
}

// ARTIST 0x82F2F710: {0x30030, "TrafficInAir", InAirEffect, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> TrafficInAir::sTypeInfo(
    0x30030, "TrafficInAir", &BrnSound::Vehicles::Wheels::InAirEffect::sTypeInfo, &TrafficInAir::CreateObject);

const char* TrafficInAir::GetTypeName() const
{
    return sTypeInfo.typeName;
}

bool TrafficInAir::Attach()
{
    if (!InAirEffect::Attach())
        return false;

    BrnSound::Logic::Traffic::TrafficState* lpState =
        static_cast<BrnSound::Logic::Traffic::TrafficState*>(GetStateBase());
    CGS_ASSERT_AT(lpState != 0,
        "lpState",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../Sound/Vehicles/Wheels/BrnInAirEffect.cpp", 1123 /* ARTIST 0x826F48EC */);

    mpTrafficEntity = lpState->GetTrafficEntity();
    return true;
}

// DWARF BrnInAirEffect.cpp:1140 Clear(): `mIsOnGround = true`, a `uint32_t liWheelIndex` loop of DataPoint<bool>
// assignments, `mfTimeInAir = 0`. ARTIST inlines it into UpdatePhysicsData (0x826B72D4..0x826B732C) and the loop
// updates the element one past maWheelOnGround[3] (+0x3CA, the padding before mafSuspensionHeights) on all four
// passes, with the same element each time.
void TrafficInAir::Clear()
{
    mPhysicsData.mIsOnGround = true;
    for (u32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
        mPhysicsData.maWheelOnGround[4] = true;
    mPhysicsData.mfTimeInAir = CgsSound::Utils::DataPoint<f32>(0.0f);
    mPhysicsData.mbIsCrashing = false;
}

// DWARF BrnInAirEffect.cpp:1167. Only a physical car is tracked. ARTIST adds an arm the PS3 DWARF does not have:
// while the replay sound serialiser plays back (modes 4 / 5 / 6, BaseSerialiser::IsPlaying) the wheel flags and the
// crash flag come from the recorded entity state (GetTrafficEnt) and the suspension heights are not touched;
// otherwise the live PhysicalTrafficState path of the DWARF runs. The shared tail updates mfTimeInAir and takes
// mfTimeSinceReset from the physics control's slot (+0x68 = PhysicsData::mfTimeSinceRespawn, 0x826B72BC); nothing
// updated: Clear.
void TrafficInAir::UpdatePhysicsData(f32 lfTimeStep)
{
    bool lbUpdated = false;
    if (mpTrafficEntity->mbIsPhysical)
    {
        BrnReplays::SoundSerialiser& lrSerialiser =
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetSoundSerialiser();
        if (lrSerialiser.IsPlaying())
        {
            BrnReplays::SoundSerialiserTrafficEntityState* lpState =
                lrSerialiser.GetTrafficEnt(mpTrafficEntity->mEntityId);
            if (lpState)
            {
                lbUpdated = true;
                mPhysicsData.mIsOnGround = false;
                for (u32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
                {
                    mPhysicsData.maWheelOnGround[liWheelIndex] = lpState->mabIsOnGround[liWheelIndex];
                    if (mPhysicsData.maWheelOnGround[liWheelIndex].GetCurrent())
                        mPhysicsData.mIsOnGround = true;
                }
                mPhysicsData.mbIsCrashing = lpState->mbIsCrashing;
            }
        }
        else
        {
            const BrnSound::Module::Io::LogicInputBuffer* lpInputBuffer =
                static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetBrnInputStructure();
            CGS_ASSERT_AT(lpInputBuffer != 0, "lpInputBuffer", CGS_ARTIST_BRNINAIREFFECT_FILE, 1205);
            const BrnSound::Module::Io::RootInputBuffer::PhysicalTrafficStateQueue*
                lpPhysicalTrafficStates = lpInputBuffer->GetPhysicalTrafficStates();

            const s32 liPhysicalIndex =
                BrnSound::Logic::Traffic::TrafficSkid::FindPhysicalTrafficState(
                    lpPhysicalTrafficStates, mpTrafficEntity->mEntityId);
            if (liPhysicalIndex != -1)
            {
                lbUpdated = true;
                const BrnPhysics::Vehicle::PhysicalTrafficState& lPhysicalTrafficState =
                    lpPhysicalTrafficStates->GetEvent(liPhysicalIndex);

                mPhysicsData.mIsOnGround = false;
                for (u32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
                {
                    mPhysicsData.maWheelOnGround[liWheelIndex] =
                        lPhysicalTrafficState.maWheels[liWheelIndex].mRoadContact.mbIsOnGround;
                    mPhysicsData.mafSuspensionHeights[liWheelIndex] =
                        lPhysicalTrafficState.maWheels[liWheelIndex].mfSuspensionHeight;
                    if (mPhysicsData.maWheelOnGround[liWheelIndex].GetCurrent())
                        mPhysicsData.mIsOnGround = true;
                }

                mPhysicsData.mbIsCrashing = false;
                if (lPhysicalTrafficState.mbIsFatallyCrashing)
                {
                    mPhysicsData.mbIsCrashing =
                        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetBrnInputStructure()
                            ->GetVehicleInterface()->IsPlayerCarFatalyCrashing();
                }
            }
        }
    }

    if (lbUpdated)
    {
        if (mPhysicsData.mIsOnGround.GetCurrent())
            mPhysicsData.mfTimeInAir = 0.0f;
        else
            mPhysicsData.mfTimeInAir = mPhysicsData.mfTimeInAir.GetCurrent() + lfTimeStep;
        mPhysicsData.mfTimeSinceReset = mpPhysicsControl->GetPhysicsData().mfTimeSinceRespawn;
    }

    if (!lbUpdated)
        Clear();
}

// X360-only override (the PS3 DWARF lists no TrafficInAir::ProcessUpdate, so there are no variable hints; the
// shape is ARTIST 0x826B7340): while the replay sound serialiser records, a physical traffic car's four wheel-contact
// flags and its crash flag are copied into the recorded entity state (SoundSerialiser::GetTrafficEnt), then the
// base update runs. TrafficSoundEntity::mbIsPhysical is +0x4E, mEntityId +0x40 (DWARF BrnTrafficSoundInterfaces.h:97 / :91).
// The serialiser reference is one local because ARTIST forms it once (D20: no DWARF dump covers this function;
// without it the module pointer is reloaded for the GetTrafficEnt call and the function scores 63.0).
void TrafficInAir::ProcessUpdate()
{
    if (mpTrafficEntity->mbIsPhysical)
    {
        BrnReplays::SoundSerialiser& lrSerialiser =
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetSoundSerialiser();
        if (lrSerialiser.IsRecording())
        {
            BrnReplays::SoundSerialiserTrafficEntityState* lpState =
                lrSerialiser.GetTrafficEnt(mpTrafficEntity->mEntityId);
            if (lpState)
            {
                lpState->mbIsCrashing = mPhysicsData.mbIsCrashing;
                for (s32 liWheel = 0; liWheel < 4; ++liWheel)
                    lpState->mabIsOnGround[liWheel] = mPhysicsData.maWheelOnGround[liWheel].GetCurrent();
            }
        }
    }
    InAirEffect::ProcessUpdate();
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
