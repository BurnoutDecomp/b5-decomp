// =====================================================================================
// rw::audio::core::HighShelfIir2 -- 2nd-order high-shelf biquad shape.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm
// is authoritative. No LegacySrc reference source and no DecFIGS DWARF exist. Bodies are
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
#include "rw/audio/core/Voice.h"   // the owning Voice (mfFadeStart decay accumulator)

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

static inline f64 Fsqrts(f64 x) { return static_cast<f32>(sqrt(x)); }

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97978 -- return &off_82F8D014.
// -------------------------------------------------------------------------------------
char **HighShelfIir2::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_HighShelfIir2Desc);
}

// -------------------------------------------------------------------------------------
// CalculateFilterCoefficients @0x82B97988
// omega = pre-warped cutoff; gain = linear shelf gain. With s = sin(omega),
// c = cos(omega), A = sqrt(gain), sqrtA = sqrt(A), and 0.70710653 (= 1/sqrt(2)) the asm
// builds the RBJ high-shelf coefficients. Here the normalising denominator is
//   denom = beta - ((A-1)*c - (A+1)),   beta = 2*sqrtA*(s*0.70710653),  k = 1/denom.
// Stores (block at +0x9C, a1[39..43] -> a1,a2,b0,b1,b2):
//   a2 = -(beta - -((A-1)*c - (A+1))) * k
//   a1 = (-((A+1)*c - (A-1)) * k) * 2
//   b0 = (beta + (A-1)*c + (A+1)) * k * A
//   b2 = (-(beta - ((A-1)*c + (A+1))) * k) * A
//   b1 = (((A+1)*c + (A-1)) * k * A) * -2
// -------------------------------------------------------------------------------------
void HighShelfIir2::CalculateFilterCoefficients(f64 omega, f64 gain)
{
    const f32 s = static_cast<f32>(sin(omega)); // fp31 (frsp'd)
    const f64 c = cos(omega);
    const f64 A = Fsqrts(gain);     // v10
    const f64 sqrtA = Fsqrts(A);    // v11

    const f64 beta = (sqrtA * (s * 0.70710653)) * 2.0;
    const f64 k = 1.0 / (beta - (((A - 1.0) * c) - (A + 1.0)));

    mCoefficients.a2 = static_cast<f32>(-(beta - -(((A - 1.0) * c) - (A + 1.0))) * k);
    mCoefficients.a1 = static_cast<f32>((-(((A + 1.0) * c) - (A - 1.0)) * k) * 2.0);
    mCoefficients.b0 = static_cast<f32>(((beta + ((A - 1.0) * c)) + (A + 1.0)) * k * A);
    mCoefficients.b2 = static_cast<f32>((-(beta - (((A - 1.0) * c) + (A + 1.0))) * k) * A);
    mCoefficients.b1 = static_cast<f32>(((((A + 1.0) * c) + (A - 1.0)) * k * A) * -2.0);
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2EA8
// As LowShelf but seeds cutoff/cached omega to 96000 (a Nyquist-parked high shelf):
// Initialize<HighShelfIir2>(self, 0x28), clear active flag, cutoff 96000 / gain 1
// (live + cached), fold (700 - oldAttr) into the voice's decay accumulator (mfFadeStart), park
// at 700. (Initialize<T> reproduced inline; FLAGGED.)
// -------------------------------------------------------------------------------------
bool HighShelfIir2::CreateInstance(PlugIn* instance, void* /*context*/)
{
    HighShelfIir2* self = static_cast<HighShelfIir2*>(instance);
    // Reference plugin.h:1776 Initialize<T>: placement construction (vtable, six Iir2
    // constructors) and the attribute table at +0x28 (ARTIST li r4,0x28 before the call).
    Initialize(self, offsetof(HighShelfIir2, mAttribute));

    const f32 oldAttr = self->mDecaySamples;       // lfs 0x18

    self->mFilterState = FILTERSTATE_OFF;                               // stw 0 -> 0x98
    self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 96000.0f;                    // stfs flt_820AA8F0 -> 0x28
    self->mLastNormalizedFrequency = 96000.0f;                     // stfs -> 0xB0
    self->mAttribute[ATTRIBUTE_SETGAIN].f32 = 1.0f;                              // stfs flt_82001C98 -> 0x30
    self->mLastGain = 1.0f;                          // stfs -> 0xB4

    // Fold this shape's decay-tail delta into the owning voice's accumulator:
    // voice+0x28 == Voice::mfFadeStart, BY NAME (2026-08-25 wave 4; was a raw
    // reinterpret over the old void* mpInput misreading).
    self->mpVoice->mfFadeStart = (700.0f - oldAttr) + self->mpVoice->mfFadeStart;

    self->mDecaySamples = 700.0f;                   // stfs flt_8205820C -> 0x18
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B9E1F8
// Mirror of LowShelf with the bypass test inverted toward Nyquist: bypass (clear-on-
// deactivate) when omega is at/above the high edge OR gain == 1; otherwise activate,
// clamp omega up to the low edge, recompute on a changed (omega, gain) and filter.
// -------------------------------------------------------------------------------------
#if defined(_XBOX) && defined(_MSC_VER)
// ARTIST shares a single function epilogue between the filter and bypass paths.
#pragma optimize("s", on)
#endif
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
            for (u32 ch = 0; ch < mOutputChannels; ++ch)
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
