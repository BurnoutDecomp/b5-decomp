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

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"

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

namespace
{
// BrnPassbyEffect.cpp:30 / :31 (DWARF `extern float32_t`): the relative-speed range the pitch
// and volume slopes map onto their curves. KF_MIN_CAR_SPEED is the .bss word 0x82FFB940 (read
// at 0x826D51C4 and written by nothing -- 0.0); KF_MAX_CAR_SPEED is the .data word 0x82F2CF08
// (0x42A00000, read at 0x826D51D0 only).
const f32 KF_MIN_CAR_SPEED = 0.0f;
const f32 KF_MAX_CAR_SPEED = 80.0f;

// BrnPassbyEffect.cpp:33 (DWARF `extern int32_t[19]`): the ducking level Attach sends on mixer
// input 1, per ePassbyTypes -- the .data words at 0x82F2CF20..0x82F2CF68.
const s32 KAI_PASSBY_DUCKING_ARRAY[AttribSys::Enums::ePassbyTypes::MaxPassbyTypes] =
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

// The mixer-output scales ProcessUpdate applies inline (0x826F9A7C / 0x826F9ABC): the azimuth
// in degrees (flt_820AA8EC, 0x3BB400B4) and the Q12 pitch multiplier (flt_820AA8F4, 0x39800000).
const f32 KF_MIXER_AZIMUTH_TO_DEGREES = 0.0054932479f;
const f32 KF_MIXER_Q12_TO_PITCH = 0.000244140625f;

// ProcessUpdate's collision-pass-by pitch bend (0x826F9B08..0x826F9B40): the record's
// relative speed clamped to flt_820047C4 (15.0), times flt_820AA540 (0x3D888889, 1/15), then
// `fmadds` with flt_820138AC (0x3ECCCCCE -- one ulp above 0.4f) and flt_820054C8 (0.8).
const f32 KF_COLLISION_SPEED_MAX = 15.0f;
const f32 KF_COLLISION_SPEED_SCALE = 0.06666667f;
const f32 KF_COLLISION_PITCH_RANGE = 0.40000003576278687f;
const f32 KF_COLLISION_PITCH_MIN = 0.8f;

// [DIAG] NOT IN THE X360 BINARY -- BRN_PASSBY_SOUND_DIAG (any value but "0"), the same switch
// the manager's prepare witnesses use. Every line is capped by its caller.
} // namespace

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
            GetLogicModule(), GetLogicModule()->GetUniqueId(),
            static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue()),
            static_cast<u32>(CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec")));
        // fall through
    case E_PREPARE_STATE_CONNECT_VOICE:
    {
        mePrepareState = E_PREPARE_STATE_CONNECT_VOICE;
        if (!mVoice.IsReady())
            return false;

        PassbyState* lpPassbyState = static_cast<PassbyState*>(GetStateBase());
        CGS_ASSERT_AT(lpPassbyState != 0, "lpPassbyState", BRN_PASSBYEFFECT_CPP_FILE, 190);
        PassbyStateManager* lpStateManager =
            static_cast<PassbyStateManager*>(lpPassbyState->GetStateManager());
        CGS_ASSERT_AT(lpStateManager != 0, "lpStateManager", BRN_PASSBYEFFECT_CPP_FILE, 193);

        mVoice.Attach(static_cast<s32>(CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~")),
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
    CgsSound::Logic::EffectBase::Attach();
    const PassbyStateManager::Passby& lrPassby = GetPassbyData();
    CGS_ASSERT_AT(lrPassby.meType >= 0 && lrPassby.meType < AttribSys::Enums::ePassbyTypes::PassbyBoostOffset,
               "lPassby.meType >= 0 && lPassby.meType < AttribSys::Enums::ePassbyTypes::PassbyBoostOffset", BRN_PASSBYEFFECT_CPP_FILE, 441);

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    mAttribs.ChangeWithDefault(
        lpModule->GetGlobalData().mPassbyBins(static_cast<u32>(lrPassby.meType)));

    const CgsSound::Logic::Cgs3dEffectControl* lpControl = lrPassby.mp3dControl;
    if (lpControl != 0 &&
        lpControl->GetAttachState() == CgsSound::Logic::EffectBase::E_ATTACH_STATE_FINISHED)
    {
        mu16AttachCount = lpControl->GetAttachCount();
    }

    if (!UpdatePosition())
    {
        meLifetime = E_CULLED;
        return true;
    }
    mpPassby3DControl->AttachEmitterPosition(&mPosition);

    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpVehicles =
        lpModule->GetBrnInputStructure()->GetVehicleInterface();
    if (lpVehicles->IsPlayerCarActive())
        mbPlayerIsBoosting =
            lpVehicles->GetBoostOutputInfoN(lpVehicles->GetPlayerActiveRaceCarIndex())->mbIsBoosting;
    else
        mbPlayerIsBoosting = false;
    mbPlayerIsBoosting = lrPassby.mbSuppressBoostBys ? false : mbPlayerIsBoosting;

    muSampleId = ChooseSampleId(lrPassby, mbPlayerIsBoosting);
    mVoice.Play(static_cast<s32>(muSampleId));
    // ARTIST loads the shared default send name (dword_8300866C, K_DefaultSendName, DWARF
    // CgsSubmixVoice.h:6) at 0x826D541C instead of hashing "Send01" here.
    const u32 luSend01 = static_cast<u32>(CgsSound::Playback::K_DefaultSendName.GetValue());
    mVoice.SetGain(0, 0.0f, &luSend01);

    meLifetime = E_NOT_PLAYED;
    mfPitchScale = 1.0f;
    mfVolumeScale = 1.0f;
    SetMixerInputValue(0, 0x7FFF);
    SetMixerInputValue(1, KAI_PASSBY_DUCKING_ARRAY[lrPassby.meType]);
    mbFirstUpdate = true;

    // [DIAG] NOT IN THE X360 BINARY (BRN_PASSBY_SOUND_DIAG): what the voice was started with.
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
u32 PassbyEffect::ChooseSampleId(const PassbyStateManager::Passby& /*arPassby*/, bool abPlayerIsBoosting)
{
    const u32 luFirst = static_cast<u32>(abPlayerIsBoosting ? mAttribs.mFirstBoostPassBy() : mAttribs.mFirstPassBy());
    const u32 luLast = static_cast<u32>(abPlayerIsBoosting ? mAttribs.mLastBoostPassBy() : mAttribs.mLastPassBy());
    const u32 luCount = luLast - luFirst + 1u;
    const u32 luFirst16 = static_cast<u16>(luFirst);
    if (luCount == 0)
        return luFirst16;
    const u32 luSample = smuSampleIndex % luCount + luFirst16;
    ++smuSampleIndex;
    return luSample;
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
    const CgsSound::Logic::MicrophoneSystem::Microphone* lpListener =
        GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
            CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER, CgsSound::Logic::MicrophoneSystem::E_PLAYER_1);
    const Vector3& lrListenerVelocity = lpListener->GetVelocity();
    const Vector3 lControlPosition = mpPassby3DControl->GetEmitterPosition().GetCurrent();
    const f32 lfInverseTimeStep = 1.0f / mfDeltaTime;

    const f32 lfX = (mPosition.mV.x - lControlPosition.mV.x) * lfInverseTimeStep - lrListenerVelocity.mV.x;
    const f32 lfY = (mPosition.mV.y - lControlPosition.mV.y) * lfInverseTimeStep - lrListenerVelocity.mV.y;
    const f32 lfZ = (mPosition.mV.z - lControlPosition.mV.z) * lfInverseTimeStep - lrListenerVelocity.mV.z;
    const f32 lfSquared = lfX * lfX + lfY * lfY + lfZ * lfZ;
    return lfSquared == 0.0f ? 0.0f : std::sqrt(lfSquared);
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
void PassbyEffect::UpdateParams(f32 /*afDeltaTime*/)
{
    if (!UpdatePosition())
        return;

    const f32 lfRelativeVelocity = GetRelativeVelocityMag();
    if (lfRelativeVelocity < mAttribs.VelocityThreshold_Min() && meLifetime != E_CULLED && mVoice.IsPlaying())
    {
        const u32 luSend01 = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));
        mVoice.SetGain(0, 0.0f, &luSend01);
        meLifetime = E_CULLED;
        if (KI_SPEW_PASSBY_INFO_VERBOSE
            && !static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetFrameInformation().IsPaused())
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[Passby][" << ((GetId() >> 11) & 0x1F) << "]\tT["
                << static_cast<PassbyState*>(GetStateBase())->GetTimeOutTimer()
                << "]\tCulled with a velocity of " << lfRelativeVelocity << "\n";
        }
    }

    const Attrib::Gen::passbybin::RwVector2& lrPitchCurve =
        mbPlayerIsBoosting ? mAttribs.PitchCurveBoost() : mAttribs.PitchCurveNormal();
    CgsSound::Utils::SlopeParams lParams(KF_MIN_CAR_SPEED, KF_MAX_CAR_SPEED, lrPitchCurve.x, lrPitchCurve.y);
    mfPitchScale = CgsSound::Utils::Slope(lParams).GetValue(
        lfRelativeVelocity, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);

    const Attrib::Gen::passbybin::RwVector2& lrVolumeCurve =
        mbPlayerIsBoosting ? mAttribs.VolumeBoost() : mAttribs.VolumeNormal();
    lParams.mfMinOutput = lrVolumeCurve.x;
    lParams.mfMaxOutput = lrVolumeCurve.y;
    mfVolumeScale = CgsSound::Utils::Slope(lParams).GetValue(
        lfRelativeVelocity, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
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
    if (GetDMixIOPtr())
        GetDMixIOPtr()->SetDMixInput(0, 0);
    const PassbyStateManager::Passby& lrPassby = GetPassbyData();

    if (mVoice.IsPlaying())
    {
        if (meLifetime == E_NOT_PLAYED)
            meLifetime = E_HAS_PLAYED;

        f32 lfAzimuth = 0.0f;
        if (GetDMixIOPtr())
            lfAzimuth = static_cast<f32>(GetDMixIOPtr()->GetDMixOutput(0, 3)) * KF_MIXER_AZIMUTH_TO_DEGREES;
        f32 lfPitch = 0.0f;
        if (GetDMixIOPtr())
            lfPitch = static_cast<f32>(GetDMixIOPtr()->GetDMixOutput(1, 1)) * KF_MIXER_Q12_TO_PITCH;

        const f32 lfGain = mfVolumeScale * GetRWACMixerOutputValue(lrPassby.meType, Nicotine::DMixIO::DMX_VOL) * lrPassby.mfVolumeModifier;
        lfPitch = mfPitchScale * lfPitch;
        if (lrPassby.meType == AttribSys::Enums::ePassbyTypes::Collision)
        {
            lfAzimuth = 0.0f;
            const f32 lfSpeed = (lrPassby.mfRelativeVelocityMagnitude - KF_COLLISION_SPEED_MAX >= 0.0f)
                                    ? KF_COLLISION_SPEED_MAX
                                    : lrPassby.mfRelativeVelocityMagnitude;
            const f32 lfScaledSpeed = lfSpeed * KF_COLLISION_SPEED_SCALE;
            const f32 lfCollisionPitch = lfScaledSpeed * KF_COLLISION_PITCH_RANGE + KF_COLLISION_PITCH_MIN;
            lfPitch = lfCollisionPitch * lfPitch;
        }

        const u32 luSend01 = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));
        const u32 luPitch = static_cast<u32>(CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Pitch~"));
        const u32 luAzimuth = static_cast<u32>(CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Azimuth~"));
        mVoice.SetGain(0, lfGain, &luSend01);
        mVoice.SetParameter(0, lfPitch, &luPitch);
        mVoice.SetParameter(1, lfAzimuth, &luAzimuth);

        if (KI_SPEW_PASSBY_INFO && mbFirstUpdate
            && !static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetFrameInformation().IsPaused())
        {
            mbFirstUpdate = false;
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[" << mfRunningTime << "][Passby][" << ((GetId() >> 11) & 0x1F) << "] \tT["
                << static_cast<PassbyState*>(GetStateBase())->GetTimeOutTimer() << "]\tType: "
                << AttribSys::Enums::ePassbyTypes::gaNames[lrPassby.meType]
                << "\tVol: " << lfGain << "\tPitch: " << mfPitchScale
                << "\tRelVelMag: " << GetRelativeVelocityMag() << "\tBoost: " << mbPlayerIsBoosting
                << "\tSampleID: " << muSampleId << "\n";
        }

        if (KB_DRAW_PASSBY_INFO)
        {
            Brn3DEffectControl::DrawSphere lSphere;
            lSphere.mfHeightOffset = 0.0f;
            lSphere.mfRadius = 2.0f;
            lSphere.mfDurationVisible = 0.5f;
            lSphere.mpDebugString = 0;
            CgsSound::Io::Message<Brn3DEffectControl::DrawSphere> lMessage;
            lMessage.Construct(1, static_cast<u16>((GetId() >> 16) & 0xFF),
                static_cast<u16>((GetId() >> 11) & 0x1F), 0,
                CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
            lMessage.mData = lSphere;
            GetLogicModule()->PostMessage(lMessage);
        }

        // [DIAG] NOT IN THE X360 BINARY (BRN_PASSBY_SOUND_DIAG): what a playing pass-by sends.
        return;
    }

    if (meLifetime == E_HAS_PLAYED || meLifetime == E_CULLED)
    {
        if (KI_SPEW_PASSBY_INFO_VERBOSE)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "[Passby][" << ((GetId() >> 11) & 0x1F) << "] \tT["
                << static_cast<PassbyState*>(GetStateBase())->GetTimeOutTimer() << "]\tType["
                << AttribSys::Enums::ePassbyTypes::gaNames[lrPassby.meType] << "]\tDetach. \n";
        }
        // [DIAG] NOT IN THE X360 BINARY (BRN_PASSBY_SOUND_DIAG): the voice ended; the state lets go.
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
