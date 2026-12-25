#include "GameSource/Sound/Global/BrnFxEffect.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"              // CGS_ASSERT
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"         // CgsSound::Io::Message / MessageHeader
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"        // State -> StateManager walk
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"    // Name::MakeHash
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameSource/Sound/Collision/BrnCollisionStateManager.h" // Notify case 8: the collision splice bank
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // SplicerVoiceSpec parameter names (0x8300832C)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"   // SplicerVoiceSpec send name (0x8300866C)
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#define CGS_ARTIST_BRNSOUNDLOGICMODULE_H_FILE "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModule.h"
// ARTIST's assert path for this unity member (__FILE__ inside BrnSoundUnity).
#define BRN_FXEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnFxEffect.cpp"
// =============================================================================
// BrnSound::Logic::FxEffect - out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnFxEffect.h for the dual-base
// layout rationale, the embedded VoiceWrapper[4] array member, and the X360-32-bit
// -vs-host-64-bit offset note + the un-homed-leaf-member FLAG.
//
// This TU's recon'd function set is exactly two entries:
//   FxEffect()                                     @ 0x826C9288 (leaf constructor)
//   `vector deleting destructor'`adjustor{4}'      @ 0x826C9328 (a thin `this-4`
//        forwarder to FxEffect::`scalar deleting destructor', a SEPARATE un-homed
//        slice; compiler-synthesised, no source body -- see below).
//
// NOTE: class is BrnSound::Logic::FxEffect (X360 mangling
// `BrnSound::Logic::FxEffect::FxEffect`) -- there is NO `Fx` sub-namespace. The
// `Global/` directory is only a filesystem location, not a namespace level.
// =============================================================================

namespace BrnSound
{
namespace Logic
{

CgsSound::Logic::EffectObject* FxEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) FxEffect();
    else
        return new (sTypeInfo.typeName, true) FxEffect();
}

// ARTIST 0x82F2F8BC: {0x30, "FxEffect", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> FxEffect::sTypeInfo(
    48, "FxEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &FxEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* FxEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* FxEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* FxEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}


// ---------------------------------------------------------------------------
// FxEffect::FxEffect  @ 0x826C9288
//
//   stfs 0.0f, 0x20 ; stfs 0.0f, 0x1C           ; leaf f32 = 0.0f (FLAG: un-homed)
//   sth 0,0x10 ; stw 0,0xC ; stw 0,0x34 ; stw 0,8 ; stb 0,0x30 ; sth 0,0x12
//   stw 0,0x28 ; stw 0,0x24                      ; base meDetach/meAttach region = 0
//   stw off_820AE954,4 ; stw off_820B3800,0 ; stw off_820B37CC,4   ; dual-base vptrs
//   do { CgsSound::Logic::VoiceWrapper::VoiceWrapper(this + 0x38 + 0x50*i); } while(--i>=0)
//     ; r29 = 3 -> 4 iterations; 4 sub-objects constructed at +0x38/+0x88/+0xD8/+0x128.
//   stw 0,0x18C ; stb 0,0x190 ; stb 0,0x191      ; leaf words/bytes (FLAG: un-homed)
//   return this
//
// Same shape as the committed sibling ExplosionEffect::ExplosionEffect @ 0x826D5480:
// MSVC's INLINED full-object constructor installs the BrnEffectObject dual-vptr pair
// directly (primary @ this+0, IResourceRequester sub-object @ this+4, the transient
// off_820AE954 @ +4 overwritten by the final off_820B37CC) and inlines the base
// member zero-inits (meAttachState @ +0x24, meDetachState @ +0x28). In reconstructed
// C++ the vptr installs + base zero-inits are produced implicitly by the
// BrnEffectObject base sub-object's own default constructor (reused BY NAME). The raw
// vptr addresses NATURALLY DIFFER from ExplosionEffect's because each leaf class owns
// its own vtable -- what is shared is the dual-base STRUCTURE, not the addresses.
//
// FxEffect's own leaf tail differs from ExplosionEffect's: instead of one embedded
// VoiceWrapper it embeds an ARRAY of 4, constructed in the do/while loop (stride
// 0x50 = 80 bytes, base +0x38), reused BY NAME from the minimal VoiceWrapper home.
//
// FLAG (un-homed leaf members): the additional inlined leaf scalar zero-inits target
// FxEffect's OWN leaf members. Names/types are un-homed (no DWARF, no LegacySrc
// source). They are DECLARATION-ONLY (see header FLAG) and are NOT fabricated as
// named fields and NOT raw-offset-hacked here.
// ---------------------------------------------------------------------------
FxEffect::FxEffect()
    : BrnEffectObject()   // installs the base vptrs + zero-inits the base members (BY NAME)
    , mVoiceWrappers()    // tail do/while `bl CgsSound::Logic::VoiceWrapper::VoiceWrapper`
                          // x4 at this+0x38, +0x88, +0xD8, +0x128 (stride 0x50)
    , mpGlobalStateManager(0)   // ARTIST 0x826C9310 `stw r30, 0x18C(r31)`; the DataPoint<bool> bytes follow
{
    // The remaining inlined leaf scalar zero-inits target un-homed leaf members
    // (DECLARATION-ONLY; see header FLAG). NOT fabricated here.
}

// ---------------------------------------------------------------------------
// ~FxEffect  (the leaf destructor the deleting-destructor thunks forward to).
// Its full member-teardown slice is DEFERRED; this out-of-line anchor forwards to
// the inherited BrnEffectObject base destructor chain (which tears down the embedded
// mVoiceWrappers[] array + the base members BY NAME). No fabricated teardown added.
// It exists so the class has a defined key function (the vtable emission point).
// ---------------------------------------------------------------------------
FxEffect::~FxEffect()
{
}

// ---------------------------------------------------------------------------
// `vector deleting destructor'`adjustor{4}'  @ 0x826C9328
//
//   0x826C9328  addi  r3, r3, -4
//   0x826C932C  b     BrnSound::Logic::FxEffect::`scalar deleting destructor'
//
// The compiler-synthesised multiple-inheritance adjustor thunk. A delete through an
// IResourceRequester* enters here on the IResourceRequester sub-object (which lives
// at this+4), recovers the primary FxEffect `this` (this - 4), then tail-calls the
// real (scalar) deleting destructor. The MI layout comes from the DWARF-confirmed
// base graph (FxEffect : BrnEffectObject; BrnEffectObject : EffectObject,
// IResourceRequester -> IResourceRequester sub-object vptr @ this+4). Per project
// convention this pure `this-4` MI-adjustor-then-tailcall is a compiler-synthesised
// artifact -- the host toolchain regenerates the equivalent thunk automatically from
// `virtual ~FxEffect()` plus the inheritance graph. No source body is emitted.
// (Same precedent as the committed BrnEffectObject.cpp adjustor{4} @ 0x826967E0.)
// ---------------------------------------------------------------------------

// =============================================================================
// THE FX-STING LANE -- Attach / Detach / ProcessUpdate / Notify.
// FxEffect is registered with ObjectID 0x30, so it resolves as Global state /
// effect id ((0x30 >> 4) & 0x7F) == 3 -- exactly where SoundLogicModule's
// ProcessGameActionQueue posts sound message 4 (E_SOUNDMESSAGE_FXMESSAGE) for
// game actions 40 (quit event -> type 7), 56 (stunt jump -> type 4) and 58
// (stunt smash -> type 2 / stunt -> type 3). Notify @0x826F7248 had NO BODY, so
// every one of those landed on the base EffectObject::Notify no-op: the stunt,
// stunt-jump, smash and quit-event stings were silent.
// =============================================================================

// ---------------------------------------------------------------------------
// FxEffect::Attach()  @ 0x8269E158
//
//   *(a1 + 14) += 1 ; *(a1 + 36) = 0            ; base attach (inlined)
//   for ( i = 0; i < 4; ++i ) {
//       *(a1 + 388 + i) = 0;                    ; mau8MixerOutputs[i] = 0
//       *(f32*)(a1 + 372 + 4*i) = 1.0;          ; mafVolumes[i] = 1.0
//   }
//   mpGlobalStateManager = *(*(a1 + 8) + 36);   ; mpState->mpStateManager
//   assert( mpGlobalStateManager );                              ; cpp:213
//   *(a1 + 400) = 0;                            ; the UpdateParams cooldown word
//   return 1;
// ---------------------------------------------------------------------------
bool FxEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    for (s32 liVoice = 0; liVoice < KI_NUM_VOICES; ++liVoice)
    {
        mau8MixerOutputs[liVoice] = 0;
        mafVolumes[liVoice]       = 1.0f;
    }

    // No null test of the state: ARTIST reads it straight through (0x8269E1B0/B4).
    mpGlobalStateManager = static_cast<GlobalStateManager*>(GetStateBase()->GetStateManager());
    CGS_ASSERT_AT(mpGlobalStateManager != 0, "mpGlobalStateManager", BRN_FXEFFECT_CPP_FILE, 213);

    miFrameCountBeforeRetrigger = 0;
    return true;
}

// ---------------------------------------------------------------------------
// FxEffect::Detach()  @ 0x826F71D8
//
//   if ( !BrnSound::Logic::BrnEffectObject::Detach(a1) ) return 0;
//   4x VoiceWrapper::Release(a1 + 52 + 80*i);     ; mVoiceWrappers
//   return 1;
// ---------------------------------------------------------------------------
bool FxEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
        return false;

    for (s32 liVoice = 0; liVoice < KI_NUM_VOICES; ++liVoice)
        mVoiceWrappers[liVoice].Release();
    return true;
}

// ---------------------------------------------------------------------------
// FxEffect::ProcessUpdate()  @ 0x826E74F8
//
//   for ( i = 0; i < 4; ++i ) {
//       mVoiceWrappers[i].Update();
//       if ( state == FINISHED || state == IDLE ) continue;
//       gain = mpDynamicMixIo ? GetDMixOutput(mau8MixerOutputs[i], 0) / 32767 : 0.0;
//       if ( live voice ) {
//           Voice::SetGain(0, mafVolumes[i] * gain, &<send name>);
//           Voice::SetParameter(0, 1.0, &<~SplicerPlayerVoice::Pitch~>);
//       }
//   }
// ---------------------------------------------------------------------------
void FxEffect::ProcessUpdate()
{
    // ARTIST 0x826E7540..0x826E760C (DWARF liCount :168, lfVolume :177): the alive test is VoiceWrapper::IsAlive
    // (`cmpwi 7 ; beq ; cmpwi 0 ; li 1 ; bne` materialised, 0x826E754C..0x826E7568), the mixer output is the RWAC
    // form (scaled by 1/32767 = 0x820AA8F8 in the dmix-present arm), and SetGain / SetParameter each test the voice
    // object themselves (0x826E75B0 / 0x826E75D8). The names are SplicerVoiceSpec's send name (0x8300866C) and
    // SplicerVoiceSpec's pitch parameter name (0x8300832C).
    for (s32 liCount = 0; liCount < KI_NUM_VOICES; ++liCount)
    {
        mVoiceWrappers[liCount].Update();

        if (mVoiceWrappers[liCount].IsAlive())
        {
            const f32 lfVolume = GetRWACMixerOutputValue(mau8MixerOutputs[liCount], Nicotine::DMixIO::DMX_VOL);
            mVoiceWrappers[liCount].SetGain(0, lfVolume * mafVolumes[liCount], SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
            mVoiceWrappers[liCount].SetParameter(
                0, 1.0f, ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
        }
    }
}

// ARTIST 0x826F7248 (DWARF BrnFxEffect.cpp:262; the cases in ARTIST's order). Plays the sample of an FX message on the last
// free voice wrapper. E_STUNT_JUMP has no case: the jump sting game action 56 posts plays nothing through this effect.
// Nothing in ARTIST posts E_WINDOW_SMASH: glass reaches the sound through CollisionStateManager::UpdateGlass (0x826D4850).
void FxEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(lpMessageHeader, "lpMessageHeader", BRN_FXEFFECT_CPP_FILE, 268);
    CGS_ASSERT_AT(lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_FXMESSAGE,
                  "lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_FXMESSAGE", BRN_FXEFFECT_CPP_FILE, 269);

    const CgsSound::Io::Message<FxMessage>* lpMessage =
        static_cast<const CgsSound::Io::Message<FxMessage>*>(lpMessageHeader);

    s32 liIndexToUse = -1;
    for (s32 liCount = 0; liCount < KI_NUM_VOICES; ++liCount)
    {
        if (!mVoiceWrappers[liCount].IsAlive())
        {
            liIndexToUse = liCount;
        }
    }

    if (liIndexToUse == -1)
    {
        return;
    }

    SampleTag lTag;
    lTag.Construct();
    bool lbSampleFound = true;
    const CgsSound::Logic::Content* lpContent = 0;

    switch (lpMessage->mData.meType)
    {
    case FxMessage::E_WINDOW_SMASH:
    {
        const CgsSound::Io::Message<FxMessage_WindowSmash>* lpWindowSmashMessage =
            static_cast<const CgsSound::Io::Message<FxMessage_WindowSmash>*>(lpMessageHeader);
        const BrnPhysics::Deformation::GlassSmashOrCrackEvent& lEvent = lpWindowSmashMessage->mData.mEvent;
        static u32 gsRoundRobin = 0;
        if (lEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_CRACKED)
        {
            lbSampleFound = GetSampleTag(2, 2, gsRoundRobin++, lTag);
        }
        else if (lEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_SMASHED)
        {
            lbSampleFound = GetSampleTag(2, 0, gsRoundRobin++, lTag);
        }
        lpContent = &mpGlobalStateManager->GetFxSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_STUNT_SMASH:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(4, 0, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetPresentationSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_CRASH_IN_WATER:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(1, 5, gsRoundRobin++, lTag);
        Collision::CollisionStateManager* lpCollisionStateManager =
            static_cast<Collision::CollisionStateManager*>(GetLogicModule()->GetEnvironment().GetStateManager(5));
        lpContent = &lpCollisionStateManager->GetSplicerBank(Collision::E_COLLISION_SPLICE_BANK_COLLISION);
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_STUNT_STUNT:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(4, 1, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetPresentationSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_CAMERA_CUT:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(4, 2, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetPresentationSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_QUIT_EVENT:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(4, 8, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetPresentationSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_ONLINE_RIVAL_SWEEP:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(4, 23, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetPresentationSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_RESET_ON_TRACK:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(2, 3, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetFxSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    case FxMessage::E_CAMERA_PHOTO:
    {
        static u32 gsRoundRobin = 0;
        lbSampleFound = GetSampleTag(2, 6, gsRoundRobin++, lTag);
        lpContent = &mpGlobalStateManager->GetFxSpliceBank();
        mau8MixerOutputs[liIndexToUse] = 3;
        break;
    }

    default:
        lbSampleFound = false;
        break;
    }

    if (lbSampleFound)
    {
        CGS_ASSERT_AT(liIndexToUse >= 0, "liIndexToUse >= 0", BRN_FXEFFECT_CPP_FILE, 483);
        CGS_ASSERT_AT(liIndexToUse < KI_NUM_VOICES, "liIndexToUse < KI_NUMBER_OF_FX_VOICES", BRN_FXEFFECT_CPP_FILE, 484);

        CgsSound::Logic::VoiceWrapper::CreateParams lParams;
        lParams.mpLogicModule    = GetLogicModule();
        lParams.mFactoryName     = CgsSound::Playback::SplicerFactory::SK_NAME.GetValue();
        lParams.mVoiceSpecName   = CgsSound::Playback::Name("SplicerVoiceSpec").GetValue();
        lParams.mSlotName        = CgsSound::Playback::Name("~SplicerPlayerVoice::Slot~").GetValue();
        lParams.mpContent        = lpContent;
        lParams.mContentSpecName = 0;
        lParams.mSendName        = CgsSound::Playback::Name("Send01").GetValue();
        lParams.miSendIndex      = 0;
        lParams.mSubMixVoiceID   = 1;
        mVoiceWrappers[liIndexToUse].Create(lParams);
        mVoiceWrappers[liIndexToUse].Play(lTag.miSampleIndex);
        mafVolumes[liIndexToUse] = lTag.mfVolume;
    }
}

// ---------------------------------------------------------------------------
// FxEffect::UpdateParams  @ 0x826BC338   (vtable 0x820B37CC slot +0x18)
//
// BASE POINTER: this == primary + 4. Slot 0 of table 0x820B37CC is
// FxEffect::`vector deleting destructor'`adjustor{4}' @0x826C9328 (`addi r3,r3,-4`), and
// 0x826BC348 `lwz r30, 0x28(r31)` == primary +0x2C == mpLogicModule.
//
// The f32 parameter is UNUSED -- there is not one floating-point instruction in
// 0x826BC338..0x826BC4DC.
//
//   826BC348  lwz r30, 0x28(r31)      ; mpLogicModule
//   826BC34C  lwz r11, 0x4C94(r30)    ; + the "mpBrnLogicInputBuffer" assert
//   826BC378  bl 0x82694D30           ; RootInputBuffer::GetVehicleInterface() const
//   826BC380/8C/94                    ; --miFrameCountBeforeRetrigger
//   826BC388/90/98                    ; CgsSound::Utils::IntClamp(v, 0, 256)
//   826BC3A0..3F0                     ; RCEntityActiveRaceCarOutputInterface::
//                                     ;   IsPlayerCarActive() inlined
//   826BC3FC                          ; GetPlayerActiveRaceCarIndex() inlined + its assert
//   826BC420  bl 0x823A7BC8           ; HasCrashedIntoWater(EActiveRaceCarIndex)
//   826BC42C/30                       ; DataPoint<bool>::Update -- previous = current
//   826BC440 / 826BC4D4               ; ...then current = true / false
//   826BC444..68                      ; (previous != current) && (current == true)
//   826BC46C                          ; if (miFrameCountBeforeRetrigger != 0) return
//   826BC49C  stw 0x78 (120)          ; miFrameCountBeforeRetrigger = 120
//   826BC4A0..C0                      ; the stack Message: id 4, dest 0xFFFF x3, data 8
//   826BC494/C4/C8                    ; an indirect call through the vptr, slot +0x24 ==
//                                     ;   FxEffect::Notify @0x826F7248
//
// [FLAG] KI_MAX_RETRIGGER_FRAMES / KI_RETRIGGER_FRAMES: the NAMES are ours. Both are `li`
// immediates (0x826BC388, 0x826BC49C), not .rdata, so there is nothing for findinit.py to
// find and no DWARF constant exists in BrnFxEffect.h besides KI_NUMBER_OF_FX_VOICES.
// ---------------------------------------------------------------------------
void FxEffect::UpdateParams(f32 /*af32DeltaTime*/)
{
    const s32 KI_MAX_RETRIGGER_FRAMES = 256;   // 826BC388  li r5, 0x100
    const s32 KI_RETRIGGER_FRAMES     = 120;   // 826BC49C  li r9, 0x78

    // 826BC348..826BC37C. DWARF BrnFxEffect.cpp:115 `const RootInputBuffer::VehicleInterface& lVehicleInterface`: one
    // GetBrnLogicModule(), one GetBrnInputStructure() (its own mpBrnLogicInputBuffer assert, BrnSoundLogicModule.h:432,
    // is the only one in ARTIST) and one GetVehicleInterface().
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface& lVehicleInterface =
        static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)->GetBrnInputStructure()->GetVehicleInterface();

    // 826BC380 / 826BC38C / 826BC394 then 826BC388 / 826BC390 / 826BC398 / 826BC39C
    --miFrameCountBeforeRetrigger;
    miFrameCountBeforeRetrigger = CgsSound::Utils::IntClamp(
        miFrameCountBeforeRetrigger, 0, KI_MAX_RETRIGGER_FRAMES);

    // 826BC3A0..826BC3F0
    if (!lVehicleInterface.IsPlayerCarActive())
        return;

    // ARTIST 0x826BC424..0x826BC440 and 0x826BC4D4 rotate the history on both arms.
    const EActiveRaceCarIndex luiActiveIndex = lVehicleInterface.GetPlayerActiveRaceCarIndex();
    if (lVehicleInterface.HasCrashedIntoWater(luiActiveIndex))
    {
        mbHasCrashedIntoWater = true;
        if (mbHasCrashedIntoWater.HasChangedTo(true) && miFrameCountBeforeRetrigger == 0)
        {
            miFrameCountBeforeRetrigger = KI_RETRIGGER_FRAMES;

            // ARTIST 0x826BC484..0x826BC4C8 builds the message and dispatches virtual Notify.
            CgsSound::Io::Message<FxMessage> lMessage;
            lMessage.Construct(BrnSound::E_SOUNDMESSAGE_FXMESSAGE);
            lMessage.mData.meType = FxMessage::E_CRASH_IN_WATER;
            Notify(&lMessage);
        }
    }
    else
        mbHasCrashedIntoWater = false;
}

} // namespace Logic
} // namespace BrnSound

#undef BRN_FXEFFECT_CPP_FILE
