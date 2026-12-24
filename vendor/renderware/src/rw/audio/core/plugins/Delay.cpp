// =====================================================================================
// rw::audio::core::Delay bodies -- the "Delay" feedback delay-line audio plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch. See plugins/Delay.h for the byte-exact
// layout and the per-function X360 addresses.
//
// The plug-in runs a single feedback DelayLine (mDelayLine) coloured by a DelayFilter
// (mDelayFilter), reconfigured by a profiling TimerHandle (mTimerHandle). It reuses the committed
// audio-core homes DelayLine (W22), DelayFilter (W21), TimerHandle / TimerManager / System
// (W25) -- it does NOT fork them.
// =====================================================================================

#include "rw/audio/core/plugins/Delay.h"
#include "rw/audio/core/Voice.h"   // the owning Voice (mfFadeStart decay accumulator)
#include "rw/audio/core/PlugIn.h"       // rw::audio::core::System (mTimerManager @+0x60)
#include "rw/audio/core/TimerManager.h" // rw::audio::core::TimerManager::AddTimer
#include "rw/audio/core/IFilter.h"      // rw::audio::core::IFilter (filter apply/reset install)

#include <cmath> // log10, std::fabs
#include <new>   // placement new (DelayLine sub-object construction)

namespace rw
{
namespace audio
{
namespace core
{

// The records at 0x82F8CA20 (channel maps), 0x82F8CA24 (descriptor) and 0x82F8CA58 (parameters:
// the constructor's maximum delay, then the two attributes).
ChannelMapPair Delay::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime Delay::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 20.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 20.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -0.99, 0.99, 0 }
};

PlugInDescRunTime Delay::sPlugInDescRunTime = {
    "Delay",
    reinterpret_cast<void *>(&Delay::GetSize),
    &Delay::CreateInstance,
    0,
    reinterpret_cast<void *>(&Delay::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0,
    0,
    0x44656C30u, // 'Del0'
    4, 1, ATTRIBUTE_MAX, 0, 0, 0,
    0
};

PlugInDescRunTime *Delay::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

static const f32 KF_INTERNAL_RATE = 48000.0f; // flt_820AA808

// The per-frame scratch local buffer Process reserves for the delay line: 704 f32 samples
// (0xB00 bytes) carved off the top of the System object table's scratch cursor (word [3]).
static const s32 KI_SCRATCH_SAMPLES = 704; // li r5, 0x2C0

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2918 -- construct, seed the attributes (optionally overriding the maximum
// delay from the constructor parameters), size the ring and register the reconfigure timer.
// -------------------------------------------------------------------------------------
bool Delay::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    Delay *self = static_cast<Delay *>(pPlugIn);
    Initialize(self, offsetof(Delay, mAttribute));

    self->mTimerAdded = 0;
    self->mAttribute[ATTRIBUTE_SETDELAYTIME].f32 = 0.0f;
    self->mAttribute[ATTRIBUTE_SETFEEDBACK].f32 = 0.0f;
    self->mFilterState = FILTERSTATE_OFF;
    self->mSampleRate = 48000.0f;
    self->mMaxDelaySeconds = 0.0f;
    if (pConstructorParams)
        self->mMaxDelaySeconds = static_cast<ConstructorParams *>(pConstructorParams)->maxDelaySeconds;

    const s32 maxSamples = static_cast<s32>(self->mMaxDelaySeconds * self->mSampleRate);
    if (!self->mDelayLine.Init(self->mInputChannels, maxSamples, self->mDelayFilter.miReadLength))
        goto abort;

    if (self->mpSystemUseGetSystemAccessor->mTimerManager.AddTimer(
            &self->mTimerHandle, &Delay::RwacTimerClient, self, "Delay",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
        goto abort;

    self->mTimerAdded = 1;
    return true;

abort: // the audio PDB's label
    return false;
}

// -------------------------------------------------------------------------------------
// Process @0x82BA2A08 -- process one frame.
//
// Install the filter's apply/reset dispatch funcs and hand the filter to the delay line,
// reserve a scratch local buffer off the System object table, then run the crossfade
// machine: on the frame the delay first goes live (state 0) reset the filter and prime the
// line; while running (state 1) re-tune the feedback / re-delay when the requested delay
// still fits the valid samples, else fall to state 2 to wait; state 2 completes the re-delay
// once enough samples are valid. When the delay is live, filter one frame through the line
// and ping-pong the src/dst context buffers. Finally refresh the reported latency and
// restore the scratch cursor. Always returns 1.
// -------------------------------------------------------------------------------------
BufferStatus Delay::Process(PlugIn *plugIn, Mixer *ctx, bool)
{
    Delay *self = static_cast<Delay *>(plugIn);
    DelayFilter *pFilter    = &self->mDelayFilter;
    DelayLine   *pDelayLine = &self->mDelayLine;

    pFilter->mpApplyFunc = &DelayFilter::DelayFilterApplyFunc;
    pFilter->mpResetFunc = &DelayFilter::DelayFilterResetFunc;
    pDelayLine->SetFilter(pFilter);

    // Reserve a 704-sample region from the System scratch stack.
    System *system = self->mpSystemUseGetSystemAccessor;
    StackAllocator *scratch = static_cast<StackAllocator *>(system->mpObjectTable);
    u8 *scratchTop = scratch->mpTop;
    u8 *localBuffer = scratchTop - KI_SCRATCH_SAMPLES * sizeof(f32);
    scratch->mpTop = localBuffer;
    pDelayLine->SetLocalBuffer(reinterpret_cast<f32 *>(localBuffer), KI_SCRATCH_SAMPLES);

    // The requested delay this frame, in samples (output sample rate * live delay time).
    const s32 requestedDelay =
        static_cast<s32>(ctx->mpFormat->mfSampleRate * self->mAttribute[ATTRIBUTE_SETDELAYTIME].f32); // v13
    const f32 feedback = self->mAttribute[ATTRIBUTE_SETFEEDBACK].f32;                                 // v9 (f31)

    switch (self->mFilterState)
    {
    case FILTERSTATE_OFF: // idle / priming -- go live once a delay is requested
        if (requestedDelay > 0)
        {
            pFilter->mpResetFunc(pFilter);
            pFilter->SetFeedback(feedback);
            pDelayLine->Reset(requestedDelay);
            self->mFilterState = FILTERSTATE_ON;
        }
        break;

    case FILTERSTATE_ON: // running
        if (requestedDelay <= 0)
            self->mFilterState = FILTERSTATE_OFF;
        else if (pDelayLine->GetValidDelaySamples() < requestedDelay)
            self->mFilterState = FILTERSTATE_PENDING;
        else
        {
            pFilter->SetFeedback(feedback);
            pDelayLine->SetDelay(requestedDelay);
        }
        break;

    case FILTERSTATE_PENDING: // waiting until the new delay becomes valid
        if (requestedDelay <= 0)
            self->mFilterState = FILTERSTATE_OFF;
        else if (requestedDelay <= pDelayLine->GetValidDelaySamples())
        {
            pFilter->SetFeedback(feedback);
            pDelayLine->SetDelay(requestedDelay);
            self->mFilterState = FILTERSTATE_ON;
        }
        break;

    default: // >= 3 -- inert
        break;
    }

    // When the delay is live, filter one frame through the ring and ping-pong the buffers.
    if (self->mFilterState)
    {
        pDelayLine->ApplyFilter(256, ctx->mpSrcBuffer, ctx->mpDstBuffer, IFilter::OVERWRITE);
        ctx->SwapBuffers();
    }

    self->UpdateLatencyAndDecay();

    System *owner = self->mpSystemUseGetSystemAccessor;
    static_cast<StackAllocator *>(owner->mpObjectTable)->mpTop = scratchTop;
    return BUFFERSTATUS_AVAILABLE;
}

// -------------------------------------------------------------------------------------
// UpdateLatencyAndDecay @0x82B9DE50 -- recompute the delay's latency (mLatencyInSamples,
// +0x14: the raw delay length the mixer must pre-roll) and its DECAY-TAIL length
// (mDecaySamples, +0x18: the Schroeder RT60 form  d - d*5/log10(|g|) -- how long the
// feedback tail rings), folding the decay CHANGE into the owning voice's decay
// accumulator (voice+0x28 == Voice::mfFadeStart, the expel-after-decay deadline).
// When the delay is not running (state != 1) both collapse to zero.
// (2026-08-25 wave 4: the "+0x28 latency word" naming here was WRONG -- the
// accumulator is the fade/decay deadline System::UpdateExpellingVoices consumes.)
// -------------------------------------------------------------------------------------
void Delay::UpdateLatencyAndDecay()
{
    if (mFilterState == FILTERSTATE_ON)
    {
        const f32 delaySamples = static_cast<f32>(mDelayLine.miReadPosition);
        const f32 feedback = mDelayFilter.mfFeedback;
        f32 decaySamples = delaySamples;
        if (feedback != 0.0f)
            decaySamples = delaySamples - (delaySamples * 5.0f) / static_cast<f32>(log10(fabs(feedback)));

        SetLatency(delaySamples);
        SetDecay(decaySamples);
    }
    else
    {
        SetLatency(0.0f);
        SetDecay(0.0f);
    }
}

// -------------------------------------------------------------------------------------
// RwacTimerClient @0x82B972C8 -- the per-frame reconfigure timer callback. Clamp the max
// delay time up to at least the live delay time, force the internal rate back to 48 kHz
// (dropping the crossfade state if it had drifted), and grow the ring if the max delay no
// longer fits. The Xbox 360 audio PDB declares a timer callback with a
// context and a time argument. This callback only uses the context.
// -------------------------------------------------------------------------------------
void Delay::RwacTimerClient(void *context, f32)
{
    Delay *self = static_cast<Delay *>(context);
    if (self->mMaxDelaySeconds < self->mAttribute[ATTRIBUTE_SETDELAYTIME].f32)
        self->mMaxDelaySeconds = self->mAttribute[ATTRIBUTE_SETDELAYTIME].f32;

    if (self->mSampleRate != KF_INTERNAL_RATE)
    {
        self->mSampleRate = KF_INTERNAL_RATE;
        self->mFilterState = FILTERSTATE_OFF;
    }

    const s32 required = static_cast<s32>(self->mMaxDelaySeconds * self->mSampleRate);
    if (self->mDelayLine.miMaxDelaySamples < required)
        self->mDelayLine.Resize(required);
}

// -------------------------------------------------------------------------------------
// ReleaseEvent @0x82B97278 -- tear the delay down: release the ring back to the allocator,
// and (if it was registered) remove the reconfigure timer through the shared System
// singleton. The Xbox 360 audio PDB declares the hook void.
// -------------------------------------------------------------------------------------
void Delay::ReleaseEvent()
{
    mDelayLine.Release();

    if (mTimerAdded)
        System::RemoveTimer(System::GetInstance(), &mTimerHandle);

}

} // namespace core
} // namespace audio
} // namespace rw
