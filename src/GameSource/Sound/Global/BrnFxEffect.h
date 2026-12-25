#ifndef BRN_SOUND_LOGIC_BRN_FX_EFFECT_H
#define BRN_SOUND_LOGIC_BRN_FX_EFFECT_H

#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"   // GlassSmashOrCrackEvent
#include "types.hpp"
#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"   // committed BrnEffectObject dual base (BY NAME)
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"          // CgsSound::Utils::DataPoint<T>
#include "GameShared/GameClasses/Sound/Logic/CgsVoiceWrapper.h"     // CgsSound::Logic::VoiceWrapper element (BY NAME)
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"        // GlobalStateManager (the cached splice-bank owner)

// =============================================================================
// BrnSound::Logic::FxEffect
//   GameSource/Sound/Global/BrnFxEffect.h (DWARF home inferred) +
//   GameSource/Sound/Global/BrnFxEffect.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// FxEffect is a sound-logic EFFECT OBJECT (a leaf like the committed sibling
// ExplosionEffect). The X360 mangling is BrnSound::Logic::FxEffect::FxEffect --
// the class lives DIRECTLY in namespace BrnSound::Logic; there is NO `Fx`
// sub-namespace (the `Global/` path is filesystem-only). Its ctor (@ 0x826C9288)
// installs the SAME dual-vptr pair as the committed BrnEffectObject sibling
// (primary vptr @ this+0, IResourceRequester sub-object vptr @ this+4), so FxEffect
// reuses the COMMITTED BrnEffectObject dual base BY NAME and embeds an ARRAY of 4
// CgsSound::Logic::VoiceWrapper sub-objects (the ctor's tail do/while loop, stride
// 0x50, base +0x38: +0x38/+0x88/+0xD8/+0x128).
//
// This TU's recon'd function set is exactly two entries:
//   FxEffect()                                @ 0x826C9288 (leaf constructor)
//   `vector deleting destructor'`adjustor{4}' @ 0x826C9328 (compiler-synthesised
//        `this - 4` MI thunk forwarding to FxEffect::`scalar deleting destructor';
//        no hand-written body -- see .cpp).
//
// FLAG (un-homed leaf members): the X360 ctor additionally zero-inits a set of LEAF
// scalar members (two f32 @ +0x1C/+0x20, two s16 @ +0x10/+0x12, word/byte fields @
// +0x08/+0x0C/+0x30/+0x34, and the trailing +0x18C word / +0x190 byte / +0x191 byte
// past the VoiceWrapper array). Their names/types are un-homed (no DWARF, no
// LegacySrc source) -- DECLARATION-ONLY, deferred to the layout recon slice. NOT
// fabricated as named fields here. The committed VoiceWrapper minimal home is a
// size-1 shell, so the [4] array does NOT yet reproduce the 0x50-byte per-element
// stride; that is DEFERRED with the rest of the VoiceWrapper layout. Element COUNT
// (4) and construction COUNT/ORDER are attested here.
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): members are pinned BY NAME + SEQUENCE;
// absolute offsets are NOT static_asserted across pointer members on the 64-bit host.
// =============================================================================

namespace BrnSound
{
namespace Logic
{

// =============================================================================
// BrnSound::Logic::FxMessage family (DWARF home BrnFxEffect.h:32/33) -- the small
// "FX" command messages the sound logic module posts onto the command queue as
// CgsSound::Io::Message<FxMessage_*>. Distinct from the FxEffect runtime object
// below; homed here alongside it because BrnFxEffect.h is their DWARF home.
//
// The base FxMessage holds a single 4-byte FxType discriminant; each concrete
// FxMessage_* is an EMPTY subclass whose only job is to fix meType to its FxType
// (the DWARF declares each derived default ctor and adds no members), so
// sizeof(FxMessage_*) == sizeof(FxMessage) == 4. X360-attested: every
// CgsModule::VariableEventQueue<*,16>::AddEvent<CgsSound::Io::Message<FxMessage_*>>
// bakes sizeof(Message<...>) == 0x14 == 16 (MessageHeader) + 4 (payload) as its
// record-size argument.
// =============================================================================
struct FxMessage
{
    // BrnFxEffect.h:33 (DWARF). The kind of FX event this message carries.
    enum FxType
    {
        E_WINDOW_SMASH       = 0,
        E_CAMERA_CUT         = 1,
        E_STUNT_SMASH        = 2,
        E_STUNT_STUNT        = 3,
        E_STUNT_JUMP         = 4,
        E_RESET_ON_TRACK     = 5,
        E_CAMERA_PHOTO       = 6,
        E_QUIT_EVENT         = 7,
        E_CRASH_IN_WATER     = 8,
        E_ONLINE_RIVAL_SWEEP = 9,
    };

    // BrnFxEffect.h:46 (DWARF). The only data member (4 bytes).
    FxType meType;

    // DWARF declares FxMessage() and FxMessage(FxType). The default ctor body is not
    // recovered, so meType is left default-initialised (no fabricated value); the
    // FxType-taking ctor is what the derived types below use to fix the discriminant.
    FxMessage() {}
    explicit FxMessage(FxType leType) : meType(leType) {}
};

// Empty FxMessage subclasses that only fix the discriminant (DWARF BrnFxEffect.h:65..).
// The glass event FxEffect::Notify's first case reads: ARTIST loads its meNewState at message +0xC8 (0x826F73E0), i.e. the
// 16-byte aligned GlassSmashOrCrackEvent follows the type. PROVISIONAL NAME for the member: the DWARF dump lacks the struct.
struct FxMessage_WindowSmash : public FxMessage
{
    BrnPhysics::Deformation::GlassSmashOrCrackEvent mEvent;
};
struct FxMessage_CameraCut  : public FxMessage { FxMessage_CameraCut()  : FxMessage(E_CAMERA_CUT)  {} };
struct FxMessage_StuntSmash : public FxMessage { FxMessage_StuntSmash() : FxMessage(E_STUNT_SMASH) {} };
struct FxMessage_StuntStunt : public FxMessage { FxMessage_StuntStunt() : FxMessage(E_STUNT_STUNT) {} };
struct FxMessage_StruntJump : public FxMessage { FxMessage_StruntJump() : FxMessage(E_STUNT_JUMP)  {} };
struct FxMessage_CameraPhoto: public FxMessage { FxMessage_CameraPhoto(): FxMessage(E_CAMERA_PHOTO){} };
struct FxMessage_QuitEvent  : public FxMessage { FxMessage_QuitEvent()  : FxMessage(E_QUIT_EVENT)  {} };
struct FxMessage_ResetOnTrack : public FxMessage { FxMessage_ResetOnTrack() : FxMessage(E_RESET_ON_TRACK) {} };
struct FxMessage_OnlineRivalSweep : public FxMessage { FxMessage_OnlineRivalSweep() : FxMessage(E_ONLINE_RIVAL_SWEEP) {} };

// DWARF home inferred: struct BrnSound::Logic::FxEffect : public BrnEffectObject.
// Reuses the committed BrnEffectObject dual base BY NAME and embeds a 4-element
// CgsSound::Logic::VoiceWrapper array. The two leaf vptrs the X360 ctor installs
// (off_820B3800 @ +0, off_820B37CC @ +4) are produced structurally by the dual-base
// + virtual-destructor declaration; the VoiceWrapper array is the ctor's tail
// do/while sub-object construction (4x, stride 0x50, base +0x38).
struct FxEffect : public BrnEffectObject
{
    enum { KI_NUM_VOICES = 4 };

    FxEffect();
    virtual ~FxEffect();

    // @ 0x8269E158 -- cache the Global state manager and seed the per-voice
    // volume/mixer arrays.
    virtual bool Attach();
    // @ 0x826F71D8 -- release all four wrappers after the base detach.
    virtual bool Detach();
    // @ 0x826BC338 -- vtable 0x820B37CC slot +0x18. The f32 is UNUSED by the console
    // body (there is not one FP instruction in 0x826BC338..0x826BC4DC); it exists
    // because this overrides EffectBase::UpdateParams(f32).
    virtual void UpdateParams(f32 af32DeltaTime);
    // @ 0x826E74F8 -- pump the four wrappers and re-apply their DMix gains.
    virtual void ProcessUpdate();
    // @ 0x826F7248 -- the FX message (sound message 4) entry point.
    virtual void Notify(const CgsSound::Io::MessageHeader* apMessageHeader);

    CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const ;
    const char* GetTypeName() const ;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF: static data member (ARTIST 0x82F2F8BC)
    static CgsSound::Logic::EffectObject* CreateObject(u32 auType);

    // +0x38 (X360), stride 0x50 per element. The do/while loop (r29 = 3 -> 0)
    // constructs 4 sub-objects at +0x38/+0x88/+0xD8/+0x128. Reused BY NAME from the
    // minimal CgsVoiceWrapper home (same wrapper the committed ExplosionEffect embeds
    // a single instance of).
    CgsSound::Logic::VoiceWrapper mVoiceWrappers[KI_NUM_VOICES];

    // +0x178 (376) -- the per-voice authored gain the SampleTag carried, applied
    // every ProcessUpdate (`*&v6[v8 + 93] = v41` in Notify, `v3 = a1 + 372` in
    // ProcessUpdate/Attach).
    f32 mafVolumes[KI_NUM_VOICES];
    // +0x188 (392) -- the per-voice dynamic-mixer output slot (Attach seeds 0,
    // every handled Notify case stamps 3).
    u8  mau8MixerOutputs[KI_NUM_VOICES];
    // +0x18C (396) -- the Global state manager Attach caches
    // (`*(a1 + 392) = *(*(a1 + 8) + 36)`, asserted "mpGlobalStateManager",
    // BrnFxEffect.cpp:213). Notify reads +176 / +188 off it: mFxSpliceBank and
    // mPresentationSpliceBank.
    GlobalStateManager* mpGlobalStateManager;
    // +0x190/+0x191 -- DWARF BrnFxEffect.h:199. The ctor @0x826C9318/1C zeroes BOTH
    // bytes here; UpdateParams reads +0x18C and writes +0x18D through `this ==
    // primary + 4`. This member was MISSING and miCooldown sat on top of it.
    CgsSound::Utils::DataPoint<bool> mbHasCrashedIntoWater;

    // +0x194 -- DWARF BrnFxEffect.h:200. RENAMED from the invented `miCooldown`, and
    // moved one slot up: Attach @0x8269E1E8 does a FULL-WORD `stw r30, 0x190(r31)`
    // which, at `this == primary + 4`, is primary +0x194 -- while the ctor's two
    // stores there are BYTES. The two only reconcile with the DataPoint<bool> above
    // occupying +0x190/+0x191, which is exactly the DWARF's declaration order.
    s32 miFrameCountBeforeRetrigger;


    // FLAG: the ctor additionally zero-inits un-homed LEAF scalar members at
    // +0x08/+0x0C/+0x10/+0x12/+0x1C/+0x20/+0x30(byte)/+0x34 (pre-array) and
    // +0x18C(word)/+0x190(byte)/+0x191(byte) (post-array). Names/types un-homed
    // (no DWARF, no LegacySrc source) -- DECLARATION-ONLY, deferred to the layout
    // recon slice. NOT fabricated as named fields here.
};

} // namespace Logic
} // namespace BrnSound

#endif // BRN_SOUND_LOGIC_BRN_FX_EFFECT_H
