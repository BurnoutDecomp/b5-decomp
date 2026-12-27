#include "GameSource/Sound/Vehicles/Environment/BrnCarStereoEffect.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModule.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)
#include "GameSource/Sound/Vehicles/Environment/BrnEnvironmentNames.h"   // K_DefaultSendName (0x8300A6E8)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_CARSTEREOEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Environment/BrnCarStereoEffect.cpp"

// =============================================================================
// BrnSound::Vehicles::Environment::CarStereoEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Recon'd function set:
//   CarStereoEffect()              @ 0x826D1858  (MSVC inlined full-object ctor)
//   CreateObject(u32)              @ 0x826E6298  (the factory hook)
//   `scalar deleting destructor'   @ 0x826E62F8  (-> ~CarStereoEffect anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Environment
{

// ---------------------------------------------------------------------------
// CarStereoEffect::CarStereoEffect  @ 0x826D1858
//
// MSVC's INLINED full-object constructor (mirrors the committed ExplosionEffect ctor
// store-for-store apart from the class-specific leaf vptr constants): it inlines the
// BrnEffectObject base member zero-init and installs the two leaf vptrs directly, then
// constructs the embedded VoiceWrapper (mVoice) at +0x38. In reconstructed C++ the two
// vptr installs + base member zero-init are produced implicitly by the committed
// BrnEffectObject base sub-object's own default ctor (reused BY NAME); the only
// hand-written tail effect is the embedded mVoice construction. The leaf scalar
// zero-inits DWARF does not pin are covered by the member inits below / value-init.
// ---------------------------------------------------------------------------
// ARTIST 0x82F2F808: {0x200E0, "CarStereoEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> CarStereoEffect::sTypeInfo(
    0x200E0, "CarStereoEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &CarStereoEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* CarStereoEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* CarStereoEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* CarStereoEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

CarStereoEffect::CarStereoEffect()
    : BrnEffectObject()   // installs the base dual vptrs + zero-inits base members (BY NAME)
    , mVoice()            // tail `bl CgsSound::Logic::VoiceWrapper::VoiceWrapper(this+0x38)`
{
    // ARTIST 0x826D1858..0x826D18E0 stores nothing to mpLogicModule (+0x88) or mbHasStereo (+0x8C): the
    // constructor ends with the VoiceWrapper call, so the two members stay unwritten until the effect is attached.
}

// ---------------------------------------------------------------------------
// CarStereoEffect::CreateObject(u32)  @ 0x826E6298
// Allocates a 144-byte (0x90) block via CgsSound::MemBase::operator new(size, tag,
// flavour) tagged "CarStereoEffect" and constructs a CarStereoEffect, handing it back
// through its EffectObject base sub-object (+4). The arg only selects the operator-new
// flavour (0/1).
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectObject* CarStereoEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) CarStereoEffect();
    else
        return new (sTypeInfo.typeName, true) CarStereoEffect();
}

// At most this many car stereos play at once.
static const s32 KI_MAX_CAR_STEREOS_PLAYING = 2;

s32 CarStereoEffect::siNumStereos = 0;

// ---------------------------------------------------------------------------
// CarStereoEffect::Attach
//
// A car gets a stereo when fewer than two are already playing, the player is in free
// roam, and its vehicle-list entry names a music loop. The loop is created on the car's
// positional voice (player slot, Send01 on the logic submix), started at once, and given
// its fixed simple-panning radius / centre / main / LFE levels.
// ---------------------------------------------------------------------------
bool CarStereoEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    mpLogicModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(CgsSound::Logic::EffectBase::mpLogicModule);

    const BrnSound::Vehicles::VehicleState* lpState =
        static_cast<const BrnSound::Vehicles::VehicleState*>(GetStateBase());
    CGS_ASSERT_AT(lpState->GetAttachInfo().mpVehicleAsset != 0,
                  "lpState->GetAttachInfo().mpVehicleAsset", BRN_CARSTEREOEFFECT_CPP_FILE, 87);

    if (siNumStereos >= KI_MAX_CAR_STEREOS_PLAYING || !ShouldPlayMusic() ||
        static_cast<const BrnResource::VehicleListEntry*>(
            lpState->GetAttachInfo().mpVehicleAsset)->GetAudioData()->GetAIMusicLoop() == 0)
    {
        mbHasStereo = false;
        return true;
    }

    ++siNumStereos;
    mbHasStereo = true;

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    // The CreateParams constructor zeroes mpOnPostInit, mpContent, mReverbSendName and mReverbSubMixVoiceID (ARTIST stores them
    // first, 0x826F54C4..0x826F54E0); the body never assigns them.
    lParams.mpLogicModule = CgsSound::Logic::EffectBase::mpLogicModule;
    lParams.mFactoryName = static_cast<u32>(
        CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("PositionalVoiceSpec"));
    lParams.mSlotName = static_cast<u32>(
        CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
    lParams.mContentSpecName = static_cast<const BrnResource::VehicleListEntry*>(
        lpState->GetAttachInfo().mpVehicleAsset)->GetAudioData()->GetAIMusicLoop();
    CGS_ASSERT_AT(lParams.mContentSpecName != 0x7FFFFFFF,
                  "lParams.mContentSpecName != 0x7FFFFFFF", BRN_CARSTEREOEFFECT_CPP_FILE, 113);
    lParams.miSendIndex = 0;
    lParams.mSubMixVoiceID = 1;
    // ARTIST 0x826F5578 reads the interned "Send01" word at 0x8300A6E8, the Environment unit's K_DefaultSendName
    // (DWARF BrnReverbEffect.cpp:40; shared through BrnEnvironmentNames.h).
    lParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());

    mVoice.Create(lParams);
    mVoice.Play(0);

    // The simple-panning names are elements 2..5 of PositionalVoiceSpec's parameter-name array (0x83008314, ARTIST 0x826F559C).
    // 0.85f: ARTIST 0x82013A78 (loaded at 0x826F55B4).
    using namespace ParameterIndexes::PositionalVoiceSpec;
    mVoice.SetParameter(2, 0.85f, gaPositionalVoiceSpecParameterNames[2]);
    mVoice.SetParameter(3, 1.0f, gaPositionalVoiceSpecParameterNames[3]);
    mVoice.SetParameter(4, 1.0f, gaPositionalVoiceSpecParameterNames[4]);
    mVoice.SetParameter(5, 0.0f, gaPositionalVoiceSpecParameterNames[5]);

    return true;
}

// ---------------------------------------------------------------------------
// CarStereoEffect::UpdateParams
//
// Drives the voice wrapper, then stops the stereo as soon as the player leaves free roam.
// ---------------------------------------------------------------------------
void CarStereoEffect::UpdateParams(f32 /*afTimeStep*/)
{
    mVoice.Update();
    if (mbHasStereo && !ShouldPlayMusic())
    {
        mVoice.Stop();
        --siNumStereos;
        mbHasStereo = false;
    }
}

// ---------------------------------------------------------------------------
// CarStereoEffect::ProcessUpdate
//
// Pushes the dynamic-mixer outputs onto the positional voice: azimuth (output 1),
// pitch (output 2) and the Send01 gain (output 0, scaled by 4).
// ---------------------------------------------------------------------------
void CarStereoEffect::ProcessUpdate()
{
    const f32 lfVolume = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    const f32 lfPitch = GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_PITCH);
    const f32 lfPan = GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_AZIM);

    // PositionalVoiceSpec's parameter names (0x83008314: pitch, azimuth, ...) and its send names (0x82FFBDA8: Send01).
    using namespace ParameterIndexes::PositionalVoiceSpec;
    using namespace SendIndexes::PositionalVoiceSpec;
    mVoice.SetParameter(1, lfPan, gaPositionalVoiceSpecParameterNames[1]);
    mVoice.SetParameter(0, lfPitch, gaPositionalVoiceSpecParameterNames[0]);
    // 4.0f: ARTIST 0x82004EF4 (loaded at 0x826BA988).
    mVoice.SetGain(0, lfVolume * 4.0f, gaPositionalVoiceSpecSendNames[0]);
}

// ---------------------------------------------------------------------------
// CarStereoEffect::Detach
//
// Resumable detach: give back the stereo slot, run the base detach, then release the
// voice wrapper. An unknown detach state reports "not finished".
// ---------------------------------------------------------------------------
bool CarStereoEffect::Detach()
{
    switch (meDetachState)
    {
    case E_DETACH_STATE_NONE:
    case E_DETACH_STATE_BEGIN:
        meDetachState = E_DETACH_STATE_BEGIN;
        if (mbHasStereo)
        {
            --siNumStereos;
            mbHasStereo = false;
        }
        // fall through
    case E_DETACH_STATE_UPDATING:
        meDetachState = E_DETACH_STATE_UPDATING;
        if (!BrnEffectObject::Detach())
            return false;
        // fall through
    case E_DETACH_STATE_FINISHED:
        meDetachState = E_DETACH_STATE_FINISHED;
        mVoice.Release();
        return true;
    default:
        return false;
    }
}

// ---------------------------------------------------------------------------
// CarStereoEffect::ShouldPlayMusic
// ---------------------------------------------------------------------------
bool CarStereoEffect::ShouldPlayMusic()
{
    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =
        mpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
    CGS_ASSERT_AT(lpGameModeInterface != 0, "lpGameModeInterface", BRN_CARSTEREOEFFECT_CPP_FILE, 267);

    // DWARF local lbResult (cpp:269); ARTIST 0x8269BF20 sets it on a branch.
    bool lbResult = false;
    if (lpGameModeInterface->GetCurrentState()->GetGameModeType() == BrnGameState::GameStateModuleIO::E_MODE_NONE)
        lbResult = true;
    return lbResult;
}

// ---------------------------------------------------------------------------
// ~CarStereoEffect  @ 0x826E62F8  (anchor for the X360 `scalar deleting destructor').
// The embedded mVoice teardown + the dual-vptr settle + the attach/detach/resources-
// ready clears are the inherited BrnEffectObject teardown (plus the mVoice member dtor)
// the compiler emits; this leaf body adds nothing. The (a2 & 1) allocator-free tail is
// left to the host toolchain (off_82FFB954 not homed here).
// ---------------------------------------------------------------------------
// (~CarStereoEffect is implicit: see the header.)

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound
