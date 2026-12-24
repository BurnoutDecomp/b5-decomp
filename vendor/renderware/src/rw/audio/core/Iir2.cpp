// =====================================================================================
// rw::audio::core::Iir2::Filter -- 2nd-order (biquad) IIR filter kernel.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX @0x82B69DD0; the
// PowerPC asm is authoritative. No LegacySrc reference source and no DecFIGS DWARF exist.
//
// Form (direct-form-I, per the fmadds/fnmsubs trace -- fnmsubs a,b,c == c - a*b):
//   y[n] = c2*x[n] + c3*x[n-1] + c4*x[n-2] - c0*y[n-1] - c1*y[n-2] + 1e-18
// where the coefficient block is { c0, c1, c2, c3, c4 } and the persistent state is
// { x[-1], x[-2], y[-1], y[-2] }. The +1e-18 term is the engine's denormal-flush bias
// (flt_8214B108). The X360 kernel processes a fixed 256-sample block (r5 < r5+0x400),
// unrolled 8 samples per iteration. Preserve its feedforward order and single-rounding
// fused sites: algebraically equivalent sums diverge once fed back into the history.
//
// IDA renders this as a nullary method because the _savefpr_24/_restfpr_24 prologue
// hides the register arguments; the call-site/asm register usage is authoritative:
//   r3 = filter state (4 floats)   r4 = dst   r5 = src   r6 = coeffs (5 floats)
// =====================================================================================

#include "rw/audio/core/Iir2.h"

#include <cmath>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
// XDK has no scalar FMA intrinsic. Keep this helper out of line so each ordered
// f32 product-plus-add is contracted by the target compiler without re-associating
// adjacent filter taps across their intermediate rounding point.
__declspec(noinline) f32 Iir2MulAdd(f32 a, f32 b, f32 c)
{
    return a * b + c;
}
}

void Iir2::Filter(f32 *pDst, const f32 *pSrc, const FilterCoefficients *pFilterCoefficients)
{
    const f32 KF_DENORMAL_FLUSH = 1.0e-18f; // ARTIST 0x8214B108

    const f32 *pEnd = pSrc + KI_BLOCK_SAMPLES;
    const f32 a1 = pFilterCoefficients->a1;
    const f32 a2 = pFilterCoefficients->a2;
    const f32 b0 = pFilterCoefficients->b0;
    const f32 b1 = pFilterCoefficients->b1;
    const f32 b2 = pFilterCoefficients->b2;
    f32 in1 = mInHistory.delay1;
    f32 in2 = mInHistory.delay2;
    f32 out1 = mOutHistory.delay1;
    f32 out2 = mOutHistory.delay2;

    // Eight samples a pass; the console reads the whole group before the first store (0x82B69E18..0x82B69E44).
    while (pSrc < pEnd)
    {
        const f32 x0 = pSrc[0];
        const f32 x1 = pSrc[1];
        const f32 x2 = pSrc[2];
        const f32 x3 = pSrc[3];
        const f32 x4 = pSrc[4];
        const f32 x5 = pSrc[5];
        const f32 x6 = pSrc[6];
        const f32 x7 = pSrc[7];
        pSrc += 8;

        const f32 y0 = x0 * b0 + in1 * b1 + in2 * b2 + KF_DENORMAL_FLUSH - out1 * a1 - out2 * a2;
        pDst[0] = y0;
        const f32 y1 = x1 * b0 + x0 * b1 + in1 * b2 + KF_DENORMAL_FLUSH - y0 * a1 - out1 * a2;
        pDst[1] = y1;
        const f32 y2 = x2 * b0 + x1 * b1 + x0 * b2 + KF_DENORMAL_FLUSH - y1 * a1 - y0 * a2;
        pDst[2] = y2;
        const f32 y3 = x3 * b0 + x2 * b1 + x1 * b2 + KF_DENORMAL_FLUSH - y2 * a1 - y1 * a2;
        pDst[3] = y3;
        const f32 y4 = x4 * b0 + x3 * b1 + x2 * b2 + KF_DENORMAL_FLUSH - y3 * a1 - y2 * a2;
        pDst[4] = y4;
        const f32 y5 = x5 * b0 + x4 * b1 + x3 * b2 + KF_DENORMAL_FLUSH - y4 * a1 - y3 * a2;
        pDst[5] = y5;
        const f32 y6 = x6 * b0 + x5 * b1 + x4 * b2 + KF_DENORMAL_FLUSH - y5 * a1 - y4 * a2;
        pDst[6] = y6;
        const f32 y7 = x7 * b0 + x6 * b1 + x5 * b2 + KF_DENORMAL_FLUSH - y6 * a1 - y5 * a2;
        pDst[7] = y7;
        pDst += 8;

        in1 = x7;
        in2 = x6;
        out1 = y7;
        out2 = y6;
    }

    mInHistory.delay1 = in1;
    mInHistory.delay2 = in2;
    mOutHistory.delay1 = out1;
    mOutHistory.delay2 = out2;
}

// -------------------------------------------------------------------------------------
// rw::audio::core::Iir2::ClearBuffer
// Zero one channel's biquad history. The leaf at 0x82B69F58 is called from
// the per-channel reset loop at 0x82B9E360.
// -------------------------------------------------------------------------------------
void Iir2::ClearBuffer()
{
    mInHistory.delay1 = 0.0f;
    mInHistory.delay2 = 0.0f;
    mOutHistory.delay1 = 0.0f;
    mOutHistory.delay2 = 0.0f;
}

} // namespace core
} // namespace audio
} // namespace rw
