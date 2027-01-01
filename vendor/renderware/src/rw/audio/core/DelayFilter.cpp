// =====================================================================================
// rw::audio::core::DelayFilter bodies -- the feedback delay-line filter of the
// rw::audio::core::Delay plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store. No DecFIGS DWARF exists.
//   DelayFilter::DelayFilter          @0x82B67D10 -- store-for-store
//   DelayFilter::DelayFilterApplyFunc @0x82B67DD0
//   DelayFilter::DelayFilterResetFunc @0x82B67E88
//   DelayFilter::SetFeedback          @0x82B67EA0
// See DelayFilter.h for the byte-exact layout.
// =====================================================================================

#include "rw/audio/core/DelayFilter.h"

#include <cmath> // std::fabs (the fabs the feedback clamp uses)

const f32 MAX_FEEDBACK_MAGNITUDE = 0.99f; // ARTIST 0x8214AF4C

namespace rw
{
namespace audio
{
namespace core
{

// flt_82001CC0 == 0.0f (the float-zero immediate the ctor / reset store, and the
// clamp's sign test comparand).

// -------------------------------------------------------------------------------------
// DelayFilter::DelayFilter @0x82B67D10 -- clear the record, mark the read-length slot.
// -------------------------------------------------------------------------------------
DelayFilter::DelayFilter()
{
    mfFeedback = 0.0f;
    mfPrevFeedback = 0.0f;
    miReadLength = 1;
}

// -------------------------------------------------------------------------------------
// DelayFilter::DelayFilterApplyFunc @0x82B67DD0
//
// When a feedback change is in flight (ctx->pDelayCross != 0) it hands off to the
// crossfade recurrence. Otherwise it runs the delay loop over `count` samples: the
// delayed input (mpBase) mixed with the fed-back "work" stream (mpFeedback) scaled by the
// current feedback gain lands in the accumulate buffer, and the raw work sample is copied
// forward into the delay-write buffer.
// ARTIST uses r3 for the filter, r4 for the count and r7 for the locations.
// -------------------------------------------------------------------------------------
void DelayFilter::DelayFilterApplyFunc(IFilter *filter, s32 count, FilterOutputMode,
                                       s32, LocationParams *ctx)
{
    DelayFilter *self = static_cast<DelayFilter *>(filter);
    if (!ctx->pDelayCross)
    {
        f32 *output = ctx->pOutput;
        const f32 feedback = self->mfFeedback;
        f32 *delay = ctx->pDelayZero;
        const f32 *full = ctx->pDelayFull;
        const f32 *input = ctx->pInput;
        for (s32 n = 0; n < count; ++n)
        {
            delay[n] = full[n] * feedback + input[n];
            output[n] = full[n];
        }
    }
    else
    {
        DelayFilterCrossFadeFunc(count, self->mfFeedback, self->mfPrevFeedback,
                                 ctx->pInput, ctx->pDelayFull, ctx->pDelayCross,
                                 ctx->pCrossFadeCoeff, ctx->pDelayZero, ctx->pOutput);
    }
}

// ARTIST 82B67D40: each output is computed separately, with source streams
// re-read after the accumulation store (the buffers may alias).
void DelayFilterCrossFadeFunc(s32 numSamples, f32 curFeedback, f32 oldFeedback, f32 *pInput, f32 *pDelayFull,
                              f32 *pDelayCross, f32 *pCrossFadeCoeff, f32 *pDelayZero, f32 *pOutput)
{
    for (s32 i = 0; i < numSamples; ++i)
    {
        pDelayZero[i] = ((1.0f - pCrossFadeCoeff[i]) * pDelayFull[i]) * curFeedback
                      + pCrossFadeCoeff[i] * pDelayCross[i] * oldFeedback + pInput[i];
        pOutput[i] = (1.0f - pCrossFadeCoeff[i]) * pDelayFull[i] + pCrossFadeCoeff[i] * pDelayCross[i];
    }
}

// -------------------------------------------------------------------------------------
// DelayFilter::DelayFilterResetFunc @0x82B67E88 -- clear both feedback gain snapshots.
// -------------------------------------------------------------------------------------
void DelayFilter::DelayFilterResetFunc(IFilter *filter)
{
    DelayFilter *self = static_cast<DelayFilter *>(filter);
    self->mfFeedback = 0.0f;     // stfs flt @ +0x10
    self->mfPrevFeedback = 0.0f; // stfs flt @ +0x14
}

// -------------------------------------------------------------------------------------
// DelayFilter::SetFeedback @0x82B67EA0 -- clamp the requested feedback to +/-0.99 (a
// magnitude >= 1.0 makes the feedback loop unstable), latch the outgoing gain into the
// "previous" slot so the apply func can cross-fade, then install the new gain.
// -------------------------------------------------------------------------------------
void DelayFilter::SetFeedback(f32 feedback)
{
    // ARTIST loads the upper bound from 0x8214AF4C (the constant) and the lower from 0x820CC338 (a folded literal).
    if (std::fabs(feedback) > MAX_FEEDBACK_MAGNITUDE)
    {
        if (feedback > 0.0f)
            feedback = MAX_FEEDBACK_MAGNITUDE;
        else
            feedback = -MAX_FEEDBACK_MAGNITUDE;
    }

    mfPrevFeedback = mfFeedback;
    mfFeedback = feedback;
}

} // namespace core
} // namespace audio
} // namespace rw

namespace rw { namespace audio { namespace core {
} } }
