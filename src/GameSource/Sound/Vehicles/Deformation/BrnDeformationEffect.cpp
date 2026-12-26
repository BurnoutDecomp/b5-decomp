// ============================================================================
// b5-decomp/src/GameSource/Sound/Vehicles/Deformation/BrnDeformationEffect.cpp
//
// BrnSound::Vehicles::Deformation::DeformationEffect -- the car-body crumple/deformation
// sound effect object. Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
// Lifecycle and live deformation controls are reconstructed below. UpdateParams
// restores the ARTIST 826B53B0 sensor/envelope path. SoundLogicModule replay
// serialiser plumbing remains an explicit separate dependency.
// ============================================================================

#include "GameSource/Sound/Vehicles/Deformation/BrnDeformationEffect.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h" // complete PhysicsControl for the AttachController downcast (BY NAME)
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"   // K_ReverbSendName
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_DEFORMATIONEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Deformation/BrnDeformationEffect.cpp"

namespace BrnSound
{
namespace Vehicles
{
namespace Deformation
{
// DecFIGS BrnDeformationEffect.cpp:31 / ARTIST82FFB8AC.
static s32 KI_DEBUG_SPEW_DEFORM_INFO = 0;
f32 KF_DEFORMATION_FADE_OUT_TIME = 1000.0f;        // 0x82F2CD58
f32 KF_DEFORMATION_THRESHOLD_FOR_SKEW = 700.0f;    // 0x82F2CD5C

// ---------------------------------------------------------------------------
// DeformationEffect::DeformationEffect()  @ 0x826CF6C0
//
// MSVC's INLINED full-object constructor. It does NOT `bl` a base ctor -- it inlines
// the BrnEffectObject dual-base member zero-inits + installs both leaf vptrs (this+0
// off_820B3E44 + this+4 IResourceRequester off_820B3E10), then default-constructs
// every leaf member. In reconstructed C++ the dual-base settle is produced structurally
// by the BrnEffectObject base default ctor (BY NAME); the leaf members' zero-inits are
// their own default ctors (DataPoint / Average / InterpolateLine all zero-init;
// InterpolateLine seeds mbComplete=true == the X360 stb 1 @+0x80), and the tail
// `bl VoiceWrapper::VoiceWrapper(this+0x8C)` is mPatchVoice's default ctor.
// The X360 leaves mfAemsIntensity / mfTimeDeforming / mpPhysicsControl UNINITIALIZED
// (populated on Attach / AttachController) -- same convention as the sibling
// ReverbEffect ctor -- so they are not seeded here.
// ---------------------------------------------------------------------------
DeformationEffect::DeformationEffect()
    : BrnSound::Logic::BrnEffectObject()  // dual-base vptr settle + base zero-init (BY NAME)
    // mbDeforming/mDeformAmount/mDeformDeltaAverage/mDeformIntensityLagged/mFadeOut/
    // mPatchVoice: default-constructed (each embedded default ctor zeroes; InterpolateLine
    // mbComplete=true -> stb 1 @+0x80; VoiceWrapper ctor is the tail bl @ +0x8C).
    // mfAemsIntensity(+0x64)/mfTimeDeforming(+0x84)/mpPhysicsControl(+0x88): intentionally
    // UNINITIALIZED -- the X360 ctor writes nothing there (seeded on Attach/AttachController).
{
}

DeformationEffect::~DeformationEffect()
{
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
DeformationEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ---------------------------------------------------------------------------
// DeformationEffect::GetTypeName() const  @ 0x82685730  -> "DeformationEffect"
//   The X360 leaf loads the interned type-name string (off_82F2F684, the tag
//   CreateObject's operator new / RTTI uses) and returns it. Mirrors the
//   committed PlayerVehicleStateManager / TrafficStateManager GetTypeName leaves.
// ---------------------------------------------------------------------------
// ARTIST 0x82F2F680: {0x100F0, "DeformationEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> DeformationEffect::sTypeInfo(
    0x100F0, "DeformationEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &DeformationEffect::CreateObject);

CgsSound::Logic::EffectObject* DeformationEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) DeformationEffect();
    else
        return new (sTypeInfo.typeName, true) DeformationEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* DeformationEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

const char* DeformationEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// DeformationEffect::SetupLoadData()  @ 0x826E4C88
//   Tail-forwards to the IResourceRequester base's LoadAsset: request the crumple
//   patch bank bundle. The X360 `addi r3,r3,-4` is the multiple-inheritance base
//   adjustment recovering the IResourceRequester sub-object from the BrnEffectObject
//   `this`; reproduced here as a static_cast to the IResourceRequester base plus a
//   plain member call. r5=0 -> the 2nd (const char*) arg is null; r6=0 -> EType == E_DATA.
// ---------------------------------------------------------------------------
void DeformationEffect::SetupLoadData()
{
    static_cast<BrnSound::Logic::IResourceRequester*>(this)->LoadAsset(
        "sound\\aems\\CRUMPLEPATCHBANK.BUNDLE", 0,
        BrnSound::Logic::ResourceRegistrar::E_DATA);
}

// The controller-class band the AttachController gate tests. The X360 masks the
// supplied controller's object-id (`*(controller+0x14) & 0x7F0`) -- the class-tag band
// shared with the sibling SingleGinsuEffect::AttachController. DeformationEffect accepts
// ONLY a controller whose class band is 0 (the PhysicsControl class); any set bit in the
// band is a mis-attached controller and trips the assert.
static const s32 KI_CONTROLLER_CLASS_MASK = 0x7F0;

s32 DeformationEffect::GetController(s32 aiSlot)
{
    // DecFIGS @ 0x823E44: slot zero requests PhysicsControl; every other slot
    // terminates the controller walk.
    return aiSlot == 0 ? 0 : -1;
}

// ---------------------------------------------------------------------------
// DeformationEffect::AttachController  @ 0x82685740   (override of EffectBase::AttachController)
//
//   r11 = *(controller+0x14);            ; controller->miObjectId  (GetObjectId)
//   r11 &= 0x7F0;                         ; class-tag band
//   if (r11 != 0)                         ; wrong controller class?
//       << assert "Cound't attach controller " >>   ; (Begin/Fire/EndAssert chain)
//   else
//       this->mpPhysicsControl = controller - 4;     ; latch the physics controller
//
// The controller is handed in via its CgsSound::Logic::EffectBase sub-object pointer; the
// X360 `controller - 4` recovers the primary object, modelled here as a by-name downcast
// to PhysicsControl (its EffectBase primary base performs the equivalent adjustment). The
// de-inlined BeginAssert/Clear/FireAssert/EndAssert chain (which streams the failing
// object-id after the message) collapses to one CGS_ASSERT with the verbatim rodata
// string; the file-path/line args are dropped per convention.
// ---------------------------------------------------------------------------
void DeformationEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685740: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_DEFORMATIONEFFECT_CPP_FILE, 128);
        break;
    }
}

// DWARF BrnDeformationEffect.cpp, locals K_AEMS_CLASS :171, K_AEMS_SLOT :172, K_PATCH_NAME :173, lParams :182. ARTIST 0x826F37E8.
bool DeformationEffect::Attach()
{
    CgsSound::Logic::EffectBase::Attach();

    static const CgsSound::Playback::Name K_AEMS_CLASS("AEMS_crumple");
    static const CgsSound::Playback::Name K_AEMS_SLOT("AEMS_Slot");
    static const CgsSound::Playback::Name K_PATCH_NAME("CrumplePatchBank.abi");

    mFadeOut.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);
    mfAemsIntensity = 0.0f;

    if (!mPatchVoice.IsAlive())
    {
        CgsSound::Logic::VoiceWrapper::CreateParams lParams;
        lParams.mpLogicModule = GetLogicModule();
        lParams.mpOnPostInit = 0;
        lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());
        lParams.mVoiceSpecName = static_cast<u32>(K_AEMS_CLASS.GetValue());
        lParams.mContentSpecName = static_cast<u32>(K_PATCH_NAME.GetValue());
        lParams.mSlotName = static_cast<u32>(K_AEMS_SLOT.GetValue());
        lParams.mSendName = static_cast<u32>(CgsSound::Playback::K_DefaultSendName.GetValue());    // 0x8300A6E0
        lParams.mSubMixVoiceID = 1;
        lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170
        lParams.mReverbSubMixVoiceID = 2;
        lParams.miSendIndex = 0;
        mPatchVoice.Create(lParams);
        mPatchVoice.Play(0);
    }

    mfTimeDeforming = 0.0f;
    mDeformAmount = 0.0f;
    mDeformDeltaAverage.Flush(0.0f);
    mDeformIntensityLagged.Flush(0.0f);
    return true;
}

// DWARF BrnDeformationEffect.cpp:226, locals lFrame :237, lpInput :240, lfVolume :243, lfPitch :244, lfAzimuth :245,
// lfIntensity :246, lbIsDeforming :249, lDeformationInterface :257, lpCarState :262, lfTotalMax :275, luCount :277, i :278,
// lpSensor :280, lfTotal :282, lfDelta :289, lfAverageDelta :300, KF_AEMS_INTENSITY_SCALE :334, KF_DOWN_CHANGE :347.
// ARTIST 0x826B53B0 adds the replay serialiser: the intensity is recorded, and taken from the recording on playback.
void DeformationEffect::UpdateParams(f32 lfTimeStep)
{
    const BrnSound::Logic::FrameInformation& lFrame = GetBrnLogicModule()->GetFrameInformation();
    BrnSound::Module::Io::LogicInputBuffer* lpInput = GetBrnLogicModule()->GetBrnInputStructure();
    BrnReplays::SoundSerialiser& lrSerialiser = GetBrnLogicModule()->GetSoundSerialiser();

    f32 lfVolume = GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    f32 lfPitch = GetMixerOutputValue(2, Nicotine::DMixIO::DMX_PITCH);
    f32 lfAzimuth = GetMixerOutputValue(1, Nicotine::DMixIO::DMX_AZIM);
    f32 lfIntensity;

    if (lrSerialiser.IsPlaying())
    {
        lfIntensity = lrSerialiser.GetStaticLayout()->mfA24;
    }
    else
    {
        bool lbIsDeforming = lFrame.meFatality.GetCurrent() != BrnSound::Logic::E_FATAL_OFF &&
                             lFrame.meImpactTime.GetCurrent() == AttribSys::Enums::eImpactTime::VSlow;   // :249
        mbDeforming = lbIsDeforming;
        if (mbDeforming.GetCurrent())                                                       // :254
        {
            const BrnSound::Module::Io::RootInputBuffer::DeformationInterface& lDeformationInterface =
                lpInput->GetDeformationInterface();                                         // :257
            if (lDeformationInterface.GetDeformationState() != 0)                             // :260
            {
                const BrnPhysics::Deformation::CarState* lpCarState =                       // :262
                    lDeformationInterface.GetDeformationState()->GetCarStateFromEntityId(
                        mpPhysicsControl->GetRawPhysicsData()->mEntityId);
                if (lpCarState != 0)                                                        // :266
                {
                    if (mbDeforming.HasChangedTo(true))
                    {
                        mFadeOut.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);   // :271
                        mDeformIntensityLagged = 0.0f;
                    }

                    f32 lfTotalMax = 0.0f;
                    u32 luCount = lpCarState->mu8NumSensors;                                // :277
                    for (u32 i = 0; i < luCount; ++i)
                    {
                        const BrnPhysics::Deformation::CarSensorState* lpSensor = lpCarState->GetSensor(static_cast<u8>(i));
                        f32 lfTotal = rw::math::vpu::MagnitudeSquared(lpSensor->mDisplacement);   // :282
                        lfTotalMax = rw::math::fpu::Max(lfTotalMax, lfTotal);
                    }
                    mDeformAmount = lfTotalMax;

                    f32 lfDelta = mDeformAmount.GetDelta();                                 // :289
                    if (mbDeforming.HasChangedFrom(false))
                        lfDelta = 0.0f;
                    mDeformDeltaAverage.Record(lfDelta);                                    // :297

                    f32 lfAverageDelta = mDeformDeltaAverage.GetAverage();                  // :300
                    if (lfAverageDelta > mFadeOut.GetValueFloat() * mDeformIntensityLagged)   // :302
                    {
                        mDeformIntensityLagged = lfAverageDelta;
                        mFadeOut.Initialize(1.0f, 0.0f, KF_DEFORMATION_FADE_OUT_TIME, CgsSound::Utils::Curve::E_LINEAR);   // :306
                    }
                    else
                    {
                        mFadeOut.Update(lfTimeStep);                                        // :311
                    }
                    mfTimeDeforming += lfTimeStep;                                          // :315
                }
            }
        }
        else
        {
            if (mbDeforming.HasChangedTo(false))
                mFadeOut.Initialize(mFadeOut.GetValueFloat(), 0.0f, KF_DEFORMATION_FADE_OUT_TIME,
                                    CgsSound::Utils::Curve::E_LINEAR);                      // :323
            mFadeOut.Update(lfTimeStep);                                                    // :326
            mfTimeDeforming = 0.0f;
            mDeformAmount = 0.0f;                                                           // :328
            mDeformDeltaAverage.Flush(0.0f);                                                // :330
        }

        static f32 KF_AEMS_INTENSITY_SCALE = 655340.0f;                                     // :334, 0x82F2FD0C
        f32 lfIntensityLagged = mFadeOut.GetValueFloat() * mDeformIntensityLagged;          // :336
        lfIntensity = rw::math::fpu::Clamp(lfIntensityLagged * KF_AEMS_INTENSITY_SCALE, 0.0f, 32767.0f);   // :340
        if (mfAemsIntensity < KF_DEFORMATION_THRESHOLD_FOR_SKEW && lfIntensity < KF_DEFORMATION_THRESHOLD_FOR_SKEW)   // :343
        {
            f32 KF_DOWN_CHANGE = 500.0f;                                                    // :347, 0x820AA508
            mfAemsIntensity =                                                               // :348
                (lfIntensity - mfAemsIntensity > 32000.0f) ? mfAemsIntensity + 32000.0f     // 0x820B1C10
                : (mfAemsIntensity - lfIntensity > KF_DOWN_CHANGE * lfTimeStep) ? mfAemsIntensity - KF_DOWN_CHANGE * lfTimeStep
                : lfIntensity;
        }
        else
        {
            mfAemsIntensity = lfIntensity;
        }

        if (lrSerialiser.IsRecording())
            lrSerialiser.GetStaticLayout()->mfA24 = lfIntensity;

        if (KI_DEBUG_SPEW_DEFORM_INFO != 0)                                                 // :357
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[Deform] " << "[" << mfRunningTime << "]"
                << "DeformAmmount: " << static_cast<f32>(mDeformAmount) << "\t"
                << "DeformDelta: " << mDeformAmount.GetDelta() << "\t"
                << "DeformDeltaAverage: " << mDeformDeltaAverage.GetAverage() << "\t"
                << "IntensityLagged: " << static_cast<f32>(mDeformIntensityLagged) << "\t"
                << "AEMS-Intensity: " << lfIntensity << "\t"
                << "Volume: " << lfVolume << "\t"
                << "Pitch: " << lfPitch << "\t"
                << "Time: " << mfTimeDeforming << "\t"
                << "Time-Step: " << lfTimeStep << "\t"
                << "\n";
        }
    }

    using namespace BrnSound::ParameterIndexes::AEMS_crumple;
    using namespace BrnSound::SendIndexes::AEMS_crumple;
    mPatchVoice.SetParameter(2, lfIntensity, gaAEMS_crumpleParameterNames[2]);
    mPatchVoice.SetParameter(0, lfVolume, gaAEMS_crumpleParameterNames[0]);
    mPatchVoice.SetParameter(3, lfAzimuth, gaAEMS_crumpleParameterNames[3]);
    mPatchVoice.SetParameter(1, lfPitch, gaAEMS_crumpleParameterNames[1]);
    mPatchVoice.SetGain(0, 1.0f, gaAEMS_crumpleSendNames[0]);
    mPatchVoice.SetGain(1, 0.0f, gaAEMS_crumpleSendNames[1]);
}

void DeformationEffect::ProcessUpdate()
{
    // DecFIGS @ 0x8A206C is this exact tail-forwarder.
    mPatchVoice.Update();
}

// ---------------------------------------------------------------------------
// DeformationEffect::Detach  @ 0x826F39C8   (override of EffectBase::Detach)
//
//   if (!BrnEffectObject::Detach()) return false;   ; base teardown must succeed
//   VoiceWrapper::Release(this+0x88);                 ; release mPatchVoice
//   return true;
//
// Forwards to the committed BrnEffectObject::Detach (resource-request teardown +
// attach-state finalise). If that succeeds, releases the crumple patch voice.
// ---------------------------------------------------------------------------
bool DeformationEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
    {
        return false;
    }
    mPatchVoice.Release();
    return true;
}

} // namespace Deformation
} // namespace Vehicles
} // namespace BrnSound
