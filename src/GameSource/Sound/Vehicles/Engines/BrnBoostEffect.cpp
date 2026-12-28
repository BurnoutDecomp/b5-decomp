#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameSource/Sound/Vehicles/Engines/BrnBoostEffect.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "rw/math/fpu/scalar_operation.h"   // Min / Clamp
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEnginesNames.h"   // Engines::K_DefaultSendName
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // MusicVoiceSpec parameter names (UpdateVoiceParams)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"        // MusicVoiceSpec send names (UpdateVoiceParams)
#include "GameSource/Sound/Vehicles/Environment/BrnSpeedStreamControl.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h" // PlayerVoice::SK_PLAYER_SLOT_NAME (ARTIST reads the static, 0x830080A8)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnBoostEffect.cpp"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_BOOSTEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnBoostEffect.cpp"

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// DWARF BrnBoostEffect.cpp:29 `const float32_t KF_BOOST_STREAM_FADE_OUT` (0.4); ARTIST 0x820AA510.
static const f32 KF_BOOST_STREAM_FADE_OUT = 0.4f;

// PROVISIONAL NAMES: ARTIST's constant block holds two more words here, 0.25 at 0x820AA514 and 20.0 at 0x820AA518, between
// KF_BOOST_STREAM_FADE_OUT and BrnWheelControl.cpp's KAE_FLIPPED_WHEELS_LOOKUP (0x820AA51C). Nothing reads them and neither DWARF
// nor the PS3 build has a constant of these values there. An unread word stays in the block only when the constant is external.
extern const f32 KF_UNREAD_820AA514 = 0.25f;
extern const f32 KF_UNREAD_820AA518 = 20.0f;

s32 KI_DEBUG_SPEW_BOOST_INFO = 0; // dword_82FFB8A4; ARTIST bool-tag alias

BoostEffect::BoostEffect()
    : BrnSound::Logic::BrnEffectObject()
    , BrnSound::Logic::Streaming::IStreamUser()
    , mBoostVoice()
    , mBoostFunctionPointer()
    , mParams()
    , mTimeOfLastBoostOut(0.0f)
    , mTimeOfLastBoostIn(0.0f)
    , mTimeInBoost(0.0f)
    , mpPhysicsControl(0)
{
    // ARTIST 0x826CE590..0x826CE6B8 stores mParams (+0xA8..+0xD4), the three DataPoint<f32> members (+0x104..+0x118)
    // and mpPhysicsControl (+0x11C); the eleven mfParam_AEMS_* floats (+0xD8..+0x100) and mpSpeedStreamControl
    // (+0x120) are not written by the constructor.
    mBoostFunctionPointer.Construct(this, &BoostEffect::OnPostInit);
}

BoostEffect::~BoostEffect() {}

// ARTIST 0x82F2F628: {0x10050, "BoostEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> BoostEffect::sTypeInfo(
    0x10050, "BoostEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &BoostEffect::CreateObject);

CgsSound::Logic::EffectObject* BoostEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) BoostEffect();
    else
        return new (sTypeInfo.typeName, true) BoostEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* BoostEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* BoostEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* BoostEffect::GetTypeName() const {
    return sTypeInfo.typeName;
}

s32 BoostEffect::GetController(s32 aiSlot)
{
    // ARTIST 0x826851F0: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 15;
    default:
        return -1;
    }
}

void BoostEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685218: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<PhysicsControl*>(apController);
        break;
    case 15:
        mpSpeedStreamControl = static_cast<BrnSound::Vehicles::Environment::SpeedStreamControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_BOOSTEFFECT_CPP_FILE, 143);
        break;
    }
}

// DWARF BrnBoostEffect.cpp:166 `char lacPath[64]` after the two asserts (:163 / :164). ARTIST 0x826E4428 has no guard on
// mpPhysicsControl and no early return: the asserts fire (the bank is non-null and not the shared empty string, the inline
// strcmp against 0x820046A7), then the bundle is requested from the attribute read afresh.
void BoostEffect::SetupLoadData()
{
    CGS_ASSERT_AT(mpPhysicsControl->GetVehicleEngineAttributes().mBoostBank(), "mpPhysicsControl->GetVehicleEngineAttributes().mBoostBank()", BRN_BOOSTEFFECT_CPP_FILE, 163);
    CGS_ASSERT_AT(std::strcmp(mpPhysicsControl->GetVehicleEngineAttributes().mBoostBank(), "") != 0, "strcmp(mpPhysicsControl->GetVehicleEngineAttributes().mBoostBank(),\"\") != 0", BRN_BOOSTEFFECT_CPP_FILE, 164);

    char lacPath[64];
    CgsCore::SPrintf(lacPath, sizeof(lacPath), "sound\\aems\\%s.bundle", mpPhysicsControl->GetVehicleEngineAttributes().mBoostBank());
    static_cast<BrnSound::Logic::IResourceRequester*>(this)->LoadAsset(
        lacPath, 0, BrnSound::Logic::ResourceRegistrar::E_DATA);
}

// DWARF BrnBoostEffect.cpp:193 `static const Name K_AEMS_CLASS`, :194 `K_AEMS_SLOT`, :197 `char lacPath[64]`, :199 `const Name
// K_PATCH_NAME`, :201 `lParams`. ARTIST 0x826F2880 has no guard and no assert: the two statics are interned on first use behind
// a guard bit (0x826F28A0..0x826F28FC), the patch name is hashed from the formatted path (0x826F2924), lParams takes the
// shared Engines send name (0x8300A6E4) and BrnSound::Logic::K_ReverbSendName (0x83008170), and the AEMS parameters are
// cleared in this order (is_boost_blue / skid_intensity first, then the three time_* parameters, 0x826F29D4..0x826F29E4).
bool BoostEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    static const CgsSound::Playback::Name K_AEMS_CLASS("AEMS_Class");
    static const CgsSound::Playback::Name K_AEMS_SLOT("AEMS_Slot");

    char lacPath[64];
    CgsCore::SPrintf(lacPath, sizeof(lacPath), "%s.abi", mpPhysicsControl->GetVehicleEngineAttributes().mBoostBank());
    const CgsSound::Playback::Name K_PATCH_NAME(lacPath);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = GetLogicModule();
    lParams.mpOnPostInit = &mBoostFunctionPointer;
    lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(K_AEMS_CLASS.GetValue());
    lParams.mContentSpecName = static_cast<u32>(K_PATCH_NAME.GetValue());
    lParams.mSlotName = static_cast<u32>(K_AEMS_SLOT.GetValue());
    lParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());
    lParams.mSubMixVoiceID = 1;
    lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170 (0x826F2988)
    lParams.mReverbSubMixVoiceID = 2;
    lParams.miSendIndex = 0;
    mBoostVoice.Create(lParams);
    mBoostVoice.Play(0);

    mfParam_AEMS_velocity = 0.0f;
    mfParam_AEMS_start_stage_2 = 0.0f;
    mfParam_AEMS_boost_remaining = 0.0f;
    mfParam_AEMS_car_speed = 0.0f;
    mfParam_AEMS_volume = 0.0f;
    mfParam_AEMS_control = 2.0f;
    mfParam_AEMS_is_boost_blue = 0.0f;
    mfParam_AEMS_skid_intensity = 0.0f;
    mfParam_AEMS_time_since_last_boostin = 0.0f;
    mfParam_AEMS_time_since_last_boostout = 0.0f;
    mfParam_AEMS_time_boosting = 0.0f;
    mTimeOfLastBoostIn.Update(0.0f);
    mTimeOfLastBoostOut.Update(0.0f);
    mTimeInBoost.Update(0.0f);
    return true;
}

// DWARF BrnBoostEffect.cpp:256, locals lfTime :259, KR_MAX_SPEED_MPH :261, KF_TIMER_RESOLUTION :307. ARTIST 0x826B4238.
void BoostEffect::UpdateParams(f32 lfTimeStep)
{
    f32 lfTime = GetStateBase()->mfCurTime;                                                 // :259, the owning state's clock
    f32 KR_MAX_SPEED_MPH = 256.0f;                                                          // :261, 0x820ADBFC
    mfParam_AEMS_start_stage_2 = 0.0f;
    mfParam_AEMS_velocity = 1024.0f;
    mfParam_AEMS_volume = GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    mfParam_AEMS_is_boost_blue = mpPhysicsControl->GetPhysicsData().IsBlueBoost ? 1.0f : 0.0f;
    mfParam_AEMS_skid_intensity = mpPhysicsControl->GetPhysicsData().mDrifting.GetCurrent() * 1024.0f;
    mfParam_AEMS_boost_remaining = mpPhysicsControl->GetPhysicsData().mfBoostRemaining * 1024.0f;
    mfParam_AEMS_car_speed =
        1024.0f * (rw::math::fpu::Min<f32>(mpPhysicsControl->GetPhysicsData().mSpeedMPH, KR_MAX_SPEED_MPH) / KR_MAX_SPEED_MPH);   // :277


    if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent() && !mpPhysicsControl->GetPhysicsData().IsBoosting.GetPrevious())
    {
        mfParam_AEMS_control = 1.0f;
        mTimeOfLastBoostIn.Update(lfTime);
        mTimeInBoost.Update(0.0f);
    }
    else if (!mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent() && mpPhysicsControl->GetPhysicsData().IsBoosting.GetPrevious())
    {
        mfParam_AEMS_control = 2.0f;
        mTimeOfLastBoostOut.Update(lfTime);
    }

    if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent())
        mTimeInBoost.Update(mTimeInBoost.GetCurrent() + lfTimeStep);

    const f32 KF_TIMER_RESOLUTION = 100.0f;                                                 // :307, 0x820049E0
    mfParam_AEMS_time_boosting =
        rw::math::fpu::Clamp(mTimeInBoost.GetCurrent() * KF_TIMER_RESOLUTION, 0.0f, 32767.0f);
    mfParam_AEMS_time_since_last_boostin =
        rw::math::fpu::Clamp((lfTime - mTimeOfLastBoostIn.GetPrevious()) * KF_TIMER_RESOLUTION, 0.0f, 32767.0f);
    mfParam_AEMS_time_since_last_boostout =
        rw::math::fpu::Clamp((lfTime - mTimeOfLastBoostOut.GetCurrent()) * KF_TIMER_RESOLUTION, 0.0f, 32767.0f);

    if (KI_DEBUG_SPEW_BOOST_INFO != 0)
    {
        CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
        lrLog << "vel[" << mfParam_AEMS_velocity << "]\t"
              << "ss2[" << mfParam_AEMS_start_stage_2 << "]\t"
              << "rem[" << mfParam_AEMS_boost_remaining << "]\t"
              << "spd[" << mfParam_AEMS_car_speed << "]\t"
              << "vol[" << mfParam_AEMS_volume << "]\t"
              << "ctrl[" << mfParam_AEMS_control << "]\t"
              << "tin[" << mfParam_AEMS_time_since_last_boostin << "]\t"
              << "tout[" << mfParam_AEMS_time_since_last_boostout << "]\t"
              << "tbst[" << mfParam_AEMS_time_boosting << "]\n";
    }

    UpdateBoostStream();
}

void BoostEffect::ProcessUpdate()
{
    UpdateAemsBoostParameters();
    mBoostVoice.Update();
}

// DWARF BrnBoostEffect.cpp:399, local lfReverbSend :403. ARTIST 0x826B4680.
void BoostEffect::UpdateAemsBoostParameters()
{
    const f32 lfReverbSend = GetRWACMixerOutputValue(5, Nicotine::DMixIO::DMX_VOL);    // DWARF cpp:403

    mBoostVoice.SetParameter(0, mfParam_AEMS_velocity, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[0]);
    mBoostVoice.SetParameter(1, mfParam_AEMS_start_stage_2, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[1]);
    mBoostVoice.SetParameter(4, mfParam_AEMS_boost_remaining, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[4]);
    mBoostVoice.SetParameter(5, mfParam_AEMS_car_speed, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[5]);
    mBoostVoice.SetParameter(6, mfParam_AEMS_volume, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[6]);
    mBoostVoice.SetParameter(2, mfParam_AEMS_control, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[2]);
    mBoostVoice.SetParameter(7, mfParam_AEMS_time_since_last_boostin, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[7]);
    mBoostVoice.SetParameter(8, mfParam_AEMS_time_since_last_boostout, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[8]);
    mBoostVoice.SetParameter(9, mfParam_AEMS_time_boosting, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[9]);
    mBoostVoice.SetParameter(10, mfParam_AEMS_is_boost_blue, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[10]);
    mBoostVoice.SetParameter(11, mfParam_AEMS_skid_intensity, BrnSound::ParameterIndexes::AEMS_Class::gaAEMS_ClassParameterNames[11]);
    mBoostVoice.SetGain(1, lfReverbSend, BrnSound::SendIndexes::AEMS_Class::gaAEMS_ClassSendNames[1]);
    mBoostVoice.SetGain(0, 3.0f /* 0x82004270 */, BrnSound::SendIndexes::AEMS_Class::gaAEMS_ClassSendNames[0]);
}

void BoostEffect::OnPostInit(CgsSound::Logic::VoiceWrapper&)
{
    UpdateAemsBoostParameters();
}

const CgsSound::Logic::VoiceWrapper::CreateParams& BoostEffect::GetCreateParams() const
{
    return mParams;
}

// DWARF BrnBoostEffect.cpp:478 (local lfMixerVolume). ARTIST 0x826B4910: the mixer volume first, then the voice's PauseControl
// parameter and its Send01 gain, both through the MusicVoiceSpec name arrays (0x83008430 +4, 0x83006064), as in the speech effect.
void BoostEffect::UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& lVoice,
                                    f32 lfStreamGain, f32 lfElapsedTime)
{
    const f32 lfMixerVolume = GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_VOL);

    lVoice.SetParameter(BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl, 0.0f,
        BrnSound::ParameterIndexes::MusicVoiceSpec::gaMusicVoiceSpecParameterNames[BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl]);
    lVoice.SetGain(0, lfMixerVolume * lfStreamGain, BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames[0]);
}

// DWARF BrnBoostEffect.cpp:500..:537. ARTIST 0x8269A308 reads the status straight from mpSpeedStreamControl (+0x120, no
// null test, no assert before it), and the two asserts (line 527 / 537, "lpStreamingStateMan") are not guards: the request
// is posted unconditionally after each. The two Names are function-local statics (DWARF K_MUSIC_VOICE_SPEC :506 /
// K_BOOST_URBAN :507; one guard word 0x8300C6B0, bits 0 / 1, values 0x8300C6AC / 0x8300C6A8). mParams is not cleared
// here (the constructor did): the on-branch stores only the eight fields below (+0xA8, +0xB0, +0xB4, +0xBC, +0xC0, +0xC4,
// +0xC8, +0xD4).
void BoostEffect::UpdateBoostStream()
{
    const CgsSound::Utils::DataPoint<bool>& lBoostStream = mpSpeedStreamControl->GetBoostStreamStatus();
    if (lBoostStream.HasChanged())
    {
        if (lBoostStream.GetCurrent())
        {
            static const CgsSound::Playback::Name K_MUSIC_VOICE_SPEC("MusicVoiceSpec"); // 0x820AF470
            static const CgsSound::Playback::Name K_BOOST_URBAN("BoostUrban");          // 0x820AF464

            mParams.mpLogicModule = GetLogicModule();
            mParams.mFactoryName = static_cast<u32>(
                CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
            mParams.mVoiceSpecName = static_cast<u32>(K_MUSIC_VOICE_SPEC.GetValue());
            mParams.mSlotName = static_cast<u32>(
                CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
            mParams.mContentSpecName = static_cast<u32>(K_BOOST_URBAN.GetValue());
            mParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());   // 0x8300A6E4 (0x8269A3FC)
            mParams.miSendIndex = 0;
            mParams.mSubMixVoiceID = 1;

            BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =
                static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
                    static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)
                        ->GetEnvironment().GetStateManager(6));
            // Fade-in lag tolerance 0.1f = 0x820ABB14 (ARTIST 0x8269A3A0 loads it).
            BrnSound::Logic::Streaming::StreamRequest lRequest(this, 3, 0.1f);
            CGS_ASSERT_AT(lpStreamingStateMan, "lpStreamingStateMan", CGS_ARTIST_FILE, 527);
            lpStreamingStateMan->PostStreamRequest(lRequest);
        }
        else
        {
            BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =
                static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
                    static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)
                        ->GetEnvironment().GetStateManager(6));
            // ARTIST 0x8269A464 loads 0x820AA510.
            BrnSound::Logic::Streaming::StreamStopRequest lRequest(this, KF_BOOST_STREAM_FADE_OUT);
            CGS_ASSERT_AT(lpStreamingStateMan, "lpStreamingStateMan", CGS_ARTIST_FILE, 537);
            lpStreamingStateMan->PostStreamRequest(lRequest);
        }
    }
}

bool BoostEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
        return false;
    mBoostVoice.Release();

    // ARTIST 0x826F2A50: module+0x296C, the Environment's streaming state manager read straight
    // from mpLogicModule (PresentationEffect::Detach's expression); the assert (cpp:358) is not a
    // guard, the request is posted unconditionally. DWARF lpStreamingStateMan cpp:356, lRequest cpp:361.
    BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =
        static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
            static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)
                ->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMan, "lpStreamingStateMan", BRN_BOOSTEFFECT_CPP_FILE, 358);

    BrnSound::Logic::Streaming::StreamStopRequest lRequest(this, 0.25f);
    lpStreamingStateMan->PostStreamRequest(lRequest);
    return true;
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound

#undef CGS_ARTIST_FILE
