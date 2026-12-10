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
// Imdct36X1 and Imdct12X1 are still the earlier straight-line butterfly networks (nonmatching; ARTIST's
// 0x82B78B18 / 0x82B78748 are not reconstructed from the assembly yet).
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

// The PDB's static sTwoToNegativeQuarterPower[256] (ARTIST 0x8214D718): the dequantisation gains
// 2^((45 - i) / 4), i = 0..255. Dequantize reads them through spTwoToNegativeQuarterPower2, two entries per
// scale-factor step.
const f32 sTwoToNegativeQuarterPower[256] =
{
    2435.496f, 2048.0f, 1722.1559f, 1448.1547f, 1217.748f, 1024.0f, 861.07794f, 724.07733f,
    608.874f, 512.0f, 430.53897f, 362.03867f, 304.437f, 256.0f, 215.26949f, 181.01933f,
    152.2185f, 128.0f, 107.63474f, 90.50967f, 76.10925f, 64.0f, 53.81737f, 45.254833f,
    38.054626f, 32.0f, 26.908686f, 22.627417f, 19.027313f, 16.0f, 13.454343f, 11.313708f,
    9.513657f, 8.0f, 6.7271714f, 5.656854f, 4.7568283f, 4.0f, 3.3635857f, 2.828427f,
    2.3784142f, 2.0f, 1.6817929f, 1.4142135f, 1.1892071f, 1.0f, 0.8408964f, 0.70710677f,
    0.59460354f, 0.5f, 0.4204482f, 0.35355338f, 0.29730177f, 0.25f, 0.2102241f, 0.17677669f,
    0.14865088f, 0.125f, 0.10511205f, 0.088388346f, 0.07432544f, 0.0625f, 0.052556027f, 0.044194173f,
    0.03716272f, 0.03125f, 0.026278013f, 0.022097087f, 0.01858136f, 0.015625f, 0.013139007f, 0.011048543f,
    0.00929068f, 0.0078125f, 0.0065695033f, 0.0055242716f, 0.00464534f, 0.00390625f, 0.0032847517f, 0.0027621358f,
    0.00232267f, 0.001953125f, 0.0016423758f, 0.0013810679f, 0.001161335f, 0.0009765625f, 0.0008211879f, 0.00069053395f,
    0.0005806675f, 0.00048828125f, 0.00041059396f, 0.00034526698f, 0.00029033376f, 0.00024414062f, 0.00020529698f, 0.00017263349f,
    0.00014516688f, 0.00012207031f, 0.00010264849f, 8.6316744e-05f, 7.258344e-05f, 6.1035156e-05f, 5.1324245e-05f, 4.3158372e-05f,
    3.629172e-05f, 3.0517578e-05f, 2.5662122e-05f, 2.1579186e-05f, 1.814586e-05f, 1.5258789e-05f, 1.2831061e-05f, 1.0789593e-05f,
    9.07293e-06f, 7.6293945e-06f, 6.4155306e-06f, 5.3947965e-06f, 4.536465e-06f, 3.8146973e-06f, 3.2077653e-06f, 2.6973983e-06f,
    2.2682325e-06f, 1.9073486e-06f, 1.6038827e-06f, 1.3486991e-06f, 1.1341162e-06f, 9.536743e-07f, 8.019413e-07f, 6.7434956e-07f,
    5.670581e-07f, 4.7683716e-07f, 4.0097066e-07f, 3.3717478e-07f, 2.8352906e-07f, 2.3841858e-07f, 2.0048533e-07f, 1.6858739e-07f,
    1.4176453e-07f, 1.1920929e-07f, 1.00242666e-07f, 8.4293696e-08f, 7.0882265e-08f, 5.9604645e-08f, 5.0121333e-08f, 4.2146848e-08f,
    3.5441133e-08f, 2.9802322e-08f, 2.5060666e-08f, 2.1073424e-08f, 1.7720566e-08f, 1.4901161e-08f, 1.2530333e-08f, 1.0536712e-08f,
    8.860283e-09f, 7.450581e-09f, 6.2651666e-09f, 5.268356e-09f, 4.4301416e-09f, 3.7252903e-09f, 3.1325833e-09f, 2.634178e-09f,
    2.2150708e-09f, 1.8626451e-09f, 1.5662917e-09f, 1.317089e-09f, 1.1075354e-09f, 9.313226e-10f, 7.831458e-10f, 6.585445e-10f,
    5.537677e-10f, 4.656613e-10f, 3.915729e-10f, 3.2927225e-10f, 2.7688385e-10f, 2.3283064e-10f, 1.9578646e-10f, 1.6463612e-10f,
    1.3844192e-10f, 1.1641532e-10f, 9.789323e-11f, 8.231806e-11f, 6.922096e-11f, 5.820766e-11f, 4.8946614e-11f, 4.115903e-11f,
    3.461048e-11f, 2.910383e-11f, 2.4473307e-11f, 2.0579516e-11f, 1.730524e-11f, 1.4551915e-11f, 1.22366535e-11f, 1.0289758e-11f,
    8.65262e-12f, 7.275958e-12f, 6.1183268e-12f, 5.144879e-12f, 4.32631e-12f, 3.637979e-12f, 3.0591634e-12f, 2.5724394e-12f,
    2.163155e-12f, 1.8189894e-12f, 1.5295817e-12f, 1.2862197e-12f, 1.0815775e-12f, 9.094947e-13f, 7.6479085e-13f, 6.4310986e-13f,
    5.4078877e-13f, 4.5474735e-13f, 3.8239542e-13f, 3.2155493e-13f, 2.7039438e-13f, 2.2737368e-13f, 1.9119771e-13f, 1.6077747e-13f,
    1.3519719e-13f, 1.1368684e-13f, 9.5598856e-14f, 8.038873e-14f, 6.7598596e-14f, 5.684342e-14f, 4.7799428e-14f, 4.0194366e-14f,
    3.3799298e-14f, 2.842171e-14f, 2.3899714e-14f, 2.0097183e-14f, 1.6899649e-14f, 1.4210855e-14f, 1.1949857e-14f, 1.00485916e-14f,
    8.4498245e-15f, 7.1054274e-15f, 5.9749285e-15f, 5.0242958e-15f, 4.2249122e-15f, 3.5527137e-15f, 2.9874642e-15f, 2.5121479e-15f,
    2.1124561e-15f, 1.7763568e-15f, 1.4937321e-15f, 1.2560739e-15f, 1.0562281e-15f, 8.881784e-16f, 7.4686606e-16f, 6.2803697e-16f,
    5.2811403e-16f, 4.440892e-16f, 3.7343303e-16f, 3.1401849e-16f, 2.6405702e-16f, 2.220446e-16f, 1.8671652e-16f, 1.5700924e-16f,
};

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

// IMDCT window per block type (0 normal, 1 start, 2 short, 3 stop).
const f32 kafImdctWindow[4][36] =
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

// Multiply numSamples samples by scale in place (PDB Snd::ScaleSamples; ARTIST 0x82B774B0, 340 B): one
// leading pair when the buffer is not 16-byte aligned, then strides of 16 samples, then of 2. The bands
// Dequantize hands it are an even number of lines wide, so every line of the band is scaled.
// ARTIST shifts the counts logically (srwi at 0x82B774EC and 0x82B775CC) after signed compares (cmpwi at
// 0x82B774E4 and 0x82B775C4), so the stride counts are taken as unsigned; the sixteen products are written
// out as ARTIST's straight-line block (a counted loop stays rolled in the XDK). Remaining difference, D18:
// from the fourth product of the block on, ARTIST's fmuls reads `fmuls fN,fN,f1` where this compiles to
// `fmuls fN,f1,fN` (a respelling does not move it).
static void ScaleSamples(f32 *pSamples, f32 scale, s32 numSamples)
{
    if ((reinterpret_cast<u32>(pSamples) & 0xF) != 0)
    {
        pSamples[0] = pSamples[0] * scale;
        pSamples[1] = pSamples[1] * scale;
        pSamples += 2;
        numSamples -= 2;
    }
    if (numSamples >= 16)
    {
        u32 blocks = static_cast<u32>(numSamples) >> 4; // srwi, see above
        numSamples -= blocks << 4;
        do
        {
            pSamples[0] = pSamples[0] * scale;
            pSamples[1] = pSamples[1] * scale;
            pSamples[2] = pSamples[2] * scale;
            pSamples[3] = pSamples[3] * scale;
            pSamples[4] = pSamples[4] * scale;
            pSamples[5] = pSamples[5] * scale;
            pSamples[6] = pSamples[6] * scale;
            pSamples[7] = pSamples[7] * scale;
            pSamples[8] = pSamples[8] * scale;
            pSamples[9] = pSamples[9] * scale;
            pSamples[10] = pSamples[10] * scale;
            pSamples[11] = pSamples[11] * scale;
            pSamples[12] = pSamples[12] * scale;
            pSamples[13] = pSamples[13] * scale;
            pSamples[14] = pSamples[14] * scale;
            pSamples[15] = pSamples[15] * scale;
            pSamples += 16;
            --blocks;
        } while (blocks != 0);
    }
    if (numSamples >= 2)
    {
        u32 pairs = static_cast<u32>(numSamples) >> 1;
        do
        {
            pSamples[0] = pSamples[0] * scale;
            pSamples[1] = pSamples[1] * scale;
            pSamples += 2;
            --pairs;
        } while (pairs != 0);
    }
}

// 36-point IMDCT of one sub-band (18 lines, stride 4 in the four-sub-band
// interleave), windowed by apWin, written to apOut (36 outputs, stride 4). The
// input is first prefix-summed in place (in[k] += in[k-1], then odd in[k] +=
// in[k-2]), as the butterfly network expects.
static void Imdct36X1(f32* apIn, f32* apOut, const f32* apWin)
{
    for (s32 li = 17; li >= 1; --li)
        apIn[li * 4] = apIn[(li - 1) * 4] + apIn[li * 4];
    for (s32 li = 17; li >= 3; li -= 2)
        apIn[li * 4] = apIn[(li - 2) * 4] + apIn[li * 4];

    const f32 lfT1 = apIn[0 * 4] * 2.0f;
    const f32 lfT2 = apIn[12 * 4] + lfT1;
    const f32 lfT3 = apIn[6 * 4] * 1.7320508f;
    const f32 lfT4 = apIn[1 * 4] * 2.0f;
    const f32 lfT5 = ((apIn[2 * 4] - apIn[10 * 4]) - apIn[14 * 4]) * 1.7320508f;
    const f32 lfT6 = (((apIn[0 * 4] - apIn[4 * 4]) + apIn[8 * 4]) - apIn[12 * 4]) + apIn[16 * 4];
    const f32 lfT7 = apIn[14 * 4] * 0.6840403f + (apIn[10 * 4] * 1.2855753f + (apIn[2 * 4] * 1.9696155f + lfT3));
    const f32 lfT8 = apIn[14 * 4] * 1.9696155f + ((apIn[2 * 4] * 1.2855753f - lfT3) - apIn[10 * 4] * 0.6840403f);
    const f32 lfT9 = (apIn[10 * 4] * 1.9696155f + (apIn[2 * 4] * 0.6840403f - lfT3)) - apIn[14 * 4] * 1.2855753f;
    const f32 lfT10 = (apIn[16 * 4] * 0.34729636f + (apIn[4 * 4] * 1.8793852f + (apIn[8 * 4] * 1.5320889f))) + lfT2;
    const f32 lfT11 = ((((apIn[4 * 4] + lfT1) - apIn[8 * 4]) - apIn[12 * 4]) - apIn[12 * 4]) - apIn[16 * 4];
    const f32 lfT12 = apIn[16 * 4] * 1.5320889f + ((lfT2 - apIn[4 * 4] * 0.34729636f) - apIn[8 * 4] * 1.8793852f);
    const f32 lfT13 = (apIn[8 * 4] * 0.34729636f + (lfT2 - apIn[4 * 4] * 1.5320889f)) - apIn[16 * 4] * 1.8793852f;
    const f32 lfT14 = apIn[7 * 4] * 1.7320508f;
    const f32 lfT15 = apIn[13 * 4] + lfT4;
    const f32 lfT16 = apIn[15 * 4] * 0.6840403f + (apIn[11 * 4] * 1.2855753f + (apIn[3 * 4] * 1.9696155f + lfT14));
    const f32 lfT17 = ((apIn[3 * 4] - apIn[11 * 4]) - apIn[15 * 4]) * 1.7320508f;
    const f32 lfT18 = apIn[15 * 4] * 1.9696155f + ((apIn[3 * 4] * 1.2855753f - lfT14) - apIn[11 * 4] * 0.6840403f);
    const f32 lfT19 = ((((apIn[5 * 4] + lfT4) - apIn[9 * 4]) - apIn[13 * 4]) - apIn[13 * 4]) - apIn[17 * 4];
    const f32 lfT20 = ((((apIn[1 * 4] - apIn[5 * 4]) + apIn[9 * 4]) - apIn[13 * 4]) + apIn[17 * 4]) * 0.70710677f;
    const f32 lfT21 = (apIn[17 * 4] * 0.34729636f + (apIn[5 * 4] * 1.8793852f + (apIn[9 * 4] * 1.5320889f))) + lfT15;
    const f32 lfT22 = apIn[17 * 4] * 1.5320889f + ((lfT15 - apIn[5 * 4] * 0.34729636f) - apIn[9 * 4] * 1.8793852f);
    const f32 lfT23 = (apIn[9 * 4] * 0.34729636f + (lfT15 - apIn[5 * 4] * 1.5320889f)) - apIn[17 * 4] * 1.8793852f;
    const f32 lfT24 = lfT7 + lfT10;
    const f32 lfT25 = lfT6 - lfT20;
    const f32 lfT26 = lfT20 + lfT6;
    const f32 lfT27 = (lfT16 + lfT21) * 0.5019099f;
    const f32 lfT28 = (apIn[11 * 4] * 1.9696155f + (apIn[3 * 4] * 0.6840403f - lfT14)) - apIn[15 * 4] * 1.2855753f;
    const f32 lfT29 = (lfT17 + lfT19) * 0.5176381f;
    const f32 lfT30 = lfT24 - lfT27;
    const f32 lfT31 = lfT27 + lfT24;
    const f32 lfT32 = lfT5 + lfT11;
    const f32 lfT33 = lfT8 + lfT12;
    const f32 lfT34 = lfT32 - lfT29;
    const f32 lfT35 = lfT29 + lfT32;
    const f32 lfT36 = (lfT18 + lfT22) * 0.55168897f;
    const f32 lfT37 = (lfT28 + lfT23) * 0.61038727f;
    const f32 lfT38 = lfT33 - lfT36;
    const f32 lfT39 = lfT36 + lfT33;
    const f32 lfT40 = lfT9 + lfT13;
    const f32 lfT41 = (lfT23 - lfT28) * 0.8717234f;
    const f32 lfT42 = (lfT22 - lfT18) * 1.1831008f;
    const f32 lfT43 = lfT40 - lfT37;
    const f32 lfT44 = lfT37 + lfT40;
    const f32 lfT45 = lfT13 - lfT9;
    const f32 lfT46 = (lfT19 - lfT17) * 1.9318516f;
    const f32 lfT47 = (lfT21 - lfT16) * 5.7368565f;
    const f32 lfT48 = lfT45 - lfT41;
    const f32 lfT49 = lfT41 + lfT45;
    const f32 lfT50 = lfT12 - lfT8;
    const f32 lfT51 = lfT50 - lfT42;
    const f32 lfT52 = lfT42 + lfT50;
    const f32 lfT53 = lfT11 - lfT5;
    const f32 lfT54 = lfT53 - lfT46;
    const f32 lfT55 = lfT46 + lfT53;
    const f32 lfT56 = lfT10 - lfT7;
    const f32 lfT57 = lfT56 - lfT47;
    const f32 lfT58 = lfT47 + lfT56;
    apOut[0 * 4] = lfT57 * apWin[0];
    apOut[1 * 4] = apWin[1] * lfT54;
    apOut[2 * 4] = apWin[2] * lfT51;
    apOut[3 * 4] = apWin[3] * lfT48;
    apOut[4 * 4] = apWin[4] * lfT25;
    apOut[5 * 4] = apWin[5] * lfT43;
    apOut[6 * 4] = apWin[6] * lfT38;
    apOut[7 * 4] = apWin[7] * lfT34;
    apOut[8 * 4] = apWin[8] * lfT30;
    apOut[9 * 4] = apWin[9] * lfT30;
    apOut[10 * 4] = apWin[10] * lfT34;
    apOut[11 * 4] = apWin[11] * lfT38;
    apOut[12 * 4] = apWin[12] * lfT43;
    apOut[13 * 4] = apWin[13] * lfT25;
    apOut[14 * 4] = apWin[14] * lfT48;
    apOut[15 * 4] = apWin[15] * lfT51;
    apOut[16 * 4] = apWin[16] * lfT54;
    apOut[17 * 4] = apWin[17] * lfT57;
    apOut[18 * 4] = apWin[18] * lfT58;
    apOut[19 * 4] = apWin[19] * lfT55;
    apOut[20 * 4] = apWin[20] * lfT52;
    apOut[21 * 4] = apWin[21] * lfT49;
    apOut[22 * 4] = apWin[22] * lfT26;
    apOut[23 * 4] = apWin[23] * lfT44;
    apOut[24 * 4] = apWin[24] * lfT39;
    apOut[25 * 4] = apWin[25] * lfT35;
    apOut[26 * 4] = apWin[26] * lfT31;
    apOut[27 * 4] = apWin[27] * lfT31;
    apOut[28 * 4] = apWin[28] * lfT35;
    apOut[29 * 4] = apWin[29] * lfT39;
    apOut[30 * 4] = apWin[30] * lfT44;
    apOut[31 * 4] = apWin[31] * lfT26;
    apOut[32 * 4] = apWin[32] * lfT49;
    apOut[33 * 4] = apWin[33] * lfT52;
    apOut[34 * 4] = apWin[34] * lfT55;
    apOut[35 * 4] = apWin[35] * lfT58;
}

// Three 12-point IMDCTs of one short-block sub-band (6 lines per window, the
// windows interleaved line by line, stride 4), each windowed and overlap-added
// into apOut at 6 + 6 * window (36 outputs, stride 4, cleared first).
static void Imdct12X1(f32* apIn, f32* apOut)
{
    for (s32 li = 0; li < 36; ++li)
        apOut[li * 4] = 0.0f;

    for (s32 liWin = 0; liWin < 3; ++liWin)
    {
        f32* lpIn = &apIn[liWin * 4];

        // In-place prefix sums over this window's six lines (lpIn[3k * 4]).
        for (s32 li = 5; li >= 1; --li)
            lpIn[li * 12] = lpIn[(li - 1) * 12] + lpIn[li * 12];
        lpIn[15 * 4] = lpIn[9 * 4] + lpIn[15 * 4];
        lpIn[9 * 4]  = lpIn[3 * 4] + lpIn[9 * 4];

        f32 lafOut[12];
        const f32 lfT1 = lpIn[6 * 4] * 0.8660254f;
        const f32 lfT2 = lpIn[0 * 4] - lpIn[12 * 4];
        const f32 lfT3 = lpIn[12 * 4] * 0.5f + lpIn[0 * 4];
        const f32 lfT4 = lfT3 + lfT1;
        const f32 lfT5 = lfT3 - lfT1;
        const f32 lfT6 = lpIn[15 * 4] * 0.5f + lpIn[3 * 4];
        const f32 lfT7 = lpIn[9 * 4] * 0.8660254f;
        const f32 lfT8 = (lpIn[3 * 4] - lpIn[15 * 4]) * 0.70710677f;
        const f32 lfT9 = (lfT6 + lfT7) * 0.5176381f;
        const f32 lfT10 = (lfT6 - lfT7) * 1.9318516f;
        const f32 lfT11 = (lfT9 + lfT4) * 0.5043145f;
        const f32 lfT12 = (lfT8 + lfT2) * 0.5411961f;
        const f32 lfT13 = (lfT4 - lfT9) * 3.830649f;
        const f32 lfT14 = (lfT2 - lfT8) * 1.306563f;
        const f32 lfT15 = (lfT10 + lfT5) * 0.6302362f;
        const f32 lfT16 = (lfT5 - lfT10) * 0.8213398f;
        lafOut[0] = lfT16 * 0.13052619f;
        lafOut[1] = lfT14 * 0.38268343f;
        lafOut[2] = lfT13 * 0.6087614f;
        lafOut[3] = lfT13 * -0.7933533f;
        lafOut[4] = lfT14 * -0.9238795f;
        lafOut[5] = lfT16 * -0.9914449f;
        lafOut[6] = lfT15 * -0.9914449f;
        lafOut[7] = lfT12 * -0.9238795f;
        lafOut[8] = lfT11 * -0.7933533f;
        lafOut[9] = lfT11 * -0.6087614f;
        lafOut[10] = lfT12 * -0.38268343f;
        lafOut[11] = lfT15 * -0.13052619f;

        f32* lpOut = &apOut[(6 + 6 * liWin) * 4];
        for (s32 li = 0; li < 12; ++li)
            lpOut[li * 4] = lpOut[li * 4] + lafOut[li];
    }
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

// The alias-reduction coefficients (PDB: static AntiAliasCoefficients sAntiAliasCoefficients; ARTIST
// 0x82155EB8): cs[8] then ca[8].
AntiAliasCoefficients CMpegLayer3Base::sAntiAliasCoefficients =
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

// ARTIST 0x82B778D0. Joint stereo of granule gr over the left channel samples[0..575] and the right
// channel samples[576..1151], in place: intensity stereo (the ISO is_pos / ratio scheme, with the LSF
// scale pairs from i_stereo_k_values) and then mid-side.
void CMpegLayer3Base::Stereo(s32 gr, f32 *samples)
{
    u32 is_pos[576];
    f32 is_ratio[576];
    f32 k[2][576];
    bool i_stereo = mucMode == 1 && (mucModeExtension & 1);
    bool ms_stereo = mucMode == 1 && (mucModeExtension & 2);

    if (i_stereo)
    {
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
                            if (samples[576 + i] != 0.0f)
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
                    sb = sfBandIndex[sfreq].s[10];
                    sfb = sfBandIndex[sfreq].s[11] - sb;
                    sfb = sb * 3 + j * sfb;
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
                if (max_sfb <= 3)
                {
                    i = 2;
                    ss = 17;
                    sb = -1;
                    while (i >= 0)
                    {
                        if (samples[576 + i * 18 + ss] != 0.0f)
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
                        s32 temp = sfBandIndex[sfreq].s[sfb];
                        s32 lines = sfBandIndex[sfreq].s[sfb + 1] - temp;
                        i = temp * 3 + (j + 1) * lines - 1;
                        while (lines > 0)
                        {
                            if (samples[576 + i] != 0.0f)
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
                    sb = sfBandIndex[sfreq].s[10];
                    sfb = sfBandIndex[sfreq].s[11] - sb;
                    sfb = sb * 3 + j * sfb;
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
                if (samples[576 + i * 18 + ss] != 0.0f)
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

        for (sb = 0; sb < 32; ++sb)
        {
            for (ss = 0; ss < 18; ++ss)
            {
                i = sb * 18 + ss;
                if (is_pos[i] == 7)
                {
                    if (ms_stereo)
                    {
                        const f32 left = samples[i];
                        const f32 right = samples[576 + i];
                        samples[576 + i] = (left - right) * 0.70710677f; // 0x82157038
                        samples[i] = (right + left) * 0.70710677f; // 0x82157038
                    }
                }
                else
                {
                    if (mucIsLsf)
                    {
                        const f32 xr0 = samples[i];
                        samples[576 + i] = k[1][i] * xr0;
                        samples[i] = k[0][i] * xr0;
                    }
                    else
                    {
                        const f32 xr0 = samples[i];
                        const f32 scale = xr0 / (is_ratio[i] + 1.0f);
                        samples[576 + i] = scale;
                        samples[i] = is_ratio[i] * scale;
                    }
                }
            }
        }
    }
    else if (ms_stereo)
    {
        for (s32 i = 0; i < 576; ++i)
        {
            const f32 left = samples[i];
            const f32 right = samples[576 + i];
            samples[i] = (right + left) * 0.70710677f; // 0x82157038
            samples[576 + i] = (left - right) * 0.70710677f; // 0x82157038
        }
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
            for (s32 sfb = 3; sfb < 13; ++sfb)
            {
                const s32 start = sfBandIndex[sfreq].s[sfb] * 3;
                const s32 width = sfBandIndex[sfreq].s[sfb + 1] - sfBandIndex[sfreq].s[sfb];
                for (s32 freq = 0; freq < width; ++freq)
                {
                    outputSamples[start + freq * 3] = inputSamples[start + freq];
                    outputSamples[start + freq * 3 + 1] = inputSamples[start + width + freq];
                    outputSamples[start + freq * 3 + 2] = inputSamples[start + width * 2 + freq];
                }
            }
        }
        else
        {
            for (s32 sfb = 0; sfb < 3; ++sfb)
            {
                const f32 *in = inputSamples + sfb * 12;
                f32 *out = outputSamples + sfb * 12;
                out[0] = in[0];
                out[1] = in[4];
                out[2] = in[8];
                out[3] = in[1];
                out[4] = in[5];
                out[5] = in[9];
                out[6] = in[2];
                out[7] = in[6];
                out[8] = in[10];
                out[9] = in[3];
                out[10] = in[7];
                out[11] = in[11];
            }
            s32 in = 36;
            s32 out = 36;
            for (s32 block = 0; block < REORDER_BLOCKS; ++block)
            {
                const s32 width = reorderMap[sfreq][block];
                for (s32 freq = 0; freq < width; freq += 2)
                {
                    outputSamples[out] = inputSamples[in];
                    outputSamples[out + 1] = inputSamples[in + width];
                    outputSamples[out + 2] = inputSamples[in + 2 * width];
                    outputSamples[out + 3] = inputSamples[in + 1];
                    outputSamples[out + 4] = inputSamples[in + width + 1];
                    outputSamples[out + 5] = inputSamples[in + 2 * width + 1];
                    in += 2;
                    out += 6;
                }
                in += 2 * width;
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
        {
            const f32 lo = p[17];
            const f32 hi = p[18];
            p[17] = lo * sAntiAliasCoefficients.cs[0] - hi * sAntiAliasCoefficients.ca[0];
            p[18] = hi * sAntiAliasCoefficients.cs[0] - lo * 0.51449573f; // 0x821564AC
        }
        {
            const f32 lo = p[16];
            const f32 hi = p[19];
            p[16] = lo * sAntiAliasCoefficients.cs[1] - hi * sAntiAliasCoefficients.ca[1];
            p[19] = hi * sAntiAliasCoefficients.cs[1] - lo * 0.47173196f; // 0x821564B0
        }
        {
            const f32 lo = p[15];
            const f32 hi = p[20];
            p[15] = lo * sAntiAliasCoefficients.cs[2] - hi * sAntiAliasCoefficients.ca[2];
            p[20] = hi * sAntiAliasCoefficients.cs[2] - lo * 0.31337744f; // 0x821564B4
        }
        {
            const f32 lo = p[14];
            const f32 hi = p[21];
            p[14] = lo * sAntiAliasCoefficients.cs[3] - hi * sAntiAliasCoefficients.ca[3];
            p[21] = hi * sAntiAliasCoefficients.cs[3] - lo * 0.1819132f; // 0x821564B8
        }
        {
            const f32 lo = p[13];
            const f32 hi = p[22];
            p[13] = lo * sAntiAliasCoefficients.cs[4] - hi * sAntiAliasCoefficients.ca[4];
            p[22] = hi * sAntiAliasCoefficients.cs[4] - lo * 0.09457419f; // 0x821564BC
        }
        {
            const f32 lo = p[12];
            const f32 hi = p[23];
            p[12] = lo * sAntiAliasCoefficients.cs[5] - hi * sAntiAliasCoefficients.ca[5];
            p[23] = hi * sAntiAliasCoefficients.cs[5] - lo * 0.040965583f; // 0x821564C0
        }
        {
            const f32 lo = p[11];
            const f32 hi = p[24];
            p[11] = lo * sAntiAliasCoefficients.cs[6] - hi * sAntiAliasCoefficients.ca[6];
            p[24] = hi * sAntiAliasCoefficients.cs[6] - lo * 0.014198569f; // 0x821564C4
        }
        {
            const f32 lo = p[10];
            const f32 hi = p[25];
            p[10] = lo * sAntiAliasCoefficients.cs[7] - hi * sAntiAliasCoefficients.ca[7];
            p[25] = hi * sAntiAliasCoefficients.cs[7] - lo * 0.0036999746f; // 0x821564C8
        }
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
        const u32 luBytes = static_cast<u32>(mucChannelCount) * KI_GRANULE_LINES * sizeof(f32);
        // CODANew returns raw memory; the PDB declares mpPrevBlockX4 (+0x1B0) as float (*)[8][18][4], one [8][18][4]
        // block (0x900 bytes) per channel, which Hybrid indexes by channel (ARTIST 0x82B792B8 sizes the block as channels * 0x900, 0x82B792C8 stores it at 0x1B0).
        mpPrevBlockX4 = reinterpret_cast<f32 (*)[8][18][4]>(CODANew(luBytes));
        if (mpPrevBlockX4 != 0)
            std::memset(mpPrevBlockX4, 0, luBytes);
        else
            outputSamples[0][0][0] = 0.0f;
    }

    f32 (*lpPrev)[18][4] = mpPrevBlockX4[ch];
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];

    f32 imdctOutputX4[36][4];
    s32 band = 0;
    if (gr_info->windowSwitchingFlag && gr_info->mixedBlockFlag)
    {
        Imdct36X1(&outputSamples[0][0][0], &imdctOutputX4[0][0], kafImdctWindow[0]);
        Imdct36X1(&outputSamples[0][0][1], &imdctOutputX4[0][1], kafImdctWindow[0]);
        Imdct12X1(&outputSamples[0][0][2], &imdctOutputX4[0][2]);
        Imdct12X1(&outputSamples[0][0][3], &imdctOutputX4[0][3]);
        OverlapAddX4(outputSamples[0], imdctOutputX4, lpPrev[0]);
        band = 1;
    }

    if (gr_info->blockType == 2)
    {
        for (; band < 8; ++band)
        {
            for (s32 lane = 0; lane < 4; ++lane)
                Imdct12X1(&outputSamples[band][0][lane], &imdctOutputX4[0][lane]);
            OverlapAddX4(outputSamples[band], imdctOutputX4, lpPrev[band]);
        }
    }
    else
    {
        for (; band < 8; ++band)
        {
            for (s32 lane = 0; lane < 4; ++lane)
                Imdct36X1(&outputSamples[band][0][lane], &imdctOutputX4[0][lane], kafImdctWindow[gr_info->blockType]);
            OverlapAddX4(outputSamples[band], imdctOutputX4, lpPrev[band]);
        }
    }
}

} // namespace Snd
