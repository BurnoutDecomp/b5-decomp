#include "GameSource/Sound/Global/BrnFxEffect.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"              // CGS_ASSERT
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"         // CgsSound::Io::Message / MessageHeader
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"        // State -> StateManager walk
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"    // Name::MakeHash
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameSource/Sound/Collision/BrnCollisionStateManager.h" // Notify case 8: the collision splice bank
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

namespace
{
    // [DIAG] NOT IN THE X360 BINARY -- witness budget.
    u32 guFxDiagMessages = 0;

    // The X360 keeps ONE round-robin counter per FxType in .data
    // (dword_8300C784 .. dword_8300C7A4, post-incremented at each use) and hands
    // it to GetSampleTag as the selection value. Same lifetime (module globals),
    // same post-increment.
    u32 guFxSelectWindowSmash     = 0;  // dword_8300C7A4
    u32 guFxSelectCameraCut       = 0;  // dword_8300C794
    u32 guFxSelectStuntSmash      = 0;  // dword_8300C7A0
    u32 guFxSelectStuntStunt      = 0;  // dword_8300C798
    u32 guFxSelectResetOnTrack    = 0;  // dword_8300C788
    u32 guFxSelectCameraPhoto     = 0;  // dword_8300C784
    u32 guFxSelectQuitEvent       = 0;  // dword_8300C790
    u32 guFxSelectCrashInWater    = 0;  // dword_8300C79C
    u32 guFxSelectOnlineRivalSweep = 0; // dword_8300C78C
}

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
    const u32 luSendName = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());   // ARTIST dword_8300866C, 0x826E75B8
    const u32 luSplicerPitchName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Pitch~"));

    for (s32 liVoice = 0; liVoice < KI_NUM_VOICES; ++liVoice)
    {
        CgsSound::Logic::VoiceWrapper& lrVoice = mVoiceWrappers[liVoice];
        lrVoice.Update();

        const s32 liState = lrVoice.GetState();
        if (liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED ||
            liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE)
            continue;

        const f32 lfGain = GetMixerOutputValue(mau8MixerOutputs[liVoice],
                                               Nicotine::DMixIO::DMX_VOL) / 32767.0f;
        if (lrVoice.HasLiveVoice())
        {
            lrVoice.SetGain(0, mafVolumes[liVoice] * lfGain, &luSendName);
            lrVoice.SetParameter(0, 1.0f, &luSplicerPitchName);
        }
    }
}

// ---------------------------------------------------------------------------
// FxEffect::FindFreeVoice()  -- the four-slot scan the X360 inlines at the head
// of Notify @0x826F7248 (`v6[31] / v6[51] / v6[71] / v6[91]`, i.e. each
// wrapper's meUpdateStage). Like HUDEffect::PlaySound it keeps the LAST free
// slot rather than breaking out.
// ---------------------------------------------------------------------------
s32 FxEffect::FindFreeVoice() const
{
    s32 liSlot = -1;
    for (s32 liVoice = 0; liVoice < KI_NUM_VOICES; ++liVoice)
    {
        const s32 liState = mVoiceWrappers[liVoice].GetState();
        if (liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED ||
            liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE)
            liSlot = liVoice;
    }
    return liSlot;
}

// ---------------------------------------------------------------------------
// FxEffect::Notify(const MessageHeader*)  @ 0x826F7248
//
//   assert( lpMessageHeader );                                       ; cpp:268
//   assert( GetEventId() == E_SOUNDMESSAGE_FXMESSAGE );               ; cpp:269
//   liSlot = <the four-slot free scan>;  if ( liSlot == -1 ) return;
//   lTag = { 0.0f, 0 };
//   switch ( message.meType ) {
//     case 0 E_WINDOW_SMASH:      tag 2, index by the glass event's meNewState
//                                 (see NOTE; no producer in ARTIST), bank = FX
//     case 1 E_CAMERA_CUT:        GetSampleTag(4,  2, sel),  bank = PRESENTATION
//     case 2 E_STUNT_SMASH:       GetSampleTag(4,  0, sel),  bank = PRESENTATION
//     case 3 E_STUNT_STUNT:       GetSampleTag(4,  1, sel),  bank = PRESENTATION
//     case 5 E_RESET_ON_TRACK:    GetSampleTag(2,  3, sel),  bank = FX
//     case 6 E_CAMERA_PHOTO:      GetSampleTag(2,  6, sel),  bank = FX
//     case 7 E_QUIT_EVENT:        GetSampleTag(4,  8, sel),  bank = PRESENTATION
//     case 8 E_CRASH_IN_WATER:    GetSampleTag(1,  5, sel),  bank = the COLLISION
//                                 state manager's own splice bank:
//                                 GetEnvironment().GetStateManager(5)
//                                   ->GetSplicerBank(E_COLLISION_SPLICE_BANK_COLLISION)
//     case 9 E_ONLINE_RIVAL_SWEEP:GetSampleTag(4, 23, sel),  bank = PRESENTATION
//     default (4 E_STUNT_JUMP):   result = 0 -> play nothing
//   }
//   every handled case also stamps mau8MixerOutputs[liSlot] = 3.
//   if ( resolved ) {
//       assert( liIndexToUse >= 0 ); assert( liIndexToUse < KI_NUMBER_OF_FX_VOICES );
//       mVoiceWrappers[liSlot].Create({ module, ~SplicerFactory::SK_NAME~,
//            SplicerVoiceSpec, <bank>, 0, ~SplicerPlayerVoice::Slot~, Send01,
//            submix 1, sendIndex 0 });
//       mVoiceWrappers[liSlot].Play(lTag.miSampleIndex);   ; inlined Play
//       mafVolumes[liSlot] = lTag.mfVolume;
//   }
//
// ⚠ NOTE ON case 4 (E_STUNT_JUMP): the X360 switch has NO case 4 arm -- the jump
// table's "default" covers it and sets result = 0, i.e. the stunt-jump FX message
// game action 56 posts plays NOTHING through this effect. That is the console's
// own behaviour, reproduced, not an omission here.
//
// NOTE (case 0, E_WINDOW_SMASH) -- a REAL FIELD of a LARGER record, and dead code on the
// console (corrected 2026-09-24; the old FLAG called the read "out-of-record"):
//   0x826F73E0  lwz r11, 0xC8(r27)      ; == 1 -> GetSampleTag(2, 2, dword_8300C7A4++)
//   0x826F73E4..0x826F73FC              ; == 2 -> GetSampleTag(2, 0, dword_8300C7A4++); else none
// Type 0 does not travel in the 0x14-byte record the OTHER FxMessage_* types use. The DWARF
// names this arm's locals `const Message<FxMessage_WindowSmash>* lpWindowSmashMessage`
// (BrnFxEffect.cpp:296) and `const GlassSmashOrCrackEvent& lEvent` (:299): the payload embeds
// a BrnPhysics::Deformation::GlassSmashOrCrackEvent, 16-byte aligned at message +0x20, and
// +0xC8 is its meNewState (+0xA8). The X360 event layout is pinned by the glass collision
// builder sub_826BE398: +0xA0 mVehicleEntityId, +0xA4 meGlassPart, +0xA8 meNewState (asserted
// "lEvent.meNewState < BrnPhysics::Deformation::NUM_GLASS_STATES", BrnCollisionStateManager.cpp
// :1525), +0xB0 mbDontPlaySmashEffect. So E_GLASS_STATE_CRACKED (1) -> tag 2 and
// E_GLASS_STATE_SMASHED (2) -> tag 0 (DWARF EGlassState: INTACT 0 / CRACKED 1 / SMASHED 2).
// THE PRODUCER IS MISSING ON THE CONSOLE TOO: the sound unity TU emits all of its
// AddEvent<Message<T>> instantiations in one block (0x826DDF28..0x826DFCD8: 36 named -- FX
// types 1/2/3/4/5/6/7 only -- plus three unnamed ones whose record sizes are 0x18 / 0x14 /
// 0x14, none large enough to carry a glass event); no ARTIST or DecFIGS export names
// FxMessage_WindowSmash outside the CgsCommandStream.h forward declaration; and Notify has no
// direct caller. Glass smashes/cracks reach the sound through
// CollisionStateManager::UpdateGlass @0x826D4850 (called by UpdateResolver 0x826F8F20) as INPUT
// COLLISIONS on the collision bank -- not through this arm. With no producer on either side
// and FxMessage_WindowSmash un-homed (its member name is not in the DWARF dump), the arm keeps
// the console's own "neither 1 nor 2" outcome: no GetSampleTag call, sample 0, gain 0.0, FX
// splice bank. Home the record and restore the meNewState read if a producer ever appears.
// ---------------------------------------------------------------------------
void FxEffect::Notify(const CgsSound::Io::MessageHeader* apMessageHeader)
{
    // ARTIST 0x826F7260..0x826F72AC: both asserts (:268 / :269) fall through, there is no early return.
    CGS_ASSERT_AT(apMessageHeader != 0, "lpMessageHeader", BRN_FXEFFECT_CPP_FILE, 268);
    CGS_ASSERT_AT(apMessageHeader->GetEventId() == 4,
               "lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_FXMESSAGE", BRN_FXEFFECT_CPP_FILE, 269);

    const s32 liSlot = FindFreeVoice();
    if (liSlot == -1)
        return;

    const CgsSound::Io::Message<s32>* lpMessage =
        static_cast<const CgsSound::Io::Message<s32>*>(apMessageHeader);
    const s32 leType = lpMessage->mData;

    BrnEffectObject::SampleTag lTag;
    lTag.mfVolume      = 0.0f;
    lTag.miSampleIndex = 0;

    const CgsSound::Logic::Content* lpBank = 0;
    bool lbResolved = true;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());

    switch (leType)
    {
    case FxMessage::E_WINDOW_SMASH:
        // See the NOTE above: the console's selector is the embedded glass event's meNewState
        // (message +0xC8, 0x826F73E0); no producer posts type 0 in ARTIST, so the arm is dead.
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetFxSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_CAMERA_CUT:
        lbResolved = GetSampleTag(4, 2, guFxSelectCameraCut++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetPresentationSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_STUNT_SMASH:
        lbResolved = GetSampleTag(4, 0, guFxSelectStuntSmash++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetPresentationSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_STUNT_STUNT:
        lbResolved = GetSampleTag(4, 1, guFxSelectStuntStunt++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetPresentationSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_RESET_ON_TRACK:
        lbResolved = GetSampleTag(2, 3, guFxSelectResetOnTrack++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetFxSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_CAMERA_PHOTO:
        lbResolved = GetSampleTag(2, 6, guFxSelectCameraPhoto++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetFxSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_QUIT_EVENT:
        lbResolved = GetSampleTag(4, 8, guFxSelectQuitEvent++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetPresentationSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    case FxMessage::E_CRASH_IN_WATER:
    {
        // 826F7474..826F7498 -- SampleTagCollision (1), tag index 5
        // (Collision::E_COLLISION_SPLICE_CRASH_IN_WATER), round-robin dword_8300C79C.
        lbResolved = GetSampleTag(1, 5, guFxSelectCrashInWater++, lTag);

        // 826F749C  lwz   r11, 0x28(r31)      ; mpLogicModule (this == primary + 4)
        // 826F74A4  lwz   r11, 0x2968(r11)    ; GetEnvironment().GetStateManager(5), inlined
        // 826F74AC  addis r30, r11, 1
        // 826F74B0  addi  r30, r30, -0x7DD8   ; +0x8228 == &mCollisionSplicerBank[0]
        // Module +0x2950 is the logic Environment (CreateStateManagers 0x826AFF18
        // `addi r26, r29, 0x2950` before AddStateManager) and map slot N sits at +4 + 4*N
        // (AddStateManager 0x82680E0C `stwx` at (type + 1) * 4), so +0x2968 is slot 5: the
        // CollisionStateManager (ObjectID 5). Its +0x8228 is the Content that
        // CollisionStateManager::Prepare 0x826F8B78 constructs with the splicer factory
        // dword_83008404 (the same factory this voice is created with) and the name
        // dword_83005F24 == MakeHash("CollisionSpliceBank") (CRT thunk 0x82C63340). The PS3 twin
        // (DecFIGS 0x899534..0x899564) makes the Environment::GetStateManager(5) call out of
        // line, and the DWARF names the local (BrnFxEffect.cpp:354). No null check exists on
        // either console. The earlier null bank (a stale "no PC producer posts type 8" FLAG --
        // UpdateParams below posts it) tripped VoiceWrapper::Create's mpContent assert and
        // then faulted on every player crash into water.
        Collision::CollisionStateManager* lpCollisionStateManager =
            static_cast<Collision::CollisionStateManager*>(
                lpModule->GetEnvironment().GetStateManager(5));
        lpBank = &lpCollisionStateManager->GetSplicerBank(
            Collision::E_COLLISION_SPLICE_BANK_COLLISION);

        // 826F74A8  stb r28 (== 3), 0x184(r10)
        mau8MixerOutputs[liSlot] = 3;
        break;
    }

    case FxMessage::E_ONLINE_RIVAL_SWEEP:
        lbResolved = GetSampleTag(4, 23, guFxSelectOnlineRivalSweep++, lTag);
        lpBank = mpGlobalStateManager ? &mpGlobalStateManager->GetPresentationSpliceBank() : 0;
        mau8MixerOutputs[liSlot] = 3;
        break;

    default:
        // Includes E_STUNT_JUMP (4): the console's jump table has no arm for it.
        lbResolved = false;
        break;
    }

    if (!lbResolved)
        return;

    // 826F7630..826F7674 (BrnFxEffect.cpp:483 / :484).
    CGS_ASSERT_AT(liSlot >= 0, "liIndexToUse >= 0", BRN_FXEFFECT_CPP_FILE, 483);
    CGS_ASSERT_AT(liSlot < KI_NUM_VOICES, "liIndexToUse < KI_NUMBER_OF_FX_VOICES", BRN_FXEFFECT_CPP_FILE, 484);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.Clear();
    lParams.mpLogicModule  = lpModule;
    lParams.mFactoryName   = static_cast<u32>(
        CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
    lParams.mVoiceSpecName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec"));
    lParams.mpContent      = lpBank;
    lParams.mContentSpecName = 0;
    lParams.mSlotName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~"));
    lParams.mSendName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("Send01"));
    lParams.mSubMixVoiceID = 1;
    lParams.miSendIndex    = 0;

    mVoiceWrappers[liSlot].Create(lParams);
    mVoiceWrappers[liSlot].Play(static_cast<u32>(lTag.miSampleIndex));
    mafVolumes[liSlot] = lTag.mfVolume;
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

    // 826BC3F4..826BC430 + 826BC440 / 826BC4D4. MSVC specialised DataPoint<bool>::Update
    // across the branch: `previous = current` is emitted once and `current` is then stored
    // as 1 or 0 in the two arms. The false arm falls out because HasChangedTo(true) cannot
    // hold when current is false.
    mbHasCrashedIntoWater =
        lVehicleInterface.HasCrashedIntoWater(lVehicleInterface.GetPlayerActiveRaceCarIndex());

    // 826BC444..826BC468 -- (previous != current) && (current == true)
    if (!mbHasCrashedIntoWater.HasChangedTo(true))
        return;

    // 826BC46C / 826BC474
    if (miFrameCountBeforeRetrigger != 0)
        return;

    // 826BC49C
    miFrameCountBeforeRetrigger = KI_RETRIGGER_FRAMES;

    // 826BC4A0/84/A8/B0/B4/B8/C0 -- the stack message. mData == 8 is
    // FxMessage::E_CRASH_IN_WATER; the three 0xFFFF destination words are
    // MessageHeader::Construct's KU16_NO_DESTINATION.
    CgsSound::Io::Message<s32> lMessage;
    lMessage.Construct(4);   // E_SOUNDMESSAGE_FXMESSAGE -- this TU spells ids as
                            // literals with the name in a comment (cf. Notify's assert)
    lMessage.mData = 8;

    // 826BC494 / 826BC4C4 / 826BC4C8 -- a real indirect call through the sub-object vptr.
    Notify(&lMessage);
}

} // namespace Logic
} // namespace BrnSound

#undef BRN_FXEFFECT_CPP_FILE
