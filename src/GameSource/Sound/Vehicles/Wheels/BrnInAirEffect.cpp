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
#include "GameSource/Sound/BrnDebugComponent.h"   // DebugComponent::mLogCombined
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"   // AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"   // SplicerVoiceSpec::gaSplicerVoiceSpecSendNames
#include "GameSource/Sound/Vehicles/BrnVehicleContentNames.h"  // K_IN_AIR_CONTENT_NAME (0x8300A6AC)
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
// DWARF BrnInAirEffect.cpp:48..:63: the file-scope tuning data, in DWARF's order and linkage (no `extern` printed for
// KF_MIN_TIME_SINCE_RESET and the const: internal). The values and addresses are ARTIST's .data words 0x82F2CD64..0x82F2CD84
// (read by UpdateWheelLandings 0x826FDF00, Attach 0x826F45E0..0x826F4604, UpdateSuspensionSqueeks 0x826FE0F4..0x826FE10C).
// KF_TIME_AFTER_LAND_TO_MONITOR_COMPRESSION (:49) has no word in the X360 image and no reader: the seven floats from 0x82F2CD64
// are exactly JUMP, THRESHOLD, THRESHOLD_SENSITIVE, MORE_SENSITIVE, MIN_RATE, MAX_RATE and VOLUME_MODIFIER, so it is not defined.
f32 KF_TIME_IN_AIR_FOR_JUMP = 0.15f;                              // :48  0x82F2CD64
bool KB_DEBUG_SPEW_WHEEL_COMPRESSION = false;                      // :50  0x82FFB86F
f32 KF_COMPRESSION_THRESHOLD = 0.15f;                              // :53  0x82F2CD68
f32 KF_COMPRESSION_THRESHOLD_SENSITIVE = 0.05f;                    // :54  0x82F2CD6C
f32 KF_COMPRESSION_MIN_RATE_OF_CHANGE_MORE_SENSITIVE = 0.01f;      // :56  0x82F2CD70
f32 KF_COMPRESSION_MIN_RATE_OF_CHANGE = 0.05f;                     // :57  0x82F2CD74
f32 KF_COMPRESSION_MAX_RATE_OF_CHANGE = 0.15f;                     // :58  0x82F2CD78
f32 KF_COMPRESSION_VOLUME_MODIFIER = 2.0f;                         // :59  0x82F2CD7C
static f32 KF_MIN_TIME_SINCE_RESET = 0.5f;                         // :61  0x82F2CD80

// ARTIST table order (0x82CD1F50..0x82CD1F58): the three descriptors of this file's classes (JunkyardInAirEffect's functions
// sit in BrnJunkyardInAirEffect.cpp, which follows in the unity) come ahead of the ramp-launch data and the AEMS names.
// ARTIST 0x82F2F6F0: {0x10090, "InAirEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> InAirEffect::sTypeInfo(
    0x10090, "InAirEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &InAirEffect::CreateObject);

// ARTIST 0x82F2F700: {0x60, "JunkyardInAirEffect", InAirEffect, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> JunkyardInAirEffect::sTypeInfo(
    0x60, "JunkyardInAirEffect", &BrnSound::Vehicles::Wheels::InAirEffect::sTypeInfo, &JunkyardInAirEffect::CreateObject);

// ARTIST 0x82F2F710: {0x30030, "TrafficInAir", InAirEffect, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> TrafficInAir::sTypeInfo(
    0x30030, "TrafficInAir", &BrnSound::Vehicles::Wheels::InAirEffect::sTypeInfo, &TrafficInAir::CreateObject);

// DWARF :74 / :75 (external): no ARTIST reader. The words are the zero ahead of KB_DEBUG_SPEW_RAMP_LAUNCH and the 0.1 ahead of gfFORCE_RAMP_LUNCH.
f32 KF_MINIMUM_TIME_ON_RAMP = 0.0f;                    // 0x82FFB8B8
f32 KF_TIME_AFTER_LEAVING_RAMP_TO_PLAY_IN_AIR = 0.1f;  // 0x82F2CD84
bool KB_DEBUG_SPEW_RAMP_LAUNCH = false;
f32 gfFORCE_RAMP_LUNCH = -1.0f;
CgsSound::Utils::SlopeParams K_RAMP_LAUNCH_PARAMS(30.0f, 180.0f, 500.0f, 150.0f);
// DWARF BrnInAirEffect.cpp:66 `extern Slope K_RAMP_LAUNCH_DURATION`: built from K_RAMP_LAUNCH_PARAMS by the start-up initialiser
// 0x82C62790 (104 B).
CgsSound::Utils::Slope K_RAMP_LAUNCH_DURATION(K_RAMP_LAUNCH_PARAMS);

// DWARF BrnInAirEffect.cpp:68..:72 `const Name K_SLOT / K_TAKE_OFF / K_SPLICE_VOICE_SPEC / K_SPLICE_VOICE_SLOT / K_AEMS_IN_AIR`
// (internal linkage); ARTIST builds them in the start-up initialisers 0x82C627F8 / 0x82C62828 / 0x82C62858 / 0x82C62888 /
// 0x82C628B8 into 0x82FFBDD0 / 0x82FFBDCC / 0x82FFBDC8 / 0x8300840C / 0x8300A6A8.
static const CgsSound::Playback::Name K_SLOT("AEMS_Slot");
static const CgsSound::Playback::Name K_TAKE_OFF("AEMS_PlayTakeOff");
static const CgsSound::Playback::Name K_SPLICE_VOICE_SPEC("SplicerVoiceSpec");
static const CgsSound::Playback::Name K_SPLICE_VOICE_SLOT("~SplicerPlayerVoice::Slot~");
static const CgsSound::Playback::Name K_AEMS_IN_AIR("AEMS_PlayInAir");

namespace
{
const f32 KF_JUMP_CAMERA_LANDING_WINDOW = 0.5f;
}

void InAirEffect::SuspensionStatus::Clear()
{
    mfSuspensionHeight = 0.0f;
    meSuspensionLatchedState = E_NONE;
    mSuspensionDelta.Flush(0.0f);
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

// DWARF _compile/BrnSoundUnity.cpp:32441 (BrnInAirEffect.cpp:758..:844): locals lParams (:792), liWheekIndex (:819). ARTIST 0x826F4598
// (568 B) has no null test on the player state manager (`lwz r3,0x2958(r11)` is passed straight to GetContent), no assert on the
// content it returns and no module test: its only asserts are the two on mpCollisionMgr (:815) and mBin (:818). The bank name is
// BrnPlayerVehicleStateManager.cpp's K_IN_AIR_CONTENT_NAME (0x8300A6AC), the voice spec / slot names are this file's K_AEMS_IN_AIR
// / K_SLOT (0x8300A6A8 / 0x82FFBDD0) and the in-air height parameter is AEMS_PlayInAir's array element 5 (0x83008380), by value.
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
        mfSuspensionSensitivity = KF_COMPRESSION_MIN_RATE_OF_CHANGE;
        mfSuspensionThreshold = KF_COMPRESSION_THRESHOLD;
    }
    else
    {
        mfSuspensionSensitivity = KF_COMPRESSION_MIN_RATE_OF_CHANGE_MORE_SENSITIVE;
        mfSuspensionThreshold = KF_COMPRESSION_THRESHOLD_SENSITIVE;
    }

    mLandingVoices.Prepare(GetLogicModule());

    if (GetStateId() == 1)
    {
        CgsSound::Logic::VoiceWrapper::CreateParams lParams;
        lParams.mpLogicModule = GetLogicModule();
        lParams.mFactoryName = static_cast<u32>(
            CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
        lParams.mVoiceSpecName = static_cast<u32>(K_AEMS_IN_AIR.GetValue());
        lParams.mpContent = static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
            ->GetEnvironment().GetStateManager(1)->GetContent(K_IN_AIR_CONTENT_NAME);
        lParams.mSlotName = static_cast<u32>(K_SLOT.GetValue());
        lParams.mSendName = static_cast<u32>(
            CgsSound::Playback::K_DefaultSendName.GetValue());
        lParams.mSubMixVoiceID = 1;
        lParams.miSendIndex = 0;
        mInAirVoice.Create(lParams);
        mInAirVoice.Play(0);
        mInAirVoice.SetParameter(
            5, 0.0f, BrnSound::ParameterIndexes::AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames[5]);
    }

    mpCollisionMgr = static_cast<BrnSound::Logic::Collision::CollisionStateManager*>(
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
            ->GetEnvironment().GetStateManager(5));
    CGS_ASSERT_AT(mpCollisionMgr != 0, "mpCollisionMgr", CGS_ARTIST_BRNINAIREFFECT_FILE, 815);
    mBin.ChangeWithDefault(static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
                               ->GetGlobalData().InAirCrashBin());
    CGS_ASSERT_AT(mBin.mNumCollisionsMedium() > 0,
               "mBin.mNumCollisionsMedium() > 0", CGS_ARTIST_BRNINAIREFFECT_FILE, 818);

    for (u32 liWheekIndex = 0; liWheekIndex < 4; ++liWheekIndex)
        mSuspensionStatus[liWheekIndex].Clear();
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

// DWARF _compile/BrnSoundUnity.cpp:23010 (BrnInAirEffect.cpp:695..:743): no locals. The PS3 line sequence gives the order: the
// landing pool's gain and two parameters (:703), then one `if (voice.IsPlaying())` block per splice voice (:707 jump-camera,
// :714 hard landing, :721 junkyard sweetener), then the in-air voice (:729, time-in-air :736). Every mixer value is the inline
// GetRWACMixerOutputValue (ARTIST 0x82680778); the names are the autogen arrays' elements by value (SendIndexes /
// ParameterIndexes::SplicerVoiceSpec 0x8300866C / 0x8300832C, ParameterIndexes::AEMS_PlayInAir 0x8300836C), and the time-in-air
// scale is 0x82009E10 (1000.0f). The in-air speed parameter is the physics control's mVelocityMagnitude current value (ARTIST
// 0x826B6BEC lfs f1,0x120(r10) straight off mpPhysicsControl, no GetRawPhysicsData call and no null test; DWARF's call list names
// DataPoint<f32>::operator f32 for it, CgsSoundUtils.h:486).
void InAirEffect::ProcessUpdate()
{
    mLandingVoices.SetGain(
        0, GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL),
        BrnSound::SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
    mLandingVoices.SetParameter(
        0, GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_PITCH),
        BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
    mLandingVoices.SetParameter(
        1, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL),
        BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[1]);

    if (mJumpCamLandingVoice.IsPlaying())
    {
        mJumpCamLandingVoice.SetGain(
            0, GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL) * mfJumpCamLandingVoiceSecondGain,
            BrnSound::SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
        mJumpCamLandingVoice.SetParameter(
            0, GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_PITCH),
            BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
        mJumpCamLandingVoice.SetParameter(
            1, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL),
            BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[1]);
    }
    if (mHardLandingVoice.IsPlaying())
    {
        mHardLandingVoice.SetGain(
            0, GetRWACMixerOutputValue(12, Nicotine::DMixIO::DMX_VOL) * mfHardLandingVoiceSecondGain,
            BrnSound::SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
        mHardLandingVoice.SetParameter(
            0, GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_PITCH),
            BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
        mHardLandingVoice.SetParameter(
            1, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL),
            BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[1]);
    }
    if (mJunkyardLandingSweetnerVoice.IsPlaying())
    {
        mJunkyardLandingSweetnerVoice.SetGain(
            0, GetRWACMixerOutputValue(12, Nicotine::DMixIO::DMX_VOL) * mfJunkyardLandingSweetnerVoiceSecondGain,
            BrnSound::SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
        mJunkyardLandingSweetnerVoice.SetParameter(
            0, GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_PITCH),
            BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
        mJunkyardLandingSweetnerVoice.SetParameter(
            1, GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL),
            BrnSound::ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[1]);
    }

    if (mInAirVoice.IsPlaying())
    {
        mInAirVoice.SetParameter(
            0, GetMixerOutputValue(3, Nicotine::DMixIO::DMX_VOL),
            BrnSound::ParameterIndexes::AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames[0]);
        mInAirVoice.SetParameter(
            1, GetMixerOutputValue(4, Nicotine::DMixIO::DMX_PITCH),
            BrnSound::ParameterIndexes::AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames[1]);
        mInAirVoice.SetParameter(
            2, GetMixerOutputValue(5, Nicotine::DMixIO::DMX_VOL),
            BrnSound::ParameterIndexes::AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames[2]);
        mInAirVoice.SetParameter(
            // seconds to milliseconds: 1000.0f is 0x82009E10
            3, mPhysicsData.mfTimeInAir.GetCurrent() * 1000.0f,
            BrnSound::ParameterIndexes::AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames[3]);
        mInAirVoice.SetParameter(
            4, mpPhysicsControl->mProcessedPhysicsData.mVelocityMagnitude.GetCurrent(),
            BrnSound::ParameterIndexes::AEMS_PlayInAir::gaAEMS_PlayInAirParameterNames[4]);
    }
}

// DWARF _compile/BrnSoundUnity.cpp:38951 (BrnInAirEffect.cpp:187..:247): locals lpInput (:200), lWheels (:220). ARTIST 0x82701288
// (652 B): the logic module and its input buffer are read through GetBrnLogicModule() / GetBrnInputStructure() without a null test
// (the header-inline getter's own assert is SoundLogicModule.h:432), the director camera is not tested either, the debug read-out
// streams the four wheels' suspension heights (WheelLite +0x40, stride 0x70) behind KB_DEBUG_SPEW_WHEEL_COMPRESSION, and the physics
// update runs for state ids 1 and 0 in that order.
void InAirEffect::UpdateParams(f32 lf32TimeStep)
{
    SetMixerInputValue(0, 0);
    SetMixerInputValue(2, 0);
    SetMixerInputValue(1, 0);
    SetMixerInputValue(0, 0);

    BrnSound::Module::Io::LogicInputBuffer* lpInput = GetBrnLogicModule()->GetBrnInputStructure();
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_BRNINAIREFFECT_FILE, 205);
    if (GetStateId() == 1 &&
        lpInput->GetDirectorCamera()->GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_JUMP_CAMERA))
    {
        mfTimeSinceJumpCamera = 0.0f;
    }
    else
    {
        mfTimeSinceJumpCamera += lf32TimeStep;
    }

    if (KB_DEBUG_SPEW_WHEEL_COMPRESSION && GetStateId() == 1)
    {
        const BrnPhysics::Vehicle::WheelLite* lWheels = mpPhysicsControl->GetRawPhysicsData()->maWheels;
        BrnSound::Debug::DebugComponent::mLogCombined
            << "[" << mfRunningTime << "] "
            << "[FL]" << lWheels[0].mfSuspensionHeight
            << "[FR]" << lWheels[1].mfSuspensionHeight
            << "[RR]" << lWheels[2].mfSuspensionHeight
            << "[RL]" << lWheels[3].mfSuspensionHeight << "\n";
    }

    UpdatePhysicsData(lf32TimeStep);
    UpdateWheelLandings(lf32TimeStep);
    if (GetStateId() == 1 || GetStateId() == 0)
        UpdateSuspensionSqueeks(lf32TimeStep);

    mInAirVoice.Update();
    mJunkyardLandingSweetnerVoice.Update();
    mJumpCamLandingVoice.Update();
    mLandingVoices.Update();
    mHardLandingVoice.Update();
}

// DWARF _compile/BrnSoundUnity.cpp:14598 (BrnInAirEffect.cpp:897..:917): the only local is liWheelIndex (:901). ARTIST 0x826CFB18
// (360 B) tests neither the wheel control nor the physics control (the header-inline GetRawPhysicsData's own assert is
// BrnPhysicsControl.h:475, GetSingleWheelStatus's is BrnWheelControl.h:491), copies the wheel flags through the DataPoint copy and
// advances the time in air with one Update.
void InAirEffect::UpdatePhysicsData(f32 lfTimeStep)
{
    mPhysicsData.mIsOnGround = mpWheelControl->IsOnGround();
    for (u32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
    {
        mPhysicsData.maWheelOnGround[liWheelIndex] =
            mpWheelControl->GetSingleWheelStatus(liWheelIndex).mIsOnGround;
        mPhysicsData.mafSuspensionHeights[liWheelIndex] =
            mpPhysicsControl->GetRawPhysicsData()->maWheels[liWheelIndex].mfSuspensionHeight;
    }

    if (!mPhysicsData.mIsOnGround.GetCurrent())
    {
        mPhysicsData.mfTimeInAir.Update(mPhysicsData.mfTimeInAir.GetCurrent() + lfTimeStep);
    }
    else
    {
        mPhysicsData.mfTimeInAir.Update(0.0f);
    }
    mPhysicsData.mfTimeSinceReset = mpPhysicsControl->GetPhysicsData().mfTimeSinceRespawn;
    mPhysicsData.mbIsCrashing = mpPhysicsControl->GetRawPhysicsData()->mbCrashing;
}

void InAirEffect::UpdateWheelLandings(f32 lfTimeStep)
{
    if (IsWheelOnGround(0).HasChangedTo(true) || IsWheelOnGround(1).HasChangedTo(true) ||
        IsWheelOnGround(2).HasChangedTo(true) || IsWheelOnGround(3).HasChangedTo(true))
    {
        if (mPhysicsData.mbIsCrashing)                                                  // :271
        {
            PlayLanding(BrnSound::Logic::Collision::E_COLLISION_SPLICE_CRASH_LANDINGS, 1.0f);   // :273
            SetMixerInputValue(0, 0x7FFF);
        }
        else
        {
            PlayLanding(BrnSound::Logic::Collision::E_COLLISION_SPLICE_SMALL_LANDINGS, 1.0f);   // :279
            SetMixerInputValue(0, 0x7FFF);                                              // :280
        }

        if (GetStateId() == 1)
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(14, 0, 0, 2,
                CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = false;
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->PostMessage(lMessage);
        }
    }

    if (mPhysicsData.mIsOnGround.GetCurrent() == true)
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

            static f32 KF_MAX_TIME_FOR_JUMP_CAM_LANDING = 0.5f;
            if (mfTimeSinceJumpCamera < KF_MAX_TIME_FOR_JUMP_CAM_LANDING && GetStateId() != 0)
            {
                PlayJumpCamLanding();
            }
        }
    }
    else if (mPhysicsData.mfTimeInAir.GetCurrent() > KF_TIME_IN_AIR_FOR_JUMP)
    {
        PlayInAir();                                                                        // :324
        if (GetStateId() == 1)
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(14, 0, 0, 2,
                CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = true;
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->PostMessage(lMessage);
        }
    }
}

// DWARF BrnInAirEffect.cpp:426: opens the in-air mixer input. ARTIST has no out-of-line copy (inlined at 0x826FDFAC).
void InAirEffect::PlayInAir()
{
    SetMixerInputValue(2, 0x7FFF);
}

// DWARF _compile/BrnSoundUnity.cpp:38869 (BrnInAirEffect.cpp:352..:385): locals liWheekIndex, lfPreviousSuspensionHeight,
// lSlopeParams, lSlope, lfIntensity. ARTIST 0x826FE010 (432 B): GetWheelSuspensionHeight is expanded twice per wheel (its assert
// at BrnInAirEffect.h:411, 0x826FE07C / 0x826FE0B0), the delta average is read from the status's Average (+0x18), and the slope is
// built from the compression-rate globals (0x82F2CD74 / 0x82F2CD78 / 0x82F2CD7C) around a literal 1.0f (0x82001C98).
void InAirEffect::UpdateSuspensionSqueeks(f32 lfTimeStep)
{
    for (u32 liWheekIndex = 0; liWheekIndex < 4; ++liWheekIndex)
    {
        const f32 lfPreviousSuspensionHeight = mSuspensionStatus[liWheekIndex].mfSuspensionHeight;
        mSuspensionStatus[liWheekIndex].mfSuspensionHeight = GetWheelSuspensionHeight(liWheekIndex);
        mSuspensionStatus[liWheekIndex].mSuspensionDelta.Record(
            mSuspensionStatus[liWheekIndex].mfSuspensionHeight - lfPreviousSuspensionHeight);

        if (GetWheelSuspensionHeight(liWheekIndex) > mfSuspensionThreshold)
        {
            if (mSuspensionStatus[liWheekIndex].meSuspensionLatchedState == SuspensionStatus::E_NONE &&
                mSuspensionStatus[liWheekIndex].mSuspensionDelta.GetAverage() > mfSuspensionSensitivity)
            {
                CgsSound::Utils::SlopeParams lSlopeParams;
                lSlopeParams.mfMinInput = KF_COMPRESSION_MIN_RATE_OF_CHANGE;
                lSlopeParams.mfMaxInput = KF_COMPRESSION_MAX_RATE_OF_CHANGE;
                lSlopeParams.mfMinOutput = 1.0f;
                lSlopeParams.mfMaxOutput = KF_COMPRESSION_VOLUME_MODIFIER;
                CgsSound::Utils::Slope lSlope(lSlopeParams);
                const f32 lfIntensity =
                    lSlope.GetValue(mSuspensionStatus[liWheekIndex].mSuspensionDelta.GetAverage());
                PlayLanding(BrnSound::Logic::Collision::E_COLLISION_SPLICE_SUSPENSION, lfIntensity);
            }
            mSuspensionStatus[liWheekIndex].meSuspensionLatchedState = SuspensionStatus::E_COMPRESSED;
        }
        else
        {
            mSuspensionStatus[liWheekIndex].meSuspensionLatchedState = SuspensionStatus::E_NONE;
        }
    }
}

// DWARF _compile/BrnSoundUnity.cpp:38753 (BrnInAirEffect.cpp:460..:519). ARTIST 0x8269AA68 (460 B): the debug
// trace gated on KB_DEBUG_SPEW_WHEEL_COMPRESSION (byte 0x82FFB86F) comes first, then the tag is zeroed and
// `switch (type - 1)` selects a function-local `static u32 gsRoundRobin` per arm (0x8300C6C0 type 1, 0x8300C6BC
// type 3, 0x8300C6B8 type 4, 0x8300C6B4 default) whose value is the GetSampleTag selection count; type 2 reads the
// crash bin's medium collision list. GetSampleTag's second argument is the sample type itself (ARTIST
// 0x8269AC18 `mr r5,r28`).
BrnSound::Logic::BrnEffectObject::SampleTag InAirEffect::GetSampleLandingId(
    BrnSound::Logic::Collision::ECollisionSpliceTags leSampleType)
{
    if (KB_DEBUG_SPEW_WHEEL_COMPRESSION)
    {
        BrnSound::Debug::DebugComponent::mLogCombined
            << "[" << mfRunningTime << "] Play Landing" << leSampleType << "\n";
    }

    BrnSound::Logic::BrnEffectObject::SampleTag liSampleTag;
    liSampleTag.Construct();

    switch (leSampleType)
    {
    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_SUSPENSION:
    {
        static u32 gsRoundRobin = 0;
        GetSampleTag(1, leSampleType, gsRoundRobin++, liSampleTag);
        break;
    }

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_CRASH_LANDINGS:
    {
        static u32 gsRoundRobin = 0;
        GetSampleTag(1, leSampleType, gsRoundRobin++, liSampleTag);
        break;
    }

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_HARD_LANDINGS:
    {
        const u32 KU_MAX_SAMPLE_IDS = 32;
        u16 la16Indicies[KU_MAX_SAMPLE_IDS];
        const u32 luNumCollisions =
            BrnSound::Logic::Collision::CrashBinUtils<Attrib::Gen::crashbin>::GetSampleIds(
                &mBin, &Attrib::Gen::crashbin::mNumCollisionsMedium,
                &Attrib::Gen::crashbin::mCollisionsMedium, la16Indicies, KU_MAX_SAMPLE_IDS);
        if (luNumCollisions)
        {
            liSampleTag.miSampleIndex =
                static_cast<s16>(la16Indicies[muRoundRobin % luNumCollisions]);
            ++muRoundRobin;
            liSampleTag.mfVolume = 1.0f;
        }
        break;
    }

    case BrnSound::Logic::Collision::E_COLLISION_SPLICE_JUNKYARD_LANDING_SWEETNER:
    {
        static u32 gsRoundRobin = 0;
        GetSampleTag(1, leSampleType, gsRoundRobin++, liSampleTag);
        break;
    }

    default:
    {
        static u32 gsRoundRobin = 0;
        GetSampleTag(1, leSampleType, gsRoundRobin++, liSampleTag);
        break;
    }
    }
    return liSampleTag;
}

// DWARF _compile/BrnSoundUnity.cpp:38846 (BrnInAirEffect.cpp:567..:609): locals liSampleTag, lCreateParams, lPooledVoice. ARTIST
// 0x826F4268 (468 B) tests only the time since reset (no mpCollisionMgr test); the create params take the splicer factory
// (0x83008404), K_SPLICE_VOICE_SPEC (0x82FFBDC8), K_SPLICE_VOICE_SLOT (0x8300840C), the collision manager's splicer bank
// (mpCollisionMgr + 0x8228, read without a test) and the default send (0x8300A6E0); the sample index reaches Play as the s16
// it is (sign-extended).
void InAirEffect::PlayLanding(
    BrnSound::Logic::Collision::ECollisionSpliceTags leSampleType,
    f32 lfVolumeModifier)
{
    if (GetTimeSinceReset() <= KF_MIN_TIME_SINCE_RESET)
        return;

    const BrnSound::Logic::BrnEffectObject::SampleTag liSampleTag =
        GetSampleLandingId(leSampleType);
    if (liSampleTag.miSampleIndex < 0)
        return;

    CgsSound::Logic::VoiceWrapper::CreateParams lCreateParams;
    lCreateParams.mpLogicModule = GetLogicModule();
    lCreateParams.mFactoryName = static_cast<u32>(
        CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
    lCreateParams.mVoiceSpecName = static_cast<u32>(K_SPLICE_VOICE_SPEC.GetValue());
    lCreateParams.mSlotName = static_cast<u32>(K_SPLICE_VOICE_SLOT.GetValue());
    lCreateParams.mpContent = &mpCollisionMgr->GetSplicerBank(
        BrnSound::Logic::Collision::E_COLLISION_SPLICE_BANK_COLLISION);
    lCreateParams.mContentSpecName = 0;
    lCreateParams.mSendName = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());
    lCreateParams.miSendIndex = 0;
    lCreateParams.mSubMixVoiceID = 1;

    if (leSampleType == BrnSound::Logic::Collision::E_COLLISION_SPLICE_HARD_LANDINGS)
    {
        if (mHardLandingVoice.IsAlive())
            mHardLandingVoice.Release();
        mHardLandingVoice.Create(lCreateParams);
        mHardLandingVoice.Play(liSampleTag.miSampleIndex);
        mfHardLandingVoiceSecondGain = liSampleTag.mfVolume * lfVolumeModifier;
    }
    else if (leSampleType ==
             BrnSound::Logic::Collision::E_COLLISION_SPLICE_JUNKYARD_LANDING_SWEETNER)
    {
        if (mJunkyardLandingSweetnerVoice.IsAlive())
            mJunkyardLandingSweetnerVoice.Release();
        mJunkyardLandingSweetnerVoice.Create(lCreateParams);
        mJunkyardLandingSweetnerVoice.Play(liSampleTag.miSampleIndex);
        mfJunkyardLandingSweetnerVoiceSecondGain =
            liSampleTag.mfVolume * lfVolumeModifier;
    }
    else
    {
        CgsSound::Logic::PooledVoice& lPooledVoice = mLandingVoices.GetFreeVoice();
        lPooledVoice.mfSecondaryGain = 1.0f;
        lPooledVoice.mWrapper.Create(lCreateParams);
        lPooledVoice.muAge = 0;
        lPooledVoice.mbInUse = 1;
        lPooledVoice.mWrapper.Play(liSampleTag.miSampleIndex);
        lPooledVoice.SetSecondaryGain(liSampleTag.mfVolume * lfVolumeModifier);
    }
}

// DWARF _compile/BrnSoundUnity.cpp:32476 (BrnInAirEffect.cpp:628..:662): locals lpGlobalStateMgr (:634), gsRoundRobin (:650),
// lTag (:651), lbSampleFound (:654), lCreateParams (:662). ARTIST 0x826F4440 (344 B) reads the global state manager without a
// module test, its assert (:640 = 0x280) does not return, and the time-since-reset test is the only guard; the presentation
// splice bank is the manager's inline member (+0xBC).
void InAirEffect::PlayJumpCamLanding()
{
    const BrnSound::Logic::GlobalStateManager* lpGlobalStateMgr =
        static_cast<BrnSound::Logic::GlobalStateManager*>(
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
                ->GetEnvironment().GetStateManager(0));
    CGS_ASSERT_AT(lpGlobalStateMgr != 0, "lpGlobalStateMgr", CGS_ARTIST_BRNINAIREFFECT_FILE, 640);
    if (GetTimeSinceReset() > KF_MIN_TIME_SINCE_RESET)
    {
        if (mJumpCamLandingVoice.IsAlive())
            mJumpCamLandingVoice.Release();

        static u32 gsRoundRobin = 0;
        BrnSound::Logic::BrnEffectObject::SampleTag lTag;
        lTag.Construct();
        const bool lbSampleFound = GetSampleTag(4, 3, gsRoundRobin++, lTag);
        if (lbSampleFound)
        {
            CgsSound::Logic::VoiceWrapper::CreateParams lCreateParams;
            lCreateParams.mpLogicModule = GetLogicModule();
            lCreateParams.mFactoryName = static_cast<u32>(
                CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
            lCreateParams.mVoiceSpecName = static_cast<u32>(K_SPLICE_VOICE_SPEC.GetValue());
            lCreateParams.mSlotName = static_cast<u32>(K_SPLICE_VOICE_SLOT.GetValue());
            lCreateParams.mpContent = &lpGlobalStateMgr->GetPresentationSpliceBank();
            lCreateParams.mContentSpecName = 0;
            lCreateParams.mSendName = static_cast<u32>(
                CgsSound::Playback::K_DefaultSendName.GetValue());
            lCreateParams.miSendIndex = 0;
            lCreateParams.mSubMixVoiceID = 1;
            mJumpCamLandingVoice.Create(lCreateParams);
            mJumpCamLandingVoice.Play(lTag.miSampleIndex);
            mfJumpCamLandingVoiceSecondGain = lTag.mfVolume;
        }
    }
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
    {
        // ARTIST 0x826B72E4..0x826B7320 writes one past both arrays on each pass: the count, not the loop index.
        mPhysicsData.maWheelOnGround[4] = true;
        mPhysicsData.mafSuspensionHeights[4] = 0.0f;
    }
    mPhysicsData.mfTimeInAir = 0.0f;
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
                            ->GetVehicleInterface().IsPlayerCarFatalyCrashing();
                }
            }
        }

        if (lbUpdated)
        {
            if (!mPhysicsData.mIsOnGround.GetCurrent())
                mPhysicsData.mfTimeInAir = mPhysicsData.mfTimeInAir.GetCurrent() + lfTimeStep;
            else
                mPhysicsData.mfTimeInAir = 0.0f;
            mPhysicsData.mfTimeSinceReset = mpPhysicsControl->GetPhysicsData().mfTimeSinceRespawn;
        }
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
