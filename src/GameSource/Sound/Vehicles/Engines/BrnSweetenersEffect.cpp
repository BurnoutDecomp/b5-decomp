#include "GameSource/Sound/Vehicles/Engines/BrnSweetenersEffect.h"

#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEnginesNames.h"   // K_DefaultSendName
#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"   // BrnSound::Logic::K_ReverbSendName
#include "GameSource/Sound/Vehicles/Engines/BrnShiftControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h"
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_SWEETENERSEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnSweetenersEffect.cpp"
#include <cmath>
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

namespace
{
f32 VectorElement(const Vector4& arValue, s32 aiIndex)
{
    switch (aiIndex)
    {
    case 0: return arValue.mV.x;
    case 1: return arValue.mV.y;
    case 2: return arValue.mV.z;
    default: return arValue.mV.w;
    }
}
}

// DWARF BrnSweetenersEffect.cpp:35 / :36: plain `float32_t` file-scope variables (no `extern` in the dump, so
// internal linkage); ARTIST initialises them in .data (0x82F2CD40 / 0x82F2CD44 read 0.15f) and loads them from memory.
static f32 KF_TIME_SHIFT_SPUTTERS = 0.15f;
static f32 KF_TIME_TROTTLE_OFF    = 0.15f;
// DWARF BrnSweetenersEffect.cpp:38 `MinMax K_BANG_DELAY` and :40 `float32_t KF_TIME_BEFORE_VFX_FIRE`: initialised .data objects
// (0x82F2F668 reads {0.0f, 0.1f}; 0x82F2CD48 reads 0.45f) that ARTIST loads from memory. KF_TIME_BEFORE_VFX_FIRE has external
// linkage here: as a static the XDK sinks its load below the stores to the DataPoint (UpdateDamageBangs 91.2), while ARTIST's
// load stays above them (0x826F3788).
static CgsSound::Utils::MinMax K_BANG_DELAY(0.0f, 0.1f);
// DWARF :42 / :43: the pops-VFX gap, initialised .data floats (0x82F2CD4C reads 0.15f, 0x82F2CD50 reads 0.025f); Attach builds the
// square wave's down window from them.
static f32 KF_TIME_BETWEEN_POPS_VFX_MAX = 0.15f;   // 0x82F2CD4C
static f32 KF_TIME_BETWEEN_POPS_VFX_MIN = 0.025f;   // 0x82F2CD50
f32 KF_TIME_BEFORE_VFX_FIRE = 0.45f;   // 0x82F2CD48

// ARTIST 0x82F2F670: {0x10100, "SweetenersEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> SweetenersEffect::sTypeInfo(
    0x10100, "SweetenersEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &SweetenersEffect::CreateObject);

// CreateObject  @ 0x826CF5A0 (ARTIST's export name is truncated to `CreateObjec`; the ClassTypeInfo
// create slot 0x82F2F67C points at it). The 800-byte (0x320) block is allocated through
// CgsSound::MemBase::operator new(size, tag, flavour); the EffectObject* result is the +4
// base view (addi r3,r3,4 after the null test).
CgsSound::Logic::EffectObject* SweetenersEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) SweetenersEffect();
    else
        return new (sTypeInfo.typeName, true) SweetenersEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SweetenersEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SweetenersEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* SweetenersEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// DWARF BrnSweetenersEffect.h:330. ARTIST 0x826CF290 writes only: the BrnEffectObject base, the members'
// own constructors in declaration order (VoiceWrapper::VoiceWrapper x2, the two control pointers, Content,
// mfTimeRemainingToPlaySputters, SqaureWave's inline constructor, mi16SweetenerSlot, the DataPoint
// words, VoiceWrapper x2, the two DataPoint<f32> zeros, VoiceWrapper, PathLine<2>'s constructor), then the
// body: the random generator's Construct and the two state bytes (+0x1C2 / +0x1C3). mbEnableSweetners,
// maSweetenerInfo, miRaceCarIndex, mpFXBank, both damage volumes and the car-start members are not written.
SweetenersEffect::SweetenersEffect()
    : mpPhysicsControl(0)
    , mpShiftingControl(0)
    , mfTimeRemainingToPlaySputters(0.0f)
    , mi16SweetenerSlot(0)
{
    mRandomGenerator.Construct();
    SetUpdateState(E_SWEETENER_STATE_NONE);
    SetCurrentBankElement(E_SWEETENER_BANK_ELEMENT_COUNT);
}

SweetenersEffect::~SweetenersEffect()
{
}

s32 SweetenersEffect::GetController(s32 aiSlot)
{
    // ARTIST 0x82685558: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 2;
    default:
        return -1;
    }
}

void SweetenersEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685580 neither asserts nor tests apController before the switch.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<PhysicsControl*>(apController);
        break;
    case 2:
        mpShiftingControl = static_cast<ShiftControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_SWEETENERSEFFECT_CPP_FILE, 145);
        break;
    }
}

void SweetenersEffect::CreateVoices()
{
    // The CreateParams constructor zeroes mpOnPostInit and mContentSpecName (ARTIST stores them first, 0x826F3318 / 0x826F331C);
    // the send names are the Engines unit's K_DefaultSendName (0x8300A6E4) and BrnSound::Logic::K_ReverbSendName (0x83008170).
    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule = GetLogicModule();
    lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec"));
    lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~"));
    lParams.mpContent = &mSweetenersBank;
    lParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());
    lParams.mSubMixVoiceID = 1;
    lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());
    lParams.mReverbSubMixVoiceID = 2;
    lParams.miSendIndex = 0;
    mExhaustPopsVoice.Create(lParams);
    mSweetenerVoice.Create(lParams);
    mCarStarting.Create(lParams);
}

// ---------------------------------------------------------------------------
// SweetenersEffect::Attach @ 0x826FD7A0 (runs on this+4, the EffectBase subobject: r31)
//
// Re-verified against the ARTIST words 2026-09-24 (crash parity FOLLOWUPS 12, FX-XLANE):
//   0x826FD7C4..DC  the inlined EffectBase::Attach (++mu16AttachCount, meDetachState = 0)
//   0x826FD7E8..810 miRaceCarIndex = GetAttachInfo().miVehicleIndex
//   0x826FD814..81C mfDelayToBang: previous = current, current = -1.0 (flt_820037C8) -- an
//                   Update, not a Flush; 0x826FD82C/30 mfDeleayToVFXFire = (-1.0, -1.0) -- a Flush
//   0x826FD820..834 mfDamagePopVolume / mfDamageBangVolume / mfTimeIntoStart = 0.0,
//                   meCarStartingState = NONE.  NO store to meRaceCarEngineState (+0x1C0/+0x1C4).
//   0x826FD838      mFadeOutEngine.Initialize(1.0, 1.0, 0.0, linear)
//   0x826FD8B0..8C4 module RNG (module+0x13590) draw 1: hi32(seed) kept as the HIGH word, seed
//                   = seed * 0x5851F42D4C957F2D + 1 (mulld 0x826FD8B4)
//   0x826FD8D0..8E4 draw 2 (mulld 0x826FD8D4): its hi32 is the LOW word
//   0x826FD8E8      SqaureWave::Construct(this+0x16C, seed, r5 = up, r6 = down), where
//                   up   = (flt_82001CC0 0.0, flt_82002138 0.01)   (var_50)
//                   down = (flt_82F2CD50 0.025, flt_82F2CD4C 0.15)  (var_60; initialised .data,
//                   no dyn-init writer) -- the callee stores r5 -> mUpTimeWindow (+0, 0x826AB840)
//                   and r6 -> mDownTimeWindow (+8, 0x826AB848).
//   0x826FD8EC..8F8 mpFXBank = the global state manager + 0xB0 (the "mpFXBank" assert)
// and nothing else before the attribute lookup: the module RNG is stepped exactly TWICE and the
// effect's own mRandomGenerator is NOT reseeded here. The PC used to draw a THIRD value into
// mRandomGenerator.SetSeed (shifting every later module-RNG draw and giving each instance its own
// pop / sample sequence), passed the square-wave windows as up (0.15, 0.15) / down (0.0, 0.01),
// flushed meRaceCarEngineState to OFF and flushed mfDelayToBang; and it composed the seed as
// (A() << 32) | B(), whose two calls C++ may evaluate in either order.
// ---------------------------------------------------------------------------
bool SweetenersEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    // ARTIST 0x826FD7A0 asserts neither mpPhysicsControl nor mpLogicModule and tests neither; it re-reads
    // mpLogicModule at each use (0x826FD7EC/0x826FD8C8/0x826FD8EC), so no module local is kept.
    miRaceCarIndex = static_cast<s8>(mpPhysicsControl->GetAttachInfo().miVehicleIndex);
    mfDelayToBang.Update(-1.0f);
    mfDamagePopVolume = 0.0f;
    mfDamageBangVolume = 0.0f;
    mfTimeIntoStart = 0.0f;
    mfDeleayToVFXFire.Flush(-1.0f);
    meCarStartingState = E_CARSTARTINGSTATE_NONE;
    mFadeOutEngine.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);

    u64 luSeed = static_cast<u64>(static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
        ->GetRandomGenerator().RandomUInt()) << 32;   // mulld 0x826FD8B4: the first draw is the high word
    luSeed |= static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
        ->GetRandomGenerator().RandomUInt();   // mulld 0x826FD8D4 (mpLogicModule reloaded: 0x826FD8C8)
    mPopsSquareWave.Construct(luSeed,
        CgsSound::Utils::MinMax(0.0f, 0.01f),       // up:   flt_82001CC0, flt_82002138
        CgsSound::Utils::MinMax(KF_TIME_BETWEEN_POPS_VFX_MIN, KF_TIME_BETWEEN_POPS_VFX_MAX));   // down: 0x82F2CD50, 0x82F2CD4C

    // The global state manager's FX splice bank (0x826FD8EC..8F8: module state manager 0, +0xB0; the
    // "mpFXBank" assert tests the address-of-member, never a null state manager).
    BrnSound::Logic::GlobalStateManager* lpGlobal =
        static_cast<BrnSound::Logic::GlobalStateManager*>(
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetEnvironment().GetStateManager(0));
    mpFXBank = &lpGlobal->GetFxSpliceBank();
    CGS_ASSERT_AT(mpFXBank != 0, "mpFXBank", BRN_SWEETENERSEFFECT_CPP_FILE, 618);

    // ARTIST builds a local vehicleengine from the exhaust component's key (0x826FD930..93C: the Key
    // constructor 0x82696FE0); the effect reads this instance, not PhysicsControl's own view.
    const Attrib::Gen::vehicleengine lrEngineAttributes(
        mpPhysicsControl->GetEngineComponentKey(BrnSound::Vehicles::VehicleState::E_EXHAUST), 0);
    if (!lrEngineAttributes.SweetenersAsset())
    {
        mbEnableSweetners = false;
        SetMixerInputValue(1, 0x7FFF);
        return true;
    }
    mbEnableSweetners = true;

    switch (GetUpdateState())
    {
    case E_SWEETENER_STATE_NONE:
    {
        SetUpdateState(E_SWEETENER_STATE_NONE);   // ARTIST 0x826FD9F4: an explicit store of 0 first
        UpdateSweetenerInfo(lrEngineAttributes);
        mSweetenersBank.Construct(
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule()),
            static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue()),
            static_cast<u32>(CgsSound::Playback::Name(lrEngineAttributes.SweetenersAssetName()).GetValue()));
        mfTimeRemainingToPlaySputters = 0.0f;
        mi16SweetenerSlot = 0;
        SetCurrentBankElement(E_SWEETENER_BANK_ELEMENT_GEAR_UP);
        // Continue into the loaded-content test in this attach call.
    }
    case E_SWEETENER_STATE_WAIT_CONTENT:
        SetUpdateState(E_SWEETENER_STATE_WAIT_CONTENT);   // each case stores its own state (ARTIST 0x826FDA34 follows the shared label)
        if (!mSweetenersBank.IsLoaded())
            return false;
        CreateVoices();
    case E_SWEETENER_STATE_UPDATING:
        SetUpdateState(E_SWEETENER_STATE_UPDATING);   // ARTIST 0x826FDA68: the state-2 branch lands on this store too
        return true;
    default:
        CGS_FAIL_STREAM_AT("Invalid state " << static_cast<s32>(GetUpdateState()) << "\n",
            BRN_SWEETENERSEFFECT_CPP_FILE, 675);
        return true;
    }
}

bool SweetenersEffect::SelectSampleIndex(eSweetenerBankElement aeElement,
                                         s32& ariSampleIndex)
{
    CGS_ASSERT_AT(aeElement < E_SWEETENER_BANK_ELEMENT_COUNT,
        "E_SWEETENER_BANK_ELEMENT_COUNT > leElement",
            BRN_SWEETENERSEFFECT_CPP_FILE, 798);

    const SweetenerInfo& lrInfo = maSweetenerInfo[aeElement];
    if (lrInfo.mi16FirstIndex != -1)
    {
        ariSampleIndex = mRandomGenerator.RandomInt(lrInfo.mi16FirstIndex, lrInfo.mi16LastIndex);
        return true;
    }

    return false;
}

void SweetenersEffect::UpdateSweetenerInfo(
    const Attrib::Gen::vehicleengine& arEngineAttributes)
{
    const Vector4 lCounts0 = arEngineAttributes.SweetenerCounts0();
    const Vector4 lVolumes0 = arEngineAttributes.SweetenerVolumes0();
    const Vector4 lCounts1 = arEngineAttributes.SweetenerCounts1();
    const Vector4 lVolumes1 = arEngineAttributes.SweetenerVolumes1();

    s16 liTotalSweeteners = 0;
    for (s32 liIndex = 0; liIndex < E_SWEETENER_BANK_ELEMENT_COUNT; ++liIndex)
    {
        const s32 liLane = liIndex & 3;
        const Vector4& lrCounts = liIndex < 4 ? lCounts0 : lCounts1;
        const Vector4& lrVolumes = liIndex < 4 ? lVolumes0 : lVolumes1;
        const s16 liCount = static_cast<s16>(VectorElement(lrCounts, liLane));
        SweetenerInfo& lrInfo = maSweetenerInfo[liIndex];
        if (liCount <= 0)
        {
            lrInfo.mi16FirstIndex = -1;
            lrInfo.mi16LastIndex = -1;
            lrInfo.mfVolume = 0.0f;
        }
        else
        {
            lrInfo.mi16FirstIndex = liTotalSweeteners;
            liTotalSweeteners = static_cast<s16>(liTotalSweeteners + liCount);
            lrInfo.mi16LastIndex = static_cast<s16>(liTotalSweeteners - 1);
            lrInfo.mfVolume = VectorElement(lrVolumes, liLane);
        }
    }

    FxVolumes lVolumes;
    lVolumes.mfWhineVolume = maSweetenerInfo[E_SWEETENER_BANK_ELEMENT_WHINE].mfVolume;
    lVolumes.mfTurboVolume = maSweetenerInfo[E_SWEETENER_BANK_ELEMENT_TURBO].mfVolume;
    if (std::fabs(lVolumes.mfWhineVolume) <= 0.00000011920929f)
        lVolumes.mfWhineVolume = 1.0f;
    if (std::fabs(lVolumes.mfTurboVolume) <= 0.00000011920929f)
        lVolumes.mfTurboVolume = 1.0f;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    if (!lpModule)
        return;

    CgsSound::Io::Message<FxVolumes> lMessage;
    lMessage.Construct(E_SOUNDMESSAGE_FX_VOLUMES, 1,
        static_cast<u16>(GetInstanceId()), 12,
        CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
    lMessage.mData = lVolumes;
    lpModule->PostMessage(lMessage);
    lMessage.Construct(E_SOUNDMESSAGE_FX_VOLUMES, 1,
        static_cast<u16>(GetInstanceId()), 11,
        CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
    lpModule->PostMessage(lMessage);
}

// DWARF BrnSweetenersEffect.cpp:757. ARTIST 0x8269A710 tests no pointer: the car's mVelocityMagnitude (PhysicsData
// +0xE0, abs +0x120) against 5.0, the shift control's meShiftStageChanged (+0x5C, GetShiftingStateChange) for
// stages 1 / 5, and mIsAccelerating's current / previous bytes; the two returned durations are the static f32
// globals KF_TIME_SHIFT_SPUTTERS / KF_TIME_TROTTLE_OFF (DWARF cpp:35 / :36, loaded from memory at 0x82F2CD40 / 0x82F2CD44).
f32 SweetenersEffect::UpdatePopingDuration(f32 afTimeStep)
{
    if (mpPhysicsControl->GetPhysicsData().mVelocityMagnitude.GetCurrent() < 5.0f)
        return -1.0f;

    const ShiftControl::EShiftStage leState = mpShiftingControl->GetShiftingStateChange();
    if (leState == ShiftControl::E_SHFT_UP_DISENGAGE ||
        leState == ShiftControl::E_SHFT_DOWN_ENGAGING_RISE)
        return KF_TIME_SHIFT_SPUTTERS;

    const CgsSound::Utils::DataPoint<bool>& lrAccelerating =
        mpPhysicsControl->GetPhysicsData().mIsAccelerating;
    if (!lrAccelerating.GetCurrent() && lrAccelerating.GetPrevious())
        return KF_TIME_TROTTLE_OFF;
    return -1.0f;
}

void SweetenersEffect::EmitPop(f32 afIntensity)
{
    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    if (!lpModule)
        return;

    BrnSound::Module::Io::PopEffectsMessage lMessage;
    lMessage.Construct(static_cast<u8>(miRaceCarIndex), afIntensity);
    lpModule->GetPreUpdateOutput().GetAudioEffectsMessageQueue().AddEvent(
        static_cast<const CgsModule::Event*>(&lMessage),
        lMessage.GetEventType(), static_cast<s32>(sizeof(lMessage)));
}

// DWARF BrnSweetenersEffect.cpp:236. Each case stores its own state and falls through; the engine state is read from
// meRaceCarEngineState at every test (ARTIST reloads +0x1C4 each time). The three .data floats are DWARF's function-local
// statics (0x82F2FD98 / 0x82F2FD94 / 0x82F2FD90 read 250 / 400 / 70) and KF_TIME_INTO_START_LIMIT folds to the .rdata 0.25f.
void SweetenersEffect::UpdateCarStart(f32 lfTimeStep)
{
    static const f32 KF_TIME_INTO_START_LIMIT = 0.25f;   // .rdata 0x82003F40 (ARTIST 0x826F30C4)
    static f32 KF_ENGINE_FADE_OUT = 250.0f;   // 0x82F2FD98
    static f32 KF_SUSTAIN_ENGINE = 400.0f;   // 0x82F2FD94
    static f32 KF_RAMP_BACK_IN = 70.0f;   // 0x82F2FD90
    mfTimeIntoStart -= lfTimeStep;
    mFadeOutEngine.Update(lfTimeStep);

    switch (meCarStartingState)
    {
    case E_CARSTARTINGSTATE_NONE:
        meCarStartingState = E_CARSTARTINGSTATE_NONE;
        if (meRaceCarEngineState.GetCurrent() !=
            BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING)
            return;
        // fall through
    case E_CARSTARTINGSTATE_BEGIN_STARTING:
    {
        meCarStartingState = E_CARSTARTINGSTATE_BEGIN_STARTING;
        mFadeOutEngine.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);
        s32 liSample = 0;
        if (SelectSampleIndex(E_SWEETENER_BANK_ELEMENT_STARTING, liSample))
        {
            mCarStarting.Release();
            mCarStarting.Create(mCarStarting.GetCreateParams());
            mCarStarting.Play(static_cast<u32>(liSample));
            mfTimeIntoStart = KF_TIME_INTO_START_LIMIT;
        }
        // fall through
    }
    case E_CARSTARTINGSTATE_STARTING:
        meCarStartingState = E_CARSTARTINGSTATE_STARTING;
        if (meRaceCarEngineState.GetCurrent() == BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_OFF ||
            meRaceCarEngineState.GetCurrent() == BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING)
        {
            meCarStartingState = E_CARSTARTINGSTATE_QUITTING;
            if (mfTimeIntoStart < 0.0f)
            {
                mFadeOutEngine.Initialize(1.0f, 0.0f, KF_ENGINE_FADE_OUT, CgsSound::Utils::Curve::E_LINEAR);
            }
            else
            {
                mFadeOutEngine.Initialize(1.0f, 1.0f, KF_SUSTAIN_ENGINE, CgsSound::Utils::Curve::E_LINEAR);
                mFadeOutEngine.AddLinkedStage(0.0f, KF_ENGINE_FADE_OUT, CgsSound::Utils::Curve::E_LINEAR);
            }
        }
        else if (meRaceCarEngineState.GetCurrent() ==
                 BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING)
        {
            if (!mCarStarting.IsAlive())
            {
                meCarStartingState = E_CARSTARTINGSTATE_BEGIN_STARTING;
                return;
            }
        }
        else
        {
            return;
        }
        // fall through (ARTIST 0x826F3154 / 0x826F3110 continue at the QUITTING case's state store)
    case E_CARSTARTINGSTATE_QUITTING:
        meCarStartingState = E_CARSTARTINGSTATE_QUITTING;
        if (meRaceCarEngineState.GetCurrent() ==
            BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING)
        {
            meCarStartingState = E_CARSTARTINGSTATE_STARTING;
            mFadeOutEngine.Initialize(mFadeOutEngine.mfCurrentValue, 1.0f, KF_RAMP_BACK_IN,
                                      CgsSound::Utils::Curve::E_LINEAR);
            return;
        }
        if (!mFadeOutEngine.mbComplete)
            return;
        mCarStarting.Release();
        // fall through
    case E_CARSTARTINGSTATE_RESTARTING:
        meCarStartingState = E_CARSTARTINGSTATE_RESTARTING;
        mFadeOutEngine.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);
        meCarStartingState = E_CARSTARTINGSTATE_NONE;
        return;
    default:
        return;
    }
}
// DWARF BrnSweetenersEffect.cpp:162. ARTIST 0x826F2DD8 tests neither the logic module nor the FX bank: the delay to the
// next bang is a draw from K_BANG_DELAY (0x82F2F668, DWARF cpp:38) on the module's generator, the damage-pop voice is
// started with the splice bank's sample, and the round-robin counter is the function-local static gsRoundRobin (0x8300C74C).
void SweetenersEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", BRN_SWEETENERSEFFECT_CPP_FILE, 168);
    if (lpMessageHeader->GetEventId() == E_SOUND_MESSAGE_PLAY_BANG)
    {
        mfDelayToBang.Update(static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetRandomGenerator()
                                 .RandomFloat(K_BANG_DELAY.mfMin, K_BANG_DELAY.mfMax));
        static u32 gsRoundRobin = 0;
        if (!mDamagePopVoice.IsAlive())
        {
            BrnSound::Logic::BrnEffectObject::SampleTag lTag;
            lTag.Construct();
            const bool lbSampleFound = GetSampleTag(2, 5, gsRoundRobin++, lTag);
            if (lbSampleFound)
            {
                // The CreateParams constructor zeroes mpOnPostInit and mContentSpecName; the send names are the Engines unit's
                // K_DefaultSendName (0x8300A6E4) and BrnSound::Logic::K_ReverbSendName (0x83008170).
                CgsSound::Logic::VoiceWrapper::CreateParams lParams;
                lParams.mpLogicModule = GetLogicModule();
                lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
                lParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec"));
                lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~"));
                lParams.mpContent = mpFXBank;
                lParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());
                lParams.mSubMixVoiceID = 1;
                lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());
                lParams.mReverbSubMixVoiceID = 2;
                lParams.miSendIndex = 0;
                mDamagePopVoice.Create(lParams);
                mDamagePopVoice.Play(lTag.miSampleIndex);
                mfDamagePopVolume = lTag.mfVolume;
            }
        }
    }
}

// DWARF BrnSweetenersEffect.cpp:952. The bang voice is released before it is created again; the VFX pop at the end is
// the inline PopEffectsMessage post (DWARF lPopMessege :1017, 0x826F37A4..0x826F37D4), with no null test of the module.
void SweetenersEffect::UpdateDamageBangs(f32 lfTimeStep)
{
    static u32 gsRoundRobin = 0;
    mfDelayToBang.Update(mfDelayToBang.GetCurrent() - lfTimeStep);
    mfDeleayToVFXFire.Update(mfDeleayToVFXFire.GetCurrent() - lfTimeStep);

    if (mfDelayToBang.GetCurrent() < 0.0f && mfDelayToBang.GetPrevious() > 0.0f)
    {
        BrnSound::Logic::BrnEffectObject::SampleTag lTag;
        lTag.Construct();
        const bool lbSampleFound = GetSampleTag(2, 4, gsRoundRobin++, lTag);
        if (lbSampleFound)
        {
            CgsSound::Logic::VoiceWrapper::CreateParams lParams;
            lParams.mpLogicModule = GetLogicModule();
            lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
            lParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec"));
            lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~"));
            lParams.mpContent = mpFXBank;
            lParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());
            lParams.mSubMixVoiceID = 1;
            lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());
            lParams.mReverbSubMixVoiceID = 2;
            lParams.miSendIndex = 0;
            if (mDamageBangVoice.IsAlive())
                mDamageBangVoice.Release();
            mDamageBangVoice.Create(lParams);
            mDamageBangVoice.Play(lTag.miSampleIndex);
            mfDamageBangVolume = lTag.mfVolume;
            mfDeleayToVFXFire.Update(KF_TIME_BEFORE_VFX_FIRE);
        }
    }

    if (mfDeleayToVFXFire.GetCurrent() < 0.0f && mfDeleayToVFXFire.GetPrevious() > 0.0f)
    {
        BrnSound::Module::Io::PopEffectsMessage lPopMessege;
        lPopMessege.Construct(static_cast<u8>(miRaceCarIndex), 1.0f);
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetPreUpdateOutput().GetAudioEffectsMessageQueue()
            .AddEvent(static_cast<const CgsModule::Event*>(&lPopMessege), lPopMessege.GetEventType(),
                      static_cast<s32>(sizeof(lPopMessege)));
    }
}
void SweetenersEffect::UpdateParams(f32 afTimeStep)
{
    SetMixerInputValue(0, 0);
    mFadeOutEngine.Update(afTimeStep);

    if (mbEnableSweetners)
    {
        mfTimeRemainingToPlaySputters -= afTimeStep;
        s32 liSampleIndex = 0;
        if (mfTimeRemainingToPlaySputters < 0.0f)
            mfTimeRemainingToPlaySputters = UpdatePopingDuration(afTimeStep);

        if (mfTimeRemainingToPlaySputters > 0.0f)
        {
            if (mExhaustPopsVoice.GetState() ==
                    CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING ||
                !SelectSampleIndex(E_SWEETENER_BANK_ELEMENT_EXHAUST_POP,
                                   liSampleIndex))
            {
                if (mExhaustPopsVoice.GetState() ==
                    CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING)
                {
                    const CgsSound::Utils::DataPoint<bool> lPop =
                        mPopsSquareWave.Update(afTimeStep);
                    if (lPop.GetCurrent() && !lPop.GetPrevious())
                        EmitPop(mRandomGenerator.RandomFloat(0.0f, 1.0f));
                }
            }
            else
            {
                EmitPop(mRandomGenerator.RandomFloat(0.0f, 1.0f));
                mExhaustPopsVoice.Play(static_cast<u32>(liSampleIndex));
                SetMixerInputValue(0, 0x7FFF);
            }
        }

        if (GetStateId() == 1)
        {
            BrnSound::Module::SoundLogicModule* lpModule =
                static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
            BrnSound::Module::Io::LogicInputBuffer* lpInput =
                lpModule ? lpModule->GetBrnInputStructure() : 0;
            if (lpInput)
            {
                const BrnSound::Module::Io::RootInputBuffer::VehicleInterface&
                    lrVehicles = lpInput->GetVehicleInterface();
                BrnWorld::RaceCarEntityModuleIO::EActiveRaceCarEngineState leState =
                    BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_COUNT;
                if (lrVehicles.GetPlayerActiveRaceCarIndex() !=
                    E_ACTIVE_RACE_CAR_INDEX_INVALID)
                    leState = lrVehicles.GetPlayerEngineState();
                meRaceCarEngineState.Update(leState);
                SetMixerInputValue(1,
                    leState == BrnWorld::RaceCarEntityModuleIO::
                        E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING ? 0x7FFF : 0);
            }
        }

        if (mpShiftingControl && mpShiftingControl->IsActive() &&
            mpShiftingControl->GetShiftingState() != ShiftControl::E_SHFT_UP_LFO)
        {
            const ShiftControl::EShiftStage leChanged =
                mpShiftingControl->GetShiftingStateChange();
            if (leChanged == ShiftControl::E_SHFT_UP_DISENGAGE &&
                SelectSampleIndex(E_SWEETENER_BANK_ELEMENT_GEAR_UP, liSampleIndex))
            {
                mSweetenerVoice.Play(static_cast<u32>(liSampleIndex));
                mi16SweetenerSlot = 0;
                SetCurrentBankElement(E_SWEETENER_BANK_ELEMENT_GEAR_UP);
            }
            else if (leChanged == ShiftControl::E_SHFT_DOWN_DISENGAGE &&
                     SelectSampleIndex(E_SWEETENER_BANK_ELEMENT_GEAR_DOWN,
                                       liSampleIndex))
            {
                mSweetenerVoice.Play(static_cast<u32>(liSampleIndex));
                mi16SweetenerSlot = 1;
                SetCurrentBankElement(E_SWEETENER_BANK_ELEMENT_GEAR_DOWN);
            }
        }

        UpdateCarStart(afTimeStep);
    }

    UpdateDamageBangs(afTimeStep);
}

void SweetenersEffect::ProcessUpdate()
{
    if (mpPhysicsControl)
        UpdateSweetenerInfo(mpPhysicsControl->GetVehicleEngineAttributes());

    mExhaustPopsVoice.Update();
    mSweetenerVoice.Update();
    mDamageBangVoice.Update();
    mDamagePopVoice.Update();
    mCarStarting.Update();

    const u32 luPitchName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Pitch~"));
    const u32 luSendName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("Send01"));
    const u32 luReverbName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("ReverbSend"));
    const f32 lfReverbGain = GetRWACMixerOutputValue(9, Nicotine::DMixIO::DMX_VOL);
    const f32 lfPitch = GetRWACMixerOutputValue(6, Nicotine::DMixIO::DMX_PITCH);

    struct VoiceUpdate
    {
        const f32& mfPitch;
        const f32& mfReverbGain;
        const u32& muPitchName;
        const u32& muSendName;
        const u32& muReverbName;

        void operator()(CgsSound::Logic::VoiceWrapper& arVoice, f32 afGain) const
        {
            if (!arVoice.IsAlive())
                return;
            arVoice.SetParameter(0, mfPitch, &muPitchName);
            arVoice.SetGain(1, mfReverbGain, &muReverbName);
            arVoice.SetGain(0, afGain, &muSendName);
        }
    };
    const VoiceUpdate lUpdateVoice = {
        lfPitch, lfReverbGain, luPitchName, luSendName, luReverbName
    };

    lUpdateVoice(mExhaustPopsVoice,
        maSweetenerInfo[E_SWEETENER_BANK_ELEMENT_EXHAUST_POP].mfVolume *
        GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_VOL) * 4.0f);

    CGS_ASSERT_AT(GetCurrentBankElement() < E_SWEETENER_BANK_ELEMENT_COUNT,
               "E_SWEETENER_BANK_ELEMENT_COUNT > GetCurrentBankElement()", BRN_SWEETENERSEFFECT_CPP_FILE, 528);
    if (GetCurrentBankElement() < E_SWEETENER_BANK_ELEMENT_COUNT)
    {
        lUpdateVoice(mSweetenerVoice,
            maSweetenerInfo[GetCurrentBankElement()].mfVolume *
            GetRWACMixerOutputValue(mi16SweetenerSlot, Nicotine::DMixIO::DMX_VOL));
    }

    lUpdateVoice(mCarStarting,
        mFadeOutEngine.mfCurrentValue * GetRWACMixerOutputValue(5, Nicotine::DMixIO::DMX_VOL) *
        maSweetenerInfo[E_SWEETENER_BANK_ELEMENT_STARTING].mfVolume);
    lUpdateVoice(mDamageBangVoice,
        mfDamageBangVolume * GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_VOL));
    lUpdateVoice(mDamagePopVoice,
        mfDamagePopVolume * GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_VOL));
}

// ARTIST 0x826F3208: the detach-state switch of the BrnEffectObject leaves (TrafficSkid::Detach's
// form: NONE and BEGIN share the release arm, each state stored as it is passed, a failed base
// Detach and an out-of-range state return false at 0x826F32D8).
bool SweetenersEffect::Detach()
{
    switch (meDetachState)
    {
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE:
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN;
        mExhaustPopsVoice.Release();
        mSweetenerVoice.Release();
        mCarStarting.Release();
        mDamageBangVoice.Release();
        mDamagePopVoice.Release();
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING;
        if (!BrnSound::Logic::BrnEffectObject::Detach())
            return false;
        if (mSweetenersBank.IsCreated())
            mSweetenersBank.Destruct();
        SetUpdateState(E_SWEETENER_STATE_NONE);
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED;
        return true;
    default:
        return false;
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
