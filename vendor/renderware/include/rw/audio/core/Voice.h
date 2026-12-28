#pragma once

// =====================================================================================
// rw::audio::core::Voice
//
// EARenderWare "rwaudio" mixing voice: the run-time object that owns a chain of PlugIn
// stages (a decoder/source stage plus effect stages), is inserted into the System's
// priority-sorted active-voice list, and is torn down through the System's deferred
// command ring. A Voice is a plain (non-polymorphic) object allocated as a single block
// that also carries, inline behind its fixed header, its per-stage PlugIn* pointer array,
// its per-stage record array, and the placement-constructed PlugIn instances themselves.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// offset, width and side-effect. There is NO DecFIGS DWARF for this type. Sibling to the committed
// rw::audio::core homes (PlugIn, PlugInRegistry, Decoder, TimerManager, ...). NOTE: this is
// rw::audio::core::Voice, NOT the CgsSound::Logic::Voice in CgsVoice.h.
//
// LAYOUT NOTE (X360 byte offsets, from the asm). The compile target is x64 PC, so pointer
// members widen; the +0xNN annotations describe the X360 image and are reached only by
// named member -- only the member ORDER is load-bearing. The trailing arrays and the
// packed PlugIn instances form a hand-rolled sub-allocation inside the one block, so
// CreateInstance computes their positions arithmetically (offsetof/sizeof/alignment), the
// same layout the asm builds by hand.
//   +0x00  mCpuCycleAverager     (overridden with 800.0 for a fresh voice, 0 for a silenced one)
//   +0x10  mpSystem              (owning System)
//   +0x14  mpName                ("Unknown" by default)
//   +0x18  mpPlugInLocationDescs           (points at the inline per-stage record array in this block)
//   +0x1C  mExpelNode            (intrusive node in System::mExpelledVoiceList)
//   +0x24  mPitch              (f32, init 1.0)
//   +0x28  mDecaySamples           (f32, init 0.0)
//   +0x2C  mDecayEatenSamples             (f32, init 0.0)
//   +0x30  mExpelAfterDecaySamples             (f32, init 0.0; ExpelAfterDecay copies mDecaySamples here)
//   +0x34  mCreationTimeStamp         (snapshot of System::muFrameCounter at create time)
//   +0x38  mPriority            (f32, init 100.0; SetPriorityHandler writes here)
//   +0x3C  mCpuTicks   (init 0; zeroed on expel; Mixer::Execute's raw frame cost)
//   +0x40  mSize           (total allocation size; also the active-node key)
//   +0x44  mNumPlugIns          (plug-in stage count)
//   +0x45  mDiscontinuityPlugIn             (init 0)
//   +0x46  mInputPlugInStartPoint    (init 0xFF; index of the source/decoder stage, or 0xFF)
//   +0x47  mState              (0=active, 1=decaying, 2=expelled)
//   +0x48  mProcessingStage      (byte sort key for the active-voice list)
//   +0x49  mExpelReason     (init 0)
//   +0x4C  mpPlugIns[mNumPlugIns] (trailing PlugIn* array -- the stage instances)
// =====================================================================================

#include "types.hpp" // f32, s8, u8, u16, u32, s32

#include "rw/audio/core/private/pbase.h" // CpuCycleAverager
#include "rw/audio/core/PlugIn.h" // System, PlugIn, PlugInDescRunTime (+ Voice/link fwd decls)

namespace rw
{
namespace audio
{
namespace core
{


// -------------------------------------------------------------------------------------
// VoiceListNode -- one 8-byte entry (on X360) of System::mppVoiceListNodes, the priority-
// sorted array of live voices. size snapshots the voice's mSize. Reached only by
// name / array index, so its (widening) size is not layout-critical.
// -------------------------------------------------------------------------------------
struct VoiceListNode
{
    Voice *pVoice; // +0x00
    u32 size;      // +0x04 (== Voice::mSize at insert time)
};

// -------------------------------------------------------------------------------------
// PlugInLocationDesc -- one per-stage record, laid out inline (12-byte stride on X360) in the
// Voice block at mpPlugInLocationDescs. CreateInstance copies the stage descriptor's pre-process /
// process hooks here and records the stage's sample count.
// -------------------------------------------------------------------------------------
struct PlugInLocationDesc
{
    void *pPreProcess;  // +0x00 (from PlugInDescRunTime +0x0C)
    void *pProcess;     // +0x04 (from PlugInDescRunTime +0x10)
    u16 instanceSize;   // +0x08 (low 16 bits of the stage's GetSize())
    u16 mPad0A;          // +0x0A
};

// -------------------------------------------------------------------------------------
// PlugInConfig -- one entry of the stage-configuration array handed to CreateInstance
// (12-byte stride on X360). Voice passes each entry to the descriptor's GetSize hook
// and to PlugIn::CreateInstance.
// -------------------------------------------------------------------------------------
struct PlugInConfig
{
    // ⭐ (phase-D probe crash root-cause, 2026-08-28): the +0x00 word is the stage's
    // CREATE CONTEXT POINTER -- the console PlugIn::CreateInstance reads this SAME
    // record as its `a4` (context at +0, init byte at +8); the splice staging's
    // config literals ({&1.0f,'SnP1',1}...) put the ctor-param float pointer here.
    // The former separate 'PlugInCreateDesc' host view diverged from this layout on
    // x64 (its +8 byte landed INSIDE the widened plugInHandle pointer -- a garbage channel
    // count that overran the mixer), so the view is RETIRED and the create path
    // reads THIS record by name.
    void *pConstructorParams;             // +0x00 -- the create-context pointer (0 when unused)
    PlugInDescRunTime *plugInHandle;   // +0x04 -- describes this stage's plug-in
    u8 outputChannels;       // +0x08 -- channel byte loaded by PlugIn::CreateInstance
};

#if defined(D_PLATFORM_X360)
CGS_STATIC_ASSERT(offsetof(PlugInConfig, outputChannels) == 8, "ARTIST voice stage channel byte");
CGS_STATIC_ASSERT(sizeof(PlugInConfig) == 12, "ARTIST voice stage config stride");
#endif

// The audio PDB's ExpelReason: why a voice was expelled (Voice +0x49).
enum ExpelReason
{
    EXPELREASON_NOTEXPELLED = 0,
    EXPELREASON_ERROR = 1,
    EXPELREASON_CPULIMIT = 2,
    EXPELREASON_PLAYBACKOVER = 3
};

// -------------------------------------------------------------------------------------
// Voice -- see the file header for the byte layout. Plain object (no vtable).
// -------------------------------------------------------------------------------------
class Voice
{
public:
    // Constructs the averager, whose constructor clears its slot switcher: the one store of
    // System::New2<Voice> @0x82B6E140 (CreateInstance writes every other field afterwards).
    Voice() {}

    // @0x82B6EC50 -- allocate + lay out a voice for `numStages` stages, placement-construct
    // each stage's PlugIn, insert the create-handler command into the ring. Returns the
    // voice (and writes its plug-in array through outPlugIns) or null on failure.
    static Voice *CreateInstance(int processingStage, int numPlugIns, PlugInConfig *pPlugInConfigs,
                                 PlugIn ***pPlugInPtrs, System *pSystem);

    // @0x82B6C020 -- deferred handler: insert the voice into the priority-sorted active list
    // (growing it if full; else park the voice on the expelled list). Returns the record
    // size: X360 `li r3,8`, i.e. the CONSOLE sizeof -- on the host return
    // sizeof(Command) (16), which must equal the producer's cursor advance.
    static int CreateInstanceHandler(Command *cmd);

    // @0x82B6BFD8 -- begin a fade-out: latch the decay target and queue the voice on the
    // System's expel-after-decay candidate list (no-op if not currently active).
    static Voice *ExpelAfterDecay(Voice *self);

    // @0x82B6E030 -- silence + expel the voice immediately: reset its stage CPU counters,
    // drop it from the active list, and re-link it onto the expelled list.
    void ExpelImmediate(ExpelReason reason);

    // @0x82B6EEA0 -- queue a release command (ReleaseHandler) into the System ring.
    static Voice *Release(Voice *self);

    // @0x82B6E0F8 -- deferred handler: ReleaseImmediate(voice, 0). Returns the record size:
    // X360 `li r3,8` is the CONSOLE sizeof -- on the host return sizeof(Command)
    // (16), matching the producer's cursor advance.
    static int ReleaseHandler(Command *cmd);

    // @0x82B6DF38 -- tear down every stage PlugIn, unlink from the active/expelled lists
    // (unless keepInList), and free the voice block through the System allocator.
    static void ReleaseImmediate(Voice *self, u8 keepInList);   // DWARF voice.h:156 returns void

    // @0x82B6C1A8 -- remove the voice from the active list (compacting it) and from the
    // expulsion-candidate list. Returns 1 if it was present, 0 otherwise.
    static bool RemoveActiveVoice(Voice *self);  // DWARF voice.h:184 returns bool

    // @0x82B6EED0 -- queue a set-priority command (SetPriorityHandler) into the System ring.
    static Voice *SetPriority(Voice *self, f32 priority);

    // @0x82B6E128 -- deferred handler: write the queued priority into mPriority. Returns the
    // record size: X360 `li r3,0xC` is the CONSOLE sizeof -- on the host return
    // sizeof(VoiceSetPriorityCommand) (24), matching the producer's cursor advance.
    static int SetPriorityHandler(Command *cmd);

    bool IsExpelled() const { return mState == 2; }   // DWARF voice.h:489 (inlined in 0x8268A7E8)
    // The X360 audio PDB's Voice::ProvideCpuEstimate(float): raises the averaged cost to an estimate.
    // ARTIST carries it inline in ReverbIR1::ApplyReverbHandler.
    void ProvideCpuEstimate(f32 cycles)
    {
        if (mCpuCycleAverager.GetAverage() < cycles)
            mCpuCycleAverager.OverRide(cycles);
    }
    // The X360 audio PDB's Voice::AdjustDecaySamples(float) (its mDecaySamples is +0x28).
    void AdjustDecaySamples(f32 adjustment) { mDecaySamples += adjustment; }

    // ---- layout (X360 byte offsets in the file-header comment; x64 widths, by-name access) ----
    // Names and types: the X360 audio PDB.
    CpuCycleAverager mCpuCycleAverager; // +0x00 -- the voice's mix cost per frame (Mixer::Execute @0x82B6D900)
    System *mpSystem;      // +0x10
    const char *mpName;    // +0x14
    PlugInLocationDesc *mpPlugInLocationDescs; // +0x18
    ListDNode mExpelNode;        // +0x1C (the audio PDB's linklist node; head: System::mExpelledVoiceList)
    f32 mPitch;          // +0x24
    f32 mDecaySamples;       // +0x28
    f32 mDecayEatenSamples;         // +0x2C
    f32 mExpelAfterDecaySamples;         // +0x30
    u32 mCreationTimeStamp;     // +0x34
    f32 mPriority;        // +0x38
    s32 mCpuTicks; // +0x3C -- raw cycles of the last mix frame
    u32 mSize;       // +0x40
    u8 mNumPlugIns;       // +0x44
    u8 mDiscontinuityPlugIn;          // +0x45
    u8 mInputPlugInStartPoint; // +0x46 (audio PDB: uchar mInputPlugInStartPoint)
    u8 mState;           // +0x47
    u8 mProcessingStage;   // +0x48
    u8 mExpelReason;  // +0x49
    u8 mPad4A[2];          // +0x4A -- align the trailing pointer array
    PlugIn *mpPlugIns[1];  // +0x4C -- trailing flexible array: mNumPlugIns entries
};

// Every ARTIST CreateInstance that changes its decay carries this body inline, e.g.
// LowPassIir2::CreateInstance 0x82BA3130.
inline void PlugIn::SetDecay(f32 decay)
{
    mpVoice->AdjustDecaySamples(decay - mDecaySamples);
    mDecaySamples = decay;
}

} // namespace core
} // namespace audio
} // namespace rw
