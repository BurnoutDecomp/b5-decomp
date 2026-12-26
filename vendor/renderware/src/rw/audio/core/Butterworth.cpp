// =====================================================================================
// rw::audio::core::Butterworth -- cascaded 2nd-order Butterworth IIR section bodies.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store. No DecFIGS DWARF exists.
//   Filter        @0x82B649E8 -- store-for-store
//   ClearBuffer   @0x82B64980 -- store-for-store
//   CreateInstance@0x82B6C420 -- store-for-store
//   GetSize       @0x82B6C408 -- store-for-store
//   CalculateFilterCoefficients @0x82B64698 -- the cascade designer, DECODED AND
//                              BODIED 2026-08-28 (phase E); see its header comment.
// See Butterworth.h for the byte-exact layout.
// =====================================================================================

#include "rw/audio/core/Butterworth.h"

#include <xtl.h>   // XMemSet
#include <cmath>   // std::tan / std::pow (the design maths)

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// GetSize @0x82B6C408
// align8(20*order + 55) + 20*order  -- header (rounded so buffer A starts 8-aligned)
// plus the two 20*order work buffers (the second packed immediately after the first).
// -------------------------------------------------------------------------------------
u32 Butterworth::GetSize(int order)
{
    return ((20u * order + 55u) & 0xFFFFFFF8u) + 20u * order;
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82B6C420
// ARTIST records the channel count and the offsets of the two history buffers
// at +0x28, +0x2C and +0x2E. Both buffers start on eight-byte boundaries.
// -------------------------------------------------------------------------------------
Butterworth* Butterworth::CreateInstance(System* /*system*/, int channels, u32 address)
{
    Butterworth* self = reinterpret_cast<Butterworth*>(address);
    const u32 historyBytes = KU_ROW_BYTES * channels;
    const u32 inputHistory = (address + sizeof(Butterworth) + 7u) & ~7u;
    self->mInputHistoryOffset = static_cast<u16>(inputHistory - address);
    self->mChannels = static_cast<u8>(channels);

    // Filter at 0x82B649E8 walks five float samples per history row.
    f32* input = reinterpret_cast<f32*>(inputHistory);
    const u32 outputHistory =
        (reinterpret_cast<u32>(input + (KU_ROW_BYTES / sizeof(f32)) * channels) + 7u) & ~7u;
    self->mOutputHistoryOffset = static_cast<u16>(outputHistory - address);

    XMemSet(reinterpret_cast<void*>(inputHistory), 0, historyBytes);
    XMemSet(reinterpret_cast<void*>(outputHistory), 0, historyBytes);
    return self;
}

// -------------------------------------------------------------------------------------
// ClearBuffer @0x82B64980
// Zero both work buffers (each 20*count bytes), addressed via the recorded relative
// offsets.
// -------------------------------------------------------------------------------------
void Butterworth::ClearBuffer()
{
    char *base = reinterpret_cast<char *>(this);
    char *bufA = base + mInputHistoryOffset;
    char *bufB = base + mOutputHistoryOffset;
    XMemSet(bufA, 0, 20u * mChannels);
    XMemSet(bufB, 0, 20u * mChannels);
}

// -------------------------------------------------------------------------------------
// Filter @0x82B649E8
// Run the 2nd-order section over a 256-sample block for every channel, threading the
// per-channel input/output history through the two work-buffer rows (5 f32 each: row A
// holds x[n-1..n-4]+scratch, row B holds y[n-1..n-4]+scratch), and ping-pong the ctx
// src/dst buffer slots at the end (asm: ctx+0x3000C <-> ctx+0x30010).
//
// Per output sample (the difference equation, fmadds/fsubs, +1e-18 denormal-flush bias
// flt_8214B108, store-for-store):
//   ff = b[1]*x1 + b[0]*x0 + b[2]*x2 + b[3]*x3 + b[4]*x4
//   fb = a[2]*y1 + a[1]*y0h + a[3]*y2 + a[4]*y3
//   y  = ff - fb + 1e-18
// with the input/output delay lines rotated each sample exactly as the asm shifts the
// fp registers.
// -------------------------------------------------------------------------------------
void Butterworth::Filter(AudioProcessContext *pMixer)
{
    AudioChannelBuffer *pSrcSampleBuffer = pMixer->mpSrcBuffer;
    AudioChannelBuffer *pDstSampleBuffer = pMixer->mpDstBuffer;

    // Five history values per channel: x[n]..x[n-4], and y[n-1]..y[n-4] in slots 1..4.
    f32 (*pInputHistory)[5] = reinterpret_cast<f32 (*)[5]>(reinterpret_cast<char *>(this) + mInputHistoryOffset);
    f32 (*pOutputHistory)[5] = reinterpret_cast<f32 (*)[5]>(reinterpret_cast<char *>(this) + mOutputHistoryOffset);

    for (u32 channel = 0; channel < static_cast<u32>(mChannels); ++channel)
    {
        const f32 *pSrc = pSrcSampleBuffer->mpSamples + pSrcSampleBuffer->muStride * channel;
        f32 *pDst = pDstSampleBuffer->mpSamples + pDstSampleBuffer->muStride * channel;

        f32 *pInputRow = pInputHistory[channel];
        f32 *pOutputRow = pOutputHistory[channel];
        f32 x0 = pInputRow[0];
        f32 x1 = pInputRow[1];
        f32 x2 = pInputRow[2];
        f32 x3 = pInputRow[3];
        f32 x4 = pInputRow[4]; // replaced before its first use: ARTIST has no load for it
        f32 y1 = pOutputRow[1];
        f32 y2 = pOutputRow[2];
        f32 y3 = pOutputRow[3];
        f32 y4 = pOutputRow[4];

        for (int i = 0; i < 256; ++i)
        {
            x4 = x3;
            x3 = x2;
            x2 = x1;
            x1 = x0;
            x0 = pSrc[i];

            // One term a statement: ARTIST adds them in index order (0x82B64A94..0x82B64AFC).
            f32 feedforward = mCoefficients.b[0] * x0;
            feedforward += mCoefficients.b[1] * x1;
            feedforward += mCoefficients.b[2] * x2;
            feedforward += mCoefficients.b[3] * x3;
            feedforward += mCoefficients.b[4] * x4;
            f32 feedback = mCoefficients.a[1] * y1;
            feedback += mCoefficients.a[2] * y2;
            feedback += mCoefficients.a[3] * y3;
            feedback += mCoefficients.a[4] * y4;

            const f32 y0 = feedforward - feedback + 1.0e-18f; // ARTIST 0x8214B108
            pDst[i] = y0;
            y4 = y3;
            y3 = y2;
            y2 = y1;
            y1 = y0;
        }

        pInputRow[0] = x0;
        pInputRow[1] = x1;
        pInputRow[2] = x2;
        pInputRow[3] = x3;
        pInputRow[4] = x4;
        pOutputRow[1] = y1;
        pOutputRow[2] = y2;
        pOutputRow[3] = y3;
        pOutputRow[4] = y4;
    }

    pMixer->mpDstBuffer = pSrcSampleBuffer;
    pMixer->mpSrcBuffer = pDstSampleBuffer;
}

// =====================================================================================
// CalculateFilterCoefficients @0x82B64698 -- the cascade designer. NO LONGER A KEYSTONE:
// decoded and bodied 2026-08-28 (phase E; report
// progress/scratch_dossiers/butterworth_coefficients_decode_codex.md).
//
// It had TWO blockers and both are now gone:
//   * the "anonymous, fully un-typed helper sub_82C09970" it calls six times is the X360
//     CRT's double-precision pow(x, y) core (x in f1, y in f2, result in f1), identified
//     while unblocking Limiter1::Configure;
//   * the three rodata design tables are not bespoke tuning curves at all -- they are the
//     textbook pieces of a bilinear-transform Butterworth design, named by the same-era
//     audio MAP (rwaudiocore):
//       unk_82F87B88 = sButterworthPolynomials[4][5]  -- the normalized analog
//                      denominators, i.e. 1 / sqrt(2) / 2,2 / the order-4 row
//       unk_82F87BD8 = sCoefficientAMultipliers[4][5][5] -- the EXACT integer matrix
//                      expanding (1+z)^(N-j) (1-z)^j; all 100 cells verified to 0.0 error
//       unk_82F87D68 = sCoefficientsB[4][5]           -- Pascal's triangle, C(N,k)
//     The last two are exact integers and could be recomputed; the first is embedded as
//     recovered VALUES because the image stores slightly rounded source literals
//     (1.414214f, 2.613126f, 3.414214f -- up to 4 ULP off the exact irrationals), and
//     recomputing them with sqrt would silently change the target's single-precision
//     results.
//
// The design: clear the ten coefficient slots, pre-warp the cutoff with tan, build the
// basis {1, w, w^(2^shape), w^(3^shape), w^(4^shape)} with the six pow calls, combine the
// three tables into b[] and a[], normalise both by a[0], and finally scale b[] so the gain
// is unity at DC (low-pass) or Nyquist (high-pass).
//
// FLOATING-POINT FIDELITY NOTE: the console evaluates this in single precision with one
// fused multiply-add per accumulation step (fmadds). Native XDK compilation contracts
// the multiply-add expressions below; keep the other operations in their original order.
// The `shape` attribute is exponentiated as pow(2/3/4, shape) and then used as an exponent
// on the warp -- deliberately NOT collapsed to integer powers, because shape is a live
// float attribute and the nesting is what the console computes.
// =====================================================================================
namespace
{
    // ---- the three recovered design tables ------------------------------------------
    // Row index is (order - 1); orders 1..4 (the console's MAX_ORDER).
    f32 KAF_BUTTERWORTH_POLYNOMIALS[4][5] = {
        { 1.0f, 1.0f,      0.0f,      0.0f,      0.0f },
        { 1.0f, 1.414214f, 1.0f,      0.0f,      0.0f },   // word 3FB504F7
        { 1.0f, 2.0f,      2.0f,      1.0f,      0.0f },
        { 1.0f, 2.613126f, 3.414214f, 2.613126f, 1.0f }    // words 40273D75 / 405A827B
    };

    // M[k][j] = coefficient of z^k in (1+z)^(N-j) (1-z)^j -- exact small integers.
    f32 KAF_COEFFICIENT_A_MULTIPLIERS[4][5][5] = {
        { { 1,  1, 0, 0, 0 }, { 1, -1, 0, 0, 0 }, { 0, 0, 0, 0, 0 },
          { 0,  0, 0, 0, 0 }, { 0,  0, 0, 0, 0 } },
        { { 1,  1,  1, 0, 0 }, { 2,  0, -2, 0, 0 }, { 1, -1,  1, 0, 0 },
          { 0,  0,  0, 0, 0 }, { 0,  0,  0, 0, 0 } },
        { { 1,  1,  1,  1, 0 }, { 3,  1, -1, -3, 0 }, { 3, -1, -1,  3, 0 },
          { 1, -1,  1, -1, 0 }, { 0,  0,  0,  0, 0 } },
        { { 1,  1,  1,  1,  1 }, { 4,  2,  0, -2, -4 }, { 6,  0, -2,  0,  6 },
          { 4, -2,  0,  2, -4 }, { 1, -1,  1, -1,  1 } }
    };

    // C(N, k) -- Pascal's triangle, the numerator binomials.
    f32 KAF_COEFFICIENTS_B[4][5] = {
        { 1, 1, 0, 0, 0 },
        { 1, 2, 1, 0, 0 },
        { 1, 3, 3, 1, 0 },
        { 1, 4, 6, 4, 1 }
    };

}

void Butterworth::CalculateFilterCoefficients(f32 afCutoff, u32 auOrder,
                                              f32 afSampleRate, FilterType aeType,
                                              f32 afShape)
{
    XMemSet(&mCoefficients, 0, sizeof(mCoefficients));

    // The pre-warp: cot for the low-pass, tan for the high-pass; any other type keeps the zero.
    f32 transformedFreq[5] = {1.0f};
    if (aeType == KFILTER_LOWPASS)
        transformedFreq[1] = 1.0f / static_cast<f32>(std::tan(static_cast<f64>(((afCutoff * 6.2831855f) / afSampleRate) * 0.5f)));
    else if (aeType == KFILTER_HIGHPASS)
        transformedFreq[1] = static_cast<f32>(std::tan(static_cast<f64>(((afCutoff * 6.2831855f) / afSampleRate) * 0.5f)));

    transformedFreq[2] = static_cast<f32>(std::pow(static_cast<f64>(transformedFreq[1]),
        static_cast<f64>(static_cast<f32>(std::pow(2.0, static_cast<f64>(afShape))))));
    transformedFreq[3] = static_cast<f32>(std::pow(static_cast<f64>(transformedFreq[1]),
        static_cast<f64>(static_cast<f32>(std::pow(3.0, static_cast<f64>(afShape))))));
    transformedFreq[4] = static_cast<f32>(std::pow(static_cast<f64>(transformedFreq[1]),
        static_cast<f64>(static_cast<f32>(std::pow(4.0, static_cast<f64>(afShape))))));

    // The high-pass flips the sign of the odd terms (z -> -z).
    for (u32 i = 0; i <= auOrder; ++i)
    {
        const f32 sign = (aeType != KFILTER_LOWPASS && (i & 1)) ? -1.0f : 1.0f;
        mCoefficients.b[i] = KAF_COEFFICIENTS_B[auOrder - 1][i] * sign;
        mCoefficients.a[i] = 0.0f;
        for (u32 j = 0; j <= auOrder; ++j)
        {
            mCoefficients.a[i] += KAF_BUTTERWORTH_POLYNOMIALS[auOrder - 1][j]
                                * KAF_COEFFICIENT_A_MULTIPLIERS[auOrder - 1][i][j] * transformedFreq[j] * sign;
        }
    }

    // Normalise by a[0].
    const f32 inverseA0 = 1.0f / mCoefficients.a[0];
    for (int i = auOrder; i >= 0; --i)
    {
        mCoefficients.b[i] *= inverseA0;
        mCoefficients.a[i] *= inverseA0;
    }

    // Unity gain at z = 1 for the low-pass, z = -1 for the high-pass.
    f32 sumA = 0.0f;
    f32 sumB = 0.0f;
    for (u32 i = 0; i <= auOrder; ++i)
    {
        const f32 sign = (aeType != KFILTER_LOWPASS && (i & 1)) ? -1.0f : 1.0f;
        sumA += mCoefficients.a[i] * sign;
        sumB += mCoefficients.b[i] * sign;
    }
    const f32 gain = sumA / sumB;
    for (u32 i = 0; i <= auOrder; ++i)
        mCoefficients.b[i] *= gain;
}

} // namespace core
} // namespace audio
} // namespace rw
