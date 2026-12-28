// =====================================================================================
// rw::audio::core::PeakingIir2 -- 2nd-order peaking (parametric) biquad shape.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm
// is authoritative. No DecFIGS DWARF exists. Bodies are
// store-for-store translations of:
//   GetPlugInDescRunTime        @0x82B9A460
//   GetSize                     @0x82B982D8
//   CalculateFilterCoefficients @0x82B9A470
//   CreateInstance              @0x82BA3708
//   Process                     @0x82B9F168
//   `vector deleting destructor' @0x82BA1B90
// Layout in Iir2Filters.h. Shared biquad kernel/state in rw::audio::core::Iir2.
// =====================================================================================

#include <cstddef> // offsetof
#include "rw/audio/core/Iir2Filters.h"
#include "rw/audio/core/PlugIn.h"  // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/Voice.h"   // the owning Voice (mDecaySamples decay accumulator)

#include <cmath>

namespace rw
{
namespace audio
{
namespace core
{

// off_82F8F5AC -- run-time plug-in descriptor (undecoded rodata; accessor returns its
// address). FLAGGED: descriptor payload is undecoded rodata.
// off_82F8F5AC -- the "PeakingIir2" runtime descriptor, REAL (descriptor-record
// wave). Metadata FLAG'd null.
// The dispatch thunk for the record's Process slot: the console callback takes
// the instance in r3; the PC body is a member, so this static forward IS the
// dispatched (instance, ctx) shape.
static int PeakingIir2ProcessThunk(PeakingIir2 *self, AudioProcessContext *ctx)
{
    return self->Process(ctx);
}

static PlugInDescRunTime g_PeakingIir2Desc = {
    "PeakingIir2",
    reinterpret_cast<void *>(&PeakingIir2::GetSize),        // @0x82B982D8
    &PeakingIir2::CreateInstance, // @0x82BA3708
    0,
    reinterpret_cast<void *>(&PeakingIir2ProcessThunk),        // @0x82B9F168
    0, 0, 0, 0,
    0,
    0x50493230u,       // 'PI20'
    4, 0, 3, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B9A460 -- return &off_82F8F5AC.
// -------------------------------------------------------------------------------------
char **PeakingIir2::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_PeakingIir2Desc);
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B982D8 -- the per-instance allocation size, 200 bytes (0xC8).
// -------------------------------------------------------------------------------------
int PeakingIir2::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit, phase-D follow-up): the console
    // immediate under-allocates the widened host object -- GetSize is the stage
    // factory's allocation stride, so return host sizeof (the RawPuller2/Send/
    // SinePlayer precedent).
    return static_cast<int>(sizeof(PeakingIir2));   // X360: li r3, 0xC8 (200)
}

// -------------------------------------------------------------------------------------
// CalculateFilterCoefficients @0x82B9A470
// w = pre-warped centre; gainLinear = linear peak gain; Q = quality factor. The RBJ peaking
// coefficients with A = sqrt(gainLinear) and alpha = sin(w) / (2 * Q), normalised by
// 1 / (1 + alpha / A). The sine and cosine results are narrowed before the arithmetic.
// -------------------------------------------------------------------------------------
void PeakingIir2::CalculateFilterCoefficients(f32 w, f32 gainLinear, f32 Q)
{
    const f32 sine = static_cast<f32>(sin(static_cast<f64>(w)));
    const f32 cosine = static_cast<f32>(cos(static_cast<f64>(w)));
    const f32 alpha = sine / (2.0f * Q);
    const f32 A = sqrtf(gainLinear);
    const f32 a0 = 1.0f + alpha / A;

    mCoefficients.a1 = (-2.0f * cosine) / a0;
    mCoefficients.a2 = (1.0f - alpha / A) / a0;
    mCoefficients.b0 = (1.0f + alpha * A) / a0;
    mCoefficients.b1 = (-2.0f * cosine) / a0;
    mCoefficients.b2 = (1.0f - alpha * A) / a0;
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA3708
// Initialize<PeakingIir2>(self, 0x28) clears the 6 state slots and bases attributes at
// self+0x28; then clears the active flag, seeds cutoff 96000 / gain 1 / Q 3 (live +
// cached), folds (1500 - oldAttr) into the voice's decay accumulator (mDecaySamples) and parks
// the live attribute at 1500. (Initialize<T> reproduced inline; FLAGGED.)
// -------------------------------------------------------------------------------------
bool PeakingIir2::CreateInstance(PlugIn* instance, void* /*context*/)
{
    PeakingIir2* self = static_cast<PeakingIir2*>(instance);
    // Reference plugin.h:1776 Initialize<T>: placement construction (vtable, six Iir2
    // constructors) and the attribute table at +0x28 (ARTIST li r4,0x28 before the call).
    Initialize(self, reinterpret_cast<uintptr_t>(self->mAttribute) - reinterpret_cast<uintptr_t>(self));

    self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 96000.0f;                    // stfs flt_820AA8F0 -> 0x28
    self->mAttribute[ATTRIBUTE_SETGAIN].f32 = 1.0f;                              // stfs flt_82001C98 -> 0x30
    self->mAttribute[ATTRIBUTE_SETQ].f32 = 3.0f;                                 // stfs flt_82004270 -> 0x38

    self->mLastNormalizedFrequency = 96000.0f;                     // stfs -> 0xB8
    self->mLastGain = 1.0f;                          // stfs -> 0xBC
    self->mLastQ = 3.0f;                             // stfs -> 0xC0
    self->mFilterState = FILTERSTATE_OFF;                               // stw 0 -> 0xA0
    self->SetDecay(1500.0f);
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B9F168
// omega = cutoff/sampleRate*2pi, clamped to [lo, hi]. Bypass (clear-on-deactivate) when
// gain == 1; otherwise activate, clamp Q into [0.2, 20], recompute on a changed
// (omega, gain, Q) and filter every channel, then ping-pong.
// -------------------------------------------------------------------------------------
int PeakingIir2::Process(AudioProcessContext *ctx)
{
    const f32 KF_TWO_PI = 6.2831855f;
    const f32 KF_OMEGA_HI = 3.1384511f;
    const f32 KF_OMEGA_LO = 0.003141593f;
    const f32 KF_Q_MIN = 0.2f;
    const f32 KF_Q_MAX = 20.0f;

    f32 omega = (mAttribute[ATTRIBUTE_SETFREQUENCY].f32 / ctx->mpFormat->mfSampleRate) * KF_TWO_PI;
    if (omega < KF_OMEGA_LO)
        omega = KF_OMEGA_LO;
    if (omega > KF_OMEGA_HI)
        omega = KF_OMEGA_HI;

    if (mAttribute[ATTRIBUTE_SETGAIN].f32 == 1.0f)
    {
        if (mFilterState == FILTERSTATE_ON)
        {
            for (u32 ch = 0; ch < GetOutputChannels(); ++ch)
                mIir2[ch].ClearBuffer();
            mFilterState = FILTERSTATE_OFF;
        }
        mLastNormalizedFrequency = omega;
        mLastGain = mAttribute[ATTRIBUTE_SETGAIN].f32;
        mLastQ = mAttribute[ATTRIBUTE_SETQ].f32;
    }
    else
    {
        if (mFilterState == FILTERSTATE_OFF)
            mFilterState = FILTERSTATE_ON;

        // Clamp Q into [0.2, 20] (the asm reads Q, defaults the bound to 0.2, and only
        // when Q < 0.2 or Q > 20 stores the bound back into mAttribute[ATTRIBUTE_SETQ].f32).
        if (mAttribute[ATTRIBUTE_SETQ].f32 < KF_Q_MIN)
            mAttribute[ATTRIBUTE_SETQ].f32 = KF_Q_MIN;
        else if (mAttribute[ATTRIBUTE_SETQ].f32 > KF_Q_MAX)
            mAttribute[ATTRIBUTE_SETQ].f32 = KF_Q_MAX;

        if (omega != mLastNormalizedFrequency || mAttribute[ATTRIBUTE_SETGAIN].f32 != mLastGain || mAttribute[ATTRIBUTE_SETQ].f32 != mLastQ)
        {
            CalculateFilterCoefficients(omega, mAttribute[ATTRIBUTE_SETGAIN].f32, mAttribute[ATTRIBUTE_SETQ].f32);
            mLastNormalizedFrequency = omega;
            mLastGain = mAttribute[ATTRIBUTE_SETGAIN].f32;
            mLastQ = mAttribute[ATTRIBUTE_SETQ].f32;
        }

        AudioChannelBuffer *src = ctx->mpSrcBuffer;
        AudioChannelBuffer *dst = ctx->mpDstBuffer;
        for (u32 ch = 0; ch < GetOutputChannels(); ++ch)
        {
            mIir2[ch].Filter(dst->mpSamples + dst->muStride * ch,
                              src->mpSamples + src->muStride * ch,
                              &mCoefficients);
        }
        ctx->SwapBuffers();
    }
    return 1;
}

} // namespace core
} // namespace audio
} // namespace rw
