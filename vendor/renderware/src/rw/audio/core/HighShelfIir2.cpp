// =====================================================================================
// rw::audio::core::HighShelfIir2 -- 2nd-order high-shelf biquad shape.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm
// is authoritative. No DecFIGS DWARF exists. Bodies are
// store-for-store translations of:
//   GetPlugInDescRunTime        @0x82B97978
//   CalculateFilterCoefficients @0x82B97988
//   CreateInstance              @0x82BA2EA8
//   Process                     @0x82B9E1F8
//   `scalar deleting destructor' (family thunk)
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

// off_82F8D014 -- run-time plug-in descriptor (undecoded rodata; accessor returns its
// address). FLAGGED: descriptor payload is undecoded rodata.
// off_82F8D014 -- the "HighShelfIir2" runtime descriptor, REAL (descriptor-record
// wave; console GetSize = the ICF-folded Delay::GetSize @0x82B96A38). Metadata FLAG'd null.
// The dispatch thunk for the record's Process slot: the console callback takes
// the instance in r3; the PC body is a member, so this static forward IS the
// dispatched (instance, ctx) shape.
static int HighShelfIir2ProcessThunk(HighShelfIir2 *self, AudioProcessContext *ctx)
{
    return self->Process(ctx);
}

// The console record's GetSize slot is the ICF-folded Delay::GetSize @0x82B96A38 (the console
// footprints coincide); the HOST objects differ, so the fold is unfolded here --
// the slot must size THIS type's host object (the stage-carve audit).
static int HighShelfIir2GetSizeThunk() { return static_cast<int>(sizeof(HighShelfIir2)); }

static PlugInDescRunTime g_HighShelfIir2Desc = {
    "HighShelfIir2",
    reinterpret_cast<void *>(&HighShelfIir2GetSizeThunk),                                       // @0x82B96A38 (console ICF fold; host unfolded)
    &HighShelfIir2::CreateInstance, // @0x82BA2EA8
    0,
    reinterpret_cast<void *>(&HighShelfIir2ProcessThunk),        // @0x82B9E1F8
    0, 0, 0, 0,
    0,
    0x48533230u,       // 'HS20'
    4, 0, 2, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97978 -- return &off_82F8D014.
// -------------------------------------------------------------------------------------
char **HighShelfIir2::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_HighShelfIir2Desc);
}

// -------------------------------------------------------------------------------------
// CalculateFilterCoefficients @0x82B97988
// w = pre-warped cutoff; gainLinear = linear shelf gain. The RBJ high-shelf coefficients with
// A = sqrt(gainLinear) and alpha = sin(w) * 0.70710653 (0x8217F320), normalised by 1 / a0.
// The sine and cosine results are narrowed before the arithmetic, and each coefficient takes
// its own square root (five fsqrts in ARTIST).
// -------------------------------------------------------------------------------------
void HighShelfIir2::CalculateFilterCoefficients(f32 w, f32 gainLinear)
{
    const f32 sine = static_cast<f32>(sin(static_cast<f64>(w)));
    const f32 cosine = static_cast<f32>(cos(static_cast<f64>(w)));
    const f32 alpha = sine * 0.70710653f;
    const f32 A = sqrtf(gainLinear);
    const f32 reciprocal = 1.0f / ((A + 1.0f) - (A - 1.0f) * cosine + 2.0f * sqrtf(A) * alpha);

    mCoefficients.a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosine) * reciprocal;
    mCoefficients.a2 = ((A + 1.0f) - (A - 1.0f) * cosine - 2.0f * sqrtf(A) * alpha) * reciprocal;
    mCoefficients.b0 = A * ((A + 1.0f) + (A - 1.0f) * cosine + 2.0f * sqrtf(A) * alpha) * reciprocal;
    mCoefficients.b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosine) * reciprocal;
    mCoefficients.b2 = A * ((A + 1.0f) + (A - 1.0f) * cosine - 2.0f * sqrtf(A) * alpha) * reciprocal;
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2EA8
// As LowShelf but seeds cutoff/cached omega to 96000 (a Nyquist-parked high shelf):
// Initialize<HighShelfIir2>(self, 0x28), clear active flag, cutoff 96000 / gain 1
// (live + cached), fold (700 - oldAttr) into the voice's decay accumulator (mDecaySamples), park
// at 700. (Initialize<T> reproduced inline; FLAGGED.)
// -------------------------------------------------------------------------------------
bool HighShelfIir2::CreateInstance(PlugIn* instance, void* /*context*/)
{
    HighShelfIir2* self = static_cast<HighShelfIir2*>(instance);
    // Reference plugin.h:1776 Initialize<T>: placement construction (vtable, six Iir2
    // constructors) and the attribute table at +0x28 (ARTIST li r4,0x28 before the call).
    Initialize(self, reinterpret_cast<uintptr_t>(self->mAttribute) - reinterpret_cast<uintptr_t>(self));

    self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 96000.0f;                    // stfs flt_820AA8F0 -> 0x28
    self->mAttribute[ATTRIBUTE_SETGAIN].f32 = 1.0f;                              // stfs flt_82001C98 -> 0x30

    self->mLastNormalizedFrequency = 96000.0f;                     // stfs -> 0xB0
    self->mLastGain = 1.0f;                          // stfs -> 0xB4
    self->mFilterState = FILTERSTATE_OFF;                               // stw 0 -> 0x98
    self->SetDecay(700.0f);
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B9E1F8
// Mirror of LowShelf with the bypass test inverted toward Nyquist: bypass (clear-on-
// deactivate) when omega is at/above the high edge OR gain == 1; otherwise activate,
// clamp omega up to the low edge, recompute on a changed (omega, gain) and filter.
// -------------------------------------------------------------------------------------
int HighShelfIir2::Process(AudioProcessContext *ctx)
{
    const f32 KF_TWO_PI = 6.2831855f;
    const f32 KF_OMEGA_HI = 3.1384511f;
    const f32 KF_OMEGA_LO = 0.003141593f;

    f32 omega = (mAttribute[ATTRIBUTE_SETFREQUENCY].f32 / ctx->mpFormat->mfSampleRate) * KF_TWO_PI;

    if (omega >= KF_OMEGA_HI || mAttribute[ATTRIBUTE_SETGAIN].f32 == 1.0f)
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
        if (omega < KF_OMEGA_LO)
            omega = KF_OMEGA_LO;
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
