// =====================================================================================
// rw::audio::core::Mixer -- member-function bodies.
//
// EARenderWare "rwaudio" mix executive. Reconstructed from BURNOUT_X360_ARTIST.XEX;
// the PowerPC asm is authoritative for every store. No LegacySrc reference source and no
// DecFIGS DWARF exist for this type; member names are the X360 audio PDB
// rw::audio::core::Mixer names (layout proof: rw/audio/core/Mixer.h header note).
//   Mixer::Mixer (placement ctor)         @0x82B6D880
//   Mixer::Execute                        @0x82B6D900
//   Mixer::ProcessInputPlugIns            @0x82B6A048 (REAL -- register decode:
//                                          mixer_voicepath_decode_codex.md section 1)
//   Mixer::HandleBufferStatusUnavailable  @0x82B69F78 (REAL -- section 2)
// =====================================================================================

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h" // System (the full layout) + PlugIn::mCpuTicks
#include "rw/audio/core/Voice.h"  // Voice / VoiceActiveNode / VoiceStageData

#include "types.hpp" // uintptr_t (the console's clrrwi alignment at host width)
#include <cstring> // memcpy / memset
#include <xtl.h>   // XMemSet (the XDK block fill ARTIST calls from HandleBufferStatusUnavailable, 0x82B6A01C)

namespace rw
{
namespace audio
{
namespace core
{

// The PPC timebase read (System.cpp owns the one definition; this TU keeps a local
// declaration, the Profiler.cpp / CpuLoadBalancer.cpp convention -- link-merged).
u32 GetCpuCycle();

namespace
{
    // The three static master SampleBuffer descriptors (X360 unk_83271940, stride
    // 0x114). Execute re-seeds and re-publishes all three every audio frame;
    // descriptor [0] is the master output the Dac interleaves.
    SampleBuffer sSampleBuffers[Mixer::KU_NUM_REGIONS];

    // The static mixer scratch arena (X360 unk_83271D00..0x83277500 == 0x5800 bytes;
    // the .bss block the console's clrrwi bounds arithmetic carves). Mixer::Mixer
    // seeds the StackAllocator's limits over it.
    u8 sMixerScratchArena[0x5800];

    // The console's `clrrwi rN, rN, 7` -- round an arena address down to 128 -- on the
    // host's own pointer width (the same original bounds arithmetic, not offset access).
    u8 *AlignDown128(u8 *apAddress)
    {
        return reinterpret_cast<u8 *>(
            reinterpret_cast<uintptr_t>(apAddress) & ~static_cast<uintptr_t>(0x7F));
    }

    // The stage process callback shape Execute dispatches out of the copied
    // VoiceStageData::mpProcess slot: (plugin, mixer, alreadyProcessedThisFrame).
    // Cast at the call site -- the console's own generic-dispatch site (bctrl
    // @0x82B6DA9C).
    typedef int (*VoiceStageProcessFn)(PlugIn *, Mixer *, int);

    // flt_820065E0 -- the 3-sample moving-average fold (1/3).
    const f32 KF_ONE_THIRD = 0.33333334f;

}

// -------------------------------------------------------------------------------------
// Mixer::Mixer @0x82B6D880 -- placement ctor over the Dac-allocated 0x30080 block: zero
// the four header stat fields, then seed the static StackAllocator (the 4-slot record
// System::mpObjectTable points at) over the static scratch arena and link the System
// singleton into it. The sample regions and the remaining header fields are NOT
// ctor-touched (Dac::CreateInstance links mpSystem; Execute writes the rest) --
// decode-attested.
// -------------------------------------------------------------------------------------
Mixer *Mixer::Mixer_ctor(Mixer *self)
{
    self->muMixerCpuCycles = 0;   // stwx 0 -> +0x3001C
    self->mbChannelCount = 0;     // stbx 0 -> +0x3002C
    self->mNumSamples = 0;        // stwx 0 -> +0x30020
    self->mfSampleRate = 0.0f;    // stfsx flt_82001CC0 -> +0x30024

    // table = (*off_83271928)->mpObjectTable; table->mpSystem = the singleton. The
    // arena bounds are the console's own clrrwi(.,7) alignment arithmetic at host
    // width: upper/top = align-down of the arena END, lower = align-down of base+0x7F
    // (== align-UP of the unaligned base). (The asm's `cmplwi 0x80` guard on the end
    // address is constant-true on the console image and folds away.)
    System *lpSystem = System::GetInstance();
    StackAllocator *lpStack = static_cast<StackAllocator *>(lpSystem->mpObjectTable);
    lpStack->mpSystem = lpSystem;
    u8 *lpUpper = AlignDown128(sMixerScratchArena + sizeof(sMixerScratchArena));
    lpStack->mpUpperLimit = lpUpper;   // stw -> slot [1]
    lpStack->mpTop = lpUpper;          // stw -> slot [3] (the live top starts at upper)
    lpStack->mpLowerLimit = AlignDown128(sMixerScratchArena + 0x7F); // slot [2]
    return self;
}

// -------------------------------------------------------------------------------------
// Mixer::Execute @0x82B6D900 -- the per-audio-frame mix walk (called only by Dac::Mix
// @0x82B96E80). Register-level decode in the .ida-exports dossier; the shape:
//   1. stamp the frame-start cycle; publish the params (+0x30018);
//   2. re-seed the three SampleBuffer descriptors over the sample regions and
//      re-publish them at mpSampleBuffer[0..2];
//   3. per active voice (params->mpVoiceListNodes x muNumVoices, both re-read each
//      lap): reset mfTotalPitch to 1.0, run the source stages (ProcessInputPlugIns)
//      unless the voice has none (mcSourceStageIndex == -1 starts the walk at stage 0
//      with status 1), then each remaining stage's process callback; a stage that
//      declines falls back to HandleBufferStatusUnavailable, and a hard decline stops
//      the voice's walk. A full pass latches mucFlag45 = mucNumStages. Stage-0 success
//      clears the voice's decay accumulator (mfParam2C). Per-stage and per-voice CPU
//      cycles land in PlugIn::mCpuTicks and the voice's 3-sample stat block.
//   4. stamp muMixerCpuCycles; return the LAST status (0 with zero voices -- the
//      Dac then emits silence, the faithful idle frame).
// -------------------------------------------------------------------------------------
int Mixer::Execute(Mixer *self, MixerExecuteParams *apParams)
{
    u32 luFrameStartCycle = GetCpuCycle();
    self->mpFormat = apParams;   // stw r31 -> +0x30018 (the execute-params / format slot)

    // The descriptor re-seed loop (0x82B6D958..0x82B6D994): all three regions, every
    // frame, with the src/dst/aux slots (the audio PDB's mpSampleBuffer[3]) re-pointed in order.
    for (u32 luRegion = 0; luRegion < KU_NUM_REGIONS; ++luRegion)
    {
        SampleBuffer *lpBuffer = &sSampleBuffers[luRegion];
        lpBuffer->mpSystem = self->mpSystem;
        lpBuffer->mpSamples = self->mBuffer[luRegion];
        lpBuffer->muStride = KU_FRAME_SIZE;
        lpBuffer->muUnk0C = 0;
        lpBuffer->mu8ChannelCapacity = KU_CHANNEL_CAPACITY;
        (&self->mpSrcBuffer)[luRegion] = lpBuffer;
    }

    int liStatus = 0;
    for (int liVoice = 0; liVoice < self->mpFormat->muNumVoices; ++liVoice)
    {
        VoiceActiveNode *lpNode = &self->mpFormat->mpVoiceListNodes[liVoice];
        u32 luVoiceStartCycle = GetCpuCycle();
        Voice *lpVoice = lpNode->mpVoice;
        VoiceStageData *lpStageData = lpVoice->mpStageData;
        self->mfResampleGain = 1.0f;

        int liStage;
        if (lpVoice->mcSourceStageIndex < 0xFF)
        {
            self->mdStreamTime = self->mpFormat->mfSystemTime;
            liStatus = ProcessInputPlugIns(self, lpStageData, lpNode, lpVoice);
            liStage = lpVoice->mcSourceStageIndex + 1;
        }
        else
        {
            liStage = 0;
            liStatus = 1;
        }
        self->mdStreamTime = self->mpFormat->mfSystemTime;

        if (liStatus == 1)
        {
            for (; liStage < lpVoice->mucNumStages; ++liStage)
            {
                u32 luStageStartCycle = GetCpuCycle();
                PlugIn *lpPlugIn = lpVoice->mpPlugIns[liStage];
                VoiceStageProcessFn lpfnProcess =
                    reinterpret_cast<VoiceStageProcessFn>(lpStageData[liStage].mpProcess);
                liStatus = lpfnProcess(lpPlugIn, self, liStage > lpVoice->mucFlag45);
                if (!liStatus)
                {
                    liStatus = HandleBufferStatusUnavailable(self, lpVoice, lpPlugIn, KU_FRAME_SIZE);
                    if (!liStatus)
                        break;
                }
                else if (liStage == 0)
                {
                    lpVoice->mfParam2C = 0.0f;
                }
                lpPlugIn->mCpuTicks = GetCpuCycle() - luStageStartCycle;
            }

            if (liStatus == 1)
                lpVoice->mucFlag45 = lpVoice->mucNumStages;
        }

        // Latch the voice's cycles and fold them into its three-sample moving average.
        u32 luVoiceCycles = GetCpuCycle() - luVoiceStartCycle;
        lpVoice->miLastFrameCpuTicks = static_cast<s32>(luVoiceCycles);
        f32 lfCycles = static_cast<f32>(luVoiceCycles);
        lpVoice->mfAverageCpuTicks =
            (lpVoice->mafCpuTickHistory[0] + lpVoice->mafCpuTickHistory[1] + lfCycles) * KF_ONE_THIRD;
        lpVoice->mafCpuTickHistory[lpVoice->muCpuHistoryIndex] = lfCycles;
        lpVoice->muCpuHistoryIndex = !lpVoice->muCpuHistoryIndex;
    }

    self->muMixerCpuCycles = GetCpuCycle() - luFrameStartCycle;
    return liStatus;
}

// -------------------------------------------------------------------------------------
// Mixer::ProcessInputPlugIns @0x82B6A048 -- run a voice's source/input stages: chunked
// pull (pre-process backwards from the source stage cascading the requested count,
// process forwards from stage 0), each good chunk appended into the aux region until a
// full 256-sample frame is assembled, then published into the dst slot and the src/dst
// pair ping-ponged. Register-level decode:
// progress/scratch_dossiers/mixer_voicepath_decode_codex.md section 1 (the terminate/
// publish tail re-verified from the raw XEX words in-session: EVERY termination path
// forces produced=256 and falls into the unconditional publish block).
// The incoming node (r5) is decode-attested UNUSED. The caller guarantees a valid
// source-stage index (Execute rejects the 0xFF sentinel first).
// -------------------------------------------------------------------------------------
int Mixer::ProcessInputPlugIns(Mixer *self, VoiceStageData *apStageData,
                               VoiceActiveNode * /*apNode -- r5, unused (attested)*/,
                               Voice *apVoice)
{
    // The pre-process callback shape from the copied VoiceStageData::mpPreProcess slot:
    // (plugin, mixer, alreadyProcessedThisFrame, requestedCount) -> the count handed to
    // the next lower stage. Cast at the call site (bctrl @0x82B6A124).
    typedef int (*VoiceStagePreProcessFn)(PlugIn *, Mixer *, int, int);

    u32 luTotalSamples = 0;
    u32 luSrcChannels = 0;
    int liStatus = 0;
    f32 lfSrcSampleRate = 0.0f;
    u32 luPass = 0;

    while (luTotalSamples < KU_FRAME_SIZE)
    {
        int liNumSamples = KU_FRAME_SIZE - luTotalSamples;
        int liRequested = 0; // what the last pre-process call was asked for
        self->mfResampleGain = 1.0f;

        // Pre-process from the source stage down to stage 0; each returned count is the next request.
        for (int liStage = apVoice->mcSourceStageIndex; liStage >= 0; --liStage)
        {
            u32 luStartCycle = GetCpuCycle();
            PlugIn *lpPlugIn = apVoice->mpPlugIns[liStage];
            liRequested = liNumSamples;
            VoiceStagePreProcessFn lpfnPreProcess =
                reinterpret_cast<VoiceStagePreProcessFn>(apStageData[liStage].mpPreProcess);
            liNumSamples = lpfnPreProcess(lpPlugIn, self, liStage > apVoice->mucFlag45, liNumSamples);
            if (liNumSamples >= KU_FRAME_SIZE)
                liNumSamples = KU_FRAME_SIZE;
            if (luPass == 0)
                lpPlugIn->mCpuTicks = 0;
            lpPlugIn->mCpuTicks += GetCpuCycle() - luStartCycle;
        }
        ++luPass;

        // Process from stage 0 up to the source stage.
        for (int liStage = 0; liStage <= apVoice->mcSourceStageIndex; ++liStage)
        {
            u32 luStartCycle = GetCpuCycle();
            PlugIn *lpPlugIn = apVoice->mpPlugIns[liStage];
            VoiceStageProcessFn lpfnProcess =
                reinterpret_cast<VoiceStageProcessFn>(apStageData[liStage].mpProcess);
            liStatus = lpfnProcess(lpPlugIn, self, liStage > apVoice->mucFlag45);
            if (!liStatus)
            {
                liStatus = HandleBufferStatusUnavailable(self, apVoice, lpPlugIn, liRequested);
                if (!liStatus)
                {
                    lpPlugIn->mCpuTicks += GetCpuCycle() - luStartCycle;
                    break;
                }
            }
            else if (liStage == 0)
            {
                apVoice->mfParam2C = 0.0f;
            }
            lpPlugIn->mCpuTicks += GetCpuCycle() - luStartCycle;
        }

        if (liStatus == 1)
        {
            // Append the chunk to the auxiliary buffer.
            u32 luChannels = self->mbChannelCount;
            int liChunkSamples = self->mNumSamples;
            if (liChunkSamples != 0)
            {
                SampleBuffer *lpSrc = self->mpSrcBuffer;
                SampleBuffer *lpAccum = self->mpAuxBuffer;
                for (u32 luChannel = 0; luChannel < luChannels; ++luChannel)
                {
                    XMemCpy(lpAccum->LockChannel(luChannel) + luTotalSamples, lpSrc->LockChannel(luChannel),
                            liChunkSamples * sizeof(f32));
                }
                lfSrcSampleRate = self->mfSampleRate;
                luSrcChannels = luChannels;
                self->mdStreamTime += static_cast<f32>(liChunkSamples) / self->mpFormat->mfSampleRate;
            }
            luTotalSamples += liChunkSamples;
        }
        else
        {
            // Pad a partial frame with silence; either way this frame is over.
            if (luTotalSamples != 0)
            {
                SampleBuffer *lpAccum = self->mpAuxBuffer;
                for (u32 luChannel = 0; luChannel < luSrcChannels; ++luChannel)
                {
                    XMemSet(lpAccum->LockChannel(luChannel) + luTotalSamples, 0,
                            (KU_FRAME_SIZE - luTotalSamples) * sizeof(f32));
                }
                self->mfSampleRate = lfSrcSampleRate;
                liStatus = 1;
                self->mbChannelCount = static_cast<u8>(luSrcChannels);
            }
            luTotalSamples = KU_FRAME_SIZE;
        }
    }

    // Publish the assembled frame through the destination buffer (ARTIST 0x82B6A358).
    SampleBuffer *lpAccum = self->mpAuxBuffer;
    SampleBuffer *lpDst = self->mpDstBuffer;
    for (u32 luChannel = 0; luChannel < self->mbChannelCount; ++luChannel)
        XMemCpy(lpDst->LockChannel(luChannel), lpAccum->LockChannel(luChannel), KU_FRAME_SIZE * sizeof(f32));
    self->mNumSamples = KU_FRAME_SIZE;
    self->SwapBuffers();
    return liStatus;
}

// -------------------------------------------------------------------------------------
// Mixer::HandleBufferStatusUnavailable @0x82B69F78 -- a stage reported no buffer: ring
// the voice's decay tail out as silence. Clamp the decay target up to at least the
// fade start, and while the accumulator has not reached it: advance the accumulator by
// the sample count, zero the src slot's channels (the PLUG-IN's output channel count)
// and report the silence chunk as available (1). Once the tail is rung out: clear
// mucFlag45 and decline for good (0). Register-level decode:
// mixer_voicepath_decode_codex.md section 2.
// -------------------------------------------------------------------------------------
int Mixer::HandleBufferStatusUnavailable(Mixer *self, Voice *apVoice,
                                         PlugIn *apPlugIn, int aiNumSamples)
{
    // fadeEnd = max(fadeEnd, fadeStart) -- the literal clamp.
    if (apVoice->mfFadeEnd < apVoice->mfFadeStart)
        apVoice->mfFadeEnd = apVoice->mfFadeStart;

    if (apVoice->mfParam2C >= apVoice->mfFadeEnd)
    {
        apVoice->mucFlag45 = 0;
        return 0;   // the tail is rung out -- decline
    }

    apVoice->mfParam2C += static_cast<f32>(aiNumSamples);   // fcfid/frsp then fadds

    // Zero the src slot's channels from sample 0 (the PLUG-IN's output channel count
    // bounds the loop; the mixer's own +0x3002C is NOT written here).
    SampleBuffer *lpSrc = self->mpSrcBuffer;
    for (u32 lu32Ch = 0; lu32Ch < apPlugIn->mOutputChannels; ++lu32Ch)
    {
        XMemSet(lpSrc->mpSamples + lpSrc->muStride * lu32Ch, 0,
                sizeof(f32) * aiNumSamples);
    }
    self->mNumSamples = aiNumSamples;   // stwx -> +0x30020
    return 1;
}

} // namespace core
} // namespace audio
} // namespace rw
