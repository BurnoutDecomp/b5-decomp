#include "GameSource/Sound/Passby/BrnPassbyEffect.h"
#include "GameSource/Sound/Passby/BrnPassbyState.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"          // [DIAG] sink
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"             // CgsSound::Utils::Slope (UpdateParams)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"        // CgsSound::Playback::Name::MakeHash
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h"   // K_DefaultSendName
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"          // the pass-by submix voice (Prepare)
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"                  // Nicotine::DMixIO (ProcessUpdate)
#include "rw/math/vpu/vector3_operation.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Min

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_PASSBYEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Passby/BrnPassbyEffect.cpp"

// =============================================================================
// BrnSound::Logic::Passby::Passby3DControl / PassbyEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnPassbyEffect.h for the object
// layouts and the RTTI descriptors.
//
//   PassbyEffect()                  @ 0x826AFDC8
//   ~PassbyEffect()                 @ 0x826BF6D8  (scalar deleting destructor @ 0x826C9200)
//   CreateObject                    @ 0x826BF678
//   GetTypeInfo / GetTypeName       @ 0x82689028 / 0x82689038
//   GetController                   @ 0x82685D38  (identical-code-folded with MusicEffect's)
//   AttachController                @ 0x82689048
//   Prepare                         @ 0x826F9860
//   Attach                          @ 0x826D5280
//   ChooseSampleId                  @ 0x82689108
//   UpdateParams                    @ 0x826D5068
//   ProcessUpdate                   @ 0x826F99C0
//   Detach                          @ 0x826F9F10
//   UpdatePosition                  @ 0x826BF778
//   GetRelativeVelocityMag          @ 0x826BF828
//   Passby3DControl::CreateObject   @ 0x826E8E18
//   Passby3DControl GetTypeInfo / GetTypeName  @ 0x82689008 / 0x82689018
//   ~Passby3DControl                @ 0x826E8ED0
//
// The developer switches retain the original cull/detach text, first-update
// sample details and queued DrawSphere message. The first-update flag is cleared
// only inside the enabled, unpaused KI_SPEW_PASSBY_INFO arm.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Passby
{

s32 KI_SPEW_PASSBY_INFO = 0; // ARTIST dword_82FFB934
s32 KI_SPEW_PASSBY_INFO_VERBOSE = 0; // ARTIST dword_82FFB938
bool KB_DRAW_PASSBY_INFO = false; // ARTIST byte_82FFB93C

// BrnPassbyEffect.cpp:30 / :31 (DWARF `extern float32_t`): the relative-speed range the pitch
// and volume slopes map onto their curves. KF_MIN_CAR_SPEED is the .bss word 0x82FFB940 (read
// at 0x826D51C4 and written by nothing -- 0.0); KF_MAX_CAR_SPEED is the .data word 0x82F2CF08
// (0x42A00000, read at 0x826D51D0 only).
f32 KF_MIN_CAR_SPEED = 0.0f;
f32 KF_MAX_CAR_SPEED = 80.0f;

// BrnPassbyEffect.cpp:33 (DWARF `extern int32_t[19]`): the ducking level Attach sends on mixer
// input 1, per ePassbyTypes -- the .data words at 0x82F2CF20..0x82F2CF68.
s32 KAI_PASSBY_DUCKING_ARRAY[AttribSys::Enums::ePassbyTypes::MaxPassbyTypes] =
{
    0,      0,      0,          // PassbyAzimuth, PassbyPitch, PassbyCutoff
    15000,  15000,  15000,      // TrafficSmall, TrafficMedium, TrafficLarge
    8000,   8000,               // LampPost, Tree
    0x7FFF, 0x7FFF,             // Bridge, Tunnel
    8000,   8000,               // Camera, Misc
    0x7FFF, 0x7FFF, 0x7FFF,     // Collision, Overpass, Warehouse
    20000,  8000,   20000,      // Alley, StaticMetal, LargeOverheadObject
    0,                          // PassbyBoostOffset
};

u32 PassbyEffect::smuSampleIndex = 0;

// ---------------------------------------------------------------------------
// ~Passby3DControl  @ 0x826E8ED0  (the X360 `scalar deleting destructor')
//
//   bl   Attrib::Instance::~Instance(this + 176)  ; destroy mEngineDataAtrib
//   li   r7, 3 ; stw r7, 0x24(this)               ; meDetachState = FINISHED
//   stw  &off_820AA820, 0(this)                   ; primary vptr settle
//   stb  0, 0x2D(this)                            ; control bookkeeping flag = false
//   stw  0, 0x20(this)                            ; mfDeltaTime = 0
//   if (a2 & 1) { deallocate via off_82FFB954 (the global sound allocator) }
//   return this
//
// The Attrib::Instance member teardown (mEngineDataAtrib) is produced by the
// inherited ~Brn3DEffectControl destructor chain, which destroys the member via
// the committed Attrib::Instance::~Instance. The remaining stores settle members
// owned by the inherited bases, so this leaf destructor body adds nothing of its
// own.
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to
// free the object; that allocator is not homed here, so operator-delete dispatch
// is left to the host toolchain (the `delete` half of the X360 scalar deleting
// destructor) rather than reproducing the raw allocator vtable call.
// ---------------------------------------------------------------------------
// (~Passby3DControl is implicit: see the header.)

// ---------------------------------------------------------------------------
// Passby3DControl::CreateObject(u32)  @ 0x826E8E18
//   MemBase::operator new(0xD0, "Passby3DControl", a1 != 0) ; Brn3DEffectControl() ;
//   vptr = off_820B451C. Tagged new uses the shared sound allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectControl* Passby3DControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) Passby3DControl();
    else
        return new (sTypeInfo.typeName, true) Passby3DControl();
}

// sTypeInfo @0x82F2F97C: {0x40000, "Passby3DControl", &Brn3DEffectControl::sTypeInfo, CreateObject}.
// FLAG: Brn3DEffectControl's own descriptor (0x82F2E81C) is not homed, so the chain starts at
// EffectControl's -- the Collision3DControl precedent. CreateEffectFromRegistry only walks the
// base chain to break a tie between two descriptors of the same state and effect id, and
// 0x40000 has no rival.
// ARTIST 0x82F2F97C: {0x40000, "Passby3DControl", Brn3DEffectControl, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> Passby3DControl::sTypeInfo(
    262144, "Passby3DControl", &BrnSound::Logic::Brn3DEffectControl::sTypeInfo, &Passby3DControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Passby3DControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Passby3DControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* Passby3DControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// The CRT registration at 0x82C633A4.

// ---------------------------------------------------------------------------
// PassbyEffect::PassbyEffect  @ 0x826AFDC8
//
//   <BrnEffectObject base: both vptrs, the EffectBase zero-inits>
//   stw &off_820B0E20, 0x38 ; stw 0, 0x3C ; stw 0, 0x40     ; mVoice
//   bl  passbybin::passbybin(this + 0x44, 0, 0)            ; mAttribs
//   stw 0, 0x78                                            ; mePrepareState = CONSTRUCT_VOICE
//
// The console leaves every other leaf member to Attach / AttachController / UpdateParams.
// ---------------------------------------------------------------------------
PassbyEffect::PassbyEffect()
    : mVoice()
    , mAttribs(0, 0)
    , mePrepareState(E_PREPARE_STATE_CONSTRUCT_VOICE)
{
}

// ---------------------------------------------------------------------------
// ~PassbyEffect  @ 0x826BF6D8 (the leaf body), reached from the scalar deleting destructor
// @ 0x826C9200. The console body destroys mAttribs (Attrib::Instance::~Instance on +0x44) and
// mVoice (its handle release on +0x3C), then settles the BrnEffectObject base -- all of it the
// member / base destructors the host compiler emits from this empty body. The (a2 & 1) tail
// frees through the sound allocator (off_82FFB954), left to the host operator delete.
// ---------------------------------------------------------------------------
PassbyEffect::~PassbyEffect()
{
}

// ---------------------------------------------------------------------------
// PassbyEffect::CreateObject(u32)  @ 0x826BF678
//   MemBase::operator new(0x90, "PassbyEffect", a1 != 0) ; PassbyEffect() ; return this + 4
//   (the EffectBase sub-object -- the host pointer conversion does the same adjustment).
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectObject* PassbyEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) PassbyEffect();
    else
        return new (sTypeInfo.typeName, true) PassbyEffect();
}

// sTypeInfo @0x82F2F98C: {0x40000, "PassbyEffect", &BrnEffectObject::sTypeInfo, CreateObject}.
// FLAG: BrnEffectObject's descriptor (0x82F2E7FC) is not homed, so the chain starts at
// EffectObject's -- the CollisionEffect precedent (see Passby3DControl above).
// ARTIST 0x82F2F98C: {0x40000, "PassbyEffect", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> PassbyEffect::sTypeInfo(
    262144, "PassbyEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &PassbyEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* PassbyEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* PassbyEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* PassbyEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// The CRT registration at 0x82C633B4. Without it StateManager::CreateEffectObject finds no
// ObjectID 0x40000 and every PassbyState's CreateSFXObjs fires "Failed to find Effect Object".

// ---------------------------------------------------------------------------
// GetController  @ 0x82685D38: `subfic r11, r4, 0 ; subfe r3, r11, r11` -- controller 0 is
// effect 0 (the Passby3DControl), any other index -1.
// ---------------------------------------------------------------------------
s32 PassbyEffect::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 0 : -1;
}

// ---------------------------------------------------------------------------
// AttachController  @ 0x82689048  (DWARF cpp:135)
//   (ctrl->miObjectId & 0x7F0) != 0 -> the "Cound't attach controller " << id assert (cpp:146)
//   else mpPassby3DControl = ctrl                      ; stw r28, 0x70(r3)
// There is no null test on the console (it reads ctrl+0x14 first).
// ---------------------------------------------------------------------------
void PassbyEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82689048: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPassby3DControl = static_cast<Passby3DControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_PASSBYEFFECT_CPP_FILE, 146);
        break;
    }
}

// ---------------------------------------------------------------------------
// Prepare  @ 0x826F9860  (DWARF cpp:165)
//
//   mePrepareState < 1 (CONSTRUCT_VOICE):
//     mePrepareState = CONSTRUCT_VOICE                       ; stw 0, 0x74 (0x826F9898)
//     EffectBase::Prepare(apState) inlined                   ; mpState, mpLogicModule
//     mVoice.Construct(module, module->GetUniqueId() [vt +0x48],
//                      dword_83008404 (MakeHash("~SplicerFactory::SK_NAME~"), CRT 0x82C65940),
//                      MakeHash("SplicerVoiceSpec"))
//     -- falls into
//   mePrepareState == 1 (CONNECT_VOICE):
//     mePrepareState = CONNECT_VOICE ; if (!mVoice.IsReady()) return false
//     lpPassbyState = mpState            ; assert "lpPassbyState" (cpp:190)
//     lpStateManager = its manager (+0x24) ; assert "lpStateManager" (cpp:193)
//     mVoice.Attach(MakeHash("~SplicerPlayerVoice::Slot~"), lpStateManager->mSplicerBank (+0x224))
//     mVoice.Connect(dword_8300A6E0 (MakeHash("Send01"), CRT 0x82C61A20),
//                    module+0x2954 (Environment slot 0, the GlobalStateManager)
//                        +0xA4 (maSubmixVoices[E_SUBMIX_VOICE_PASSBY]) .GetIdent())
//     return true
//   anything else: return true
// ---------------------------------------------------------------------------
bool PassbyEffect::Prepare(CgsSound::Logic::State* apState)
{
    switch (mePrepareState)
    {
    case E_PREPARE_STATE_CONSTRUCT_VOICE:
        mePrepareState = E_PREPARE_STATE_CONSTRUCT_VOICE;
        CgsSound::Logic::EffectBase::Prepare(apState);
        mVoice.Construct(
            GetLogicModule(),
            static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue()),
            static_cast<u32>(CgsSound::Playback::Name("SplicerVoiceSpec").GetValue()));
        // fall through
    case E_PREPARE_STATE_CONNECT_VOICE:
    {
        mePrepareState = E_PREPARE_STATE_CONNECT_VOICE;
        if (!mVoice.IsReady())
            return false;

        PassbyState* lpPassbyState = static_cast<PassbyState*>(GetStateBase());
        CGS_ASSERT_AT(lpPassbyState != 0, "lpPassbyState", BRN_PASSBYEFFECT_CPP_FILE, 190);
        PassbyStateManager* lpStateManager = lpPassbyState->GetPassbyStateManager();
        CGS_ASSERT_AT(lpStateManager != 0, "lpStateManager", BRN_PASSBYEFFECT_CPP_FILE, 193);

        mVoice.Attach(static_cast<s32>(CgsSound::Playback::Name("~SplicerPlayerVoice::Slot~").GetValue()),
                      lpStateManager->GetSplicerBank());
        BrnSound::Logic::GlobalStateManager* lpGlobalStateManager =
            static_cast<BrnSound::Logic::GlobalStateManager*>(
                GetLogicModule()->GetEnvironment().GetStateManager(0));
        mVoice.Connect(
            static_cast<u32>(
                CgsSound::Playback::K_DefaultSendName.GetValue()),
            static_cast<u32>(lpGlobalStateManager
                                 ->GetSubmixVoice(BrnSound::Logic::GlobalStateManager::E_SUBMIX_VOICE_PASSBY)
                                 .GetIdent()));
        return true;
    }
    default:
        return true;
    }
}

// ---------------------------------------------------------------------------
// GetPassbyData  (DWARF cpp:605; inlined into Attach @0x826D52A8, UpdatePosition @0x826BF790
// and ProcessUpdate @0x826F99F0): the owning PassbyState's record, asserting "lpState"
// (cpp:616, li r5, 0x268).
// ---------------------------------------------------------------------------
const PassbyStateManager::Passby& PassbyEffect::GetPassbyData() const
{
    const PassbyState* lpState = static_cast<const PassbyState*>(GetStateBase());
    CGS_ASSERT_AT(lpState != 0, "lpState", BRN_PASSBYEFFECT_CPP_FILE, 616);
    return lpState->GetPassbyData();
}

// ---------------------------------------------------------------------------
// Attach  @ 0x826D5280  (DWARF cpp:432; runs on the EffectBase sub-object)
//
//   EffectBase::Attach() inlined                     ; meDetachState = 0, ++mu16AttachCount
//   lPassby = GetPassbyData()
//   assert 0 <= lPassby.meType < PassbyBoostOffset    ; cpp:441 (li r5, 0x1B9)
//   mAttribs.ChangeWithDefault(module->mBurnoutGlobalData (+0x13508).mPassbyBins(meType))
//   control = lPassby.mp3dControl ; control && its meAttachState == FINISHED
//       -> mu16AttachCount = control's mu16AttachCount   ; sth 0xE (0x826D5340..0x826D5344)
//   !UpdatePosition() -> meLifetime = E_CULLED ; return true
//   mpPassby3DControl->AttachEmitterPosition(&mPosition)   ; vt +0x34
//   mbPlayerIsBoosting = IsPlayerCarActive() ? the player's BoostOutputInfo.mbIsBoosting : 0
//   mbPlayerIsBoosting = lPassby.mbSuppressBoostBys ? 0 : mbPlayerIsBoosting
//   muSampleId = ChooseSampleId(lPassby, mbPlayerIsBoosting) ; mVoice.Play(muSampleId)
//   mVoice.SetGain(0, 0.0f, dword_8300866C = MakeHash("Send01"))   ; starts silent
//   meLifetime = E_NOT_PLAYED ; mfPitchScale = mfVolumeScale = 1.0f
//   SetMixerInputValue(0, 0x7FFF) ; SetMixerInputValue(1, KAI_PASSBY_DUCKING_ARRAY[meType])
//   mbFirstUpdate = true ; return true
// ---------------------------------------------------------------------------
bool PassbyEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
    {
        return false;
    }

    const PassbyStateManager::Passby& lPassby = GetPassbyData();
    CGS_ASSERT_AT(lPassby.meType >= 0 && lPassby.meType < AttribSys::Enums::ePassbyTypes::PassbyBoostOffset,
               "lPassby.meType >= 0 && lPassby.meType < AttribSys::Enums::ePassbyTypes::PassbyBoostOffset", BRN_PASSBYEFFECT_CPP_FILE, 441);
    mAttribs.ChangeWithDefault(GetBrnLogicModule()->GetGlobalData().mPassbyBins(lPassby.meType));

    if (lPassby.mp3dControl && lPassby.mp3dControl->GetAttachState() == CgsSound::Logic::EffectBase::E_ATTACH_STATE_FINISHED)
    {
        mu16AttachCount = lPassby.mp3dControl->GetAttachCount();
    }

    if (!UpdatePosition())
    {
        meLifetime = E_CULLED;
        return true;
    }
    mpPassby3DControl->AttachEmitterPosition(&mPosition);

    if (GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarActive())
    {
        mbPlayerIsBoosting = GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().GetBoostOutputInfo().mbIsBoosting;
    }
    else
    {
        mbPlayerIsBoosting = false;
    }
    mbPlayerIsBoosting = lPassby.mbSuppressBoostBys ? false : mbPlayerIsBoosting;

    muSampleId = ChooseSampleId(lPassby, mbPlayerIsBoosting);
    mVoice.Play(muSampleId);
    mVoice.SetGain(0, 0.0f, SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);

    meLifetime = E_NOT_PLAYED;
    mfPitchScale = 1.0f;
    mfVolumeScale = 1.0f;
    SetMixerInputValue(0, 0x7FFF);
    SetMixerInputValue(1, KAI_PASSBY_DUCKING_ARRAY[lPassby.meType]);
    mbFirstUpdate = true;
    return true;
}

// ---------------------------------------------------------------------------
// ChooseSampleId  @ 0x82689108  (DWARF cpp:551)
//
//   layout = mAttribs (+0x48 on the primary)
//   boost:  first = mFirstBoostPassBy (+0x68), last = mLastBoostPassBy (+0x60)
//   normal: first = mFirstPassBy (+0x64),      last = mLastPassBy (+0x5C)
//   count = last - first + 1 (u32) ; first16 = first & 0xFFFF   ; clrlwi r8, r10, 16
//   count == 0 -> return first16
//   r = smuSampleIndex % count (divwu / mullw / subf) + first16 ; ++smuSampleIndex ; return r
// The record argument is unused.
// ---------------------------------------------------------------------------
u32 PassbyEffect::ChooseSampleId(const PassbyStateManager::Passby& /*lPassby*/, bool lbPlayerBoosting)
{
    u16 luStart;
    u32 luRange;
    if (lbPlayerBoosting)
    {
        luStart = static_cast<u16>(mAttribs.mFirstBoostPassBy());
        luRange = mAttribs.mLastBoostPassBy() - mAttribs.mFirstBoostPassBy() + 1u;
    }
    else
    {
        luStart = static_cast<u16>(mAttribs.mFirstPassBy());
        luRange = mAttribs.mLastPassBy() - mAttribs.mFirstPassBy() + 1u;
    }

    u32 luSampleId;
    if (luRange)
        luSampleId = smuSampleIndex++ % luRange + luStart;
    else
        luSampleId = luStart;
    return luSampleId;
}

// ---------------------------------------------------------------------------
// UpdatePosition  @ 0x826BF778  (DWARF cpp:624)
//
//   lPassby = GetPassbyData() ; control = lPassby.mp3dControl (+0x10)
//   no control           -> mPosition = lPassby.mStaticPos ; true
//   control->meAttachState (+0x20) != FINISHED, or control->mu16AttachCount (+0xE) !=
//   mu16AttachCount      -> false (the control has let go of the source, or holds another)
//   else                 -> mPosition = control's current emitter position (+0x60) ; true
// ---------------------------------------------------------------------------
bool PassbyEffect::UpdatePosition()
{
    // DWARF BrnPassbyEffect.cpp:626 lPassby, :627 lbPositionUpdated (set after the copy, as ARTIST's
    // `li r3,0` / `li r3,1` around the two copies show).
    const PassbyStateManager::Passby& lPassby = GetPassbyData();
    bool lbPositionUpdated = false;
    if (lPassby.mp3dControl != 0)
    {
        if (lPassby.mp3dControl->GetAttachState() == CgsSound::Logic::EffectBase::E_ATTACH_STATE_FINISHED
            // Operand order is the bytes' (R7): ARTIST 0x826BF7E4 compares `cmplw r9, r10` with the member's halfword
            // first; the swapped `control == member` compiles to `cmplw r10, r9` (97.7).
            && mu16AttachCount == lPassby.mp3dControl->GetAttachCount())
        {
            mPosition = lPassby.mp3dControl->GetEmitterPosition().GetCurrent();
            lbPositionUpdated = true;
        }
    }
    else
    {
        mPosition = lPassby.mStaticPos;
        lbPositionUpdated = true;
    }
    return lbPositionUpdated;
}

// ---------------------------------------------------------------------------
// GetRelativeVelocityMag  @ 0x826BF828  (DWARF cpp:660)
//
//   v = (mPosition - mpPassby3DControl's current emitter position (+0x60))
//       * vrefp(mfDeltaTime) [two Newton steps]
//       - module+0x2B80 (the E_MIC_PLAYER / E_PLAYER_1 microphone's mVelocity)
//   return |v| : vmsum3fp, vrsqrtefp + two Newton steps, `vcmpeqfp / vsel` -> 0 for a zero vector
// The control's emitter position is the one ITS UpdateParams pushed from &mPosition last frame
// (the controls update before the effects), so the first term is the source's own velocity.
// ---------------------------------------------------------------------------
f32 PassbyEffect::GetRelativeVelocityMag() const
{
    using CgsSound::Logic::MicrophoneSystem;
    const rw::math::vpu::VecFloat lfvTimeStep(mfDeltaTime);
    const Vector3 lPassbyVelocity =
        (mPosition - mpPassby3DControl->GetEmitterPosition().GetCurrent()) / lfvTimeStep;
    const MicrophoneSystem::Microphone& lMicrophone =
        *GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
            MicrophoneSystem::E_MIC_PLAYER, MicrophoneSystem::E_PLAYER_1);
    const Vector3 lRelativeVelocity = lPassbyVelocity - lMicrophone.GetVelocity();
    const f32 lfResult = rw::math::vpu::Magnitude(lRelativeVelocity);
    return lfResult;
}

// ---------------------------------------------------------------------------
// UpdateParams  @ 0x826D5068  (DWARF cpp:224)
//
//   !UpdatePosition() -> return                              ; the source is gone: hold
//   v = GetRelativeVelocityMag()
//   v < mAttribs.VelocityThreshold_Min (+0x50) && meLifetime != E_CULLED && mVoice.IsPlaying()
//       -> mVoice.SetGain(0, 0.0f, dword_8300866C "Send01") ; meLifetime = E_CULLED
//          (`fcmpu ; bge` -- a NaN speed does not cull)
//   Slope(KF_MIN_CAR_SPEED, KF_MAX_CAR_SPEED, curve.x, curve.y).GetValue(v, E_ONE_MINUS_EQPWR)
//       mfPitchScale  <- PitchCurveBoost (+0x30) / PitchCurveNormal (+0x20) by mbPlayerIsBoosting
//       mfVolumeScale <- VolumeBoost (+0x10) / VolumeNormal (+0x00)
// ---------------------------------------------------------------------------
void PassbyEffect::UpdateParams(f32 /*lf32TimeStep*/)
{
    if (!UpdatePosition())
    {
        return;
    }

    f32 lfRelativeVelocityMagnitude = GetRelativeVelocityMag();
    if (lfRelativeVelocityMagnitude < mAttribs.VelocityThreshold_Min() && meLifetime != E_CULLED && mVoice.IsPlaying())
    {
        mVoice.SetGain(0, 0.0f, SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
        meLifetime = E_CULLED;
        if (KI_SPEW_PASSBY_INFO_VERBOSE && !GetBrnLogicModule()->GetFrameInformation().IsPaused())
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[Passby][" << GetInstanceId() << "]\t" << "T[" << static_cast<PassbyState*>(GetStateBase())->GetTimeOutTimer()
                << "]\t" << "Culled with a velocity of " << lfRelativeVelocityMagnitude << "\n";
        }
    }

    CgsSound::Utils::SlopeParams lSlopeParams;
    lSlopeParams.mfMinInput = KF_MIN_CAR_SPEED;
    lSlopeParams.mfMaxInput = KF_MAX_CAR_SPEED;
    if (!mbPlayerIsBoosting)
    {
        lSlopeParams.mfMinOutput = mAttribs.PitchCurveNormal().x;
        lSlopeParams.mfMaxOutput = mAttribs.PitchCurveNormal().y;
    }
    else
    {
        lSlopeParams.mfMinOutput = mAttribs.PitchCurveBoost().x;
        lSlopeParams.mfMaxOutput = mAttribs.PitchCurveBoost().y;
    }
    CgsSound::Utils::Slope lPitchSlops(lSlopeParams);
    mfPitchScale = lPitchSlops.GetValue(lfRelativeVelocityMagnitude, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);

    if (!mbPlayerIsBoosting)
    {
        lSlopeParams.mfMinOutput = mAttribs.VolumeNormal().x;
        lSlopeParams.mfMaxOutput = mAttribs.VolumeNormal().y;
    }
    else
    {
        lSlopeParams.mfMinOutput = mAttribs.VolumeBoost().x;
        lSlopeParams.mfMaxOutput = mAttribs.VolumeBoost().y;
    }
    CgsSound::Utils::Slope lVolumeSlope(lSlopeParams);
    mfVolumeScale = lVolumeSlope.GetValue(lfRelativeVelocityMagnitude, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
}

// ---------------------------------------------------------------------------
// ProcessUpdate  @ 0x826F99C0  (DWARF cpp:306)
//
//   mpDynamicMixIo && SetDMixInput(0, 0)
//   lPassby = GetPassbyData()
//   mVoice.IsPlaying():
//     meLifetime == E_NOT_PLAYED -> E_HAS_PLAYED
//     azimuth = dmix ? (f32)GetDMixOutput(0, 3) * flt_820AA8EC : 0.0
//     pitch   = dmix ? (f32)GetDMixOutput(1, 1) * flt_820AA8F4 : 0.0
//     gain    = mfVolumeScale * GetRWACMixerOutputValue(lPassby.meType, 0) * lPassby.mfVolumeModifier
//     pitch   = mfPitchScale * pitch
//     lPassby.meType == Collision (12):
//         azimuth = 0.0
//         pitch = fmadds(min(mfRelativeVelocityMagnitude, 15) * (1/15), 0.4, 0.8) * pitch
//         (`fsubs ; fsel`: a NaN speed stays NaN)
//     mVoice.SetGain(0, gain, "Send01") ; SetParameter(0, pitch, "~SplicerPlayerVoice::Pitch~")
//     SetParameter(1, azimuth, "~SplicerPlayerVoice::Azimuth~")  (dword_8300832C / _30, CRT
//     0x82C63F10)
//   not playing: meLifetime is E_HAS_PLAYED or E_CULLED -> mpState->Detach()   ; state vt +0x18
// ---------------------------------------------------------------------------
void PassbyEffect::ProcessUpdate()
{
    SetMixerInputValue(0, 0);

    const PassbyStateManager::Passby& lPassby = GetPassbyData();
    if (mVoice.IsPlaying())
    {
        if (meLifetime == E_NOT_PLAYED)
        {
            meLifetime = E_HAS_PLAYED;
        }

        f32 lfAzimuth = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_AZIM);
        f32 lfPitch = GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_PITCH);
        f32 lfGain = GetRWACMixerOutputValue(lPassby.meType, Nicotine::DMixIO::DMX_VOL);
        lfGain = lfGain * mfVolumeScale;
        lfGain = lfGain * lPassby.mfVolumeModifier;
        lfPitch = mfPitchScale * lfPitch;

        if (lPassby.meType == AttribSys::Enums::ePassbyTypes::Collision)
        {
            const f32 KF_MAX_VEL = 15.0f;     // ARTIST 0x820047C4
            const f32 KF_MIN_PITCH = 0.8f;    // ARTIST 0x820054C8
            const f32 KF_MAX_PITCH = 1.2f;    // folded into the range at ARTIST 0x820138AC
            f32 lfVelocityNormalised = rw::math::fpu::Min(lPassby.mfRelativeVelocityMagnitude, KF_MAX_VEL) / KF_MAX_VEL;
            f32 lfPitchMultipler = lfVelocityNormalised * (KF_MAX_PITCH - KF_MIN_PITCH) + KF_MIN_PITCH;
            lfPitch = lfPitchMultipler * lfPitch;
            lfAzimuth = 0.0f;
        }

        mVoice.SetGain(0, lfGain, SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
        mVoice.SetParameter(0, lfPitch, ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
        mVoice.SetParameter(1, lfAzimuth, ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[1]);

        if (KI_SPEW_PASSBY_INFO && mbFirstUpdate && !GetBrnLogicModule()->GetFrameInformation().IsPaused())
        {
            PassbyState* lpState = static_cast<PassbyState*>(GetStateBase());
            mbFirstUpdate = false;
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[" << mfRunningTime << "]" << "[Passby][" << GetInstanceId() << "] " << "\t"
                << "T[" << lpState->GetTimeOutTimer() << "]\t"
                << "Type: " << AttribSys::Enums::ePassbyTypes::gaNames[lPassby.meType] << "\t"
                << "Vol: " << lfGain << "\t"
                << "Pitch: " << mfPitchScale << "\t"
                << "RelVelMag: " << GetRelativeVelocityMag() << "\t"
                << "Boost: " << mbPlayerIsBoosting << "\t"
                << "SampleID: " << muSampleId << "\n";
        }

        if (KB_DRAW_PASSBY_INFO)
        {
            CgsSound::Io::Message<Brn3DEffectControl::DrawSphere> lMessage;
            lMessage.Construct(1, GetStateId(), GetInstanceId(), 0, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
            lMessage.mData.mfHeightOffset = 0.0f;
            lMessage.mData.mfRadius = 2.0f;            // ARTIST 0x82001D9C
            lMessage.mData.mfDurationVisible = 0.5f;   // ARTIST 0x82001DA0
            lMessage.mData.mpDebugString = 0;
            GetBrnLogicModule()->PostMessage(lMessage);
        }
    }
    else if (meLifetime == E_HAS_PLAYED || meLifetime == E_CULLED)
    {
        if (KI_SPEW_PASSBY_INFO_VERBOSE)
        {
            PassbyState* lpState = static_cast<PassbyState*>(GetStateBase());
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[Passby][" << GetInstanceId() << "] " << "\t" << "T[" << lpState->GetTimeOutTimer() << "]\t"
                << "Type[" << AttribSys::Enums::ePassbyTypes::gaNames[lPassby.meType] << "]\t" << "Detach. \n";
        }
        GetStateBase()->Detach();
    }
}

// ---------------------------------------------------------------------------
// Detach  @ 0x826F9F10  (DWARF cpp:526)
//   !BrnEffectObject::Detach() -> false ; mVoice.Stop() ; SetMixerInputValue(1, 0) ; true
// ---------------------------------------------------------------------------
bool PassbyEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
        return false;
    mVoice.Stop();
    SetMixerInputValue(1, 0);
    return true;
}

} // namespace Passby
} // namespace Logic
} // namespace BrnSound
