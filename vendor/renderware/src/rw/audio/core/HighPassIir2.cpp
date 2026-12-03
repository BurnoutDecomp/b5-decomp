// =====================================================================================
// rw::audio::core::HighPassIir2 -- 2nd-order high-pass biquad shape.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm
// is authoritative. No LegacySrc reference source and no DecFIGS DWARF exist. Bodies are
// store-for-store translations of:
//   GetPlugInDescRunTime        @0x82B978B0
//   CreateInstance              @0x82BA2E40  (phase-E callback wave; dossier re-exported)
//   CalculateFilterCoefficients @0x82B978C0
//   Process                     @0x82B9E0A0
//   `scalar deleting destructor' @0x82BA1830
// Layout in Iir2Filters.h (identical data layout to LowPassIir2). The shared biquad
// kernel/state lives in rw::audio::core::Iir2.
// =====================================================================================

#include <cstddef> // offsetof
#include "rw/audio/core/Iir2Filters.h"
#include "rw/audio/core/PlugIn.h"  // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/Voice.h"   // the owning Voice (mfFadeStart decay accumulator)

#include <cmath>

namespace rw
{
namespace audio
{
namespace core
{

// The dispatch thunk for the record's Process slot: the console callback takes the
// instance in r3; the PC body is a member, so this static forward IS the dispatched
// (instance, ctx) shape (the BandPassIir2 record precedent).
static int HighPassIir2ProcessThunk(HighPassIir2 *self, AudioProcessContext *ctx)
{
    return self->Process(ctx);
}

// The console record's GetSize slot is the ICF-folded Limiter1::GetSize @0x82B97DA8
// (the console footprints coincide at 0xA8); the HOST objects differ, so the fold is
// unfolded here -- the slot must size THIS type's host object (the stage-carve audit).
static int HighPassIir2GetSizeThunk() { return static_cast<int>(sizeof(HighPassIir2)); }

// off_82F8CFA8 -- the "HighPassIir2" runtime descriptor, REAL (descriptor-record wave;
// record dump progress/scratch_dossiers/plugindesc_layout_codex.md). Metadata FLAG'd
// null per the descriptor-wave convention (no committed consumer reads them).
static PlugInDescRunTime g_HighPassIir2Desc = {
    "HighPassIir2",
    reinterpret_cast<void *>(&HighPassIir2GetSizeThunk),      // @0x82B97DA8 (console ICF fold; host unfolded)
    &HighPassIir2::CreateInstance,  // @0x82BA2E40
    0,
    reinterpret_cast<void *>(&HighPassIir2ProcessThunk),      // @0x82B9E0A0
    0, 0, 0, 0,
    0,
    0x48493230u,       // 'HI20'
    4, 0, 1, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B978B0 -- return &off_82F8CFA8.
// -------------------------------------------------------------------------------------
char **HighPassIir2::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_HighPassIir2Desc);
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2E40
// Initialize<HighPassIir2>(self, 0x28) installs the vtable, points mpAttributes at
// self+0x28 and clears the 6 state slots (the templated PlugIn helper from another TU;
// its observable effect is reproduced inline, the family idiom -- the attribute-base
// store is ATTESTED by the raw Initialize<SndPlayer1> instantiation @0x82B9D368, whose
// body is exactly the vfptr install + the `self+0x28 -> +0x0C` store). Then this seeds
// the cutoff fields to ZERO (unlike LowPass's 1e6 -- high-pass starts wide open), folds
// (450 - oldDecay) into the owning voice's decay accumulator (the REBASE, not a blind
// add), and parks mDecaySamples at 450. Returns 1 (r3 set before the epilogue).
// -------------------------------------------------------------------------------------
bool HighPassIir2::CreateInstance(PlugIn* instance, void* /*context*/)
{
    HighPassIir2* self = static_cast<HighPassIir2*>(instance);
    // Reference plugin.h:1776 Initialize<T>: placement construction (vtable, six Iir2
    // constructors) and the attribute table at +0x28 (ARTIST li r4,0x28 before the call).
    Initialize(self, offsetof(HighPassIir2, mAttribute));

    const f32 oldDecay = self->mDecaySamples;   // lfs 0x18 -> f12

    self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 0.0f;                        // stfs flt_82001CC0 -> 0x28
    self->mLastNormalizedFrequency = 0.0f;                   // stfs -> 0xA4

    // Fold this shape's decay-tail delta into the owning voice's accumulator:
    // voice+0x28 == Voice::mfFadeStart; the console adds (450.0 - oldDecay), a rebase.
    self->mpVoice->mfFadeStart =
        (450.0f - oldDecay) + self->mpVoice->mfFadeStart;

    self->mDecaySamples = 450.0f;               // stfs flt_8203869C -> 0x18
    return true;                                          // li r3,1 (set early, kept)
}

// -------------------------------------------------------------------------------------
// CalculateFilterCoefficients @0x82B978C0
// s = sin(static_cast<f64>(omega)), c = cos(static_cast<f64>(omega)), k = 1/(1 + s/2). Stores (a1[36..40] ->
// a1,a2,b0,b1,b2):
//   a1 = -2*c * k
//   a2 = (1 - s/2) * k
//   b0 = (c + 1) / (2*(1 + s/2))
//   b2 = (c + 1) / (2*(1 + s/2))
//   b1 = -((c + 1) * k)
// -------------------------------------------------------------------------------------
void HighPassIir2::CalculateFilterCoefficients(f32 omega)
{
    const f32 sine = static_cast<f32>(sin(static_cast<f64>(omega)));
    const f32 cosine = static_cast<f32>(cos(static_cast<f64>(omega)));
    const f32 halfSine = sine * 0.5f;
    const f32 denominator = halfSine + 1.0f;
    const f32 reciprocal = 1.0f / denominator;

    mCoefficients.a1 = (cosine * -2.0f) * reciprocal;
    mCoefficients.a2 = (1.0f - halfSine) * reciprocal;
    mCoefficients.b0 = (cosine + 1.0f) / (denominator * 2.0f);
    mCoefficients.b2 = (cosine + 1.0f) / (denominator * 2.0f);
    mCoefficients.b1 = -((cosine + 1.0f) * reciprocal);
}

// -------------------------------------------------------------------------------------
// Process @0x82B9E0A0
// Mirror of LowPass but with the band test inverted: high-pass passes above the low
// edge. Above omega_lo it filters and ping-pongs; below it clears the running state on
// the first crossing and parks omega.
// -------------------------------------------------------------------------------------
#if defined(_XBOX) && defined(_MSC_VER)
// ARTIST shares a single function epilogue between the filter and bypass paths.
#pragma optimize("s", on)
#endif
int HighPassIir2::Process(AudioProcessContext *ctx)
{
    const f32 KF_TWO_PI = 6.2831855f;
    const f32 KF_OMEGA_HI = 3.1384511f;
    const f32 KF_OMEGA_LO = 0.003141593f;

    f32 omega = (mAttribute[ATTRIBUTE_SETFREQUENCY].f32 / ctx->mpFormat->mfSampleRate) * KF_TWO_PI;

    if (!(omega > KF_OMEGA_LO))
    {
        if (mLastNormalizedFrequency > KF_OMEGA_LO)
        {
            for (u32 ch = 0; ch < mOutputChannels; ++ch)
                mIir2[ch].ClearBuffer();
        }
        mLastNormalizedFrequency = omega;
    }
    else
    {
        if (omega > KF_OMEGA_HI)
            omega = KF_OMEGA_HI;

        if (omega != mLastNormalizedFrequency)
        {
            CalculateFilterCoefficients(omega);
            mLastNormalizedFrequency = omega;
        }

        AudioChannelBuffer *src = ctx->mpSrcBuffer;
        AudioChannelBuffer *dst = ctx->mpDstBuffer;
        for (u32 ch = 0; ch < mOutputChannels; ++ch)
        {
            mIir2[ch].Filter(dst->mpSamples + dst->muStride * ch,
                              src->mpSamples + src->muStride * ch,
                              &mCoefficients);
        }
        ctx->SwapBuffers();
    }
    return 1;
}

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

} // namespace core
} // namespace audio
} // namespace rw
