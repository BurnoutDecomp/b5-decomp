// =====================================================================================
// rw::audio::core::LowShelfIir2 -- 2nd-order low-shelf biquad shape.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm
// is authoritative. No DecFIGS DWARF exists. Bodies are
// store-for-store translations of:
//   GetPlugInDescRunTime        @0x82B97E70
//   CalculateFilterCoefficients @0x82B97E80
//   CreateInstance              @0x82BA3198
//   Process                     @0x82B9E720
//   `scalar deleting destructor' @0x82BA19E0
// Layout in Iir2Filters.h. Shared biquad kernel/state in rw::audio::core::Iir2.
// =====================================================================================

#include <cstddef> // offsetof
#include "rw/audio/core/Iir2Filters.h"
#include "rw/audio/core/PlugIn.h"        // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/plugins/Delay.h" // Delay::GetSize (the ICF-shared GetSize body)
#include "rw/audio/core/Voice.h"   // the owning Voice (mDecaySamples decay accumulator)

#include <cmath>

namespace rw
{
namespace audio
{
namespace core
{

// off_82F8D4A0 -- run-time plug-in descriptor (undecoded rodata; accessor returns its
// address). FLAGGED: descriptor payload is undecoded rodata.
// off_82F8D4A0 -- the "LowShelfIir2" runtime descriptor, REAL (descriptor-record
// wave; console GetSize = the ICF-folded Delay::GetSize @0x82B96A38). Metadata FLAG'd null.
// The dispatch thunk for the record's Process slot: the console callback takes
// the instance in r3; the PC body is a member, so this static forward IS the
// dispatched (instance, ctx) shape.
static int LowShelfIir2ProcessThunk(LowShelfIir2 *self, AudioProcessContext *ctx)
{
    return self->Process(ctx);
}

// The console record's GetSize slot is the ICF-folded Delay::GetSize @0x82B96A38 (the console
// footprints coincide); the HOST objects differ, so the fold is unfolded here --
// the slot must size THIS type's host object (the stage-carve audit).
static int LowShelfIir2GetSizeThunk() { return static_cast<int>(sizeof(LowShelfIir2)); }

static PlugInDescRunTime g_LowShelfIir2Desc = {
    "LowShelfIir2",
    reinterpret_cast<void *>(&LowShelfIir2GetSizeThunk),                                       // @0x82B96A38 (console ICF fold; host unfolded)
    &LowShelfIir2::CreateInstance, // @0x82BA3198
    0,
    reinterpret_cast<void *>(&LowShelfIir2ProcessThunk),        // @0x82B9E720
    0, 0, 0, 0,
    0,
    0x4C533230u,       // 'LS20'
    4, 0, 2, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97E70 -- return &off_82F8D4A0.
// -------------------------------------------------------------------------------------
char **LowShelfIir2::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_LowShelfIir2Desc);
}

// -------------------------------------------------------------------------------------
// CalculateFilterCoefficients @0x82B97E80
// w = pre-warped cutoff; gainLinear = linear shelf gain. The RBJ low-shelf coefficients with
// A = sqrt(gainLinear) and alpha = sin(w) * 0.70710653 (0x8217F320), normalised by 1 / a0.
// The sine and cosine results are narrowed before the arithmetic, and each coefficient takes
// its own square root (five fsqrts in ARTIST).
// -------------------------------------------------------------------------------------
void LowShelfIir2::CalculateFilterCoefficients(f32 w, f32 gainLinear)
{
    const f32 sine = static_cast<f32>(sin(static_cast<f64>(w)));
    const f32 cosine = static_cast<f32>(cos(static_cast<f64>(w)));
    const f32 alpha = sine * 0.70710653f;
    const f32 A = sqrtf(gainLinear);
    const f32 reciprocal = 1.0f / ((A + 1.0f) + (A - 1.0f) * cosine + 2.0f * sqrtf(A) * alpha);

    mCoefficients.a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosine) * reciprocal;
    mCoefficients.a2 = ((A + 1.0f) + (A - 1.0f) * cosine - 2.0f * sqrtf(A) * alpha) * reciprocal;
    mCoefficients.b0 = A * ((A + 1.0f) - (A - 1.0f) * cosine + 2.0f * sqrtf(A) * alpha) * reciprocal;
    mCoefficients.b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosine) * reciprocal;
    mCoefficients.b2 = A * ((A + 1.0f) - (A - 1.0f) * cosine - 2.0f * sqrtf(A) * alpha) * reciprocal;
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA3198
// Initialize<LowShelfIir2>(self, 0x28) clears the 6 state slots and bases attributes at
// self+0x28; then clears the active flag, seeds cutoff 0 / gain 1 (live + cached),
// folds (700 - oldAttr) into the owning voice's decay accumulator (mDecaySamples), parks the live
// attribute at 700. (Initialize<T> reproduced inline; FLAGGED.)
// -------------------------------------------------------------------------------------
bool LowShelfIir2::CreateInstance(PlugIn* instance, void* /*context*/)
{
    LowShelfIir2* self = static_cast<LowShelfIir2*>(instance);
    // Reference plugin.h:1776 Initialize<T>: placement construction (vtable, six Iir2
    // constructors) and the attribute table at +0x28 (ARTIST li r4,0x28 before the call).
    Initialize(self, reinterpret_cast<uintptr_t>(self->mAttribute) - reinterpret_cast<uintptr_t>(self));

    self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 0.0f;                        // stfs flt_82001CC0 -> 0x28
    self->mAttribute[ATTRIBUTE_SETGAIN].f32 = 1.0f;                              // stfs flt_82001C98 -> 0x30

    self->mLastNormalizedFrequency = 0.0f;                         // stfs -> 0xB0
    self->mLastGain = 1.0f;                          // stfs -> 0xB4
    self->mFilterState = FILTERSTATE_OFF;                               // stw 0 -> 0x98
    self->SetDecay(700.0f);
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B9E720
// omega = cutoff/sampleRate*2pi. Bypass (clear-on-deactivate) when omega is sub-audible
// OR gain == 1; otherwise activate, clamp omega to the high edge, recompute on a
// changed (omega, gain) and filter every channel, then ping-pong.
// -------------------------------------------------------------------------------------
int LowShelfIir2::Process(AudioProcessContext *ctx)
{
    const f32 KF_TWO_PI = 6.2831855f;
    const f32 KF_OMEGA_HI = 3.1384511f;
    const f32 KF_OMEGA_LO = 0.003141593f;

    f32 omega = (mAttribute[ATTRIBUTE_SETFREQUENCY].f32 / ctx->mpFormat->mfSampleRate) * KF_TWO_PI;

    if (omega <= KF_OMEGA_LO || mAttribute[ATTRIBUTE_SETGAIN].f32 == 1.0f)
    {
        if (mFilterState == FILTERSTATE_ON)
        {
            for (u32 ch = 0; ch < GetOutputChannels(); ++ch)
                mIir2[ch].ClearBuffer();
            mFilterState = FILTERSTATE_OFF;
        }
        mLastNormalizedFrequency = omega;
        mLastGain = mAttribute[ATTRIBUTE_SETGAIN].f32;
    }
    else
    {
        if (mFilterState == FILTERSTATE_OFF)
            mFilterState = FILTERSTATE_ON;
        if (omega > KF_OMEGA_HI)
            omega = KF_OMEGA_HI;
        if (omega != mLastNormalizedFrequency || mAttribute[ATTRIBUTE_SETGAIN].f32 != mLastGain)
        {
            CalculateFilterCoefficients(omega, mAttribute[ATTRIBUTE_SETGAIN].f32);
            mLastGain = mAttribute[ATTRIBUTE_SETGAIN].f32;
            mLastNormalizedFrequency = omega;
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
