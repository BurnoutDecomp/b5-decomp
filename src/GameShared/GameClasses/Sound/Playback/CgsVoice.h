#ifndef CGS_SOUND_PLAYBACK_CGSVOICE_H
#define CGS_SOUND_PLAYBACK_CGSVOICE_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"

// This header's path as ARTIST's inlined asserts spell it (string 0x820AABEC).
#define CGS_ARTIST_CGSVOICE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsHandle.h"    // Handle<Content>
#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"   // Content, ContentSpec, Object
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"    // Name
#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h" // ContentType, ContentClass
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"            // rw::math::vpu::Clamp (InputParameter::Get)

namespace rw { namespace audio { namespace core { class System; } } }   // the Update-context alias below
namespace rw { namespace audio { namespace core { class PlugIn; } } }   // PlayerVoice::GetSubmixAddress

// NOTE (fold DONE 2026-08-25, audio-faithfulness wave 3): there is now ONE
// CgsSound::Playback::Object -- the canonical CgsObject.h home, which CgsContent.h
// includes (its old private copy is deleted). Voice derives from that single Object.

// ============================================================================
// CgsVoice.h  (HOME for CgsSound::Playback::Slot + the minimal Voice/PlayerVoice
// slice the Slot control surface reaches).
//
// A Slot is one content-binding point on a Voice: it owns a Handle<Content>, a
// pluggable ISlotImplementation (the type-specific play/stop/attach behaviour), and
// two latch bytes (attach state, playing flag). The reconstructed Slot methods
// (Attach/Detach/Play/Stop/HandleAttach/HandleDetach/Release) drive that surface.
//
// LAYOUT (X360 byte offsets, recovered from the method member reads; host-width FLAG:
// pointer/handle members widen on the 64-bit host, so members are pinned BY NAME +
// SEQUENCE and NO absolute-offset static_assert is emitted):
//   Slot:
//     +0x04  mpContentClass  const ContentClass*   (the class this slot accepts)
//     +0x08  mhContent       Handle<Content>       (currently bound content)
//     +0x0C  mpImpl          ISlotImplementation*  (type-specific behaviour)
//     +0x10  mu8Attach       u8                    (0=detached, 2=attached)
//     +0x11  mu8Playing      u8                    (0=stopped, 1=playing)
//
// FLAG: MINIMAL FLAGGED HOME. The full Voice / PlayerVoice hierarchy (their bases
// Object/Voice, refcount, factory ref, offset tables) is DEFERRED to the Voice
// keystone TU; here Voice/PlayerVoice carry only the members the Slot methods read
// (the Release slot-disposer walk reaches the disposer through raw offsets off the
// Voice, documented inline). ISlotImplementation/ISlotDisposer are the polymorphic
// collaborators dispatched through the slot; only the vtable slots the methods call
// are declared.
// ============================================================================

namespace CgsSound
{
namespace Playback
{

class Slot;
class Voice;
class PlayerVoice;

// Fwd decls for the grown Voice surface (each bodied in its own TU).
// (2026-08-25, phase B4: the former opaque `class System;` fwd decl is now the
// REAL alias -- the per-frame Update context IS the engine System, and the
// environment's UpdateVoices hands the same pointer to both.)
typedef rw::audio::core::System System;
struct SubmixVoice;    // Connect target (Voice subclass, own TU; struct-keyed to match its CgsSubmixVoice.h definition -- a class-keyed fwd mangles divergent symbols)
struct VoiceSpec;      // referenced by ctor/GetAllocationSize (own TU; struct-keyed to match CgsDataStructures.h)
struct SlotSchema;
class Factory;         // owning module factory (own TU)

// DWARF CgsVoice.h:43 / :60. Voice playback / removal lifecycle enums.
enum EPlaybackState
{
    E_PLAYBACK_STATE_INVALID = 0,
    E_PLAYBACK_STATE_STOPPED = 1,
    E_PLAYBACK_STATE_PLAYING = 2,
    E_PLAYBACK_STATE_COUNT   = 3,
    E_PLAYBACK_STATE_CHANGED = 128
};

enum EVoiceRemoveState
{
    E_VOICE_REMOVE_INVALID  = 0,
    E_VOICE_REMOVE_ALIVE    = 1,
    E_VOICE_REMOVE_REMOVING = 2,
    E_VOICE_REMOVE_REMOVED  = 3
};

// CgsVoice.h:435 (DWARF). One aux send: a named gain that flags when it changes.
// 12 bytes { Name, f32, bool(pad) }.
struct Send
{
    Send() : mName(), mf32Gain(1.0f), mbHasChanged(false) {}
    explicit Send(Name aName) : mName(aName), mf32Gain(1.0f), mbHasChanged(false) {}

    Name  GetName() const  { return mName; }
    f32   Get() const      { return mf32Gain; }
    void  Set(f32 af32Gain) { mbHasChanged = (mf32Gain != af32Gain); mf32Gain = af32Gain; }
    bool  HasChanged() const { return mbHasChanged; }
    void  AcknowledgeChange() { mbHasChanged = false; }

    Name mName;         // +0x00
    f32  mf32Gain;      // +0x04
    bool mbHasChanged;  // +0x08   (pad to 12)
};

// CgsVoice.h:515 (DWARF). One input parameter: named [Min,Max] range + current
// value + dirty flag. 20 bytes { Name, min, max, value, bool(pad) }.
struct InputParameter
{
    InputParameter()
        : mName(), mf32Min(0.0f), mf32Max(0.0f), mf32Value(1.0f), mbHasChanged(false) {}
    explicit InputParameter(const ParameterSchema& arSchema)
        : mName(arSchema.mName), mf32Min(arSchema.mf32Minimum),
          mf32Max(arSchema.mf32Maximum), mf32Value(1.0f), mbHasChanged(false)
    {
        CGS_ASSERT_AT(arSchema.GetDirection() == E_PARAMETER_INPUT, "lSchema.GetDirection() == E_PARAMETER_INPUT",
                      "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsVoice.h", 576);
    }

    Name  GetName() const     { return mName; }
    // DWARF CgsVoice.h:535 (header-inline, no ARTIST copy): the value clamped to [Min, Max], two fsels in every
    // inlined copy (GenericRwacVoice::Update<T> 0x826DA874..0x826DA898). The DWARF call lists name rw::math::vpu::Clamp /
    // vpu::Max<float> (every operand by const reference, scalar_operation_inline.h:242), not the by-value fpu::Clamp: with
    // the fpu form the plug-in count load of the inlined GetPlugin is scheduled after the index load.
    f32   Get() const          { return rw::math::vpu::Clamp(mf32Value, mf32Min, mf32Max); }
    f32   GetValueRaw() const  { return mf32Value; }   // @0xC (Get/SetParameter)
    f32   GetMin() const       { return mf32Min; }
    f32   GetMax() const       { return mf32Max; }
    void  SetValueRaw(f32 af32V) { mf32Value = af32V; } // stfs @0xC
    void  SetChanged(bool ab)    { mbHasChanged = ab; } // stb  @0x10
    bool  HasChanged() const   { return mbHasChanged; }

    Name mName;         // +0x00
    f32  mf32Min;       // +0x04
    f32  mf32Max;       // +0x08
    f32  mf32Value;     // +0x0C
    bool mbHasChanged;  // +0x10   (pad to 20)
};

// CgsVoice.h:608 (DWARF). One output parameter: named value + old value. 12 bytes.
struct OutputParameter
{
    OutputParameter() : mName(), mf32Value(0.0f), mf32OldValue(0.0f) {}
    explicit OutputParameter(const ParameterSchema& arSchema)
        : mName(arSchema.mName) {}    // ARTIST 0x826C0C38 stores the name only

    Name  GetName() const  { return mName; }
    f32   Get() const      { return mf32Value; }   // *(p+4)
    bool  IsChanging() const { return mf32Value != mf32OldValue; }
    f32*  GetAddress()     { return &mf32Value; }
    void  Update()         { mf32OldValue = mf32Value; }

    Name mName;          // +0x00
    f32  mf32Value;      // +0x04
    f32  mf32OldValue;   // +0x08
};

// ---------------------------------------------------------------------------
// The type-specific slot behaviour, dispatched by the Slot control surface.
// DWARF (CgsVoice.h:94, full hook list :101/:110/:121/:130/:136): DoPlay/DoStop
// are slots 0/1, DoUpdatePlaying is slot 2, DoPostAttach/DoPreDetach are slots
// 3/4 (byte 0xC/0x10). (2026-08-25 audio-faithfulness wave 6: reconciled to the
// DWARF -- the Slot params are CONST refs, and slot 2 is DoUpdatePlaying, not a
// reserved hole; the three content-slot implementers -- GenericRwacContentSlot /
// AemsContentSlot / SplicerContentSlot -- all override slots 0-2, and only the
// splicer overrides DoPreDetach, so DoPostAttach/DoPreDetach are NON-pure on the
// console base. FLAG: their base default bodies are un-attested; modelled as
// no-ops, the only behaviour consistent with implementers not overriding them.)
// ---------------------------------------------------------------------------
class ISlotImplementation
{
public:
    virtual bool DoPlay(const Slot& arSlot, PlayerVoice& arVoice, Content& arContent,
                        u32 au32Param) { return false; }          // slot 0 (DWARF :101)
    virtual bool DoStop(const Slot& arSlot, PlayerVoice& arVoice, Content& arContent) { return false; } // slot 1 (:110)
    // GinsuSlot's DecFIGS class shape overrides only DoPlay/DoStop.  The base
    // inline therefore keeps a continuously synthesised slot playing unless a
    // concrete implementation (ordinary streamed RWAC/AEMS/splicer) supplies a
    // completion query.
    virtual bool DoUpdatePlaying(System* /*apSystem*/, const Slot& /*arSlot*/,
                                 PlayerVoice& /*arVoice*/, Content& /*arContent*/,
                                 f32 /*af32Dt*/) { return true; } // slot 2 (:121)
    virtual void DoPostAttach(const Slot& arSlot, Voice& arVoice, Content& arContent) {} // slot 3 (:130)
    virtual void DoPreDetach(const Slot& arSlot, Voice& arVoice, Content& arContent) {}  // slot 4 (:136)
};

// CgsVoice.h:141 (DecFIGS). Process-wide registry that maps an authored slot
// runtime-class Name to the allocator-backed implementation constructor. The
// ARTIST GenericRwacFactory::SetupConf walk follows spHead through mpNext and
// dispatches DoCreateSlot when it mounts each feature slot.
class ISlotFactory
{
public:
    explicit ISlotFactory(Name aName);

    // DWARF CgsVoice.h:153, header-inline (GenericRwacFactory::SetupConfig expands it at 0x826D9230).
    static const ISlotFactory* GetFactory(Name lName)
    {
        for (const ISlotFactory* lpFactory = spHead; lpFactory; lpFactory = lpFactory->mpNext)
        {
            if (lName == lpFactory->mName)
            {
                return lpFactory;
            }
        }
        return 0;
    }
    Name GetName() const { return mName; }

    virtual ISlotImplementation* DoCreateSlot(Voice& arVoice) const = 0;

private:
    Name mName;
    const ISlotFactory* mpNext;

    static const ISlotFactory* spHead;
};

// ---------------------------------------------------------------------------
// Minimal Playback::Voice / PlayerVoice slice. Voice derives from Object. Slot
// Release resolves the same Factory -> Environment -> allocator chain by name so
// pointer widening cannot change its meaning on the native-64 host.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// CgsSound::Playback::Voice -- one playing sound instance. Owns the tail-allocated
// slot / send / input-parameter / output-parameter tables (their base offsets kept
// in mOffsets) plus the playback + removal lifecycle bytes. DWARF CgsVoice.h is
// authoritative for the layout + method shapes below.
//
// FLAG (host-width): pointer/reference members (mFactory) widen on the 64-bit host,
// so members are pinned BY NAME + SEQUENCE and NO absolute-offset static_assert is
// emitted. GetSlot/GetSend/GetInputParameter random-access the tail tables at
//   (u8*)this + mOffsets.mu<Kind>Offset + sizeof(<Kind>) * index.
// ---------------------------------------------------------------------------
class Voice : public Object
{
public:
    // DWARF CgsVoice.h:685..:702 -- the feature / slot names every voice schema looks up. Each is interned by its own
    // start-up initialiser (ARTIST 0x82C652A0..0x82C65420, "~Voice::<name>~"; defined in CgsVoice.cpp).
    static const Name SK_REVERB_IR_SLOT_NAME;            // :685
    static const Name SK_REVERB_IR_FEATURE;              // :686
    static const Name SK_LOWPASS_IIR2_FEATURE;           // :690
    static const Name SK_LOWSHELF_IIR2_FEATURE;          // :691
    static const Name SK_LOWPASS_BUTTERWORTH_FEATURE;    // :695
    static const Name SK_DISTORTION_FEATURE;             // :699
    static const Name SK_FREQUENCYANALYSER_FEATURE;      // :700
    static const Name SK_AMBISONICSDECODER_FEATURE;      // :701
    static const Name SK_PANNING2D1_FEATURE;             // :702

    // DWARF CgsVoice.h:957.
    enum EProfileVoiceType
    {
        E_VOICETYPE_AEMS = 0, E_VOICETYPE_SPLICER = 1,
        E_VOICETYPE_GENERICRWACMASTER = 2, E_VOICETYPE_GENERICRWACSUBMIX = 3,
        E_VOICETYPE_GENERICRWACPLAYER = 4, E_VOICETYPE_COUNT = 5
    };

    // CgsVoice.h:1139. Table offsets embedded in the Voice tail allocation.
    struct Offsets
    {
        u16 muSlotOffset;             // +0x00 (Voice +0x24)
        u16 muSendOffset;             // +0x02 (Voice +0x26)
        u16 muInputParameterOffset;   // +0x04 (Voice +0x28)
        u16 muOutputParameterOffset;  // +0x06 (Voice +0x2A)
    };

    // @0x826C08B8 / PS3 0x45E0C4. The derived client object and all authored
    // slot/send/parameter tables share one allocator-owned carve.
    static void* operator new(size_t auClientSize, Factory& arFactory,
                              const VoiceSpec& arVoiceSpec);
    static void operator delete(void* apMemory, Factory& arFactory,
                                const VoiceSpec& arVoiceSpec);
    // DWARF CgsVoice.h:492. No out-of-line ARTIST symbol: every deleting destructor of the
    // family (PlayerVoice 0x826C7F94, SplicerPlayerVoice 0x826E1898, AemsPlayerVoice) calls the
    // CRT operator delete at 0x82C08FB0 directly, so the class operator inlines to it.
    static void operator delete(void* apMemory) { ::operator delete(apMemory); }

    Voice(size_t auClientSize, Factory& arFactory, const VoiceSpec& arVoiceSpec,
          u32 au32Ident);

    virtual ~Voice();                                            // vtable 0x00
    virtual f32   GetCpuTicks() = 0;                                 // vtable 0x04
    virtual void  DisplayVoiceCpu(f32*, f32*, f32, bool) = 0;        // vtable 0x08
    virtual EProfileVoiceType GetProfileVoiceType() = 0;            // vtable 0x0C
    virtual void  DoDispose();                                   // vtable 0x10
    virtual void  DoUpdate(System* apSystem, f32 af32DeltaTime) = 0; // vtable 0x14
    virtual bool  DoConnectSend(u32 au32Index, SubmixVoice* apSubmix) = 0; // vtable 0x18
    virtual bool  DoRemove();                                    // vtable 0x1C

    // @ 0x826ACC90. Resolve akName to a Send, then DoConnectSend the submix handle.
    bool Connect(Name akName, Handle<SubmixVoice>& arhSubmix);

    // @ 0x826ACAF8 / B68 / BD8 / CC30. Name -> descriptor (0 if absent).
    Slot*            FindNamedSlot(Name akName);
    Send*            FindNamedSend(Name akName);
    InputParameter*  FindNamedInputParameter(Name akName);
    OutputParameter* FindNamedOutputParameter(Name akName);

    // @ 0x826ACE60 / EC8 / F30. Name -> index (u32(-1) if absent).
    u32 GetIndexOfSlot(Name akName) const;
    u32 GetIndexOfInputParameter(Name akName) const;
    u32 GetIndexOfOutputParameter(Name akName) const;

    // @ 0x826ACDC8 / D38. Parameter value access by name / by index.
    f32  GetParameter(Name akName);
    void SetParameter(s32 as32Index, f32 af32Value, Name akParamName);   // DWARF: void / Name by value

    // @ 0x82680E18. Set low-7-bit playback state, raising 0x80 CHANGED iff it moves.
    void SetPlaybackState(EPlaybackState aeState);

    // Masked playback-state read. INLINE in the original (every Logic::Voice caller
    // reads `*(obj+0x10) & 0x7F`, and the Destruct assert string names it verbatim:
    // "E_PLAYBACK_STATE_PLAYING != GetPlaybackState()" @0x826C4E38) -- so the method
    // existed and this is its recovered shape, not an invention.
    EPlaybackState GetPlaybackState() const
    {
        return static_cast<EPlaybackState>(mu8PlaybackState & ~E_PLAYBACK_STATE_CHANGED);
    }

    // DWARF CgsVoice.h:1454 / :1461 -- the CHANGED-bit pair (test / clear of the
    // +0x10 0x80 bit). The environment's UpdateVoices @0x826C01B8 drives the
    // clear each frame after the per-voice tick.
    bool HasPlaybackStateChanged() const
    {
        return (mu8PlaybackState & E_PLAYBACK_STATE_CHANGED) != 0;
    }
    void AcknowledgePlaybackStateChange()
    {
        mu8PlaybackState &= 0x7F;
    }

    // Ident read. INLINE in the original (Logic::Voice::GetIdent @0x826AD988 returns
    // `*(obj+12)` -- this member by name).
    u32 GetIdent() const { return mIdent; }

    u32 GetSlotCount() const { return mu32SlotCount; }
    u32 GetSendCount() const { return mu32SendCount; }

    // DWARF CgsVoice.h:1432, header-inline: the master voice is the one voice with no sends
    // (Environment::~Environment 0x826D76C4 tests +0x18, PS3 0x851D14 the same word).
    bool IsMasterVoice() { return 0 == mu32SendCount; }
    u32 GetInputParameterCount() const { return mu32InputParameterCount; }
    u32 GetOutputParameterCount() const { return mu32OutputParameterCount; }

    // Ident write (DWARF CgsVoice.h:567, SetIdent(StreamBuffer::Ident)). INLINE in
    // the original -- Module::CreateVoice @0x826D7B00 stores `*(voice+12)` after a
    // successful factory CreateVoice; this member by name.
    void SetIdent(u32 au32Ident) { mIdent = au32Ident; }

    // @ (DWARF CgsVoice.h:501). Resolve akName to a Slot, then Slot::Attach the
    // content handle (caller: Module::AttachVoice @0x826D7D80).
    bool Attach(Name akName, Handle<Content>& arhContent);

    // DWARF CgsVoice.h:1205 `bool Detach(Name)` (body below, after Slot).
    inline bool Detach(Name akName);

    // Owning-factory read. INLINE in the original (Environment::GetR @0x826BFE50
    // reads `*(voice+8)` then the factory's name word -- this member by name).
    Factory& GetFactory() { return mFactory; }    // DWARF h:1121

    // Removal-lifecycle byte access. INLINE in the original (Logic::Voice::Destruct
    // @0x826C4E38 stores `*(obj+0x11) = 2` == E_VOICE_REMOVE_REMOVING; Play/Stop
    // @0x826C5068/0x826C5148 test `*(obj+0x11) == 1` == E_VOICE_REMOVE_ALIVE).
    EVoiceRemoveState GetRemoveState() const
    {
        return static_cast<EVoiceRemoveState>(mu8RemoveState);
    }
    void SetRemoveState(EVoiceRemoveState aeState)
    {
        mu8RemoveState = static_cast<u8>(aeState);
    }

    // DWARF CgsVoice.h:1546. Begin removing the voice: it must not be playing (the
    // assert ARTIST's Logic::Voice::Destruct inlines at CgsVoice.h:1548, 0x826C4EB4,
    // file string 0x820AABEC), then mark it REMOVING (`*(obj+0x11) = 2`).
    void BeginRemove()
    {
        CGS_ASSERT_AT(E_PLAYBACK_STATE_PLAYING != GetPlaybackState(),
                      "E_PLAYBACK_STATE_PLAYING != GetPlaybackState()",
                      "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsVoice.h", 1548);
        mu8RemoveState = E_VOICE_REMOVE_REMOVING;
    }

    // @ 0x826A24F0. Per-frame tick (updates slots + DoUpdate, or drives removal).
    void Update(System* apSystem, f32 af32DeltaTime);

    // Random-access the tail tables (bounds-assert index < count). Only
    // GetOutputParameter @0x82693A20 is bodied in this batch; the others are declared
    // here and bodied in the Voice keystone TU (same GetOffsetObject<T> pattern).
    Slot&            GetSlot(u32 au32Index) const;
    Send&            GetSend(u32 au32Index) const;
    InputParameter&  GetInputParameter(u32 au32Index) const;
    OutputParameter& GetOutputParameter(u32 au32Index) const;   // @ 0x82693A20

private:
    Factory& mFactory;                          // +0x08
    u32            mIdent;                       // +0x0C  (Module::StreamBuffer::Ident)
    u8             mu8PlaybackState;             // +0x10  EPlaybackState | 0x80 CHANGED
    u8             mu8RemoveState;               // +0x11  EVoiceRemoveState
    u32            mu32SlotCount;                // +0x14
    u32            mu32SendCount;                // +0x18
    u32            mu32InputParameterCount;      // +0x1C
    u32            mu32OutputParameterCount;     // +0x20
    Offsets        mOffsets;                     // +0x24 (muOutputParameterOffset @+0x2A)

    Voice& operator=(const Voice&);              // CgsVoice.h:1157 (declared-only)
};

class PlayerVoice : public Voice
{
public:
    // CgsVoice.h. Authored slot-name key used by every PlayerVoice schema.
    // ARTIST static initializer @ 0x82C65270 hashes this exact literal into
    // dword_830080A8.
    static const Name SK_PLAYER_SLOT_NAME;

    PlayerVoice(size_t auClientSize, Factory& arFactory,
                const VoiceSpec& arVoiceSpec, u32 au32Ident)
        : Voice(auClientSize, arFactory, arVoiceSpec, au32Ident) {}

    // DWARF CgsPlayerVoice.h:66: a user-declared virtual destructor. ARTIST's
    // PlayerVoice::`vector deleting destructor' (0x826C7F58) and every derived one restore the
    // PlayerVoice vtable (0x820B3608) before ~Voice, which an implicit destructor does not.
    virtual ~PlayerVoice() {}

    // DWARF CgsPlayerVoice.h:134 / :145, header-inline (no ARTIST copy; PS3
    // Logic::Voice::Play 0x87620C inlines it): while the voice is alive, play/stop
    // its player slot and move the playback state on success. Defined after Slot.
    void Play(u32 au32OptionalParam);
    void Stop();

    // DWARF CgsPlayerVoice.h:96, header-inline: a player voice owns no submix plug-in
    // (GenericRwacFactory::CreateVoiceInternal<GenericRwacPlayerVoice> passes 0 as
    // CreateVoiceInstance's submix address, `li r7,0` at 0x826EB580).
    rw::audio::core::PlugIn** GetSubmixAddress() { return 0; }
};

// ---------------------------------------------------------------------------
// CgsVoice.h. Slot -- one content-binding point on a Voice.
// ---------------------------------------------------------------------------
class Slot
{
public:
    Slot();
    explicit Slot(const SlotSchema& arSchema);

    // @ 0x826C77F8. Bind ahContent iff its ContentClass matches mpContentClass.
    bool Attach(Voice& arVoice, Handle<Content> ahContent);

    // Drop any currently-bound content (declared-only; bodied in the Voice TU).
    void Detach(Voice& arVoice);

    // @ 0x82693428 / 0x826934F8. Start/stop playback through the impl.
    bool Play(PlayerVoice& arVoice, u32 au32Param);
    bool Stop(PlayerVoice& arVoice);

    // @ 0x826935D0 / 0x82693690. Commit the attach/detach latch through the impl.
    void HandleAttach(Voice& arVoice);
    void HandleDetach(Voice& arVoice);

    // @ 0x826C0810. Detach then hand this slot's impl to the Voice's slot disposer.
    void Release(Voice& arVoice);

    // Per-frame slot tick, driven by Voice::Update @0x826A24F0 (asm arg regs:
    // r3=slot(this), r4=System*, r5=Voice&, r6=PlayerVoice*, f1=dt). The player
    // pointer is nullable for non-player voices, as pinned by DecFIGS DWARF.
    void Update(System* apSystem, Voice& arVoice, PlayerVoice* apPlayerVoice,
                f32 af32DeltaTime);

    // Header-inline pending-attachment latch reached by Content::OnAttach when
    // the asynchronous content is not loaded yet (ARTIST OnAttach @0x826A23A8).
    void PendingAttach()
    {
        // DWARF CgsVoice.h:294; the assert sits on h:296 in every ARTIST copy (Content::OnAttach
        // 0x826A242C li r5,0x128).
        CGS_ASSERT_AT(mu8Attach == 0, "AS_DETACHED == mu8Attach", CGS_ARTIST_CGSVOICE_H_FILE, 296);
        mu8Attach = 1;
    }

    // The interned name this slot answers to (the Voice name-lookup loops
    // FindNamedSlot/GetIndexOfSlot compare against it). FLAG (additive grow, by-name):
    // the slot's first word (X360 +0x00, previously modelled as an anonymous pad) is
    // the slot Name; exposed by NAME. Host-width: Name widens on the 64-bit host.
    Name GetName() const { return mName; }
    u32 GetPluginOffset() const { return mu16PluginOffset; }
    void SetPluginOffset(u32 au32Offset)
    {
        mu16PluginOffset = static_cast<u16>(au32Offset);
    }
    void SetImplementation(ISlotImplementation* apImplementation)
    {
        mpImpl = apImplementation;
    }
    // DWARF CgsVoice.h:322, header-inline.
    ISlotImplementation* GetImplementation() const { return mpImpl; }

private:
    Name                 mName;          // +0x00  interned slot name
    const ContentClass*  mpContentClass; // +0x04  class this slot accepts
    Handle<Content>      mhContent;      // +0x08  currently-bound content
    ISlotImplementation* mpImpl;         // +0x0C  type-specific behaviour
    u8                   mu8Attach;      // +0x10  0=detached, 2=attached
    u8                   mu8Playing;     // +0x11  0=stopped, 1=playing
    u16                  mu16PluginOffset; // +0x12  RWAC stage index
};

// CgsPlayerVoice.h:134.
inline void PlayerVoice::Play(u32 au32OptionalParam)
{
    if (GetRemoveState() == E_VOICE_REMOVE_ALIVE)
    {
        if (GetSlot(0).Play(*this, au32OptionalParam))
            SetPlaybackState(E_PLAYBACK_STATE_PLAYING);
    }
}

// CgsPlayerVoice.h:145.
inline void PlayerVoice::Stop()
{
    if (GetRemoveState() == E_VOICE_REMOVE_ALIVE)
    {
        if (GetSlot(0).Stop(*this))
            SetPlaybackState(E_PLAYBACK_STATE_STOPPED);
    }
}

// CgsVoice.h:1469 (DWARF), header-inline: its assert names CgsVoice.h:1471. Set the low-7-bit
// playback state, raising the CHANGED (0x80) bit iff the state actually differs from the
// latched one. ARTIST keeps an out-of-line copy (0x82680E18: the CHANGED bit cleared
// unconditionally (stb at 0x82680E70), the state compared signed (cmpw at 0x82680E6C), the
// new state stored with the CHANGED bit inserted (rlwimi at 0x82680E7C)) and inlines it with
// a constant state (GenericRwacPlayerVoice's constructor 0x826C7FFC..0x826C8018). The state
// test reads the member itself, not GetPlaybackState() (h:1440): the PS3 constructor 0x90C738
// inlines only CgsVoice.h:1463 and :1473..1476 here, and ARTIST's inlined copy compares the
// zero-extended byte unsigned (cmplwi at 0x826C8008).
inline void Voice::SetPlaybackState(EPlaybackState lePlaybackState)
{
    CGS_ASSERT_AT(!(lePlaybackState & E_PLAYBACK_STATE_CHANGED),
               "!(lePlaybackState & E_PLAYBACK_STATE_CHANGED)",
               CGS_ARTIST_CGSVOICE_H_FILE, 1471);

    AcknowledgePlaybackStateChange();
    if (mu8PlaybackState != lePlaybackState)
        mu8PlaybackState = static_cast<u8>(lePlaybackState | E_PLAYBACK_STATE_CHANGED);
}

// DWARF CgsVoice.h:1205 (local :1207 lpSlot): header-inline, ARTIST keeps no copy and Logic::Voice::Detach
// 0x826C4F98 inlines it (FindNamedSlot 0x826ACAF8, Slot::Detach 0x826ACA78).
inline bool Voice::Detach(Name akName)
{
    Slot* lpSlot = FindNamedSlot(akName);
    if (lpSlot)
    {
        lpSlot->Detach(*this);
        return true;
    }
    return false;
}

// DWARF CgsVoice.h:1555: the slot factory of one implementation class. Every content source registers one constant per class
// (sGenericRwacReverbIRSlotSlotFactory, sGenericRwacContentSlotSlotFactory, sAemsContentSlotSlotFactory,
// sSplicerContentSlotSlotFactory, sGinsuSlotSlotFactory).
template <class T>
class SlotFactory : public ISlotFactory
{
public:
    SlotFactory(Name lName) : ISlotFactory(lName) {}    // DWARF h:1558

    virtual ISlotImplementation* DoCreateSlot(Voice& lVoice) const;
};

// DWARF h:1562 (locals :1564 lpSlot, :1566 lpvMem). ARTIST keeps one 220-byte copy per class: 0x826C54A0, 0x826C5580,
// 0x826C5660, 0x826C5740, 0x826C5820 (vtables 0x820ADFBC..0x820ADFCC).
template <class T>
ISlotImplementation* SlotFactory<T>::DoCreateSlot(Voice& lVoice) const
{
    ISlotImplementation* lpSlot = 0;
    void* lpvMem = lVoice.GetFactory().GetEnvironment().Allocate(sizeof(T), 4, "SlotImplementation");
    CGS_ASSERT_AT(lpvMem, "lpvMem", CGS_ARTIST_CGSVOICE_H_FILE, 1567);
    lpSlot = new (lpvMem) T;
    return lpSlot;
}

// EVoiceType: DWARF home CgsDataStructures.h:85 (included above).

} // namespace Playback
} // namespace CgsSound

namespace CgsSound { namespace Playback {
// @ 0x82693428.
inline bool Slot::Play(PlayerVoice& arVoice, u32 au32Param)
{
    CGS_ASSERT_AT(mpImpl, "mpImpl", CGS_ARTIST_CGSVOICE_H_FILE, 254);

    if (!mu8Playing)
    {
        if (mpImpl->DoPlay(*this, arVoice, *mhContent, au32Param))
            mu8Playing = 1;
    }
    return mu8Playing != 0;
}

// @ 0x826934F8.
inline bool Slot::Stop(PlayerVoice& arVoice)
{
    CGS_ASSERT_AT(mpImpl, "mpImpl", CGS_ARTIST_CGSVOICE_H_FILE, 268);

    if (mu8Playing)
    {
        if (mpImpl->DoStop(*this, arVoice, *mhContent))
            mu8Playing = 0;
    }
    return mu8Playing == 0;
}

// @ 0x826935D0.
inline void Slot::HandleAttach(Voice& arVoice)
{
    CGS_ASSERT_AT(mpImpl, "mpImpl", CGS_ARTIST_CGSVOICE_H_FILE, 282);

    if (mu8Attach != 2)
    {
        mpImpl->DoPostAttach(*this, arVoice, *mhContent);
        mu8Attach = 2;
    }
}

// @ 0x82693690.
inline void Slot::HandleDetach(Voice& arVoice)
{
    CGS_ASSERT_AT(mpImpl, "mpImpl", CGS_ARTIST_CGSVOICE_H_FILE, 304);

    if (mu8Attach == 2)
    {
        mpImpl->DoPreDetach(*this, arVoice, *mhContent);
        mu8Attach = 0;
    }
}

// @ 0x82693A20. Random-access the output-parameter table (bounds-checked). The table
// is embedded in the Voice tail allocation at mOffsets.muOutputParameterOffset; element
// stride is sizeof(OutputParameter)==12 (Name + 2 floats).
inline OutputParameter& Voice::GetOutputParameter(u32 au32Index) const
{
    // ARTIST streams both operands (CgsVoice.h:1539, strings 0x820AE51C / 0x820AE554).
    CGS_ASSERT_STREAM_AT(au32Index < mu32OutputParameterCount,
        "lu32Index" << au32Index << " mu32OutputParameterCount" << mu32OutputParameterCount,
        CGS_ARTIST_CGSVOICE_H_FILE, 1539);

    u8* lpu8Table = const_cast<u8*>(reinterpret_cast<const u8*>(this))
                    + mOffsets.muOutputParameterOffset;
    return reinterpret_cast<OutputParameter*>(lpu8Table)[au32Index];
}

// The three sibling tail-table accessors (bodied 2026-08-25, faithful-audio-
// engine phase B5): the identical GetOffsetObject pattern over the Offsets
// words the header pins (muSlotOffset/muSendOffset/muInputParameterOffset --
// Voice +0x24/+0x26/+0x28), each against its own count word, exactly as
// GetOutputParameter above.
inline Slot& Voice::GetSlot(u32 au32Index) const
{
    // ARTIST streams both operands (CgsVoice.h:1509, strings 0x820AE51C / 0x820AE50C).
    CGS_ASSERT_STREAM_AT(au32Index < mu32SlotCount,
        "lu32Index" << au32Index << " mu32SlotCount" << mu32SlotCount, CGS_ARTIST_CGSVOICE_H_FILE, 1509);
    u8* lpu8Table = const_cast<u8*>(reinterpret_cast<const u8*>(this))
                    + mOffsets.muSlotOffset;
    return reinterpret_cast<Slot*>(lpu8Table)[au32Index];
}

inline Send& Voice::GetSend(u32 au32Index) const
{
    // ARTIST streams both operands (CgsVoice.h:1519, strings 0x820AE51C / 0x820AE528).
    CGS_ASSERT_STREAM_AT(au32Index < mu32SendCount,
        "lu32Index" << au32Index << " mu32SendCount" << mu32SendCount, CGS_ARTIST_CGSVOICE_H_FILE, 1519);
    u8* lpu8Table = const_cast<u8*>(reinterpret_cast<const u8*>(this))
                    + mOffsets.muSendOffset;
    return reinterpret_cast<Send*>(lpu8Table)[au32Index];
}

inline InputParameter& Voice::GetInputParameter(u32 au32Index) const
{
    // ARTIST streams both operands (CgsVoice.h:1529, strings 0x820AE51C / 0x820AE538).
    CGS_ASSERT_STREAM_AT(au32Index < mu32InputParameterCount,
        "lu32Index" << au32Index << " mu32InputParameterCount" << mu32InputParameterCount,
        CGS_ARTIST_CGSVOICE_H_FILE, 1529);
    u8* lpu8Table = const_cast<u8*>(reinterpret_cast<const u8*>(this))
                    + mOffsets.muInputParameterOffset;
    return reinterpret_cast<InputParameter*>(lpu8Table)[au32Index];
}

// @ 0x826ACD38. Set the value of the input parameter at as32Index (the caller passes its
// name for an integrity assert). Marks the parameter changed iff the value moved.
inline void Voice::SetParameter(s32 as32Index, f32 af32Value, Name akParamName)
{
    InputParameter& lrParam = GetInputParameter(static_cast<u32>(as32Index));

    // *a5 == *result : the caller's name must equal the resolved parameter's name.
    CGS_ASSERT_AT(lrParam.GetName() == akParamName,
        "lParam.GetName() == lParamName",
            CGS_ARTIST_CGSVOICE_H_FILE, 1288 /* ARTIST 0x826ACD78 */);


    bool lbChanged = (lrParam.GetValueRaw() != af32Value);   // fcmpu mf32Value(@0xC) vs value
    lrParam.SetValueRaw(af32Value);                          // stfs @0xC
    lrParam.SetChanged(lbChanged);                           // stb  @0x10
}
}}

#endif // CGS_SOUND_PLAYBACK_CGSVOICE_H
