#pragma once

// =====================================================================================
// Canonical RenderWare audio-core home for the plug-in family:
//   rw::audio::core::PlugIn          -- abstract processing-graph node base
//   rw::audio::core::PlugInDescRunTime      -- per-plug-in registry record (run-time type)
//   rw::audio::core::PlugInRegistry  -- intrusive singly-linked list of PlugInDescRunTime
//   rw::audio::core::Iir2            -- a 2nd-order (biquad) IIR filter kernel
//   rw::audio::core::System          -- owning sub-system (only the surface this
//                                       family touches is reconstructed here)
//
// EARenderWare "rwaudio" middleware. Reconstructed from BURNOUT_X360_ARTIST.XEX
// (PowerPC) -- the X360 asm is authoritative for member layout. There is NO DecFIGS DWARF for these
// types, so every offset below is grounded directly in the disassembly of the bodied member
// functions (see the .cpp siblings of this header).
//
// Layout is byte-for-byte from the asm; member NAMES are reconstructed to match
// the observed semantics and the public rwaudio API shape. Lowercase rw::audio::
// namespaces match the third-party middleware API (per CXX_NAMING_CONVENTIONS:
// lowercase namespaces are acceptable for matching a third-party/legacy API).
// =====================================================================================

#include "rw/audio/core/Command.h"
#include "types.hpp" // f32, u32 (project primitives)
#include "coreallocator/icoreallocator_interface.h" // EA::Allocator::ICoreAllocator
#include "rw/audio/core/TimerManager.h" // rw::audio::core::TimerManager -- embedded by value in System (+0x60)
#include "rw/audio/core/ITask.h" // rw::audio::core::ITask / ListDNode -- the System timer list (+0x5C)

#include <new> // placement new (System::New2 constructs in the allocation)

// EA::Thread::Mutex is used only through pointer members of System here; the full
// definition (eathread_mutex.h) is pulled in by the System .cpp, not by this widely
// included header.
namespace EA { namespace Thread { class Mutex; } }
// EA::Jobs::JobScheduler is a pointer-only System member (@+0x38); the ARTIST build only
// ever zeroes the slot (CreateInstance), so a forward declaration is the whole surface.
namespace EA { namespace Jobs { class JobScheduler; } }

namespace rw
{
namespace audio
{
namespace core
{

class PlugIn;
class PlugInDescRunTime;  // rwaudio PDB name (the header's former "PlugInInfo") -- registry RTTI record
class PlugInRegistry;

class System;
class Voice;              // rwaudio PDB: PlugIn::mpVoice (+0x08)

struct StackAllocator;    // System::GetStackAllocator; defined in StackAllocator.h
struct VoiceListNode;   // one entry of System::mppVoiceListNodes (defined in Voice.h)
class DecoderRegistry;    // System::mpDecoderRegistry (+0x2C); defined in DecoderRegistry.h
class EncoderRegistry;    // System::mpEncoderRegistry (+0x30); defined in EncoderRegistry.h
class Profiler;           // System::mpProfiler (+0x34); defined in Profiler.h

// The System's swappable lock/unlock/is-locked hooks (function slots @+0x3C/+0x40/+0x44).
// NULLARY -- rwaudio PDB: bool (*mMutexIsLockedFn)() / void (*mMutexLockFn)() /
// void (*mMutexUnlockFn)(); confirmed by the ARTIST asm: the second lock site inside
// ExecuteCommands @0x82B6F7D4 dispatches the hook while r3 still holds a GetCpuCycle
// result, so the hook cannot take the System. (An earlier recon pass modelled these as
// taking System* because the FIRST call sites happen to leave `this` in r3.) When null
// the System falls back to its own EA::Thread::Mutex; when set (VectorToCsisMutex) they
// route to the Csis integration's global-mutex primitives, which are likewise nullary
// (Csis::System::Lock @0x82B0F248 ignores r3, waits on a global handle).
typedef bool (*SystemMutexIsLockedHook)();
typedef void (*SystemMutexHook)();
// Physical (non-cached) memory allocator hooks (@+0x18/+0x1C). PhysicalAlloc lazily seeds
// them to the Xbox defaults. The alloc hook is called with four arguments (only the first
// three are consumed by the default); the free hook with the block pointer. The fourth
// argument was a 32-bit word on the console, but the call sites ride a debug-name string
// through it (EaXmaDec::AllocateResources @0x82B8F580 passes "XMA input buffers" /
// "XMA output buffers"), so on the x64 host it must stay pointer-wide.
typedef void *(*PhysicalAllocHook)(u32 size, u32 align, u32 protect, const char *pName);
typedef void (*PhysicalFreeHook)(void *block);

// -------------------------------------------------------------------------------------
// PlugIn -- base class for a node in the audio processing graph.
//
// Layout grounded in PlugIn::CreateInstance @0x82B6A818 (the placement-construct path).
// (The old pre-reconcile per-slot table that stood here -- naming +0x08 "mpInput
// (upstream PlugIn / input handle)" etc. -- is RETIRED 2026-08-25 wave 4: it
// contradicted the PDB reconcile below in the same header. The a2 argument at +0x08
// is the OWNING VOICE: CreateInstance's only caller is Voice::CreateInstance
// @0x82B6EC50 passing the fresh Voice in r4. See the reconciled member list below.)
// -------------------------------------------------------------------------------------
class PlugIn
{
public:
    // The audio PDB defines a float/double union. ARTIST indexes slots at an
    // eight-byte stride and places the VuMeter table at +0x40 after its timer.
    union Attribute_t
    {
        double f64;
        float f32;
    };

    // ARTIST vtable 0x820AA810 and DecFIGS plugin.h:2209–2335.
    virtual void ReleaseEvent() {}
    virtual void EventEvent(int, void*) {}
    virtual unsigned int GetPpuTicksEvent() const { return 0; }
    virtual ~PlugIn() {}

    // ---- bodied in PlugIn.cpp (offsets above are authoritative) ----
    static PlugIn *CreateInstance(void *memory, Voice *voice, PlugInDescRunTime *pDesc,
                                  struct PlugInConfig *apConfig, int inputChannels);
    void Event(int event, void* parameters);
    void GetAttribute(int index, f32 *outValue) const;
    void GetAttribute(int index, f64 *outValue) const;
    static PlugIn *SetAttribute(PlugIn *self, int index, f32 value);
    // DWARF plugin.h:2391 (header-inline member; its local pCommand is plugin.h:2397): post the attribute write to
    // `pSystem`'s command ring. ARTIST has no out-of-line copy: GenericRwacVoice::Update<T> inlines it on its own
    // lpRwacSystem argument (0x826DA798..0x826DA7C0, 0x826DA8E4..0x826DA918); the out-of-line PlugIn::SetAttribute
    // above (0x82B6E848, DWARF plugin.h:1617) is the same body on GetSystem(). Defined after System.
    void SetAttribute(System *pSystem, int attribute, f32 value);
    static int SetAttributeHandler(Command *cmd);

    // The header-inline accessors of the X360 audio PDB (plugin.h:1707, :2112, :2138, :2162).
    System *GetSystem() const { return mpSystemUseGetSystemAccessor; }
    Voice *GetVoice() const { return mpVoice; }
    int GetInputChannels() const { return mInputChannels; }
    int GetOutputChannels() const { return mOutputChannels; }

    // FLAG (rwaudio PDB reconcile -- the X360 audio PDB,
    // rw::audio::core::PlugIn [sizeof=36]): the ARTIST-asm-derived offsets below MATCH
    // the PDB exactly (every field aligns), so the PDB member NAMES/TYPES are
    // authoritative and replace the earlier semantic guesses. x64 widths (real pointers);
    // the +0xNN are the X360 (32-bit) offsets, now PDB-verified.
    // (The former explicit `void *mpVTable` +0x00 member is RETIRED, phase-D Dac slice
    // 2026-08-28: the class is polymorphic, so the HIDDEN host vptr IS the +0x00 word --
    // carrying both shifted every generic-path field one slot off the PlugInBaseView
    // composition layout the leaf plug-ins read the SAME memory through. With it gone
    // the two views line up slot-for-slot: [vptr][System*][Voice*][Attribute_t*][desc*]
    // [f32][f32][u32][u8][u8].)
    System *mpSystemUseGetSystemAccessor; // +0x04  (PDB name; access via GetSystem())
    Voice *mpVoice;                       // +0x08  (was guessed mpInput/PlugIn*)
    Attribute_t *mpAttribute;             // +0x0C  (was mpAttributes)
    PlugInDescRunTime *mpPlugInDescRunTime; // +0x10 (was guessed mpFactory/System*)
    f32 mLatencyInSamples;                // +0x14  (was mfAttrib0)
    f32 mDecaySamples;                    // +0x18  (was mfAttrib1)
    u32 mCpuTicks;                        // +0x1C  (was mState)
    u8 mInputChannels;                    // +0x20  (was mbFlag20)
    u8 mOutputChannels;                   // +0x21  (was mbFlag21)

protected:
    // X360 audio PDB plugin.h:2325 (protected): the user-declared inline constructor.
    PlugIn() {}

    // The X360 audio PDB declares both setters protected (plugin.h). SetDecay needs the complete
    // Voice, so its inline body follows that class in Voice.h.
    void SetLatency(f32 latency) { mLatencyInSamples = latency; }
    void SetDecay(f32 decay);

    // X360 audio PDB plugin.h:1921 (protected): placement-construct the plug-in
    // (its vtable and member constructors), then point the attribute table at the first
    // attribute. ARTIST keeps the instantiations out of line, e.g. PlugIn::Initialize<LowPassIir2>
    // 0x82BA1480 (null-checked vtable store + six Iir2 constructors, then `if (offset)
    // mpAttribute = this + offset`).
    // The callers pass the distance of their attribute table as a difference of two addresses: a constant argument makes the
    // compiler expand every instantiation, ARTIST calls the larger ones (Delay 0x82BA2938, ReverbModel1 0x82BA6810).
    template<class TClass>
    static void Initialize(TClass *pThis, unsigned int attributeOffset);
};

template<class TClass>
void PlugIn::Initialize(TClass *pThis, unsigned int attributeOffset)
{
    new (pThis) TClass();

    if (attributeOffset)
    {
        pThis->mpAttribute =
            reinterpret_cast<Attribute_t *>((reinterpret_cast<uintptr_t>(pThis) + attributeOffset));
    }
}

// (The former separate `PlugInCreateDesc` a4-record view is RETIRED -- the record
// PlugIn::CreateInstance reads at `a4` IS the PlugInConfig (Voice.h): context
// at +0, init byte at +8. The host view's own layout diverged from the widened
// config -- the phase-D probe crash -- so the create path reads the config by name.)

// One entry per event of a plug-in, in its descriptor (X360 audio PDB, plugin.h).
struct EventDescToolSide;
struct EventDescRunTime
{
    int numParameters;
    EventDescToolSide *pEventDescToolSide;
};

// A queued SetAttribute command, pushed into the System command ring by
// SetAttribute and replayed by SetAttributeHandler. Grounded in SetAttribute
// @0x82B6E848 (handler / target / index / value; 16 bytes on the X360).
// RECORD-STRIDE RULE (X360-literal trap): the producer's cursor advance and the
// handler's return are BOTH this record's size, and on the host that is
// sizeof(PlugInSetAttributeCommand) (24 on x64 -- the pointers widened), never the
// console literal 16. Producer and handler must always agree, or each enqueue
// overruns its reserved stride and the ring replay eats the record's tail.
struct PlugInSetAttributeCommand : Command
{
    int miIndex;               // +0x08 -- attribute index
    f32 mfValue;               // +0x0C -- the value to store
};

enum ChannelMapValue
{
    CHANNELMAPVALUE_ANY = -2,
    CHANNELMAPVALUE_STANDARD = -3,
    CHANNELMAPVALUE_SAMEASINPUT = -4,
    CHANNELMAPVALUE_TERMINATOR = -1
};

struct ChannelMapPair
{
    char input;
    char output;
};

enum ParameterDirection
{
    PARAMETERDIRECTION_INPUT = 0,
    PARAMETERDIRECTION_OUTPUT = 1
};

enum ParameterType
{
    PARAMETERTYPE_ENUM = 0,
    PARAMETERTYPE_FLOAT32 = 1,
    PARAMETERTYPE_FLOAT64 = 2,
    PARAMETERTYPE_POINTERTOSTRING = 3,
    PARAMETERTYPE_POINTER = 4,
    PARAMETERTYPE_GUID = 5
};

struct ParameterDescToolSide;

struct ParameterDescRunTime
{
    ParameterDirection parameterDirection;
    ParameterType parameterType;
    double minExtremeValue;
    double maxExtremeValue;
    ParameterDescToolSide *pParameterDescToolSide;
};

// -------------------------------------------------------------------------------------
// PlugInDescRunTime -- the run-time-type record for one registered plug-in. Forms an
// intrusive singly-linked list inside the registry. Layout grounded in
// PlugInRegistry::GetPlugInHandle @0x82B6A908 and RegisterPlugInRunTime @0x82B6A938:
//   ...                                  (object header / v-tables / construct hooks)
//   +0x24  listNode   (the link field; the registry stores &listNode as its node handle,
//                    and the public "handle" is node = &listNode - 0x24)
//   +0x28  muId     (the registration id, compared in GetPlugInHandle)
//   +0x32  mbSeq    (byte; the registry's running id counter snapshotted here)
//
// The registry threads nodes by their +0x24 link; GetPlugInHandle walks links and
// returns the owning PlugInDescRunTime (link - 0x24).
// -------------------------------------------------------------------------------------
class PlugInDescRunTime
{
public:
    // ⭐ FULLY TYPED (descriptor-record wave 2026-08-28; the field-by-field consumer
    // proof is progress/scratch_dossiers/plugindesc_layout_codex.md, cross-checked
    // against the X360 audio PDB rw::audio::core::PlugInDescRunTime
    // [sizeof=52] names). Console offsets in the comments; host layout is the natural
    // pointer widening -- every consumer reads BY NAME now (the former Voice.cpp /
    // PlugIn.cpp local views over the opaque header are retired with this).
    // DecFIGS plugin.h:1110 declares the create callback's bool contract.
    // ARTIST 0x82B6A868..0x82B6A874 dispatches descriptor +0x08 with the
    // stage and its optional constructor parameters, then tests the low byte.
    const char *pName;               // +0x00 (rodata-proven: points at the plug-in name)
    void *pGetSize;                  // +0x04 -- u32(*)(const PlugInConfig*) (Voice::CreateInstance @0x82B6ECA0)
    bool (*CreateInstance)(PlugIn*, void*); // +0x08
    void *pPreProcess;               // +0x0C -- nullable; copied into the stage slot (@0x82B6EE44)
    void *pProcess;                  // +0x10 -- copied into the stage slot (@0x82B6EE28)
    ChannelMapPair *pChannelMaps;               // +0x14
    ParameterDescRunTime *pParameterDescRunTime; // +0x18
    void *pEventDescRunTime;         // +0x1C runtime event metadata
    void *pPlugInDescToolSide;       // +0x20 (zero in all 25 console records)
    void *listNode;                    // +0x24 -- intrusive next link (PDB listNode)
    u32 muId;                        // +0x28 -- registration id fourcc (PDB guid)
    u8 mu8PlugInType;                // +0x2C -- stage classification (<=3 marks the source stage, @0x82B6EDD0)
    u8 mu8NumConstructorParameters;  // +0x2D (PDB name; unproven-consumer)
    u8 mu8NumAttributes;             // +0x2E (same)
    u8 mu8NumEvents;                 // +0x2F (same)
    u8 mbVariableInputChannels;      // +0x30 (same)
    u8 mbVariableOutputChannels;     // +0x31 (same)
    char mbSeq;                      // +0x32 -- registry sequence snapshot (@0x82B6A998)
};

// -------------------------------------------------------------------------------------
// PlugInRegistry owns the runtime descriptor list and its registration order.
// The Xbox 360 audio PDB gives the five members of this 24-byte registry.
class PlugInRegistry
{
public:
    typedef PlugInDescRunTime *PlugInHandle;

    static PlugInRegistry *CreateInstance(System *system);
    PlugInHandle GetPlugInHandle(u32 guid) const;
    PlugInHandle RegisterPlugInRunTime(PlugInDescRunTime *info);

private:
    friend class System;

    PlugInDescRunTime *GetPlugInDescRunTimeFromNode(ListNode *node) const;

    ListQueue mPlugInDescRunTimeList;
    ListNode *mpEnumerator;
    System *mpSystem;
    u8 mCurrentRegistryIndex;
};

// -------------------------------------------------------------------------------------
// System -- the owning rwaudio sub-system: the hub every audio-core family hangs off
// (the singleton is System::spInstance, ARTIST 0x83271928, defined in System.cpp). The layout below is the
// FULL System (rwaudio PDB reconcile, wave E -- see the FLAG note over the member list);
// the bodies live in System.cpp. The deferred-command ring (mpDeferredRingBase +
// muDeferredRingCursor) is the queue PlugIn::SetAttribute / Voice::Release / etc. push
// {handler, args...} records into (8-24 bytes each on the X360); ExecuteCommands replays
// it once per audio frame: it calls each record's leading handler with the record's own
// address and advances the byte cursor by the handler's return. THE RING CONTRACT: a
// record's producer advance and its handler return are the SAME value, and on the host
// that value is the HOST sizeof of the record struct (the X360 immediates are console
// record sizes that do not survive pointer widening). The full producer/handler table
// with the asm evidence lives in scratchpad/waveF/audio_ring.spec.md.
//
// New2<T> is the templated allocate-and-default-construct helper (mangled
//   ??$New2@VPlugInRegistry@...@System@... ); its three X360 instantiations belong to
// the native SDK common object and share one template in System.cpp.
// -------------------------------------------------------------------------------------
class System
{
public:
    // Allocate-and-default-construct. The audio PDB's line records put the body in system.h (2781..2792; this tree's System
    // lives in this header), so it follows the class below; System.cpp instantiates it for the four types ARTIST keeps out
    // of line and the AEMS object's copy is inlined into the sample-player factory.
    template <class T>
    void New2(T **ppThis, const char *name, unsigned size,
              unsigned alignment, EA::Allocator::ICoreAllocator *pAllocator);

    // Placement-construct the System's leaf fields: clear the expelled-voice list head and
    // the timer-task list head, default-construct the embedded TimerManager, and wire the
    // object table pointer. (The full CreateInstance allocate-and-init path is a separate
    // ledger function.) X360 @0x82B6DD20.
    System();

    // Allocate the singleton System (align 16) through `allocator`, placement-construct it
    // (System()), carve the two mutexes + the two thread-id slots from the allocation
    // tail, allocate the first VoiceListNode entry and the deferred-command ring
    // (`commandBufferSize` bytes), and seed every field. Publishes spInstance (BEFORE
    // the mutexes are initialised, and it is NOT cleared on the failure path -- both
    // faithful to the asm). Returns the System, or null when any allocation fails (the
    // partial allocations are freed). X360 @0x82B6F420. Full per-store map:
    // scratchpad/waveE/AudioSystem.spec.md.
    static System *CreateInstance(EA::Allocator::ICoreAllocator *allocator,
                                  u32 commandBufferSize);

    // Tear the System down: queue a deferred ReleaseHandler record into the ring, pump
    // ExecuteCommands (sleeping 1ms per lap, the command mutex held) until the ring is
    // empty and miRefCount drains to 0, then release the XMA contexts, the three
    // registries, the profiler, the TimerManager, the ring + voice-node allocations and
    // finally the System block itself; spInstance is cleared. (The X360 r3 return is a
    // dead unlock-result passthrough -- modelled void, same as Lock/Unlock.)
    // X360 @0x82B6F998.
    static void Release(System *self);

    // The audio-frame pump: under the system lock, tick every ITask on the timer list and
    // the TimerManager's due timers; then (unlocked) expel fully-faded voices; then (locked
    // again) replay the deferred-command ring, latch the ring high-water mark, advance
    // muFrameCounter; finally run the deferred-removal timer phase + defragment. The three
    // phases' CPU cycle costs land in muTimerExecutionCpuTicks / muExpelVoicesCpuTicks /
    // muCommandExecutionCpuTicks. (X360 r3 return = dead unlock-result passthrough --
    // modelled void.) X360 @0x82B6F6D0.
    void ExecuteCommands();

    // Lazily construct the file-scope Profiler singleton (vtable install + field seeding,
    // time source = this System) and cache it at mpProfiler (@+0x34). X360 @0x82B6DE08.
    Profiler *GetProfiler();

    // The mastering SubMix plug-in (@+0x24). The X360 audio PDB lists System::GetMasteringSubMix (and SetMasteringSubMix);
    // ARTIST keeps one out-of-line copy that ICF folds with other `lwz r3,0x24(r3) ; blr` getters (0x82AD4F88, called
    // by the AEMS sample-player factory at 0x82B724D4).
    PlugIn *GetMasteringSubMix();
    // DWARF system.h:394, out of line on ARTIST (folded `stw r4,0x24(r3) ; blr`, 0x82B6BEA0, called at 0x826D8B4C).
    void SetMasteringSubMix(PlugIn *pSubMix);

    // DWARF system.h:2567 (header-inline, local pCommand system.h:2575): hand out the next `sizeOfCommand` bytes of the
    // command ring and advance the cursor before the caller fills the record in (ARTIST 0x826DA798: cursor load,
    // base load, add, cursor += 0x10, cursor store).
    Command *GetCommandSlot(int sizeOfCommand);

    // X360 audio PDB system.h:2607 (header-inline): queue a command that holds only its handler and object.
    void SetHandler(int (*pHandler)(Command *), void *pThis);

    // X360 audio PDB system.h:2618 (header-inline): the same with the event's parameters behind the record.
    template <class T>
    void SetParamHandler(T *pParams, int (*pHandler)(Command *), void *pThis);

    // X360 audio PDB system.h:2631 (header-inline): a handler's object and its own command record.
    template <class T, class TCommand>
    static void HandlerGetThis(Command *pCommand, T **ppThis, TCommand **ppThisCommand);

    // X360 audio PDB (header-inline): the scratch stack, the System's first word.
    StackAllocator *GetStackAllocator() { return static_cast<StackAllocator *>(mpObjectTable); }

    // X360 audio PDB system.h:903, :988, :1057 (header-inline): the mixer thread's settings.
    int GetThreadProcessor() const { return mucThreadProcessor; }
    int GetThreadPriority() const { return miThreadPriority; }
    unsigned int GetThreadStackSize() const { return muThreadStackSize; }

    // X360 audio PDB system.h:2500 (header-inline): the output rate, and the timer period of one mix frame.
    void SetSampleRate(f32 sampleRate);

    // Free `mem` back through `allocatorOverride` (or, when null, the System's own
    // ICoreAllocator @+0x14). Grounded in Free @0x82B6BE48: v3 = a3 ? a3 : this->mpAllocator;
    // v3->vtable[Free](v3, mem, 0). The third argument is an OPTIONAL ALLOCATOR OVERRIDE
    // (the asm dispatches through it directly), not a flag word -- every call site passes 0.
    void Free(void *mem, EA::Allocator::ICoreAllocator *allocatorOverride);

    // Allocate `size` bytes through `allocatorOverride`, or the System's ICoreAllocator
    // (slot +0x14) when null -- the exact allocate counterpart of Free. Bodied in
    // System.cpp from the XEX-decoded @0x82B6BE18 (2026-08-25; the r7 argument the old
    // declaration guessed to be "flags" is the allocator override, tested for null just
    // like Free's -- the real flag word is the constant 1, alignment offset 0). Callers:
    // CMpegBase::AllocateSynth @0x82B8BFF0, EaXmaDec::AllocateResources @0x82B8F580
    // (both pass 0 -> the System's own allocator).
    void *Alloc(u32 size, const char *name, u32 align, EA::Allocator::ICoreAllocator *allocatorOverride);

    // Unlink `voice` from the System's expulsion-candidate bookkeeping. The body lives in
    // the System TU (mangled ?RemoveVoiceFromExpulsionCandidateList@System@core@audio@rw@@);
    // declared here because Voice::RemoveActiveVoice @0x82B6C1A8 calls it (r3=System, r4=voice).
    static void RemoveVoiceFromExpulsionCandidateList(System *self, Voice *voice);

    // Take / release the audio-core System mutex that guards the shared voice/module-bank
    // registries and the deferred-command ring. The bodies live in the System TU (mangled
    // ?Lock@System@core@audio@rw@@ / ?Unlock@System@core@audio@rw@@); declared here (r3=System)
    // because the game AEMS code (Snd9::Aems::BeginRemoveModuleBank / IsModuleBankRemoved)
    // and the RWAC scoped-lock guard bracket their registry walks with them.
    void Lock();
    void Unlock();

    // ---- additional System-TU bodies (grounded in the System.cpp disassembly) ----

    // Xbox physical-memory default hooks (installed lazily by PhysicalAlloc). @0x82B6BE88 /
    // @0x82B6BE98. DefaultPhysicalAlloc forwards to XPhysicalAlloc(size, MAXULONG_PTR, align,
    // protect); DefaultPhysicalFree tail-calls XPhysicalFree(block).
    static void *DefaultPhysicalAlloc(u32 size, u32 align, u32 protect, const char *pName);
    static void DefaultPhysicalFree(void *block);

    // Allocate/free through the physical hooks (@+0x18/+0x1C), seeding them to the defaults
    // on first use. @0x82B6DCD8 / @0x82B6BE70.
    static void *PhysicalAlloc(System *self, u32 size, u32 align, u32 protect,
                               const char *pName);
    static void PhysicalFree(System *self, void *block);

    // Take / release the command-execution mutex (@+0x48; distinct from the +0x4C system
    // mutex used by Lock/Unlock). @0x82B6BCA0 / @0x82B6BCB0.
    void ExecuteCommandsLock();
    void ExecuteCommandsUnlock();

    // Query the current-lock hook (@+0x3C); 0 when unset. @0x82B6BD10.
    bool IsLocked() const;

    // Under a scratch mutex, test whether command `commandId` has been executed
    // (commandId < the executed-frame counter @+0x10E4). @0x82B6BD30.
    static bool IsCommandComplete(System *self, u32 commandId);

    // Lazily create + return the plug-in registry (@+0x28). @0x82B6DDC0.
    static PlugInRegistry *GetPlugInRegistry(System *self);

    // Lazily create + return the decoder registry (@+0x2C). @0x82B6DD78 (dossier
    // re-exported for the RWAC/AEMS factory registration pass, 2026-08-28): the exact
    // sibling of GetPlugInRegistry -- DecoderRegistry::CreateInstance(spInstance)
    // on first use, cached at mpDecoderRegistry.
    static DecoderRegistry *GetDecoderRegistry(System *self);

    // Deferred-teardown handler queued into the command ring by Release: release every
    // active voice, then every voice on the expelled list. Returns its own record size --
    // host sizeof(Command) (X360: 8) per the ring contract. @0x82B6EA50.
    static int ReleaseHandler(Command *cmd);

    // How many still need the System; Release waits until it is zero. Bodies: PS3 0xE15698, 0xE156AC.
    void AddRef() { ++miRefCount; }
    void DecRef() { --miRefCount; }

    // Remove the manager's timer (@+0x60). @0x82B6EB80.
    static void RemoveTimer(System *self, TimerHandle *handle);

    // Publish the calling thread's id into the thread-id slot (@+0x54). @0x82B6BCB8.
    static System *SetRwAudioCoreThreadId(System *self, u32 *pThreadId);

    // Record which hardware thread the audio update runs on (@+0x10FA). @0x82B6BC98.
    static System *SetThreadProcessor(System *self, u8 processor);

    // Swap the lock/unlock hooks (@+0x40/+0x44) over to the Csis mutex primitives. @0x82B6FC50.
    static System *VectorToCsisMutex(System *self);

    // The singleton accessor, DWARF system.h:1288 `System *GetInstance()`. Inline: neither
    // ARTIST nor the PS3 build has a copy, and the BrnSoundUnity DWARF records it inlined in
    // GenericRwacFactory's constructor and AddRegistry, AemsRWSampleFactory's constructor and
    // Module::Prepare. Code outside System reads the singleton through it.
    static System *GetInstance() { return spInstance; }

    // DWARF system.h:343 `int GetCommandBufferHighWater() const` (ARTIST Environment::Update 0x826D75D8).
    int GetCommandBufferHighWater() const { return muDeferredRingHighWater; }
    // Audio PDB system.h:3073; Release inlines it at ARTIST 0x82B6FA2C.
    // Two returns: Release builds the bool before testing it (cntlzw / rlwinm., 0x82B6FA30).
    bool CommandBufferEmpty() const { if (muDeferredRingCursor == 0) return true; return false; }
    // DWARF system.h:1240, header-inline (PS3 system.h:1249).
    void Assert(const char *pExpression, const char *pInfo, const char *pFile, int line) const
    {
        mpAssertImplementation(this, pExpression, pInfo, pFile, line);
    }

private:
    // The singleton: DWARF system.h:3112 `static System *spInstance` (private), PS3
    // _ZN2rw5audio4core6System10spInstanceE, the X360 audio MAP
    // ?spInstance@System@core@audio@rw@@0PAV1234@A. ARTIST 0x83271928 (IDA off_83271928).
    // Published by CreateInstance, cleared by Release; defined in System.cpp.
    static System *spInstance;

    // Walk the expel-after-decay candidate list; expel each fully-faded voice and compact
    // the list. @0x82B6EAD0. The X360 audio MAP's ?UpdateExpellingVoices@System@core@audio@rw@@AAAXXZ:
    // a private, non-static void member (ARTIST leaves r3 untouched on the empty-list path).
    void UpdateExpellingVoices();

public:

    // ----------------------------------------------------------------------------------
    // Layout. The +0xNN annotations are the X360 (32-bit-pointer) offsets from the asm and
    // are documentary only; members are declared with x64 widths so only the ORDER is
    // load-bearing, and every access is by name.
    //
    // FLAG (rwaudio PDB reconcile, wave E -- the X360 audio PDB,
    // rw::audio::core::System [sizeof=256]): the PDB names the ENTIRE layout. The Burnout
    // System == the audio PDB's System with a 0x1000-byte insert at +0xA8 (the inline
    // expel-after-decay Voice* array + its count), i.e. every tail field maps at
    // Burnout-offset == PDB-offset + 0x1004; verified store-for-store against
    // CreateInstance @0x82B6F420 / ExecuteCommands @0x82B6F6D0 / Release @0x82B6F998
    // (mCommandBufferSize/mCommandIndex/mCommandBufferHighWater/mSystemTimerPeriod/
    // mSampleRate/mCpuFrequency/mCpuLoadLimit/the five CpuTicks/mCommandTimeStamp/
    // mRefCount/mThreadPriority/mThreadStackSize/mNumActiveVoices/mMaxActiveVoices/
    // mProcessor/mDebugFeatures all line up exactly). Members ALREADY NAMED by earlier
    // waves keep their committed names (the PDB name rides in the comment) because the
    // in-flight plug-in WIP elsewhere in this directory also uses them; NEW members adopt
    // convention-prefixed PDB names. Two hook slots (+0x10AC/+0x10B0) are PDB-mapped but
    // untouched by any ARTIST body we have -- they are typed void* and flagged as such.
    // ----------------------------------------------------------------------------------
    void *mpObjectTable;                          // +0x00  (PDB: StackAllocator *mpStackAllocator -- the ctor
                                                  //   points it at the static 4-word StackAllocator
                                                  //   {mpSystem,mpUpperLimit,mpLowerLimit,mpTop} @dword_83271930;
                                                  //   Mixer::Mixer @0x82B6D880 seeds it; AiffWriter/Delay read
                                                  //   slot [3] (mpTop) as the scratch-stack top)
    // +0x04  DWARF system.h:3071, the assert sink Assert() calls (ARTIST SpliceManager::LoadSplice 0x826C3368 `lwz r10, 4(r3)`).
    void (*mpAssertImplementation)(const System *, const char *, const char *, const char *, int);
    f64 mfSystemTime;                             // +0x08  (PDB: mSystemTime; CreateInstance seeds 0.0
                                                  //   (dbl_82001CA8); the Profiler samples it -- via its
                                                  //   mpTimeSource=System -- as its wall clock)
    ListDStack mExpelledVoiceList;               // +0x10  (PDB: ListDStack mExpelledVoiceList) expelled Voice list
    EA::Allocator::ICoreAllocator *mpAllocator;  // +0x14  (PDB: mpAllocator) the sub-system allocator
    PhysicalAllocHook mpfnPhysicalAlloc;         // +0x18  (PDB: mpPhysicalAlloc) lazy-seeded physical alloc hook
    PhysicalFreeHook mpfnPhysicalFree;           // +0x1C  (PDB: mpPhysicalFree) lazy-seeded physical free hook
    char *mpDeferredRingBase;                     // +0x20  (PDB: mpCommandBuffer) deferred-command ring base
    PlugIn *mpMasteringSubMix;                    // +0x24  (PDB: mpMasteringSubMix; CreateInstance zeroes it --
                                                  //   no other System-TU access)
    PlugInRegistry *mpPlugInRegistry;            // +0x28  (PDB: mpPlugInRegistry) lazily-created plug-in registry
    DecoderRegistry *mpDecoderRegistry;          // +0x2C  (PDB: mpDecoderRegistry; Release frees it through its
                                                  //   own +0x0C mpSystem back-pointer's allocator)
    EncoderRegistry *mpEncoderRegistry;          // +0x30  (PDB: mpEncoderRegistry; same teardown shape)
    Profiler *mpProfiler;                        // +0x34  (PDB: mpProfiler; GetProfiler lazily points it at the
                                                  //   file-scope singleton; Release invokes its vt[0])
    EA::Jobs::JobScheduler *mpJobScheduler;      // +0x38  (PDB: mpJobScheduler; only zeroed in this build)
    SystemMutexIsLockedHook mpfnIsLocked;        // +0x3C  (PDB: mMutexIsLockedFn) "is locked" hook (0 = unset)
    SystemMutexHook mpfnLock;                    // +0x40  (PDB: mMutexLockFn) lock hook (0 = use mpSystemMutex)
    SystemMutexHook mpfnUnlock;                  // +0x44  (PDB: mMutexUnlockFn) unlock hook (0 = use mpSystemMutex)
    EA::Thread::Mutex *mpCommandMutex;           // +0x48  (PDB: mpExecuteCommandsMutex) guards ExecuteCommands;
                                                  //   points into the tail carve (see CreateInstance)
    EA::Thread::Mutex *mpSystemMutex;            // +0x4C  (PDB: mpMutex) the general system mutex; tail-carved
    void *mpLockThreadId;                        // +0x50  (PDB: mpLockThreadId; points at the 8-byte tail block
                                                  //   after the two carved mutexes)
    u32 *mppThreadId;                            // +0x54  (PDB: mpRwAudioCoreThreadId; points at the 4-byte tail
                                                  //   word -- SetRwAudioCoreThreadId writes through it)
    VoiceListNode *mppVoiceListNodes;          // +0x58  (PDB: VoiceListNode *mpVoiceListNodes) active-voice array
    ListDNode *mpTimerListHead;                  // +0x5C  (PDB: ListDStack mTimerList.phead -- the ITask list
                                                  //   ExecuteCommands ticks; each node lives at ITask +0x04 (X360))
    TimerManager mTimerManager;                   // +0x60  embedded profiling-timer manager
    // +0xA8  inline "expel after decay" candidate list (Voice::ExpelAfterDecay stores into
    // it at index muExpelAfterDecayCount). Capacity inferred from the 0xA8..0x10A8 gap
    // (1024 slots on the X360 image); indexed by name so the exact span is not load-bearing.
    // This array + its count are the Burnout-only insert relative to the audio PDB layout.
    Voice *mpExpelAfterDecayList[(0x10A8 - 0xA8) / 4];
    u32 muExpelAfterDecayCount;                   // +0x10A8  live entries in mpExpelAfterDecayList
    void *mpAssertHandler;                        // +0x10AC (PDB: bool (*mpAssertHandler)(const char*).
                                                  //   PDB-mapped only -- no ARTIST body we have touches it, so it
                                                  //   is typed opaque; give it the real signature when a body does)
    void *mpfnGetCsisLibraryType;                 // +0x10B0 (PDB: unsigned char (*mGetCsisLibraryType)().
                                                  //   PDB-mapped only, opaque -- as above)
    u32 muCommandBufferSize;                      // +0x10B4 (PDB: mCommandBufferSize; CreateInstance stores its
                                                  //   commandBufferSize argument here)
    u32 muDeferredRingCursor;                     // +0x10B8 (PDB: mCommandIndex) byte cursor into the command ring
    u32 muDeferredRingHighWater;                  // +0x10BC (PDB: mCommandBufferHighWater; ExecuteCommands latches
                                                  //   the max cursor seen before each ring reset)
    f32 mfSystemTimerPeriod;                      // +0x10C0 (PDB: mSystemTimerPeriod; passed in f1 to every
                                                  //   ITask::Execute by ExecuteCommands)
    f32 mfSampleRate;                             // +0x10C4 (PDB: mSampleRate; CreateInstance seeds 0.0f)
    f32 mfCpuClockRate;                           // +0x10C8 (PDB: mCpuFrequency; CreateInstance seeds 1.0f,
                                                  //   CpuLoadBalancer::Init later seeds 3.2e9)
    f32 mfCpuLoadPercent;                         // +0x10CC (PDB: mCpuLoadLimit; CreateInstance seeds 90.0f; read
                                                  //   by CpuLoadBalancer::Balance's cull gate)
    u32 muMixerCpuTicks;                          // +0x10D0 (PDB: mMixerCpuTicks; CreateInstance zeroes)
    u32 muCommandExecutionCpuTicks;               // +0x10D4 (PDB: mCommandExecutionCpuTicks; ExecuteCommands'
                                                  //   ring-replay phase cycle cost)
    u32 muTimerExecutionCpuTicks;                 // +0x10D8 (PDB: mTimerExecutionCpuTicks; ExecuteCommands' two
                                                  //   timer phases' summed cycle cost)
    u32 muBalanceCycles;                          // +0x10DC (PDB: mLoadBalancerCpuTicks) last CpuLoadBalancer cost
    u32 muExpelVoicesCpuTicks;                    // +0x10E0 (PDB: mExpelVoicesCpuTicks; UpdateExpellingVoices cost)
    u32 muFrameCounter;                           // +0x10E4 (PDB: mCommandTimeStamp; CreateInstance seeds 1;
                                                  //   ExecuteCommands increments; IsCommandComplete compares)
    volatile s32 miRefCount;                      // +0x10E8 (PDB: volatile int mRefCount; Release pumps the ring
                                                  //   until it drains to <= 0)
    s32 miThreadPriority;                         // +0x10EC (PDB: mThreadPriority; CreateInstance seeds 15)
    u32 muThreadStackSize;                        // +0x10F0 (PDB: mThreadStackSize; CreateInstance zeroes)
    u16 muActiveVoiceCount;                       // +0x10F4 (PDB: mNumActiveVoices) live mppVoiceListNodes entries
    u16 muActiveVoiceCapacity;                    // +0x10F6 (PDB: mMaxActiveVoices) mppVoiceListNodes capacity
    u8 mucCommandsExecuting;                      // +0x10F8 (PDB: mCommandsExecuting; PDB-mapped -- untouched by
                                                  //   the bodies reconstructed so far)
    u8 mucMutexLockAttempted;                     // +0x10F9 (PDB: mMutexLockAttempted; PDB-mapped -- as above)
    u8 mucThreadProcessor;                        // +0x10FA (PDB: mProcessor; CreateInstance seeds 4)
    u8 maucDebugFeatures[6];                      // +0x10FB..0x1100 (PDB: mDebugFeatures[6]; CreateInstance
                                                  //   memsets all six to 1)
};

inline Command *System::GetCommandSlot(int sizeOfCommand)
{
    Command *pCommand = reinterpret_cast<Command *>(mpDeferredRingBase + muDeferredRingCursor);
    muDeferredRingCursor += sizeOfCommand;
    return pCommand;
}

inline void System::SetHandler(int (*pHandler)(Command *), void *pThis)
{
    Command *pCommand = GetCommandSlot(sizeof(Command));
    pCommand->handler = pHandler;
    pCommand->pObject = pThis;
}

template <class T>
inline void System::SetParamHandler(T *pParams, int (*pHandler)(Command *), void *pThis)
{
    Command *pCommand = GetCommandSlot(sizeof(Command) + sizeof(T));
    pCommand->handler = pHandler;
    pCommand->pObject = pThis;
    *reinterpret_cast<T *>(pCommand + 1) = *pParams;
}

template <class T, class TCommand>
inline void System::HandlerGetThis(Command *pCommand, T **ppThis, TCommand **ppThisCommand)
{
    *ppThis = static_cast<T *>(pCommand->pObject);
    *ppThisCommand = static_cast<TCommand *>(pCommand);
}

// New2<T> -- the templated allocate-and-default-construct helper. The audio PDB lists instantiations in several objects
// (New2<Snd9::AemsStandardSamplePlayer> in the AEMS object: params this, ppThis, name, size, alignment, pAllocator, no
// locals). Behaviour, identical in every instantiation (New2<Decoder> @0x82B6C2D0, New2<PlugInRegistry> @0x82B6C350,
// New2<Voice> @0x82B6E140): size 0 -> sizeof(T); allocate through System::Alloc(size, name, alignment, pAllocator) (a null
// allocator selects the System's own); store the result through `ppThis` both before and after construction,
// constructing only when non-null.
template <class T>
inline void System::New2(T **ppThis, const char *name, unsigned size, unsigned alignment,
                         EA::Allocator::ICoreAllocator *pAllocator)
{
    if (!size)
        size = sizeof(T);
    *ppThis = static_cast<T *>(Alloc(size, name, alignment, pAllocator));
    if (*ppThis)
        *ppThis = new (*ppThis) T;
}

inline void System::SetSampleRate(f32 sampleRate)
{
    mfSampleRate = sampleRate;
    mfSystemTimerPeriod = 256.0f / sampleRate;
    mTimerManager.mfCallbackTime = mfSystemTimerPeriod;
}

inline void PlugIn::SetAttribute(System *pSystem, int attribute, f32 value)
{
    PlugInSetAttributeCommand *pCommand =
        static_cast<PlugInSetAttributeCommand *>(pSystem->GetCommandSlot(sizeof(PlugInSetAttributeCommand)));
    pCommand->handler = &PlugIn::SetAttributeHandler;
    pCommand->pObject = this;
    pCommand->miIndex = attribute;
    pCommand->mfValue = value;
}

} // namespace core
} // namespace audio
} // namespace rw
