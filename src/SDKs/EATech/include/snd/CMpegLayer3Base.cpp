// ============================================================================
// SDKs/EATech/include/snd/CMpegLayer3Base.cpp
//
// Snd::CMpegLayer3Base -- the MPEG Layer III spectral stages (see the header).
//
//   ~CMpegLayer3Base, Dequantize, Stereo, Reorder, AntiAlias, Hybrid,
//   i_stereo_k_values, and the file-static kernels they call (PDB names):
//   ScaleSamples (Dequantize), Imdct36X1 / Imdct12X1 / OverlapAddX4 (Hybrid).
//
// Reconstructed from the console assembly, with the names, signatures and locals of the X360 audio PDB
// (Snd::CMpegLayer3Base, its static tables and the five kernels above). The stages are the same code as
// rw::audio::core::CMpegLayer3Base's (vendor/renderware/src/rw/audio/core/EaLayer3Dec.cpp: ARTIST links
// both, Reorder / AntiAlias / the kernels byte for byte alike apart from member offsets and table
// addresses). Every table is dumped from the image (big-endian), never retyped from the ISO tables: the
// image's scale-factor-band rows, IMDCT windows and alias coefficients are its own variants.
// Imdct36X1 and Imdct12X1 follow ARTIST's structure (0x82B78B18 / 0x82B78748): unrolled prefix sums, the windowed
// network, the three-window loop with its three output arms; both are still nonmatching (see their comments).
// ============================================================================

#include "SDKs/EATech/include/snd/CMpegLayer3Base.h"
#include "SDKs/EATech/include/snd/sndmix.h"

#include <cstring> // std::memset

namespace Snd
{


namespace
{

// Spectral lines per channel per granule, and per sub-band.
const s32 KI_GRANULE_LINES = 576;
const s32 KI_SUBBAND_LINES = 18;


// Pre-emphasis added to the long-block scale factors when preFlag is set (ARTIST 0x8214D700, 22 bytes).
const s8 pretab[22] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0,
};


} // namespace

// The tables stand in the image's order (ARTIST 0x82155B58 .. 0x82156137).
// The scale-factor-band table the PDB names CMpegLayer3Base::sfBandIndex[9] (Snd::SBI, 0x3C each): the nine
// sample-rate rows, 23 long-block boundaries (lines) and 14 short-block boundaries (lines per window) each.
// ARTIST's copy is at 0x82155B58, in the order the image holds them.
const SBI CMpegLayer3Base::sfBandIndex[9] =
{
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196, 238, 288, 342, 418, 576 }, { 0, 4, 8, 12, 16, 22, 30, 40, 52, 66, 84, 106, 136, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 42, 50, 60, 72, 88, 106, 128, 156, 190, 230, 276, 330, 384, 576 }, { 0, 4, 8, 12, 16, 22, 28, 38, 50, 64, 80, 100, 126, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 54, 66, 82, 102, 126, 156, 194, 240, 296, 364, 448, 550, 576 }, { 0, 4, 8, 12, 16, 22, 30, 42, 58, 78, 104, 138, 180, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 24, 32, 42, 56, 74, 100, 132, 174, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 114, 136, 162, 194, 232, 278, 330, 394, 464, 540, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 136, 180, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 580 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 164, 194 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 580 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 164, 194 } },
    { { 0, 12, 24, 36, 48, 60, 72, 88, 108, 132, 160, 192, 232, 280, 336, 400, 476, 566, 568, 570, 572, 574, 576 }, { 0, 8, 16, 24, 36, 52, 72, 96, 124, 160, 162, 164, 166, 168 } },
};

namespace
{

// MPEG-1 intensity-stereo ratios tan(is_pos * pi / 12), as dumped.
const f32 kafIsRatio[16] =
{
    0.0f, 0.2679492f, 0.57735026f, 1.0f, 1.7320508f, 3.732051f, 1e+11f, -3.732051f,
    -1.7320508f, -1.0f, -0.57735026f, -0.2679492f, 0.0f, 0.2679492f, 0.57735026f, 1.0f,
};

// LSF intensity-stereo scales: row 0 = 2^(-n/4), row 1 = 2^(-n/2).
const f32 kafIsLsf[2][32] =
{
    {
        1.0f, 0.8408964f, 0.70710677f, 0.59460354f, 0.5f, 0.4204482f, 0.35355338f, 0.29730177f,
        0.25f, 0.2102241f, 0.17677669f, 0.14865088f, 0.125f, 0.10511205f, 0.088388346f, 0.07432544f,
        0.0625f, 0.052556027f, 0.044194173f, 0.03716272f, 0.03125f, 0.026278013f, 0.022097087f, 0.01858136f,
        0.015625f, 0.013139007f, 0.011048543f, 0.00929068f, 0.0078125f, 0.0065695033f, 0.0055242716f, 0.00464534f,
    },
    {
        1.0f, 0.70710677f, 0.5f, 0.35355338f, 0.25f, 0.17677669f, 0.125f, 0.088388346f,
        0.0625f, 0.044194173f, 0.03125f, 0.022097087f, 0.015625f, 0.011048543f, 0.0078125f, 0.0055242716f,
        0.00390625f, 0.0027621358f, 0.001953125f, 0.0013810679f, 0.0009765625f, 0.00069053395f, 0.00048828125f, 0.00034526698f,
        0.00024414062f, 0.00017263349f, 0.00012207031f, 8.6316744e-05f, 6.1035156e-05f, 4.3158372e-05f, 3.0517578e-05f, 2.1579186e-05f,
    },
};

} // namespace

// The alias-reduction coefficients (PDB: static const AntiAliasCoefficients sAntiAliasCoefficients; ARTIST
// 0x82155EB8): cs[8] then ca[8].
const AntiAliasCoefficients CMpegLayer3Base::sAntiAliasCoefficients =
{
    {
    0.8574929f, // 0x82155EB8
    0.881742f, // 0x82155EBC
    0.94962865f, // 0x82155EC0
    0.9833146f, // 0x82155EC4
    0.9955178f, // 0x82155EC8
    0.9991606f, // 0x82155ECC
    0.9998992f, // 0x82155ED0
    0.99999315f, // 0x82155ED4
    },
    {
    -0.51449573f, // 0x82155ED8
    -0.47173196f, // 0x82155EDC
    -0.31337744f, // 0x82155EE0
    -0.1819132f, // 0x82155EE4
    -0.09457419f, // 0x82155EE8
    -0.040965583f, // 0x82155EEC
    -0.014198569f, // 0x82155EF0
    -0.0036999746f, // 0x82155EF4
    },
};

namespace
{

// IMDCT window per block type (0 normal, 1 start, 2 short, 3 stop): the PDB names it `win` (static float [4][36]);
// the values are ARTIST 0x82155EF8..0x82156137, dumped from the image.
const f32 win[4][36] =
{
    {
        0.016141215f, 0.05360318f, 0.100707136f, 0.16280818f, 0.5f, 0.38388735f,
        0.6206114f, 1.1659756f, 3.8720753f, -4.225629f, -1.519529f, -0.97416484f,
        -0.73744076f, -1.2071068f, -0.5163616f, -0.45426053f, -0.40715656f, -0.3696946f,
        -0.3387627f, -0.31242222f, -0.28939587f, -0.26880082f, -0.5f, -0.23251417f,
        -0.21596715f, -0.20004979f, -0.18449493f, -0.16905846f, -0.15350361f, -0.13758625f,
        -0.12103922f, -0.20710678f, -0.084752575f, -0.06415752f, -0.041131172f, -0.014790705f,
    },
    {
        0.016141215f, 0.05360318f, 0.100707136f, 0.16280818f, 0.5f, 0.38388735f,
        0.6206114f, 1.1659756f, 3.8720753f, -4.225629f, -1.519529f, -0.97416484f,
        -0.73744076f, -1.2071068f, -0.5163616f, -0.45426053f, -0.40715656f, -0.3696946f,
        -0.33908543f, -0.3151181f, -0.29642227f, -0.28184548f, -0.5411961f, -0.2621323f,
        -0.25387916f, -0.2329629f, -0.19852729f, -0.15233535f, -0.0964964f, -0.03342383f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    },
    {
        0.0483008f, 0.15715657f, 0.28325045f, 0.42953748f, 1.2071068f, 0.8242648f,
        1.1451749f, 1.769529f, 4.5470223f, -3.489053f, -0.7329629f, -0.15076515f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    },
    {
        -0.0f, -0.0f, -0.0f, -0.0f, -0.0f, -0.0f,
        0.15076514f, 0.7329629f, 3.489053f, -4.5470223f, -1.769529f, -1.1451749f,
        -0.8313774f, -1.306563f, -0.54142016f, -0.46528974f, -0.4106699f, -0.3700468f,
        -0.3387627f, -0.31242222f, -0.28939587f, -0.26880082f, -0.5f, -0.23251417f,
        -0.21596715f, -0.20004979f, -0.18449493f, -0.16905846f, -0.15350361f, -0.13758625f,
        -0.12103922f, -0.20710678f, -0.084752575f, -0.06415752f, -0.041131172f, -0.014790705f,
    },
};

} // namespace

// Multiply numSamples samples by scale in place (PDB Snd::ScaleSamples; ARTIST 0x82B774B0): two samples to reach a 16-byte
// boundary, then runs of sixteen and pairs.
static void ScaleSamples(f32 *pSamples, f32 scale, s32 numSamples)
{
    if (reinterpret_cast<u32>(pSamples) & 0xF)
    {
        pSamples[0] *= scale;
        pSamples[1] *= scale;
        numSamples -= 2;
        pSamples += 2;
    }
    while (numSamples >= 16)
    {
        pSamples[0] *= scale;
        pSamples[1] *= scale;
        pSamples[2] *= scale;
        pSamples[3] *= scale;
        pSamples[4] *= scale;
        pSamples[5] *= scale;
        pSamples[6] *= scale;
        pSamples[7] *= scale;
        pSamples[8] *= scale;
        pSamples[9] *= scale;
        pSamples[10] *= scale;
        pSamples[11] *= scale;
        pSamples[12] *= scale;
        pSamples[13] *= scale;
        pSamples[14] *= scale;
        pSamples[15] *= scale;
        pSamples += 16;
        numSamples -= 16;
    }
    while (numSamples >= 2)
    {
        pSamples[0] *= scale;
        pSamples[1] *= scale;
        pSamples += 2;
        numSamples -= 2;
    }
}

// Three 12-point IMDCTs of one short-block sub-band, one per window, each windowed and overlap-added at row 6, 12 or 18
// of output (PDB Snd::Imdct12X1; ARTIST 0x82B78748). input holds the windows' lines interleaved. Not exact yet: ARTIST subtracts tmp3 from
// save later and keeps the copy of tmp3 in tmp0's register.
static void Imdct12X1(f32 (*input)[4], f32 (*output)[4])
{
    for (s32 i = 0; i < 36; i += 4)
    {
        output[i][0] = output[i + 1][0] = output[i + 2][0] = output[i + 3][0] = 0.0f;
    }

    f32 tmp0, tmp1, tmp2, tmp3, tmp4, tmp5, tmp6, tmp7, tmp8, tmp9, tmp10, tmp11;
    f32 save;
    f32 pp1;
    f32 pp2;
    f32 sum;
    s32 offset = 0;
    for (s32 i = 0; i < 3; ++i)
    {
        // Input aliasing for the 12-point IDCT.
        input[15 + i][0] += input[12 + i][0];
        input[12 + i][0] += input[9 + i][0];
        input[9 + i][0] += input[6 + i][0];
        input[6 + i][0] += input[3 + i][0];
        input[3 + i][0] += input[0 + i][0];

        // Input aliasing on the odd indices (for the 6-point IDCT).
        input[15 + i][0] += input[9 + i][0];
        input[9 + i][0] += input[3 + i][0];

        // 3-point IDCT on the even indices.
        pp2 = input[12 + i][0] * 0.5f;       // 0x82001DA0
        pp1 = input[6 + i][0] * 0.8660254f;  // 0x821564CC
        sum = input[0 + i][0] + pp2;
        tmp1 = input[0 + i][0] - input[12 + i][0];
        tmp0 = sum + pp1;
        tmp2 = sum - pp1;

        // 3-point IDCT on the odd indices.
        pp2 = input[15 + i][0] * 0.5f;
        pp1 = input[9 + i][0] * 0.8660254f; // 0x821564CC
        tmp3 = input[3 + i][0] + pp2;
        tmp4 = input[3 + i][0] - input[15 + i][0];
        tmp5 = tmp3 + pp1;
        tmp3 -= pp1;

        // Twiddle factors on the odd indices.
        tmp3 *= 1.9318516f;  // 0x821564D0
        tmp4 *= cos4_0;
        tmp5 *= 0.5176381f;  // 0x821564D4

        // Output butterflies on the two 3-point IDCTs.
        save = tmp0;
        tmp0 += tmp5;
        tmp5 = save - tmp5;
        save = tmp1;
        tmp1 += tmp4;
        tmp4 = save - tmp4;
        save = tmp2;
        tmp2 += tmp3;
        tmp3 = save - tmp3;

        // Twiddle factors for the 12-point IDCT.
        tmp0 *= 0.5043145f;  // 0x821564D8
        tmp1 *= cos8_0;
        tmp2 *= 0.6302362f;  // 0x821564DC
        tmp3 *= 0.8213398f;  // 0x821564E0
        tmp4 *= cos8_1;
        tmp5 *= 3.830649f;   // 0x821564E4

        // The 12-point modified IDCT times the short window.
        tmp8 = -tmp0 * 0.7933533f;    // 0x821564E8
        tmp9 = -tmp0 * 0.6087614f;    // 0x821564EC
        tmp10 = -tmp1 * 0.38268343f;  // 0x821564F4
        tmp7 = -tmp1 * 0.9238795f;    // 0x821564F0
        tmp6 = -tmp2 * 0.9914449f;    // 0x821564F8
        tmp11 = -tmp2 * 0.13052619f;  // 0x821564FC
        tmp0 = tmp3 * 0.13052619f;    // 0x82156504
        tmp1 = tmp4 * 0.38268343f;    // 0x82156500
        tmp2 = tmp5 * 0.6087614f;     // 0x82156508
        save = tmp3;
        tmp3 = -tmp5 * 0.7933533f; // 0x821564E8
        tmp4 = -tmp4 * 0.9238795f; // 0x821564F0
        tmp5 = -save * 0.9914449f; // 0x821564F8

        if (offset == 0)
        {
            output[6][0] += tmp0;
            output[7][0] += tmp1;
            output[8][0] += tmp2;
            output[9][0] += tmp3;
            output[10][0] += tmp4;
            output[11][0] += tmp5;
            output[12][0] += tmp6;
            output[13][0] += tmp7;
            output[14][0] += tmp8;
            output[15][0] += tmp9;
            output[16][0] += tmp10;
            output[17][0] += tmp11;
        }
        else if (offset == 6)
        {
            output[12][0] += tmp0;
            output[13][0] += tmp1;
            output[14][0] += tmp2;
            output[15][0] += tmp3;
            output[16][0] += tmp4;
            output[17][0] += tmp5;
            output[18][0] += tmp6;
            output[19][0] += tmp7;
            output[20][0] += tmp8;
            output[21][0] += tmp9;
            output[22][0] += tmp10;
            output[23][0] += tmp11;
        }
        else
        {
            output[18][0] += tmp0;
            output[19][0] += tmp1;
            output[20][0] += tmp2;
            output[21][0] += tmp3;
            output[22][0] += tmp4;
            output[23][0] += tmp5;
            output[24][0] += tmp6;
            output[25][0] += tmp7;
            output[26][0] += tmp8;
            output[27][0] += tmp9;
            output[28][0] += tmp10;
            output[29][0] += tmp11;
        }
        offset += 6;
    }
}

// 36-point IMDCT of one sub-band (PDB Snd::Imdct36X1; ARTIST 0x82B78B18): input aliasing, two 9-point IDCTs on the even and the odd
// lines, the butterflies between them, then the window. The first sum of each IDCT half is made term by term (each has its own
// evaluation order in ARTIST, which one expression loses).
static void Imdct36X1(f32 (*input)[4], f32 (*output)[4], const f32* window)
{
    input[17][0] += input[16][0];
    input[16][0] += input[15][0];
    input[15][0] += input[14][0];
    input[14][0] += input[13][0];
    input[13][0] += input[12][0];
    input[12][0] += input[11][0];
    input[11][0] += input[10][0];
    input[10][0] += input[9][0];
    input[9][0] += input[8][0];
    input[8][0] += input[7][0];
    input[7][0] += input[6][0];
    input[6][0] += input[5][0];
    input[5][0] += input[4][0];
    input[4][0] += input[3][0];
    input[3][0] += input[2][0];
    input[2][0] += input[1][0];
    input[1][0] += input[0][0];

    input[17][0] += input[15][0];
    input[15][0] += input[13][0];
    input[13][0] += input[11][0];
    input[11][0] += input[9][0];
    input[9][0] += input[7][0];
    input[7][0] += input[5][0];
    input[5][0] += input[3][0];
    input[3][0] += input[1][0];

    // 9-point IDCT on the even indices.
    const f32 i0 = input[0][0] * 2.0f;
    const f32 i0p12 = i0 + input[12][0];
    f32 tmp0 = input[4][0] * 1.8793852f; // 0x8215653C
    tmp0 += input[8][0] * 1.5320889f; // 0x82156534
    tmp0 += input[16][0] * 0.34729636f; // 0x82156538
    tmp0 += i0p12;
    const f32 tmp1 = i0 + input[4][0] - input[8][0] - input[12][0] - input[12][0] - input[16][0];
    const f32 tmp2 = i0p12 - input[4][0] * 0.34729636f - input[8][0] * 1.8793852f + input[16][0] * 1.5320889f; // 0x82156538, 0x8215653C, 0x82156534
    const f32 tmp3 = i0p12 - input[4][0] * 1.5320889f + input[8][0] * 0.34729636f - input[16][0] * 1.8793852f; // 0x82156534, 0x82156538, 0x8215653C
    const f32 tmp4 = input[0][0] - input[4][0] + input[8][0] - input[12][0] + input[16][0];

    const f32 i6 = input[6][0] * 1.7320508f; // 0x82156528
    f32 tmp0_ = input[2][0] * 1.9696155f; // 0x82156530
    tmp0_ += i6;
    tmp0_ += input[10][0] * 1.2855753f; // 0x8215652C
    tmp0_ += input[14][0] * 0.6840403f; // 0x82156524
    const f32 tmp1_ = (input[2][0] - input[10][0] - input[14][0]) * 1.7320508f; // 0x82156528
    const f32 tmp2_ = input[2][0] * 1.2855753f - i6 - input[10][0] * 0.6840403f + input[14][0] * 1.9696155f; // 0x8215652C, 0x82156524, 0x82156530
    const f32 tmp3_ = input[2][0] * 0.6840403f - i6 + input[10][0] * 1.9696155f - input[14][0] * 1.2855753f; // 0x82156524, 0x82156530, 0x8215652C

    // 9-point IDCT on the odd indices.
    const f32 i0o = input[1][0] * 2.0f;
    const f32 i0p12o = i0o + input[13][0];
    f32 tmp0o = input[5][0] * 1.8793852f; // 0x8215653C
    tmp0o += input[9][0] * 1.5320889f; // 0x82156534
    tmp0o += input[17][0] * 0.34729636f; // 0x82156538
    tmp0o += i0p12o;
    const f32 tmp1o = i0o + input[5][0] - input[9][0] - input[13][0] - input[13][0] - input[17][0];
    const f32 tmp2o = i0p12o - input[5][0] * 0.34729636f - input[9][0] * 1.8793852f + input[17][0] * 1.5320889f; // 0x82156538, 0x8215653C, 0x82156534
    const f32 tmp3o = i0p12o - input[5][0] * 1.5320889f + input[9][0] * 0.34729636f - input[17][0] * 1.8793852f; // 0x82156534, 0x82156538, 0x8215653C
    const f32 tmp4o = (input[1][0] - input[5][0] + input[9][0] - input[13][0] + input[17][0]) * cos4_0;

    const f32 i6o = input[7][0] * 1.7320508f; // 0x82156528
    f32 tmp0o_ = input[3][0] * 1.9696155f; // 0x82156530
    tmp0o_ += i6o;
    tmp0o_ += input[11][0] * 1.2855753f; // 0x8215652C
    tmp0o_ += input[15][0] * 0.6840403f; // 0x82156524
    const f32 tmp1o_ = (input[3][0] - input[11][0] - input[15][0]) * 1.7320508f; // 0x82156528
    const f32 tmp2o_ = input[3][0] * 1.2855753f - i6o - input[11][0] * 0.6840403f + input[15][0] * 1.9696155f; // 0x8215652C, 0x82156524, 0x82156530
    const f32 tmp3o_ = input[3][0] * 0.6840403f - i6o + input[11][0] * 1.9696155f - input[15][0] * 1.2855753f; // 0x82156524, 0x82156530, 0x8215652C

    // Butterflies and the twiddle factors of the 36-point IDCT.
    f32 tmp[18];
    f32 e;
    f32 o;
    e = tmp0 + tmp0_;
    o = (tmp0o + tmp0o_) * 0.5019099f; // 0x82156520
    tmp[0] = e + o;
    tmp[17] = e - o;
    e = tmp1 + tmp1_;
    o = (tmp1o + tmp1o_) * 0.5176381f; // 0x821564D4
    tmp[1] = e + o;
    tmp[16] = e - o;
    e = tmp2 + tmp2_;
    o = (tmp2o + tmp2o_) * 0.55168897f; // 0x8215651C
    tmp[2] = e + o;
    tmp[15] = e - o;
    e = tmp3 + tmp3_;
    o = (tmp3o + tmp3o_) * 0.61038727f; // 0x82156518
    tmp[3] = e + o;
    tmp[14] = e - o;
    tmp[4] = tmp4 + tmp4o;
    tmp[13] = tmp4 - tmp4o;
    e = tmp3 - tmp3_;
    o = (tmp3o - tmp3o_) * 0.8717234f; // 0x82156514
    tmp[5] = e + o;
    tmp[12] = e - o;
    e = tmp2 - tmp2_;
    o = (tmp2o - tmp2o_) * 1.1831008f; // 0x82156510
    tmp[6] = e + o;
    tmp[11] = e - o;
    e = tmp1 - tmp1_;
    o = (tmp1o - tmp1o_) * 1.9318516f; // 0x821564D0
    tmp[7] = e + o;
    tmp[10] = e - o;
    e = tmp0 - tmp0_;
    o = (tmp0o - tmp0o_) * 5.7368565f; // 0x8215650C
    tmp[8] = e + o;
    tmp[9] = e - o;

    output[0][0] = window[0] * tmp[9];
    output[1][0] = window[1] * tmp[10];
    output[2][0] = window[2] * tmp[11];
    output[3][0] = window[3] * tmp[12];
    output[4][0] = window[4] * tmp[13];
    output[5][0] = window[5] * tmp[14];
    output[6][0] = window[6] * tmp[15];
    output[7][0] = window[7] * tmp[16];
    output[8][0] = window[8] * tmp[17];
    output[9][0] = window[9] * tmp[17];
    output[10][0] = window[10] * tmp[16];
    output[11][0] = window[11] * tmp[15];
    output[12][0] = window[12] * tmp[14];
    output[13][0] = window[13] * tmp[13];
    output[14][0] = window[14] * tmp[12];
    output[15][0] = window[15] * tmp[11];
    output[16][0] = window[16] * tmp[10];
    output[17][0] = window[17] * tmp[9];
    output[18][0] = window[18] * tmp[8];
    output[19][0] = window[19] * tmp[7];
    output[20][0] = window[20] * tmp[6];
    output[21][0] = window[21] * tmp[5];
    output[22][0] = window[22] * tmp[4];
    output[23][0] = window[23] * tmp[3];
    output[24][0] = window[24] * tmp[2];
    output[25][0] = window[25] * tmp[1];
    output[26][0] = window[26] * tmp[0];
    output[27][0] = window[27] * tmp[0];
    output[28][0] = window[28] * tmp[1];
    output[29][0] = window[29] * tmp[2];
    output[30][0] = window[30] * tmp[3];
    output[31][0] = window[31] * tmp[4];
    output[32][0] = window[32] * tmp[5];
    output[33][0] = window[33] * tmp[6];
    output[34][0] = window[34] * tmp[7];
    output[35][0] = window[35] * tmp[8];
}

// Overlap-add four interleaved sub-bands (PDB Snd::OverlapAddX4; ARTIST 0x82B79098, 492 B): the first 18 IMDCT
// outputs plus the saved overlap are the sub-band's output, then the overlap becomes the last 18 outputs.
// ARTIST unrolls both 18-line runs inside one counted loop over the four lanes.
static void OverlapAddX4(f32 (*outputBand)[4], f32 (*imdctOutput)[4], f32 (*prevBand)[4])
{
    for (s32 lane = 0; lane < 4; ++lane)
    {
        outputBand[0][lane] = imdctOutput[0][lane] + prevBand[0][lane];
        outputBand[1][lane] = imdctOutput[1][lane] + prevBand[1][lane];
        outputBand[2][lane] = imdctOutput[2][lane] + prevBand[2][lane];
        outputBand[3][lane] = imdctOutput[3][lane] + prevBand[3][lane];
        outputBand[4][lane] = imdctOutput[4][lane] + prevBand[4][lane];
        outputBand[5][lane] = imdctOutput[5][lane] + prevBand[5][lane];
        outputBand[6][lane] = imdctOutput[6][lane] + prevBand[6][lane];
        outputBand[7][lane] = imdctOutput[7][lane] + prevBand[7][lane];
        outputBand[8][lane] = imdctOutput[8][lane] + prevBand[8][lane];
        outputBand[9][lane] = imdctOutput[9][lane] + prevBand[9][lane];
        outputBand[10][lane] = imdctOutput[10][lane] + prevBand[10][lane];
        outputBand[11][lane] = imdctOutput[11][lane] + prevBand[11][lane];
        outputBand[12][lane] = imdctOutput[12][lane] + prevBand[12][lane];
        outputBand[13][lane] = imdctOutput[13][lane] + prevBand[13][lane];
        outputBand[14][lane] = imdctOutput[14][lane] + prevBand[14][lane];
        outputBand[15][lane] = imdctOutput[15][lane] + prevBand[15][lane];
        outputBand[16][lane] = imdctOutput[16][lane] + prevBand[16][lane];
        outputBand[17][lane] = imdctOutput[17][lane] + prevBand[17][lane];
        prevBand[0][lane] = imdctOutput[18][lane];
        prevBand[1][lane] = imdctOutput[19][lane];
        prevBand[2][lane] = imdctOutput[20][lane];
        prevBand[3][lane] = imdctOutput[21][lane];
        prevBand[4][lane] = imdctOutput[22][lane];
        prevBand[5][lane] = imdctOutput[23][lane];
        prevBand[6][lane] = imdctOutput[24][lane];
        prevBand[7][lane] = imdctOutput[25][lane];
        prevBand[8][lane] = imdctOutput[26][lane];
        prevBand[9][lane] = imdctOutput[27][lane];
        prevBand[10][lane] = imdctOutput[28][lane];
        prevBand[11][lane] = imdctOutput[29][lane];
        prevBand[12][lane] = imdctOutput[30][lane];
        prevBand[13][lane] = imdctOutput[31][lane];
        prevBand[14][lane] = imdctOutput[32][lane];
        prevBand[15][lane] = imdctOutput[33][lane];
        prevBand[16][lane] = imdctOutput[34][lane];
        prevBand[17][lane] = imdctOutput[35][lane];
    }
}

// The gain base Dequantize reads (PDB: static const float *spTwoToNegativeQuarterPower2; ARTIST 0x82F88800
// holds 0x8214D7CC, the table's entry 45).
const f32 *CMpegLayer3Base::spTwoToNegativeQuarterPower2 = &sTwoToNegativeQuarterPower[45];

// ----------------------------------------------------------------------------
// The class vtable store and the base-class destructor call (vtable store +
// Close() when a stream is open) are compiler-emitted around this body.
// ----------------------------------------------------------------------------
CMpegLayer3Base::~CMpegLayer3Base()
{
    if (mpPrevBlockX4 != 0)
        CODADelete(mpPrevBlockX4);
}

// ARTIST 0x82B77608. Long blocks scale the 22 long bands, mixed blocks the first 8 (MPEG-1 rows, sfreq below
// 3) or 6, short blocks none; short and mixed blocks then scale each short band's three windows. A band
// whose gain is exactly 1.0 is left alone.
void CMpegLayer3Base::Dequantize(u32 ch, u32 gr, f32 *samples)
{
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
    const Layer3ScaleFactors *scalefac = &mScaleFactors[ch];
    const SBI *sbi = &sfBandIndex[sfreq];

    s32 longBands;
    if (gr_info->windowSwitchingFlag && gr_info->blockType == 2)
    {
        if (gr_info->mixedBlockFlag)
            longBands = sfreq < 3 ? 8 : 6;
        else
            longBands = 0;
    }
    else
    {
        longBands = 22;
    }

    for (s32 sfb = 0; sfb < longBands; ++sfb)
    {
        const s32 start = sbi->l[sfb];
        const s32 width = sbi->l[sfb + 1] - start;
        s32 scale = scalefac->longBlock[sfb];
        if (gr_info->preFlag)
            scale += pretab[sfb];
        const f32 g = spTwoToNegativeQuarterPower2[(scale << gr_info->scaleFacScale) * 2];
        if (g != 1.0f)
            ScaleSamples(samples + start, g, width);
    }

    if (longBands == 22)
        longBands = 13;
    else if (longBands != 0)
        longBands = 3;
    for (s32 sfb = longBands; sfb < 13; ++sfb)
    {
        s32 pos = sbi->s[sfb] * 3;
        const s32 width = sbi->s[sfb + 1] - sbi->s[sfb];
        // The three windows are written out one after another in ARTIST (0x82B77758..0x82B77838: three
        // gain lookups and three ScaleSamples calls per band); a counted loop over the windows compiles
        // rolled here (41.1 against 52.6 written out).
        {
            const f32 g = spTwoToNegativeQuarterPower2[((scalefac->shortBlock[0][sfb] << gr_info->scaleFacScale)
                                                         + gr_info->subBlockGain[0] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
        {
            const f32 g = spTwoToNegativeQuarterPower2[((scalefac->shortBlock[1][sfb] << gr_info->scaleFacScale)
                                                         + gr_info->subBlockGain[1] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
        {
            const f32 g = spTwoToNegativeQuarterPower2[((scalefac->shortBlock[2][sfb] << gr_info->scaleFacScale)
                                                         + gr_info->subBlockGain[2] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
    }
}

// ARTIST 0x82B77848. is_pos 0: both scales 1.0. Odd is_pos: the left channel is attenuated by
// row[(is_pos + 1) / 2]. Even is_pos: the right channel by row[is_pos / 2].
void CMpegLayer3Base::i_stereo_k_values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576])
{
    if (is_pos == 0)
    {
        k[1][i] = 1.0f;
        k[0][i] = 1.0f;
    }
    else if (is_pos & 1)
    {
        k[0][i] = kafIsLsf[io_type][(is_pos + 1) >> 1];
        k[1][i] = 1.0f;
    }
    else
    {
        k[0][i] = 1.0f;
        k[1][i] = kafIsLsf[io_type][is_pos >> 1];
    }
}

// The mid-side stage of a granule, three lines per pass (PDB name). ARTIST has no copy of its own: Stereo expands it at 0x82B781D4.
static __forceinline void MidSideStereo(f32 (*samples)[32][18])
{
    f32 *left = samples[0][0];
    const f32 *end = samples[1][0];
    while (left != end)
    {
        f32 mid0 = left[0] + left[576];
        f32 side0 = left[0] - left[576];
        f32 mid1 = left[1] + left[577];
        f32 side1 = left[1] - left[577];
        f32 mid2 = left[2] + left[578];
        f32 side2 = left[2] - left[578];
        mid0 *= 0.70710677f; // 0x8214BFB8
        side0 *= 0.70710677f; // 0x8214BFB8
        mid1 *= 0.70710677f; // 0x8214BFB8
        side1 *= 0.70710677f; // 0x8214BFB8
        mid2 *= 0.70710677f; // 0x8214BFB8
        side2 *= 0.70710677f; // 0x8214BFB8
        left[0] = mid0;
        left[576] = side0;
        left[1] = mid1;
        left[577] = side1;
        left[2] = mid2;
        left[578] = side2;
        left += 3;
    }
}

// ARTIST 0x82B778D0. Joint stereo of granule gr over the left channel samples[0..575] and the right
// channel samples[576..1151], in place: intensity stereo (the ISO is_pos / ratio scheme, with the LSF
// scale pairs from i_stereo_k_values) and then mid-side.
void CMpegLayer3Base::Stereo(s32 gr, f32 (*samples)[32][18])
{
    bool i_stereo = mucMode == 1 && (mucModeExtension & 1);
    bool ms_stereo = mucMode == 1 && (mucModeExtension & 2);

    if (i_stereo)
    {
        u32 is_pos[576];
        f32 is_ratio[576];
        f32 k[2][576];
        const GranuleInfo *gr_info = &mGranuleInfo[0][gr];
        const Layer3ScaleFactors *scalefac = &mScaleFactors[1];
        const u32 io_type = gr_info->scaleFacCompress & 1;
        s32 i;
        s32 sfb;
        s32 sb;
        s32 ss;

        for (i = 0; i < 576; ++i)
            is_pos[i] = 7;

        if (gr_info->windowSwitchingFlag && gr_info->blockType == 2)
        {
            if (gr_info->mixedBlockFlag)
            {
                s32 max_sfb = 0;
                for (u32 j = 0; j < 3; ++j)
                {
                    s32 sfbcnt = 2;
                    for (sfb = 12; sfb >= 3; --sfb)
                    {
                        i = sfBandIndex[sfreq].s[sfb];
                        s32 lines = sfBandIndex[sfreq].s[sfb + 1] - i;
                        i = i * 3 + (j + 1) * lines - 1;
                        while (lines > 0)
                        {
                            if (samples[1][0][i] != 0.0f)
                            {
                                sfbcnt = sfb;
                                sfb = -10;
                                lines = -10;
                            }
                            --lines;
                            --i;
                        }
                    }
                    sfb = sfbcnt + 1;
                    if (sfb > max_sfb)
                        max_sfb = sfb;
                    while (sfb < 12)
                    {
                        const s32 temp = sfBandIndex[sfreq].s[sfb];
                        sb = sfBandIndex[sfreq].s[sfb + 1] - temp;
                        i = temp * 3 + j * sb;
                        for (; sb > 0; --sb)
                        {
                            is_pos[i] = scalefac->shortBlock[j][sfb];
                            if (is_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    i_stereo_k_values(is_pos[i], io_type, i, k);
                                else
                                    is_ratio[i] = kafIsRatio[is_pos[i]];
                            }
                            ++i;
                        }
                        ++sfb;
                    }
                    sfb = sfBandIndex[sfreq].s[10];
                    sb = sfBandIndex[sfreq].s[11] - sfb;
                    sfb = sfb * 3 + j * sb;
                    i = sfBandIndex[sfreq].s[11];
                    sb = sfBandIndex[sfreq].s[12] - i;
                    i = i * 3 + j * sb;
                    for (; sb > 0; --sb)
                    {
                        is_pos[i] = is_pos[sfb];
                        if (mucIsLsf)
                        {
                            k[0][i] = k[0][sfb];
                            k[1][i] = k[1][sfb];
                        }
                        else
                        {
                            is_ratio[i] = is_ratio[sfb];
                        }
                        ++i;
                    }
                }
                if (max_sfb <= 3)
                {
                    i = 2;
                    ss = 17;
                    sb = -1;
                    while (i >= 0)
                    {
                        if (samples[1][i][ss] != 0.0f)
                        {
                            sb = i * 18 + ss;
                            i = -1;
                        }
                        else
                        {
                            --ss;
                            if (ss < 0)
                            {
                                --i;
                                ss = 17;
                            }
                        }
                    }
                    i = 0;
                    while (sfBandIndex[sfreq].l[i] <= sb)
                        ++i;
                    sfb = i;
                    i = sfBandIndex[sfreq].l[i];
                    for (; sfb < 8; ++sfb)
                    {
                        sb = sfBandIndex[sfreq].l[sfb + 1] - sfBandIndex[sfreq].l[sfb];
                        for (; sb > 0; --sb)
                        {
                            is_pos[i] = scalefac->longBlock[sfb];
                            if (is_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    i_stereo_k_values(is_pos[i], io_type, i, k);
                                else
                                    is_ratio[i] = kafIsRatio[is_pos[i]];
                            }
                            ++i;
                        }
                    }
                }
            }
            else
            {
                for (u32 j = 0; j < 3; ++j)
                {
                    s32 sfbcnt = -1;
                    for (sfb = 12; sfb >= 0; --sfb)
                    {
                        i = sfBandIndex[sfreq].s[sfb];
                        s32 lines = sfBandIndex[sfreq].s[sfb + 1] - i;
                        i = i * 3 + (j + 1) * lines - 1;
                        while (lines > 0)
                        {
                            if (samples[1][0][i] != 0.0f)
                            {
                                sfbcnt = sfb;
                                sfb = -10;
                                lines = -10;
                            }
                            --lines;
                            --i;
                        }
                    }
                    sfb = sfbcnt + 1;
                    while (sfb < 12)
                    {
                        const s32 temp = sfBandIndex[sfreq].s[sfb];
                        sb = sfBandIndex[sfreq].s[sfb + 1] - temp;
                        i = temp * 3 + j * sb;
                        for (; sb > 0; --sb)
                        {
                            is_pos[i] = scalefac->shortBlock[j][sfb];
                            if (is_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    i_stereo_k_values(is_pos[i], io_type, i, k);
                                else
                                    is_ratio[i] = kafIsRatio[is_pos[i]];
                            }
                            ++i;
                        }
                        ++sfb;
                    }
                    i = sfBandIndex[sfreq].s[10];
                    sfb = sfBandIndex[sfreq].s[11] - i;
                    sfb = i * 3 + j * sfb;
                    sb = sfBandIndex[sfreq].s[12] - sfBandIndex[sfreq].s[11];
                    i = sfBandIndex[sfreq].s[11] * 3 + j * sb;
                    for (; sb > 0; --sb)
                    {
                        is_pos[i] = is_pos[sfb];
                        if (mucIsLsf)
                        {
                            k[0][i] = k[0][sfb];
                            k[1][i] = k[1][sfb];
                        }
                        else
                        {
                            is_ratio[i] = is_ratio[sfb];
                        }
                        ++i;
                    }
                }
            }
        }
        else
        {
            i = 31;
            ss = 17;
            sb = 0;
            while (i >= 0)
            {
                if (samples[1][i][ss] != 0.0f)
                {
                    sb = i * 18 + ss;
                    i = -2;
                }
                else
                {
                    --ss;
                    if (ss < 0)
                    {
                        --i;
                        ss = 17;
                    }
                }
            }
            i = 0;
            while (sfBandIndex[sfreq].l[i] <= sb)
                ++i;
            sfb = i;
            i = sfBandIndex[sfreq].l[i];
            for (; sfb < 21; ++sfb)
            {
                sb = sfBandIndex[sfreq].l[sfb + 1] - sfBandIndex[sfreq].l[sfb];
                for (; sb > 0; --sb)
                {
                    is_pos[i] = scalefac->longBlock[sfb];
                    if (is_pos[i] != 7)
                    {
                        if (mucIsLsf)
                            i_stereo_k_values(is_pos[i], io_type, i, k);
                        else
                            is_ratio[i] = kafIsRatio[is_pos[i]];
                    }
                    ++i;
                }
            }
            sfb = sfBandIndex[sfreq].l[20];
            for (sb = 576 - sfBandIndex[sfreq].l[21]; sb > 0 && i < 576; --sb)
            {
                is_pos[i] = is_pos[sfb];
                if (mucIsLsf)
                {
                    k[0][i] = k[0][sfb];
                    k[1][i] = k[1][sfb];
                }
                else
                {
                    is_ratio[i] = is_ratio[sfb];
                }
                ++i;
            }
        }

        i = 0;
        for (sb = 0; sb < 32; ++sb)
        {
            for (ss = 0; ss < 18; ++ss, ++i)
            {
                if (is_pos[i] == 7)
                {
                    if (ms_stereo)
                    {
                        f32 mid = samples[0][sb][ss] + samples[1][sb][ss];
                        f32 side = samples[0][sb][ss] - samples[1][sb][ss];
                        mid *= 0.70710677f; // 0x8214BFB8
                        side *= 0.70710677f; // 0x8214BFB8
                        samples[0][sb][ss] = mid;
                        samples[1][sb][ss] = side;
                    }
                }
                else
                {
                    if (mucIsLsf)
                    {
                        const f32 xr0 = samples[0][sb][ss];
                        samples[1][sb][ss] = k[1][i] * xr0;
                        samples[0][sb][ss] = k[0][i] * xr0;
                    }
                    else
                    {
                        const f32 scale = samples[0][sb][ss] / (is_ratio[i] + 1.0f);
                        samples[1][sb][ss] = scale;
                        samples[0][sb][ss] = is_ratio[i] * scale;
                    }
                }
            }
        }
    }
    else if (ms_stereo)
    {
        MidSideStereo(samples);
    }
}

// ARTIST 0x82B78270. Reorders the short-block lines of a granule from window-major to frequency-major
// order; long blocks are left alone. A mixed block copies its 36 long lines and reorders short bands 3 to
// 12 one line at a time; a pure short block reorders its first three bands (4 lines wide) in one go and
// the rest, from the reorderMap widths, two lines per pass.
void CMpegLayer3Base::Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples)
{
    // Pure-short-block band widths of short bands 3..12 per sample-rate row (the first three short bands are
    // four lines wide): the PDB's Reorder local static reorderMap (ARTIST 0x82155D78).
    static const u8 reorderMap[9][10] =
    {
        { 4, 6, 8, 10, 12, 14, 18, 22, 30, 56 },
        { 4, 6, 6, 10, 12, 14, 16, 20, 26, 66 },
        { 4, 6, 8, 12, 16, 20, 26, 34, 42, 12 },
        { 6, 6, 8, 10, 14, 18, 26, 32, 42, 18 },
        { 6, 8, 10, 12, 14, 18, 24, 32, 44, 12 },
        { 6, 8, 10, 12, 14, 18, 24, 30, 40, 18 },
        { 6, 6, 8, 10, 14, 18, 26, 32, 42, 18 },
        { 6, 8, 10, 12, 14, 18, 24, 32, 44, 12 },
        { 6, 8, 10, 12, 14, 18, 24, 30, 40, 18 },
    };
    static const int REORDER_BLOCKS = 10;
    const GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        if (pGranuleInfo->mixedBlockFlag)
        {
            for (s32 i = 0; i < 36; ++i)
                outputSamples[i] = inputSamples[i];

            s32 sfb = 3;
            u32 start = sfBandIndex[sfreq].s[3];
            u32 width = sfBandIndex[sfreq].s[4] - start;
            for (; sfb < 13; ++sfb, start = sfBandIndex[sfreq].s[sfb], width = sfBandIndex[sfreq].s[sfb + 1] - start)
            {
                const u32 bandStart = start * 3;
                for (u32 freq = 0; freq < width; ++freq)
                {
                    u32 in = bandStart + freq;
                    u32 out = bandStart + freq * 3;
                    outputSamples[out] = inputSamples[in];
                    in += width;
                    ++out;
                    outputSamples[out] = inputSamples[in];
                    in += width;
                    ++out;
                    outputSamples[out] = inputSamples[in];
                }
            }
        }
        else
        {
            const u8 *pWidths = reorderMap[sfreq];
            s32 block = 0;
            s32 in = 0;
            s32 out = 0;
            for (s32 sfb = 0; sfb < 3; ++sfb)
            {
                outputSamples[out] = inputSamples[in];
                outputSamples[out + 1] = inputSamples[in + 4];
                outputSamples[out + 2] = inputSamples[in + 8];
                outputSamples[out + 3] = inputSamples[in + 1];
                outputSamples[out + 4] = inputSamples[in + 5];
                outputSamples[out + 5] = inputSamples[in + 9];
                outputSamples[out + 6] = inputSamples[in + 2];
                outputSamples[out + 7] = inputSamples[in + 6];
                outputSamples[out + 8] = inputSamples[in + 10];
                outputSamples[out + 9] = inputSamples[in + 3];
                outputSamples[out + 10] = inputSamples[in + 7];
                outputSamples[out + 11] = inputSamples[in + 11];
                in += 12;
                out += 12;
            }

            for (; block < REORDER_BLOCKS; ++block)
            {
                const s32 width = pWidths[block];
                const s32 twoWidths = width * 2;
                for (s32 freq = 0; freq < width; freq += 2)
                {
                    const f32 *pIn = &inputSamples[in];
                    outputSamples[out] = pIn[0];
                    outputSamples[out + 1] = pIn[width];
                    outputSamples[out + 2] = pIn[twoWidths];
                    outputSamples[out + 3] = pIn[1];
                    outputSamples[out + 4] = pIn[width + 1];
                    outputSamples[out + 5] = pIn[twoWidths + 1];
                    in += 2;
                    out += 6;
                }
                in += twoWidths;
            }
        }
    }
}

// ARTIST 0x82B784E0. The alias-reduction butterflies across the sub-band boundaries (31 of them, or
// the single first one of a mixed block); pure short blocks have none. Each of the eight pairs
// around a boundary rotates by (cs, ca); the second output uses -ca as a literal (the ARTIST pool
// words 0x821564AC..0x821564C8 hold the eight values).
void CMpegLayer3Base::AntiAlias(u32 ch, u32 gr, f32 *samples)
{
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
    if (gr_info->windowSwitchingFlag && gr_info->blockType == 2 && !gr_info->mixedBlockFlag)
        return;

    f32 *end;
    if (gr_info->windowSwitchingFlag && gr_info->mixedBlockFlag && gr_info->blockType == 2)
        end = samples + 18;
    else
        end = samples + 558;

    for (f32 *p = samples; p < end; p += 18)
    {
        f32 temp;

        temp = p[17];
        p[17] = p[17] * sAntiAliasCoefficients.cs[0] - p[18] * sAntiAliasCoefficients.ca[0];
        p[18] = p[18] * sAntiAliasCoefficients.cs[0] - temp * 0.51449573f; // 0x821564AC

        temp = p[16];
        p[16] = p[16] * sAntiAliasCoefficients.cs[1] - p[19] * sAntiAliasCoefficients.ca[1];
        p[19] = p[19] * sAntiAliasCoefficients.cs[1] - temp * 0.47173196f; // 0x821564B0

        temp = p[15];
        p[15] = p[15] * sAntiAliasCoefficients.cs[2] - p[20] * sAntiAliasCoefficients.ca[2];
        p[20] = p[20] * sAntiAliasCoefficients.cs[2] - temp * 0.31337744f; // 0x821564B4

        temp = p[14];
        p[14] = p[14] * sAntiAliasCoefficients.cs[3] - p[21] * sAntiAliasCoefficients.ca[3];
        p[21] = p[21] * sAntiAliasCoefficients.cs[3] - temp * 0.1819132f; // 0x821564B8

        temp = p[13];
        p[13] = p[13] * sAntiAliasCoefficients.cs[4] - p[22] * sAntiAliasCoefficients.ca[4];
        p[22] = p[22] * sAntiAliasCoefficients.cs[4] - temp * 0.09457419f; // 0x821564BC

        temp = p[12];
        p[12] = p[12] * sAntiAliasCoefficients.cs[5] - p[23] * sAntiAliasCoefficients.ca[5];
        p[23] = p[23] * sAntiAliasCoefficients.cs[5] - temp * 0.040965583f; // 0x821564C0

        temp = p[11];
        p[11] = p[11] * sAntiAliasCoefficients.cs[6] - p[24] * sAntiAliasCoefficients.ca[6];
        p[24] = p[24] * sAntiAliasCoefficients.cs[6] - temp * 0.014198569f; // 0x821564C4

        temp = p[10];
        p[10] = p[10] * sAntiAliasCoefficients.cs[7] - p[25] * sAntiAliasCoefficients.ca[7];
        p[25] = p[25] * sAntiAliasCoefficients.cs[7] - temp * 0.0036999746f; // 0x821564C8
    }
}

// ARTIST 0x82B79288. IMDCT + windowing + overlap-add of one granule, four sub-bands at a time. The
// previous-block buffer is allocated (and cleared) on first use for all channels. Mixed blocks: sub-bands
// 0 and 1 use the normal long window, 2 and 3 the short transform. The remaining groups of four sub-bands
// use the short transform for block type 2 and the block type's long window otherwise.
void CMpegLayer3Base::Hybrid(s32 ch, s32 gr, f32 (*outputSamples)[18][4])
{
    if (mpPrevBlockX4 == 0)
    {
        // CODANew returns raw memory; the PDB declares mpPrevBlockX4 (+0x1B0) as float (*)[8][18][4], one [8][18][4]
        // block (0x900 bytes) per channel, which Hybrid indexes by channel (ARTIST 0x82B792B8 sizes the block as channels * 0x900, 0x82B792C8 stores it at 0x1B0).
        // ARTIST reads the channel count again for the clear (0x82B792D4: lbz 0x48(r31), mulli 0x900), so the size is two expressions.
        mpPrevBlockX4 = reinterpret_cast<f32 (*)[8][18][4]>(CODANew(static_cast<u32>(mucChannelCount) * KI_GRANULE_LINES * sizeof(f32)));
        if (mpPrevBlockX4 != 0)
            std::memset(mpPrevBlockX4, 0, static_cast<u32>(mucChannelCount) * KI_GRANULE_LINES * sizeof(f32));
        else
        {
            // Failed allocation: ARTIST stores a 4-byte integer zero at outputSamples (0x82B792E8 li r11,0 ; 0x82B792EC
            // stw r11,0(r30)), the inlined form of memset(outputSamples, 0, 4). The size is sizeof of the pointer parameter
            // (PDB: outputSamples is a float (*)[18][4], 4 bytes on X360), so only the first float is cleared.
            std::memset(outputSamples, 0, sizeof(outputSamples));
        }


    }

    f32 (*lpPrev)[18][4] = mpPrevBlockX4[ch];
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];

    f32 imdctOutputX4[36][4];
    s32 band;
    if (gr_info->windowSwitchingFlag && gr_info->mixedBlockFlag)
    {
        Imdct36X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][0]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][0]), win[0]);
        Imdct36X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][1]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][1]), win[0]);
        Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][2]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][2]));
        Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[0][0][3]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][3]));
        OverlapAddX4(outputSamples[0], imdctOutputX4, lpPrev[0]);
        band = 1;
    }
    else
    {
        // The start band is set on both paths (ARTIST 0x82B79374 / 0x82B7937C: li 1 after the mixed-block calls, li 0 on the
        // other path), not initialised before the test.
        band = 0;
    }

    if (gr_info->blockType == 2)
    {
        for (; band < 8; ++band)
        {
            // The four lanes are written out here (ARTIST 0x82B793B4..0x82B793D8: four calls, no counter), while the
            // long-window arm below keeps a counted loop (0x82B79430).
            Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][0]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][0]));
            Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][1]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][1]));
            Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][2]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][2]));
            Imdct12X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][3]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][3]));
            OverlapAddX4(outputSamples[band], imdctOutputX4, lpPrev[band]);
        }
    }
    else
    {
        for (; band < 8; ++band)
        {
            // The window row is picked once per band, outside the lane loop (ARTIST 0x82B79418..0x82B7942C: lbz blockType, mulli 0x90, add
            // the table base, all before the four calls); read in the loop it would reload blockType after every call.
            const f32 *lpWindow = win[gr_info->blockType];
            for (s32 lane = 0; lane < 4; ++lane)
                Imdct36X1(reinterpret_cast<f32 (*)[4]>(&outputSamples[band][0][lane]), reinterpret_cast<f32 (*)[4]>(&imdctOutputX4[0][lane]), lpWindow);
            OverlapAddX4(outputSamples[band], imdctOutputX4, lpPrev[band]);
        }
    }
}

} // namespace Snd
