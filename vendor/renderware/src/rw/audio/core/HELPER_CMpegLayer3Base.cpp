// rw::audio::core::HELPER_CMpegLayer3Base: the MPEG Layer III decode stages of the older EALayer3 decoder. The bodies are the
// twins of CMpegLayer3Base's (EaLayer3Dec.cpp) on this class's layout. The original keeps every table here; the addresses are
// ARTIST's.

#include "rw/audio/core/HELPER_CMpegLayer3Base.h"
#include "rw/audio/core/MixKernels.h" // ScaleSamples
#include "rw/audio/core/PlugIn.h"     // System

#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

#include "HELPER_HuffmanTables.inl"

// The big-values trees by table number (0x821585E0).
const HELPER_HuffTable HELPER_CMpegLayer3Base::sHuffTables[32] =
{
    { 0 }, { HELPER_gHuffTable1 }, { HELPER_gHuffTable2 }, { HELPER_gHuffTable3 },
    { 0 }, { HELPER_gHuffTable5 }, { HELPER_gHuffTable6 }, { HELPER_gHuffTable7 },
    { HELPER_gHuffTable8 }, { HELPER_gHuffTable9 }, { HELPER_gHuffTable10 }, { HELPER_gHuffTable11 },
    { HELPER_gHuffTable12 }, { HELPER_gHuffTable13 }, { 0 }, { HELPER_gHuffTable15 },
    { HELPER_gHuffTable16 }, { HELPER_gHuffTable16 }, { HELPER_gHuffTable16 }, { HELPER_gHuffTable16 },
    { HELPER_gHuffTable16 }, { HELPER_gHuffTable16 }, { HELPER_gHuffTable16 }, { HELPER_gHuffTable16 },
    { HELPER_gHuffTable24 }, { HELPER_gHuffTable24 }, { HELPER_gHuffTable24 }, { HELPER_gHuffTable24 },
    { HELPER_gHuffTable24 }, { HELPER_gHuffTable24 }, { HELPER_gHuffTable24 }, { HELPER_gHuffTable24 },
};

// The escape bits by table number (0x82158660).
const u8 HELPER_CMpegLayer3Base::sHuffTableLinearBits[32] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 2, 3, 4, 6, 8, 10, 13, 4, 5, 6, 7, 8, 9, 11, 13,
};

// The count1 tables (0x82158720).
const HELPER_HuffCountTable HELPER_CMpegLayer3Base::sHuffCountTables[2] =
{
    { HELPER_gHuffTableCount0, 6, 26 },
    { HELPER_gHuffTableCount1, 4, 28 },
};

// Scale-factor bit lengths per scaleFacCompress (0x82158730).
const char HELPER_CMpegLayer3Base::slen[2][16] =
{
    { 0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4 },
    { 0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3 },
};

// The LSF scale-factor counts per block kind and slen group (0x82158750).
const u8 HELPER_CMpegLayer3Base::sNumSfbBlock[6][3][4] =
{
    { { 6, 5, 5, 5 }, { 9, 9, 9, 9 }, { 6, 9, 9, 9 } },
    { { 6, 5, 7, 3 }, { 9, 9, 12, 6 }, { 6, 9, 12, 6 } },
    { { 11, 10, 0, 0 }, { 18, 18, 0, 0 }, { 15, 18, 0, 0 } },
    { { 7, 7, 7, 0 }, { 12, 12, 12, 0 }, { 6, 15, 12, 0 } },
    { { 6, 6, 6, 3 }, { 12, 9, 9, 6 }, { 6, 12, 9, 6 } },
    { { 8, 8, 5, 0 }, { 15, 12, 9, 0 }, { 6, 18, 9, 0 } },
};

// The pre-emphasis Dequantize adds when preFlag is set (0x82158798).
static const char HELPER_pretab[22] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0,
};

// 2^(-n / 4), from n = -45 (0x821587B0); the pointer below stands at n = 0.
const f32 HELPER_CMpegLayer3Base::sTwoToNegativeQuarterPower[256] =
{
    2435.496f, 2048.0f, 1722.1559f, 1448.1547f, 1217.748f, 1024.0f, // 0x821587B0
    861.07794f, 724.07733f, 608.874f, 512.0f, 430.53897f, 362.03867f, // 0x821587C8
    304.437f, 256.0f, 215.26949f, 181.01933f, 152.2185f, 128.0f, // 0x821587E0
    107.63474f, 90.50967f, 76.10925f, 64.0f, 53.81737f, 45.254833f, // 0x821587F8
    38.054626f, 32.0f, 26.908686f, 22.627417f, 19.027313f, 16.0f, // 0x82158810
    13.454343f, 11.313708f, 9.513657f, 8.0f, 6.7271714f, 5.656854f, // 0x82158828
    4.7568283f, 4.0f, 3.3635857f, 2.828427f, 2.3784142f, 2.0f, // 0x82158840
    1.6817929f, 1.4142135f, 1.1892071f, 1.0f, 0.8408964f, 0.70710677f, // 0x82158858
    0.59460354f, 0.5f, 0.4204482f, 0.35355338f, 0.29730177f, 0.25f, // 0x82158870
    0.2102241f, 0.17677669f, 0.14865088f, 0.125f, 0.10511205f, 0.088388346f, // 0x82158888
    0.07432544f, 0.0625f, 0.052556027f, 0.044194173f, 0.03716272f, 0.03125f, // 0x821588A0
    0.026278013f, 0.022097087f, 0.01858136f, 0.015625f, 0.013139007f, 0.011048543f, // 0x821588B8
    0.00929068f, 0.0078125f, 0.0065695033f, 0.0055242716f, 0.00464534f, 0.00390625f, // 0x821588D0
    0.0032847517f, 0.0027621358f, 0.00232267f, 0.001953125f, 0.0016423758f, 0.0013810679f, // 0x821588E8
    0.001161335f, 0.0009765625f, 0.0008211879f, 0.00069053395f, 0.0005806675f, 0.00048828125f, // 0x82158900
    0.00041059396f, 0.00034526698f, 0.00029033376f, 0.00024414062f, 0.00020529698f, 0.00017263349f, // 0x82158918
    0.00014516688f, 0.00012207031f, 0.00010264849f, 8.6316744e-05f, 7.258344e-05f, 6.1035156e-05f, // 0x82158930
    5.1324245e-05f, 4.3158372e-05f, 3.629172e-05f, 3.0517578e-05f, 2.5662122e-05f, 2.1579186e-05f, // 0x82158948
    1.814586e-05f, 1.5258789e-05f, 1.2831061e-05f, 1.0789593e-05f, 9.07293e-06f, 7.6293945e-06f, // 0x82158960
    6.4155306e-06f, 5.3947965e-06f, 4.536465e-06f, 3.8146973e-06f, 3.2077653e-06f, 2.6973983e-06f, // 0x82158978
    2.2682325e-06f, 1.9073486e-06f, 1.6038827e-06f, 1.3486991e-06f, 1.1341162e-06f, 9.536743e-07f, // 0x82158990
    8.019413e-07f, 6.7434956e-07f, 5.670581e-07f, 4.7683716e-07f, 4.0097066e-07f, 3.3717478e-07f, // 0x821589A8
    2.8352906e-07f, 2.3841858e-07f, 2.0048533e-07f, 1.6858739e-07f, 1.4176453e-07f, 1.1920929e-07f, // 0x821589C0
    1.00242666e-07f, 8.4293696e-08f, 7.0882265e-08f, 5.9604645e-08f, 5.0121333e-08f, 4.2146848e-08f, // 0x821589D8
    3.5441133e-08f, 2.9802322e-08f, 2.5060666e-08f, 2.1073424e-08f, 1.7720566e-08f, 1.4901161e-08f, // 0x821589F0
    1.2530333e-08f, 1.0536712e-08f, 8.860283e-09f, 7.450581e-09f, 6.2651666e-09f, 5.268356e-09f, // 0x82158A08
    4.4301416e-09f, 3.7252903e-09f, 3.1325833e-09f, 2.634178e-09f, 2.2150708e-09f, 1.8626451e-09f, // 0x82158A20
    1.5662917e-09f, 1.317089e-09f, 1.1075354e-09f, 9.313226e-10f, 7.831458e-10f, 6.585445e-10f, // 0x82158A38
    5.537677e-10f, 4.656613e-10f, 3.915729e-10f, 3.2927225e-10f, 2.7688385e-10f, 2.3283064e-10f, // 0x82158A50
    1.9578646e-10f, 1.6463612e-10f, 1.3844192e-10f, 1.1641532e-10f, 9.789323e-11f, 8.231806e-11f, // 0x82158A68
    6.922096e-11f, 5.820766e-11f, 4.8946614e-11f, 4.115903e-11f, 3.461048e-11f, 2.910383e-11f, // 0x82158A80
    2.4473307e-11f, 2.0579516e-11f, 1.730524e-11f, 1.4551915e-11f, 1.22366535e-11f, 1.0289758e-11f, // 0x82158A98
    8.65262e-12f, 7.275958e-12f, 6.1183268e-12f, 5.144879e-12f, 4.32631e-12f, 3.637979e-12f, // 0x82158AB0
    3.0591634e-12f, 2.5724394e-12f, 2.163155e-12f, 1.8189894e-12f, 1.5295817e-12f, 1.2862197e-12f, // 0x82158AC8
    1.0815775e-12f, 9.094947e-13f, 7.6479085e-13f, 6.4310986e-13f, 5.4078877e-13f, 4.5474735e-13f, // 0x82158AE0
    3.8239542e-13f, 3.2155493e-13f, 2.7039438e-13f, 2.2737368e-13f, 1.9119771e-13f, 1.6077747e-13f, // 0x82158AF8
    1.3519719e-13f, 1.1368684e-13f, 9.5598856e-14f, 8.038873e-14f, 6.7598596e-14f, 5.684342e-14f, // 0x82158B10
    4.7799428e-14f, 4.0194366e-14f, 3.3799298e-14f, 2.842171e-14f, 2.3899714e-14f, 2.0097183e-14f, // 0x82158B28
    1.6899649e-14f, 1.4210855e-14f, 1.1949857e-14f, 1.00485916e-14f, 8.4498245e-15f, 7.1054274e-15f, // 0x82158B40
    5.9749285e-15f, 5.0242958e-15f, 4.2249122e-15f, 3.5527137e-15f, 2.9874642e-15f, 2.5121479e-15f, // 0x82158B58
    2.1124561e-15f, 1.7763568e-15f, 1.4937321e-15f, 1.2560739e-15f, 1.0562281e-15f, 8.881784e-16f, // 0x82158B70
    7.4686606e-16f, 6.2803697e-16f, 5.2811403e-16f, 4.440892e-16f, 3.7343303e-16f, 3.1401849e-16f, // 0x82158B88
    2.6405702e-16f, 2.220446e-16f, 1.8671652e-16f, 1.5700924e-16f, // 0x82158BA0
};

const f32 *HELPER_CMpegLayer3Base::spTwoToNegativeQuarterPower2 = &sTwoToNegativeQuarterPower[45];

// SToPowerOf4over3's {offset, slope} pair per magnitude (0x82158BB0).
static const f32 HELPER_sToPowerOf4over3CoefficientsTable[9][2] =
{
    -71694.5f, 28.9105f, // 0x82158BB0
    -28452.0f, 22.9463f, // 0x82158BB8
    -11291.2f, 18.2125f, // 0x82158BC0
    -4480.91f, 14.4553f, // 0x82158BC8
    -1778.25f, 11.4731f, // 0x82158BD0
    -705.698f, 9.10624f, // 0x82158BD8
    -334.532f, 7.65322f, // 0x82158BE0
    -132.438f, 6.06935f, // 0x82158BE8
    -52.3025f, 4.80926f, // 0x82158BF0
};

// n^(4/3) of the first 32 values (0x82158BF8).
const f32 HELPER_CMpegLayer3Base::sToPowerOf4over3Coefficients0To31[32] =
{
    0.0f, 1.0f, 2.519842f, 4.326749f, 6.349604f, 8.54988f, // 0x82158BF8
    10.902724f, 13.390518f, 16.0f, 18.720755f, 21.544348f, 24.463781f, // 0x82158C10
    27.473143f, 30.56735f, 33.741993f, 36.99318f, 40.317474f, 43.71179f, // 0x82158C28
    47.173344f, 50.69963f, 54.288353f, 57.93741f, 61.644863f, 65.40894f, // 0x82158C40
    69.22798f, 73.10044f, 77.024895f, 81.0f, 85.02449f, 89.09719f, // 0x82158C58
    93.21697f, 97.3828f, // 0x82158C70
};

// The scale-factor bands per sample rate (0x82158C78).
const HELPER_SBI HELPER_CMpegLayer3Base::sfBandIndex[6] =
{
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 24, 32, 42, 56, 74, 100, 132, 174, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 114, 136, 162, 194, 232, 278, 330, 394, 464, 540, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 136, 180, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196, 238, 288, 342, 418, 576 }, { 0, 4, 8, 12, 16, 22, 30, 40, 52, 66, 84, 106, 136, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 42, 50, 60, 72, 88, 106, 128, 156, 190, 230, 276, 330, 384, 576 }, { 0, 4, 8, 12, 16, 22, 28, 38, 50, 64, 80, 100, 126, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 54, 66, 82, 102, 126, 156, 194, 240, 296, 364, 448, 550, 576 }, { 0, 4, 8, 12, 16, 22, 30, 42, 58, 78, 104, 138, 180, 192 } },
};

// tan(is_pos * pi / 12) of MPEG-1 intensity stereo (0x82158DE0).
static const f32 HELPER_TAN12[16] =
{
    0.0f, 0.2679492f, 0.57735026f, 1.0f, 1.7320508f, 3.732051f, // 0x82158DE0
    1e+11f, -3.732051f, -1.7320508f, -1.0f, -0.57735026f, -0.2679492f, // 0x82158DF8
    0.0f, 0.2679492f, 0.57735026f, 1.0f, // 0x82158E10
};

// The LSF intensity-stereo scales 2^(-n / 4) and 2^(-n / 2) (0x82158E20).
static const f32 HELPER_io[2][32] =
{
    {
        1.0f, 0.8408964f, 0.70710677f, 0.59460354f, 0.5f, 0.4204482f, // 0x82158E20
        0.35355338f, 0.29730177f, 0.25f, 0.2102241f, 0.17677669f, 0.14865088f, // 0x82158E38
        0.125f, 0.10511205f, 0.088388346f, 0.07432544f, 0.0625f, 0.052556027f, // 0x82158E50
        0.044194173f, 0.03716272f, 0.03125f, 0.026278013f, 0.022097087f, 0.01858136f, // 0x82158E68
        0.015625f, 0.013139007f, 0.011048543f, 0.00929068f, 0.0078125f, 0.0065695033f, // 0x82158E80
        0.0055242716f, 0.00464534f, // 0x82158E98
    },
    {
        1.0f, 0.70710677f, 0.5f, 0.35355338f, 0.25f, 0.17677669f, // 0x82158EA0
        0.125f, 0.088388346f, 0.0625f, 0.044194173f, 0.03125f, 0.022097087f, // 0x82158EB8
        0.015625f, 0.011048543f, 0.0078125f, 0.0055242716f, 0.00390625f, 0.0027621358f, // 0x82158ED0
        0.001953125f, 0.0013810679f, 0.0009765625f, 0.00069053395f, 0.00048828125f, 0.00034526698f, // 0x82158EE8
        0.00024414062f, 0.00017263349f, 0.00012207031f, 8.6316744e-05f, 6.1035156e-05f, 4.3158372e-05f, // 0x82158F00
        3.0517578e-05f, 2.1579186e-05f, // 0x82158F18
    },
};

// The alias-reduction coefficients (0x82158F20).
const HELPER_AntiAliasCoefficients HELPER_CMpegLayer3Base::sAntiAliasCoefficients =
{
    {
        0.8574929f, 0.881742f, 0.94962865f, 0.9833146f, 0.9955178f, 0.9991606f, // 0x82158F20
        0.9998992f, 0.99999315f, // 0x82158F38
    },
    {
        -0.51449573f, -0.47173196f, -0.31337744f, -0.1819132f, -0.09457419f, -0.040965583f, // 0x82158F40
        -0.014198569f, -0.0036999746f, // 0x82158F58
    },
};

// IMDCT window per block type: normal, start, short, stop (0x82158F60).
static const f32 HELPER_win[4][36] =
{
    {
        0.016141215f, 0.05360318f, 0.100707136f, 0.16280818f, 0.5f, 0.38388735f, // 0x82158F60
        0.6206114f, 1.1659756f, 3.8720753f, -4.225629f, -1.519529f, -0.97416484f, // 0x82158F78
        -0.73744076f, -1.2071068f, -0.5163616f, -0.45426053f, -0.40715656f, -0.3696946f, // 0x82158F90
        -0.3387627f, -0.31242222f, -0.28939587f, -0.26880082f, -0.5f, -0.23251417f, // 0x82158FA8
        -0.21596715f, -0.20004979f, -0.18449493f, -0.16905846f, -0.15350361f, -0.13758625f, // 0x82158FC0
        -0.12103922f, -0.20710678f, -0.084752575f, -0.06415752f, -0.041131172f, -0.014790705f, // 0x82158FD8
    },
    {
        0.016141215f, 0.05360318f, 0.100707136f, 0.16280818f, 0.5f, 0.38388735f, // 0x82158FF0
        0.6206114f, 1.1659756f, 3.8720753f, -4.225629f, -1.519529f, -0.97416484f, // 0x82159008
        -0.73744076f, -1.2071068f, -0.5163616f, -0.45426053f, -0.40715656f, -0.3696946f, // 0x82159020
        -0.33908543f, -0.3151181f, -0.29642227f, -0.28184548f, -0.5411961f, -0.2621323f, // 0x82159038
        -0.25387916f, -0.2329629f, -0.19852729f, -0.15233535f, -0.0964964f, -0.03342383f, // 0x82159050
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, // 0x82159068
    },
    {
        0.0483008f, 0.15715657f, 0.28325045f, 0.42953748f, 1.2071068f, 0.8242648f, // 0x82159080
        1.1451749f, 1.769529f, 4.5470223f, -3.489053f, -0.7329629f, -0.15076515f, // 0x82159098
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, // 0x821590B0
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, // 0x821590C8
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, // 0x821590E0
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, // 0x821590F8
    },
    {
        -0.0f, -0.0f, -0.0f, -0.0f, -0.0f, -0.0f, // 0x82159110
        0.15076514f, 0.7329629f, 3.489053f, -4.5470223f, -1.769529f, -1.1451749f, // 0x82159128
        -0.8313774f, -1.306563f, -0.54142016f, -0.46528974f, -0.4106699f, -0.3700468f, // 0x82159140
        -0.3387627f, -0.31242222f, -0.28939587f, -0.26880082f, -0.5f, -0.23251417f, // 0x82159158
        -0.21596715f, -0.20004979f, -0.18449493f, -0.16905846f, -0.15350361f, -0.13758625f, // 0x82159170
        -0.12103922f, -0.20710678f, -0.084752575f, -0.06415752f, -0.041131172f, -0.014790705f, // 0x82159188
    },
};


// The number of leading zero bits (Hacker's Delight's population count of the smeared value).
static s32 HELPER_LeadingZeroesCount(s32 x)
{
    x |= x >> 1;
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
    x = x - ((x >> 1) & 0x55555555);
    x = (x & 0x33333333) + ((x >> 2) & 0x33333333);
    x = (x + (x >> 4)) & 0x0F0F0F0F;
    x = x + (x >> 8);
    x = x + (x >> 16);
    return 32 - (x & 0x3F);
}

// ARTIST 0x82B887F0. |x|^(4/3) as offset + slope * x, the pair picked by the value's leading zero count.
void HELPER_CMpegLayer3Base::SToPowerOf4over3(s32 SToPowerOf4over3Count, s16 *pSToPowerOf4over3Input,
                                              f32 *pSToPowerOf4over3Results)
{
    for (s32 i = 0; i < SToPowerOf4over3Count; ++i)
    {
        const s32 value = pSToPowerOf4over3Input[i];
        s32 SToPowerOf4over3Index = HELPER_LeadingZeroesCount(value) - 18;
        if (SToPowerOf4over3Index > 8)
            SToPowerOf4over3Index = 8;
        *pSToPowerOf4over3Results++ = sToPowerOf4over3Coefficients[SToPowerOf4over3Index][0]
            + sToPowerOf4over3Coefficients[SToPowerOf4over3Index][1] * static_cast<f32>(value);
    }
}

// ARTIST 0x82B888E0. A band whose gain is exactly 1.0 is left alone.
void HELPER_CMpegLayer3Base::Dequantize(u32 ch, u32 gr, f32 *samples)
{
    const HELPER_GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
    const HELPER_Layer3ScaleFactors *scalefac = &mScaleFactors[ch];
    const HELPER_SBI *sbi = &sfBandIndex[mucSampleRateIndex2];

    s32 longBands;
    if (gr_info->windowSwitchingFlag && gr_info->blockType == 2)
    {
        if (gr_info->mixedBlockFlag)
            longBands = mucSampleRateIndex2 < 3 ? 6 : 8;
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
            scale += HELPER_pretab[sfb];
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
        // The three windows are written out one after another in ARTIST (as in its Snd twin, 0x82B77740..
        // 0x82B77838); a counted loop over the windows compiles rolled.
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

// ARTIST 0x82B88B20 (PDB name; an export hole in the image's symbols).
void HELPER_CMpegLayer3Base::i_stereo_k_values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576])
{
    if (is_pos == 0)
    {
        k[0][i] = 1.0f;
        k[1][i] = 1.0f;
    }
    else if (is_pos & 1)
    {
        k[0][i] = HELPER_io[io_type][(is_pos + 1) >> 1];
        k[1][i] = 1.0f;
    }
    else
    {
        k[0][i] = 1.0f;
        k[1][i] = HELPER_io[io_type][is_pos >> 1];
    }
}

// The mid-side stage of a granule, three lines per pass (PDB name). ARTIST has no copy of its own: Stereo expands it at 0x82B894B8.
static __forceinline void HELPER_MidSideStereo(f32 (*samples)[32][18])
{
    f32 *left = samples[0][0];
    const f32 *end = samples[1][0];
    while (left != end)
    {
        const f32 left0 = left[0];
        const f32 right0 = left[576];
        const f32 left1 = left[1];
        const f32 right1 = left[577];
        const f32 left2 = left[2];
        const f32 right2 = left[578];
        left[0] = (left0 + right0) * 0.70710677f; // 0x82157038
        left[576] = (left0 - right0) * 0.70710677f;
        left[1] = (left1 + right1) * 0.70710677f;
        left[577] = (left1 - right1) * 0.70710677f;
        left[2] = (left2 + right2) * 0.70710677f;
        left[578] = (left2 - right2) * 0.70710677f;
        left += 3;
    }
}

// ARTIST 0x82B88BA8
void HELPER_CMpegLayer3Base::Stereo(s32 gr, f32 (*samples)[32][18])
{
    bool i_stereo = mucMode == 1 && (mucModeExtension & 1);
    bool ms_stereo = mucMode == 1 && (mucModeExtension & 2);

    if (i_stereo)
    {
        u32 is_pos[576];
        f32 is_ratHELPER_io[576]; // the PDB's own spelling
        f32 k[2][576];
        const HELPER_GranuleInfo *gr_info = &mGranuleInfo[0][gr];
        const HELPER_Layer3ScaleFactors *scalefac = &mScaleFactors[1];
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
                        i = sfBandIndex[mucSampleRateIndex2].s[sfb];
                        s32 lines = sfBandIndex[mucSampleRateIndex2].s[sfb + 1] - i;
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
                        const s32 temp = sfBandIndex[mucSampleRateIndex2].s[sfb];
                        sb = sfBandIndex[mucSampleRateIndex2].s[sfb + 1] - temp;
                        i = temp * 3 + j * sb;
                        for (; sb > 0; --sb)
                        {
                            is_pos[i] = scalefac->shortBlock[j][sfb];
                            if (is_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    i_stereo_k_values(is_pos[i], io_type, i, k);
                                else
                                    is_ratHELPER_io[i] = HELPER_TAN12[is_pos[i]];
                            }
                            ++i;
                        }
                        ++sfb;
                    }
                    sfb = sfBandIndex[mucSampleRateIndex2].s[10];
                    sb = sfBandIndex[mucSampleRateIndex2].s[11] - sfb;
                    sfb = sfb * 3 + j * sb;
                    i = sfBandIndex[mucSampleRateIndex2].s[11];
                    sb = sfBandIndex[mucSampleRateIndex2].s[12] - i;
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
                            is_ratHELPER_io[i] = is_ratHELPER_io[sfb];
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
                    while (sfBandIndex[mucSampleRateIndex2].l[i] <= sb)
                        ++i;
                    sfb = i;
                    i = sfBandIndex[mucSampleRateIndex2].l[i];
                    for (; sfb < 8; ++sfb)
                    {
                        sb = sfBandIndex[mucSampleRateIndex2].l[sfb + 1] - sfBandIndex[mucSampleRateIndex2].l[sfb];
                        for (; sb > 0; --sb)
                        {
                            is_pos[i] = scalefac->longBlock[sfb];
                            if (is_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    i_stereo_k_values(is_pos[i], io_type, i, k);
                                else
                                    is_ratHELPER_io[i] = HELPER_TAN12[is_pos[i]];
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
                        s32 temp = sfBandIndex[mucSampleRateIndex2].s[sfb];
                        s32 lines = sfBandIndex[mucSampleRateIndex2].s[sfb + 1] - temp;
                        i = temp * 3 + (j + 1) * lines - 1;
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
                        const s32 temp = sfBandIndex[mucSampleRateIndex2].s[sfb];
                        sb = sfBandIndex[mucSampleRateIndex2].s[sfb + 1] - temp;
                        i = temp * 3 + j * sb;
                        for (; sb > 0; --sb)
                        {
                            is_pos[i] = scalefac->shortBlock[j][sfb];
                            if (is_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    i_stereo_k_values(is_pos[i], io_type, i, k);
                                else
                                    is_ratHELPER_io[i] = HELPER_TAN12[is_pos[i]];
                            }
                            ++i;
                        }
                        ++sfb;
                    }
                    sb = sfBandIndex[mucSampleRateIndex2].s[10];
                    sfb = sfBandIndex[mucSampleRateIndex2].s[11] - sb;
                    sfb = sb * 3 + j * sfb;
                    sb = sfBandIndex[mucSampleRateIndex2].s[12] - sfBandIndex[mucSampleRateIndex2].s[11];
                    i = sfBandIndex[mucSampleRateIndex2].s[11] * 3 + j * sb;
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
                            is_ratHELPER_io[i] = is_ratHELPER_io[sfb];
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
            while (sfBandIndex[mucSampleRateIndex2].l[i] <= sb)
                ++i;
            sfb = i;
            i = sfBandIndex[mucSampleRateIndex2].l[i];
            for (; sfb < 21; ++sfb)
            {
                sb = sfBandIndex[mucSampleRateIndex2].l[sfb + 1] - sfBandIndex[mucSampleRateIndex2].l[sfb];
                for (; sb > 0; --sb)
                {
                    is_pos[i] = scalefac->longBlock[sfb];
                    if (is_pos[i] != 7)
                    {
                        if (mucIsLsf)
                            i_stereo_k_values(is_pos[i], io_type, i, k);
                        else
                            is_ratHELPER_io[i] = HELPER_TAN12[is_pos[i]];
                    }
                    ++i;
                }
            }
            sfb = sfBandIndex[mucSampleRateIndex2].l[20];
            for (sb = 576 - sfBandIndex[mucSampleRateIndex2].l[21]; sb > 0 && i < 576; --sb)
            {
                is_pos[i] = is_pos[sfb];
                if (mucIsLsf)
                {
                    k[0][i] = k[0][sfb];
                    k[1][i] = k[1][sfb];
                }
                else
                {
                    is_ratHELPER_io[i] = is_ratHELPER_io[sfb];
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
                        const f32 left = samples[0][sb][ss];
                        const f32 right = samples[1][sb][ss];
                        samples[0][sb][ss] = (left + right) * 0.70710677f;
                        samples[1][sb][ss] = (left - right) * 0.70710677f;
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
                        const f32 scale = samples[0][sb][ss] / (is_ratHELPER_io[i] + 1.0f);
                        samples[1][sb][ss] = scale;
                        samples[0][sb][ss] = is_ratHELPER_io[i] * scale;
                    }
                }
            }
        }
    }
    else if (ms_stereo)
    {
        HELPER_MidSideStereo(samples);
    }
}

// ARTIST 0x82B89550. Reorders the short-block lines of a granule from window-major to frequency-major order; long blocks are
// left alone. A mixed block copies its 36 long lines and reorders short bands 3 to 12 one line at a time; a pure short block
// reorders its first three bands (4 lines wide) in one go and the rest, from the HELPER_reorderMap widths, two lines per pass.
void HELPER_CMpegLayer3Base::Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples)
{
    // Short-block reorder band widths, bands 3 to 12 for each sample rate (ARTIST 0x8215A8AC).
    static const u8 HELPER_reorderMap[6][10] =
    {
        { 6, 6, 8, 10, 14, 18, 26, 32, 42, 18 },
        { 6, 8, 10, 12, 14, 18, 24, 32, 44, 12 },
        { 6, 8, 10, 12, 14, 18, 24, 30, 40, 18 },
        { 4, 6, 8, 10, 12, 14, 18, 22, 30, 56 },
        { 4, 6, 6, 10, 12, 14, 16, 20, 26, 66 },
        { 4, 6, 8, 12, 16, 20, 26, 34, 42, 12 },
    };
    static const int HELPER_REORDER_BLOCKS = 10;
    HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];

    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        if (pGranuleInfo->mixedBlockFlag)
        {
            for (s32 i = 0; i < 36; ++i)
                outputSamples[i] = inputSamples[i];

            s32 sfb = 3;
            u32 start = sfBandIndex[mucSampleRateIndex2].s[3];
            u32 width = sfBandIndex[mucSampleRateIndex2].s[4] - start;
            for (; sfb < 13; ++sfb, start = sfBandIndex[mucSampleRateIndex2].s[sfb], width = sfBandIndex[mucSampleRateIndex2].s[sfb + 1] - start)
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
            const u8 *pWidths = HELPER_reorderMap[mucSampleRateIndex2];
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

            for (; block < HELPER_REORDER_BLOCKS; ++block)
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

// ARTIST 0x82B897C0
void HELPER_CMpegLayer3Base::AntiAlias(u32 ch, u32 gr, f32 *samples)
{
    const HELPER_GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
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
            p[18] = hi * sAntiAliasCoefficients.cs[0] - lo * 0.51449573f;
        }
        {
            const f32 lo = p[16];
            const f32 hi = p[19];
            p[16] = lo * sAntiAliasCoefficients.cs[1] - hi * sAntiAliasCoefficients.ca[1];
            p[19] = hi * sAntiAliasCoefficients.cs[1] - lo * 0.47173196f;
        }
        {
            const f32 lo = p[15];
            const f32 hi = p[20];
            p[15] = lo * sAntiAliasCoefficients.cs[2] - hi * sAntiAliasCoefficients.ca[2];
            p[20] = hi * sAntiAliasCoefficients.cs[2] - lo * 0.31337744f;
        }
        {
            const f32 lo = p[14];
            const f32 hi = p[21];
            p[14] = lo * sAntiAliasCoefficients.cs[3] - hi * sAntiAliasCoefficients.ca[3];
            p[21] = hi * sAntiAliasCoefficients.cs[3] - lo * 0.1819132f;
        }
        {
            const f32 lo = p[13];
            const f32 hi = p[22];
            p[13] = lo * sAntiAliasCoefficients.cs[4] - hi * sAntiAliasCoefficients.ca[4];
            p[22] = hi * sAntiAliasCoefficients.cs[4] - lo * 0.09457419f;
        }
        {
            const f32 lo = p[12];
            const f32 hi = p[23];
            p[12] = lo * sAntiAliasCoefficients.cs[5] - hi * sAntiAliasCoefficients.ca[5];
            p[23] = hi * sAntiAliasCoefficients.cs[5] - lo * 0.040965583f;
        }
        {
            const f32 lo = p[11];
            const f32 hi = p[24];
            p[11] = lo * sAntiAliasCoefficients.cs[6] - hi * sAntiAliasCoefficients.ca[6];
            p[24] = hi * sAntiAliasCoefficients.cs[6] - lo * 0.014198569f;
        }
        {
            const f32 lo = p[10];
            const f32 hi = p[25];
            p[10] = lo * sAntiAliasCoefficients.cs[7] - hi * sAntiAliasCoefficients.ca[7];
            p[25] = hi * sAntiAliasCoefficients.cs[7] - lo * 0.0036999746f;
        }
    }
}

// ARTIST 0x82B89B60: three 12-point IMDCTs of one short-block sub-band.
static void HELPER_Imdct12X1(f32* input, f32* output)
{
    f32* lpClear = output;
    for (s32 li = 0; li < 9; ++li)
    {
        lpClear[3 * 4] = 0.0f;
        lpClear[2 * 4] = 0.0f;
        lpClear[1 * 4] = 0.0f;
        lpClear[0 * 4] = 0.0f;
        lpClear += 4 * 4;
    }

    for (s32 liWin = 0, liOffset = 0; liWin < 3; ++liWin, liOffset += 6)
    {
        f32* lpIn = &input[liWin * 4];

        // In-place prefix sums over this window's six lines (lpIn[3k * 4]).
        lpIn[5 * 12] = lpIn[4 * 12] + lpIn[5 * 12];
        lpIn[4 * 12] = lpIn[3 * 12] + lpIn[4 * 12];
        lpIn[3 * 12] = lpIn[2 * 12] + lpIn[3 * 12];
        lpIn[2 * 12] = lpIn[1 * 12] + lpIn[2 * 12];
        lpIn[1 * 12] = lpIn[0 * 12] + lpIn[1 * 12];
        lpIn[5 * 12] = lpIn[3 * 12] + lpIn[5 * 12];
        lpIn[3 * 12] = lpIn[1 * 12] + lpIn[3 * 12];

        const f32 lfT3 = lpIn[4 * 12] * 0.5f + lpIn[0 * 12];
        const f32 lfT2 = lpIn[0 * 12] - lpIn[4 * 12];
        const f32 lfT1 = lpIn[2 * 12] * 0.8660254f;
        const f32 lfT5 = lfT3 - lfT1;
        const f32 lfT6 = lpIn[5 * 12] * 0.5f + lpIn[1 * 12];
        const f32 lfT7 = lpIn[3 * 12] * 0.8660254f;
        const f32 lfT4 = lfT3 + lfT1;
        const f32 lfT10 = (lfT6 - lfT7) * 1.9318516f;
        const f32 lfT9 = (lfT6 + lfT7) * 0.5176381f;
        const f32 lfT13 = (lfT4 - lfT9) * 3.830649f;
        const f32 lfT15 = (lfT10 + lfT5) * 0.6302362f;
        const f32 lfT11 = (lfT9 + lfT4) * 0.5043145f;
        const f32 lfO8 = lfT11 * -0.7933533f;
        const f32 lfO6 = lfT15 * -0.9914449f;
        const f32 lfT8 = (lpIn[1 * 12] - lpIn[5 * 12]) * 0.70710677f;
        const f32 lfT12 = (lfT8 + lfT2) * 0.5411961f;
        const f32 lfO9 = lfT11 * -0.6087614f;
        const f32 lfO7 = lfT12 * -0.9238795f;
        const f32 lfT14 = (lfT2 - lfT8) * 1.306563f;
        const f32 lfT16 = (lfT5 - lfT10) * 0.8213398f;
        const f32 lfO0 = lfT16 * 0.13052619f;
        const f32 lfO11 = lfT15 * -0.13052619f;
        const f32 lfO2 = lfT13 * 0.6087614f;
        const f32 lfO5 = lfT16 * -0.9914449f;
        const f32 lfO3 = lfT13 * -0.7933533f;
        const f32 lfO10 = lfT12 * -0.38268343f;
        const f32 lfO4 = lfT14 * -0.9238795f;
        const f32 lfO1 = lfT14 * 0.38268343f;
        if (liOffset == 0)
        {
            output[6 * 4] = output[6 * 4] + lfO0;
            output[7 * 4] = output[7 * 4] + lfO1;
            output[8 * 4] = output[8 * 4] + lfO2;
            output[9 * 4] = output[9 * 4] + lfO3;
            output[10 * 4] = output[10 * 4] + lfO4;
            output[11 * 4] = output[11 * 4] + lfO5;
            output[12 * 4] = output[12 * 4] + lfO6;
            output[13 * 4] = output[13 * 4] + lfO7;
            output[14 * 4] = output[14 * 4] + lfO8;
            output[15 * 4] = output[15 * 4] + lfO9;
            output[16 * 4] = output[16 * 4] + lfO10;
            output[17 * 4] = output[17 * 4] + lfO11;
        }
        else if (liOffset == 6)
        {
            output[12 * 4] = output[12 * 4] + lfO0;
            output[13 * 4] = output[13 * 4] + lfO1;
            output[14 * 4] = output[14 * 4] + lfO2;
            output[15 * 4] = output[15 * 4] + lfO3;
            output[16 * 4] = output[16 * 4] + lfO4;
            output[17 * 4] = output[17 * 4] + lfO5;
            output[18 * 4] = output[18 * 4] + lfO6;
            output[19 * 4] = output[19 * 4] + lfO7;
            output[20 * 4] = output[20 * 4] + lfO8;
            output[21 * 4] = output[21 * 4] + lfO9;
            output[22 * 4] = output[22 * 4] + lfO10;
            output[23 * 4] = output[23 * 4] + lfO11;
        }
        else
        {
            output[18 * 4] = output[18 * 4] + lfO0;
            output[19 * 4] = output[19 * 4] + lfO1;
            output[20 * 4] = output[20 * 4] + lfO2;
            output[21 * 4] = output[21 * 4] + lfO3;
            output[22 * 4] = output[22 * 4] + lfO4;
            output[23 * 4] = output[23 * 4] + lfO5;
            output[24 * 4] = output[24 * 4] + lfO6;
            output[25 * 4] = output[25 * 4] + lfO7;
            output[26 * 4] = output[26 * 4] + lfO8;
            output[27 * 4] = output[27 * 4] + lfO9;
            output[28 * 4] = output[28 * 4] + lfO10;
            output[29 * 4] = output[29 * 4] + lfO11;
        }
    }
}

// ARTIST 0x82B89F30: the 36-point IMDCT of one sub-band.
static void HELPER_Imdct36X1(f32* input, f32* output, const f32* window)
{
    input[17 * 4] = input[16 * 4] + input[17 * 4];
    input[16 * 4] = input[15 * 4] + input[16 * 4];
    input[15 * 4] = input[14 * 4] + input[15 * 4];
    input[14 * 4] = input[13 * 4] + input[14 * 4];
    input[13 * 4] = input[12 * 4] + input[13 * 4];
    input[12 * 4] = input[11 * 4] + input[12 * 4];
    input[11 * 4] = input[10 * 4] + input[11 * 4];
    input[10 * 4] = input[9 * 4] + input[10 * 4];
    input[9 * 4] = input[8 * 4] + input[9 * 4];
    input[8 * 4] = input[7 * 4] + input[8 * 4];
    input[7 * 4] = input[6 * 4] + input[7 * 4];
    input[6 * 4] = input[5 * 4] + input[6 * 4];
    input[5 * 4] = input[4 * 4] + input[5 * 4];
    input[4 * 4] = input[3 * 4] + input[4 * 4];
    input[3 * 4] = input[2 * 4] + input[3 * 4];
    input[2 * 4] = input[1 * 4] + input[2 * 4];
    input[1 * 4] = input[0 * 4] + input[1 * 4];
    input[17 * 4] = input[15 * 4] + input[17 * 4];
    input[15 * 4] = input[13 * 4] + input[15 * 4];
    input[13 * 4] = input[11 * 4] + input[13 * 4];
    input[11 * 4] = input[9 * 4] + input[11 * 4];
    input[9 * 4] = input[7 * 4] + input[9 * 4];
    input[7 * 4] = input[5 * 4] + input[7 * 4];
    input[5 * 4] = input[3 * 4] + input[5 * 4];
    input[3 * 4] = input[1 * 4] + input[3 * 4];

    const f32 lfT1 = input[0 * 4] * 2.0f;
    const f32 lfT3 = input[6 * 4] * 1.7320508f;
    const f32 lfT7 = input[14 * 4] * 0.6840403f + (input[10 * 4] * 1.2855753f + (input[2 * 4] * 1.9696155f + lfT3));
    const f32 lfT6 = (((input[0 * 4] - input[4 * 4]) + input[8 * 4]) - input[12 * 4]) + input[16 * 4];
    const f32 lfT11 = ((((input[4 * 4] + lfT1) - input[8 * 4]) - input[12 * 4]) - input[12 * 4]) - input[16 * 4];
    const f32 lfT2 = input[12 * 4] + lfT1;
    const f32 lfT13 = (input[8 * 4] * 0.34729636f + (lfT2 - input[4 * 4] * 1.5320889f)) - input[16 * 4] * 1.8793852f;
    const f32 lfT12 = input[16 * 4] * 1.5320889f + ((lfT2 - input[4 * 4] * 0.34729636f) - input[8 * 4] * 1.8793852f);
    const f32 lfT10 = (input[16 * 4] * 0.34729636f + (input[8 * 4] * 1.5320889f + input[4 * 4] * 1.8793852f)) + lfT2;
    const f32 lfT9 = (input[10 * 4] * 1.9696155f + (input[2 * 4] * 0.6840403f - lfT3)) - input[14 * 4] * 1.2855753f;
    const f32 lfT5 = ((input[2 * 4] - input[10 * 4]) - input[14 * 4]) * 1.7320508f;
    const f32 lfT4 = input[1 * 4] * 2.0f;
    const f32 lfT15 = input[13 * 4] + lfT4;
    const f32 lfT14 = input[7 * 4] * 1.7320508f;
    const f32 lfT17 = ((input[3 * 4] - input[11 * 4]) - input[15 * 4]) * 1.7320508f;
    const f32 lfT16 = input[15 * 4] * 0.6840403f + (input[11 * 4] * 1.2855753f + (input[3 * 4] * 1.9696155f + lfT14));
    const f32 lfT19 = ((((input[5 * 4] + lfT4) - input[9 * 4]) - input[13 * 4]) - input[13 * 4]) - input[17 * 4];
    const f32 lfT23 = (input[9 * 4] * 0.34729636f + (lfT15 - input[5 * 4] * 1.5320889f)) - input[17 * 4] * 1.8793852f;
    const f32 lfT18 = input[15 * 4] * 1.9696155f + ((input[3 * 4] * 1.2855753f - lfT14) - input[11 * 4] * 0.6840403f);
    const f32 lfT24 = lfT7 + lfT10;
    const f32 lfT32 = lfT5 + lfT11;
    const f32 lfT8 = input[14 * 4] * 1.9696155f + ((input[2 * 4] * 1.2855753f - lfT3) - input[10 * 4] * 0.6840403f);
    const f32 lfT20 = ((((input[1 * 4] - input[5 * 4]) + input[9 * 4]) - input[13 * 4]) + input[17 * 4]) * 0.70710677f;
    const f32 lfT21 = (input[17 * 4] * 0.34729636f + (input[9 * 4] * 1.5320889f + input[5 * 4] * 1.8793852f)) + lfT15;
    const f32 lfT45 = lfT13 - lfT9;
    const f32 lfT29 = (lfT17 + lfT19) * 0.5176381f;
    const f32 lfT22 = input[17 * 4] * 1.5320889f + ((lfT15 - input[5 * 4] * 0.34729636f) - input[9 * 4] * 1.8793852f);
    const f32 lfT27 = (lfT16 + lfT21) * 0.5019099f;
    const f32 lfT34 = lfT32 - lfT29;
    const f32 lfT31 = lfT27 + lfT24;
    const f32 lfT36 = (lfT18 + lfT22) * 0.55168897f;
    const f32 lfT33 = lfT8 + lfT12;
    const f32 lfT28 = (input[11 * 4] * 1.9696155f + (input[3 * 4] * 0.6840403f - lfT14)) - input[15 * 4] * 1.2855753f;
    const f32 lfT47 = (lfT21 - lfT16) * 5.7368565f;
    const f32 lfT35 = lfT29 + lfT32;
    const f32 lfT40 = lfT9 + lfT13;
    const f32 lfT30 = lfT24 - lfT27;
    const f32 lfT41 = (lfT23 - lfT28) * 0.8717234f;
    const f32 lfT37 = (lfT28 + lfT23) * 0.61038727f;
    const f32 lfT39 = lfT36 + lfT33;
    const f32 lfT46 = (lfT19 - lfT17) * 1.9318516f;
    const f32 lfT25 = lfT6 - lfT20;
    const f32 lfT50 = lfT12 - lfT8;
    const f32 lfT26 = lfT20 + lfT6;
    const f32 lfT42 = (lfT22 - lfT18) * 1.1831008f;
    const f32 lfT53 = lfT11 - lfT5;
    const f32 lfT38 = lfT33 - lfT36;
    const f32 lfT44 = lfT37 + lfT40;
    const f32 lfT54 = lfT53 - lfT46;
    const f32 lfT52 = lfT42 + lfT50;
    const f32 lfT48 = lfT45 - lfT41;
    const f32 lfT51 = lfT50 - lfT42;
    const f32 lfT56 = lfT10 - lfT7;
    const f32 lfT58 = lfT47 + lfT56;
    const f32 lfT49 = lfT41 + lfT45;
    const f32 lfT55 = lfT46 + lfT53;
    const f32 lfT43 = lfT40 - lfT37;
    const f32 lfT57 = lfT56 - lfT47;
    output[0 * 4] = lfT57 * window[0];
    output[1 * 4] = window[1] * lfT54;
    output[2 * 4] = window[2] * lfT51;
    output[3 * 4] = window[3] * lfT48;
    output[4 * 4] = window[4] * lfT25;
    output[5 * 4] = window[5] * lfT43;
    output[6 * 4] = window[6] * lfT38;
    output[7 * 4] = window[7] * lfT34;
    output[8 * 4] = window[8] * lfT30;
    output[9 * 4] = window[9] * lfT30;
    output[10 * 4] = window[10] * lfT34;
    output[11 * 4] = window[11] * lfT38;
    output[12 * 4] = window[12] * lfT43;
    output[13 * 4] = window[13] * lfT25;
    output[14 * 4] = window[14] * lfT48;
    output[15 * 4] = window[15] * lfT51;
    output[16 * 4] = window[16] * lfT54;
    output[17 * 4] = window[17] * lfT57;
    output[18 * 4] = window[18] * lfT58;
    output[19 * 4] = window[19] * lfT55;
    output[20 * 4] = window[20] * lfT52;
    output[21 * 4] = window[21] * lfT49;
    output[22 * 4] = window[22] * lfT26;
    output[23 * 4] = window[23] * lfT44;
    output[24 * 4] = window[24] * lfT39;
    output[25 * 4] = window[25] * lfT35;
    output[26 * 4] = window[26] * lfT31;
    output[27 * 4] = window[27] * lfT31;
    output[28 * 4] = window[28] * lfT35;
    output[29 * 4] = window[29] * lfT39;
    output[30 * 4] = window[30] * lfT44;
    output[31 * 4] = window[31] * lfT26;
    output[32 * 4] = window[32] * lfT49;
    output[33 * 4] = window[33] * lfT52;
    output[34 * 4] = window[34] * lfT55;
    output[35 * 4] = window[35] * lfT58;
}

// ARTIST 0x82B8A4B0 (file-static in the PDB): overlap-add of four interleaved sub-bands.
static void HELPER_OverlapAddX4(f32 (*outputBand)[4], f32 (*imdctOutput)[4], f32 (*prevBand)[4])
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

// ARTIST 0x82B8A6A0. The history block is made on the first call; when that fails the output's first line is cleared.
void HELPER_CMpegLayer3Base::Hybrid(s32 ch, s32 gr, f32 (*outputSamples)[18][4])
{
    f32 imdctOutputX4[36][4];

    if (!mpPrevBlockX4)
    {
        mpPrevBlockX4 = static_cast<f32 (*)[8][18][4]>(
            System::GetInstance()->Alloc(mucChannelCount * 2304, "MP3HybridHistory", 16, 0));
        if (!mpPrevBlockX4)
        {
            XMemSet(outputSamples, 0, sizeof(outputSamples));
            return;
        }
        XMemSet(mpPrevBlockX4, 0, mucChannelCount * 2304);
    }

    HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    f32 (*pPrevBlock)[18][4] = mpPrevBlockX4[ch];
    s32 band;

    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->mixedBlockFlag)
    {
        HELPER_Imdct36X1(&outputSamples[0][0][0], &imdctOutputX4[0][0], HELPER_win[0]);
        HELPER_Imdct36X1(&outputSamples[0][0][1], &imdctOutputX4[0][1], HELPER_win[0]);
        HELPER_Imdct12X1(&outputSamples[0][0][2], &imdctOutputX4[0][2]);
        HELPER_Imdct12X1(&outputSamples[0][0][3], &imdctOutputX4[0][3]);
        HELPER_OverlapAddX4(outputSamples[0], imdctOutputX4, pPrevBlock[0]);
        band = 1;
    }
    else
    {
        band = 0;
    }

    if (pGranuleInfo->blockType == 2)
    {
        for (; band < 8; ++band)
        {
            for (s32 lane = 0; lane < 4; ++lane)
                HELPER_Imdct12X1(&outputSamples[band][0][lane], &imdctOutputX4[0][lane]);
            HELPER_OverlapAddX4(outputSamples[band], imdctOutputX4, pPrevBlock[band]);
        }
    }
    else
    {
        for (; band < 8; ++band)
        {
            const f32 *pWindow = HELPER_win[pGranuleInfo->blockType];
            for (s32 lane = 0; lane < 4; ++lane)
                HELPER_Imdct36X1(&outputSamples[band][0][lane], &imdctOutputX4[0][lane], pWindow);
            HELPER_OverlapAddX4(outputSamples[band], imdctOutputX4, pPrevBlock[band]);
        }
    }
}

// ARTIST 0x82B8A878. Negates every odd time sample of every odd subband before the polyphase synthesis: eight blocks of
// four interleaved subbands (samples[block][time][subband]).
void HELPER_FrequencyInversionX4(f32 (*samples)[18][4])
{
    for (f32 (*pBlock)[18][4] = samples; pBlock < samples + 8; ++pBlock)
    {
        (*pBlock)[1][1] *= -1.0f;
        (*pBlock)[1][3] *= -1.0f;
        (*pBlock)[3][1] *= -1.0f;
        (*pBlock)[3][3] *= -1.0f;
        (*pBlock)[5][1] *= -1.0f;
        (*pBlock)[5][3] *= -1.0f;
        (*pBlock)[7][1] *= -1.0f;
        (*pBlock)[7][3] *= -1.0f;
        (*pBlock)[9][1] *= -1.0f;
        (*pBlock)[9][3] *= -1.0f;
        (*pBlock)[11][1] *= -1.0f;
        (*pBlock)[11][3] *= -1.0f;
        (*pBlock)[13][1] *= -1.0f;
        (*pBlock)[13][3] *= -1.0f;
        (*pBlock)[15][1] *= -1.0f;
        (*pBlock)[15][3] *= -1.0f;
        (*pBlock)[17][1] *= -1.0f;
        (*pBlock)[17][3] *= -1.0f;
    }
}

// ARTIST 0x82B89A28 (folded with Snd::ReorderForVectoring). From 32 sub-bands of 18 lines to the interleaved layout.
void HELPER_ReorderForVectoring(f32* source, f32 (*dest)[18][4])
{
    f32* const end = source + 18;
    f32 (*dst)[4] = dest[0];
    for (f32* src = source; src < end; ++src, ++dst)
    {
        {
            const f32 a = src[0];
            const f32 b = src[18];
            const f32 c = src[36];
            const f32 d = src[54];
            dst[18 * 0][0] = a;
            dst[18 * 0][1] = b;
            dst[18 * 0][2] = c;
            dst[18 * 0][3] = d;
        }
        {
            const f32 a = src[72];
            const f32 b = src[90];
            const f32 c = src[108];
            const f32 d = src[126];
            dst[18 * 1][0] = a;
            dst[18 * 1][1] = b;
            dst[18 * 1][2] = c;
            dst[18 * 1][3] = d;
        }
        {
            const f32 a = src[144];
            const f32 b = src[162];
            const f32 c = src[180];
            const f32 d = src[198];
            dst[18 * 2][0] = a;
            dst[18 * 2][1] = b;
            dst[18 * 2][2] = c;
            dst[18 * 2][3] = d;
        }
        {
            const f32 a = src[216];
            const f32 b = src[234];
            const f32 c = src[252];
            const f32 d = src[270];
            dst[18 * 3][0] = a;
            dst[18 * 3][1] = b;
            dst[18 * 3][2] = c;
            dst[18 * 3][3] = d;
        }
        {
            const f32 a = src[288];
            const f32 b = src[306];
            const f32 c = src[324];
            const f32 d = src[342];
            dst[18 * 4][0] = a;
            dst[18 * 4][1] = b;
            dst[18 * 4][2] = c;
            dst[18 * 4][3] = d;
        }
        {
            const f32 a = src[360];
            const f32 b = src[378];
            const f32 c = src[396];
            const f32 d = src[414];
            dst[18 * 5][0] = a;
            dst[18 * 5][1] = b;
            dst[18 * 5][2] = c;
            dst[18 * 5][3] = d;
        }
        {
            const f32 a = src[432];
            const f32 b = src[450];
            const f32 c = src[468];
            const f32 d = src[486];
            dst[18 * 6][0] = a;
            dst[18 * 6][1] = b;
            dst[18 * 6][2] = c;
            dst[18 * 6][3] = d;
        }
        {
            const f32 a = src[504];
            const f32 b = src[522];
            const f32 c = src[540];
            const f32 d = src[558];
            dst[18 * 7][0] = a;
            dst[18 * 7][1] = b;
            dst[18 * 7][2] = c;
            dst[18 * 7][3] = d;
        }
    }
}

// ARTIST 0x82B8A9B0 (folded with Snd::ReorderForFPolySynth). From the interleaved layout to 18 time slots of 32 samples.
void HELPER_ReorderForFPolySynth(f32 (*source)[18][4], f32 (*dest)[32])
{
    f32 (*const end)[32] = dest + 18;
    f32 (*src)[4] = source[0];
    for (f32 (*dst)[32] = dest; dst < end; ++src, ++dst)
    {
        {
            const f32 a = src[18 * 0][0];
            const f32 b = src[18 * 0][1];
            const f32 c = src[18 * 0][2];
            const f32 d = src[18 * 0][3];
            (*dst)[0] = a;
            (*dst)[1] = b;
            (*dst)[2] = c;
            (*dst)[3] = d;
        }
        {
            const f32 a = src[18 * 1][0];
            const f32 b = src[18 * 1][1];
            const f32 c = src[18 * 1][2];
            const f32 d = src[18 * 1][3];
            (*dst)[4] = a;
            (*dst)[5] = b;
            (*dst)[6] = c;
            (*dst)[7] = d;
        }
        {
            const f32 a = src[18 * 2][0];
            const f32 b = src[18 * 2][1];
            const f32 c = src[18 * 2][2];
            const f32 d = src[18 * 2][3];
            (*dst)[8] = a;
            (*dst)[9] = b;
            (*dst)[10] = c;
            (*dst)[11] = d;
        }
        {
            const f32 a = src[18 * 3][0];
            const f32 b = src[18 * 3][1];
            const f32 c = src[18 * 3][2];
            const f32 d = src[18 * 3][3];
            (*dst)[12] = a;
            (*dst)[13] = b;
            (*dst)[14] = c;
            (*dst)[15] = d;
        }
        {
            const f32 a = src[18 * 4][0];
            const f32 b = src[18 * 4][1];
            const f32 c = src[18 * 4][2];
            const f32 d = src[18 * 4][3];
            (*dst)[16] = a;
            (*dst)[17] = b;
            (*dst)[18] = c;
            (*dst)[19] = d;
        }
        {
            const f32 a = src[18 * 5][0];
            const f32 b = src[18 * 5][1];
            const f32 c = src[18 * 5][2];
            const f32 d = src[18 * 5][3];
            (*dst)[20] = a;
            (*dst)[21] = b;
            (*dst)[22] = c;
            (*dst)[23] = d;
        }
        {
            const f32 a = src[18 * 6][0];
            const f32 b = src[18 * 6][1];
            const f32 c = src[18 * 6][2];
            const f32 d = src[18 * 6][3];
            (*dst)[24] = a;
            (*dst)[25] = b;
            (*dst)[26] = c;
            (*dst)[27] = d;
        }
        {
            const f32 a = src[18 * 7][0];
            const f32 b = src[18 * 7][1];
            const f32 c = src[18 * 7][2];
            const f32 d = src[18 * 7][3];
            (*dst)[28] = a;
            (*dst)[29] = b;
            (*dst)[30] = c;
            (*dst)[31] = d;
        }
    }
}

// ARTIST 0x82B92DA8
HELPER_CMpegLayer3Base::HELPER_CMpegLayer3Base()
{
    mpPrevBlockX4 = 0;
    for (s32 i = 0; i < 9; ++i)
        sToPowerOf4over3Coefficients[i] = HELPER_sToPowerOf4over3CoefficientsTable[i];
}

// ARTIST 0x82B92DF0
HELPER_CMpegLayer3Base::~HELPER_CMpegLayer3Base()
{
    if (mpPrevBlockX4)
        System::GetInstance()->Free(mpPrevBlockX4, 0);
}

} // namespace core
} // namespace audio
} // namespace rw
