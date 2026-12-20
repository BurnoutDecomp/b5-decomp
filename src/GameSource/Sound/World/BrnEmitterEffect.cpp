#include "GameSource/Sound/World/BrnEmitterEffect.h"

#include "GameSource/Sound/Module/LogicModule/BrnEmitter3dControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"   // K_ReverbSendName (0x83008170)
#include "GameSource/Sound/Module/LogicModule/BrnEmitterState.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "SharedClasses/Sound/World/BrnStaticSoundMap.h"
#include "GameSource/AttribSys/Generated/classes/worldemitter.h"
#include "GameSource/AttribSys/Generated/classes/worldemitterlist.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"      // CgsSound::Utils::Curve (ProcessUpdate fall-off)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG] BRN_EMITTER_DIAG

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Min / Max / Clamp
#include <cmath>
#include <cstdlib>

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_EMITTEREFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/World/BrnEmitterEffect.cpp"

namespace BrnSound
{
namespace Logic
{
namespace World
{

// DWARF BrnEmitterEffect.cpp:39, namespace World: this unit's copy of "Send01" (ARTIST .bss 0x8300A6EC, initialiser
// 0x82C62CE8 hashing .rdata 0x820AF630 "Send01"), read by EmitterEffect::Attach at 0x826F58F4. Its :40 sibling
// K_ReverbSendName (0x83008178, initialiser 0x82C62D18 hashing "ReverbSend") is never read by name: Attach reads
// BrnSound::Logic::K_ReverbSendName, 0x83008170.
static const CgsSound::Playback::Name K_DefaultSendName("Send01");
static const CgsSound::Playback::Name K_ReverbSendName("ReverbSend");

// DWARF BrnEmitterEffect.cpp:42; ARTIST 82FFB8CB is a zero-initialized
// debug-menu variable, read by EmitterEffect and EmitterStateManager.
bool KB_DEBUG_WORLD_EMITTERS = false;

namespace
{
// The emitter effect's mixer outputs. Only the azimuth output is attested by name: ProcessUpdate
// @0x826E6BC8 asserts `mi16PitchOutput < E_WORLD_EMITTER_EFFECT_OUTPUT_AZIMUTH` (l.185) as
// `extsh r9 ; cmpwi cr6,r9,3` (0x826E6DB0/0x826E6DB4) and reads the azimuth from output 3.
enum { E_WORLD_EMITTER_EFFECT_OUTPUT_AZIMUTH = 3 };
} // namespace

EmitterEffect::EmitterEffect()
    : BrnEffectObject()
    , mVoice()
{
    // ARTIST 0x826D1C00..0x826D1C88 ends with the VoiceWrapper call: mPos, mp3dControl and mi16PitchOutput are
    // not written by the constructor.
}

EmitterEffect::~EmitterEffect()
{
}

// ARTIST 0x82F2F81C: {0x70000, "EmitterEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> EmitterEffect::sTypeInfo(
    0x70000, "EmitterEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &EmitterEffect::CreateObject);

const char* EmitterEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

CgsSound::Logic::EffectObject* EmitterEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) EmitterEffect();
    else
        return new (sTypeInfo.typeName, true) EmitterEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
EmitterEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
EmitterEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}


s32 EmitterEffect::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 0 : -1;
}

// ARTIST @0x826866A8: `lwz r11,0x14(r4) ; rlwinm r11,r11,0,21,27` (id & 0x7F0) -- non-zero fires
// "Unexpected control." (l.138) and returns, zero stores the controller at +0x9C. The console reads
// the controller without a null test.
void EmitterEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x826866A8: no null test; a switch whose default asserts.
    switch (apController->GetEffectID())
    {
    case 0:
        mp3dControl = static_cast<Emitter3dControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_EMITTEREFFECT_CPP_FILE, 138);
        break;
    }
}

const BrnSound::World::StaticSoundEntity& EmitterEffect::GetSoundEntity() const
{
    // ARTIST 0x82686708: one assert of this file (line 0x163, "lpState"), then EmitterState::GetSoundEntity inlined with its
    // own header assert (BrnEmitterState.h:157, "IsAttached()").
    const EmitterState* lpState = static_cast<const EmitterState*>(mpState);
    CGS_ASSERT_AT(lpState != 0, "lpState", BRN_EMITTEREFFECT_CPP_FILE, 355);
    return lpState->GetSoundEntity();
}

bool EmitterEffect::Attach()
{
    CgsSound::Logic::EffectBase::Attach();

    // ARTIST 0x826F576C..0x826F57C0: the entity position is copied into mPos and handed to the
    // 3D control (`lwz r3,0x9C(r31)` ; vtable +0x34 ; `bctrl`) with no null test, then
    // "lpLogicModule" is asserted (l.231) and the body carries on regardless.
    const BrnSound::World::StaticSoundEntity& lEntity = GetSoundEntity();
    mPos = lEntity.GetPos();
    mp3dControl->AttachEmitterPosition(&mPos);

    BrnSound::Module::SoundLogicModule* lpLogicModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule);
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_EMITTEREFFECT_CPP_FILE, 231);

    // ARTIST 0x826F57E4..0x826F57F8: the entity's packed W lane read as one u32, high half
    // (`srwi r29,r11,16`). The count is the list's SCALAR mNumWorldEmitters at layout +0x4B8
    // (`lwz r11,0x4B8(r11)`, 0x826F5804 for the assert and 0x826F5838 for the gate), not
    // the array header's Num_mWorldEmitters -- see worldemitterlist.h. The assert is armed
    // only by the debug switch (`lbz r11,byte_82FFB8CB ; cmplwi ; beq`, 0x826F57EC..0x826F57FC);
    // the gate below it is unconditional.
    const Attrib::RefSpec& lWorldEmittersRefSpec = lpLogicModule->GetGlobalData().WorldEmitterList();
    Attrib::Gen::worldemitterlist lWorldEmitters(lWorldEmittersRefSpec);
    const u32 luEmitter = lEntity.GetType();
    if (KB_DEBUG_WORLD_EMITTERS)
    {
        CGS_ASSERT_AT(luEmitter < static_cast<u32>(lWorldEmitters.mNumWorldEmitters()),
                   "luEmitter < static_cast< uint32_t >( lWorldEmitters.mNumWorldEmitters() )", BRN_EMITTEREFFECT_CPP_FILE, 242);
    }

    // [DIAG] NOT IN THE X360 BINARY (BRN_EMITTER_DIAG=1): FX-EMITTER live witness -- every
    // world emitter that attaches (capped) and every entity type the console gate refuses.

    mi16PitchOutput = 1;
    // ARTIST 0x826F5838..0x826F5840: the unconditional gate leaves with the list destroyed alone (0x826F59F8); DWARF
    // declares lEmitter (BrnEmitterEffect.cpp:248) in the function body, so the gate is an early return.
    if (!(luEmitter < static_cast<u32>(lWorldEmitters.mNumWorldEmitters())))
        return true;

    Attrib::Gen::worldemitter lEmitter;
    lEmitter.ChangeWithDefault(lWorldEmitters.mWorldEmitters(luEmitter));
    // ARTIST 0x826F586C..0x826F5890: a streamed emitter fires the assert (l.287) and skips
    // the voice; any other emitter's EmitterName is hashed as it stands (no null test).
    if (!lEmitter.IsStream())
    {
        if (lEmitter.AffectedByDoppler())
            mi16PitchOutput = 2;

        // ARTIST 0x826F5890..0x826F5894: the content spec name is hashed first (DWARF lContentSpecName, :258).
        const CgsSound::Playback::Name lContentSpecName(lEmitter.EmitterName());

        CgsSound::Logic::VoiceWrapper::CreateParams lParams;   // :260
        lParams.mpLogicModule = lpLogicModule;
        lParams.mFactoryName = static_cast<u32>(
            CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
        lParams.mVoiceSpecName = static_cast<u32>(
            CgsSound::Playback::Name::MakeHash("PositionalVoiceSpec"));
        lParams.mContentSpecName = static_cast<u32>(lContentSpecName.GetValue());
        lParams.miSendIndex = 0;
        lParams.mSubMixVoiceID = 1;
        lParams.mReverbSubMixVoiceID = 2;
        lParams.mSlotName = static_cast<u32>(
            CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
        lParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());   // ARTIST 0x8300A6EC (this file's copy)
        lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());   // 0x83008170
        mVoice.Create(lParams);
        mVoice.Play(0);

        // The simple-panning names are elements 2..5 of PositionalVoiceSpec's parameter-name array (0x83008314, 0x826F5924).
        using namespace ParameterIndexes::PositionalVoiceSpec;
        mVoice.SetParameter(2, 0.85f, gaPositionalVoiceSpecParameterNames[2]);   // 0.85f: ARTIST 0x82013A78
        mVoice.SetParameter(3, 1.0f, gaPositionalVoiceSpecParameterNames[3]);
        mVoice.SetParameter(4, 1.0f, gaPositionalVoiceSpecParameterNames[4]);
        mVoice.SetParameter(5, 0.0f, gaPositionalVoiceSpecParameterNames[5]);
    }
    else
    {
        CGS_FAIL_AT("EmitterEffect : Emitter streams not yet supported.", BRN_EMITTEREFFECT_CPP_FILE, 287);
    }

    return true;
}

// ARTIST @0x826E6BC8. "lpModule" is asserted (l.165) and the body carries on. The listener is the camera
// microphone's current position (module +0x29E0: `li r8,0x29E0 ; lvx128 v13,r30,r8`, 0x826E6C24/0x826E6C50),
// DWARF lMicrophone (BrnEmitterEffect.cpp:168), not the frame's player transform. Its offset from the entity
// is scaled by the reciprocal of the entity radius (W & 0xFFFF: `and r10,r10,r12` with r12 = ...0000FFFF,
// `fcfid`, then `fdivs f0,f31(1.0),f0`), multiplied into the vmsum3fp/vrsqrtefp magnitude as a VecFloat
// (`vspltw v6,v13,0 ; vmulfp128 v0,v6,v0`, 0x826E6CAC/0x826E6CDC) and clamped to [0, 1] by the two `fsel`s.
// The volume is the mixer output scaled by the fall-off Curve::GetOutput(1 - t, E_ONE_MINUS_EQPWR), inlined at
// 0x826E6D70..0x826E6DE4 (the "( lfInput <= 1.0f ) && ( lfInput >= 0.0f )" assert of CgsSoundUtils.cpp:161, then
// `fmsubs f0,f30,511,511 ; fctiwz ; slwi 2 ; subf` into the quarter-sine table at 0x82F2D920 and `fsubs
// f0,1.0,f0`, `fmuls f30,f0,f27`). The voice names are PositionalVoiceSpec's parameter and send name arrays
// (0x83008314, 0x82FFBDA8: `lwz r11,4(r30) ; stw r11,0x50(r1)` before each SetParameter / SetGain).
void EmitterEffect::ProcessUpdate()
{
    CgsSound::Logic::Module* lpModule = GetLogicModule();
    CGS_ASSERT_AT(lpModule != 0, "lpModule", BRN_EMITTEREFFECT_CPP_FILE, 165);

    const CgsSound::Logic::MicrophoneSystem::Microphone& lMicrophone =
        *lpModule->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
            CgsSound::Logic::MicrophoneSystem::E_MIC_CAMERA, CgsSound::Logic::MicrophoneSystem::E_PLAYER_1);

    const BrnSound::World::StaticSoundEntity& lEntity = GetSoundEntity();
    const rw::math::vpu::Vector3 lEntityOffset = lMicrophone.GetCurPosition() - lEntity.GetPos();
    // rw::math::fpu::Clamp: ARTIST fsel(0 - x) then fsel(1 - x') (0x826E6CFC..D04).
    const f32 lfNormalisedDist = rw::math::fpu::Clamp(
        static_cast<f32>(rw::math::vpu::VecFloat(1.0f / lEntity.GetRadius()) * rw::math::vpu::Magnitude(lEntityOffset)),
        0.0f, 1.0f);

    f32 lfVolume = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    const f32 lfReverbSend = GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_VOL);
    lfVolume *= CgsSound::Utils::Curve::GetOutput(
        1.0f - lfNormalisedDist, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);

    CGS_ASSERT_AT(mi16PitchOutput < E_WORLD_EMITTER_EFFECT_OUTPUT_AZIMUTH,
               "mi16PitchOutput < E_WORLD_EMITTER_EFFECT_OUTPUT_AZIMUTH", BRN_EMITTEREFFECT_CPP_FILE, 185);
    const f32 lfPitch = GetRWACMixerOutputValue(mi16PitchOutput, Nicotine::DMixIO::DMX_PITCH);
    const f32 lfPan = GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_AZIM);

    using namespace ParameterIndexes::PositionalVoiceSpec;
    using namespace SendIndexes::PositionalVoiceSpec;
    mVoice.SetParameter(1, lfPan, gaPositionalVoiceSpecParameterNames[1]);
    mVoice.SetParameter(0, lfPitch, gaPositionalVoiceSpecParameterNames[0]);
    mVoice.SetGain(0, lfVolume, gaPositionalVoiceSpecSendNames[0]);
    mVoice.SetGain(1, lfReverbSend, gaPositionalVoiceSpecSendNames[1]);
    mVoice.Update();
}

// ARTIST @0x826F5A10 -- an export hole: slot 8 of the effect's +4 vtable 0x820B3FDC, the bytes
// right after Attach (tools/re/ppcdis.py). A staged detach on meDetachState (`cmplwi 3 ; bgt`
// + a four-entry jump table): NONE/BEGIN store BEGIN and fall into UPDATING, which runs
// BrnEffectObject::Detach and reports "not yet" while that fails; FINISHED releases the voice
// and reports done; any other state reports "not detached". The 3D control keeps its position
// pointer -- the console never hands it a null one.
bool EmitterEffect::Detach()
{
    switch (meDetachState)
    {
    case E_DETACH_STATE_NONE:
    case E_DETACH_STATE_BEGIN:
        meDetachState = E_DETACH_STATE_BEGIN;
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

} // namespace World
} // namespace Logic
} // namespace BrnSound
