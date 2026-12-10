#include "rw/audio/core/EaLayer3Dec.h"

#include "rw/audio/core/CMpegBase.h"
#include "rw/audio/core/CMpegLayer3Base.h"
#include "rw/audio/core/MixKernels.h"
#include "rw/audio/core/PlugIn.h"

#include <cstddef>
#include <cstring>
#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{

#include "EaLayer3Tables.inl"

const usize kCoreAlignment = 16;

usize AlignCore(usize address)
{
    return (address + kCoreAlignment - 1) & ~(kCoreAlignment - 1);
}


// The pre-emphasis table Dequantize adds to the long-block scale factors when preFlag is set
// (ARTIST 0x82159768, 22 bytes).
const s8 pretab[22] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0,
};

// SToPowerOf4over3's piecewise-linear |x|^(4/3) coefficients (ARTIST 0x82159780): per leading-zero
// bucket a {offset, slope} pair, used as offset + slope * x.
const f32 sToPowerOf4over3Coefficients[9][2] =
{
    -71694.5f, // 0x82159780
    28.9105f, // 0x82159784
    -28452.0f, // 0x82159788
    22.9463f, // 0x8215978C
    -11291.2f, // 0x82159790
    18.2125f, // 0x82159794
    -4480.91f, // 0x82159798
    14.4553f, // 0x8215979C
    -1778.25f, // 0x821597A0
    11.4731f, // 0x821597A4
    -705.698f, // 0x821597A8
    9.10624f, // 0x821597AC
    -334.532f, // 0x821597B0
    7.65322f, // 0x821597B4
    -132.438f, // 0x821597B8
    6.06935f, // 0x821597BC
    -52.3025f, // 0x821597C0
    4.80926f, // 0x821597C4
};

// The tan(is_pos * pi / 12) ratios of MPEG-1 intensity stereo (ARTIST 0x821599B0; entry 6 is the
// "infinite" ratio, entry 7 on is the mirrored half).
const f32 TAN12[16] =
{
    0.0f, // 0x821599B0
    0.2679492f, // 0x821599B4
    0.57735026f, // 0x821599B8
    1.0f, // 0x821599BC
    1.7320508f, // 0x821599C0
    3.732051f, // 0x821599C4
    1e+11f, // 0x821599C8
    -3.732051f, // 0x821599CC
    -1.7320508f, // 0x821599D0
    -1.0f, // 0x821599D4
    -0.57735026f, // 0x821599D8
    -0.2679492f, // 0x821599DC
    0.0f, // 0x821599E0
    0.2679492f, // 0x821599E4
    0.57735026f, // 0x821599E8
    1.0f, // 0x821599EC
};

// The LSF intensity-stereo scales (ARTIST 0x821599F0): row 0 is 2^(-n/4), row 1 is 2^(-n/2).
const f32 kIsLsfScale[2][32] =
{
    {
    1.0f, // 0x821599F0
    0.8408964f, // 0x821599F4
    0.70710677f, // 0x821599F8
    0.59460354f, // 0x821599FC
    0.5f, // 0x82159A00
    0.4204482f, // 0x82159A04
    0.35355338f, // 0x82159A08
    0.29730177f, // 0x82159A0C
    0.25f, // 0x82159A10
    0.2102241f, // 0x82159A14
    0.17677669f, // 0x82159A18
    0.14865088f, // 0x82159A1C
    0.125f, // 0x82159A20
    0.10511205f, // 0x82159A24
    0.088388346f, // 0x82159A28
    0.07432544f, // 0x82159A2C
    0.0625f, // 0x82159A30
    0.052556027f, // 0x82159A34
    0.044194173f, // 0x82159A38
    0.03716272f, // 0x82159A3C
    0.03125f, // 0x82159A40
    0.026278013f, // 0x82159A44
    0.022097087f, // 0x82159A48
    0.01858136f, // 0x82159A4C
    0.015625f, // 0x82159A50
    0.013139007f, // 0x82159A54
    0.011048543f, // 0x82159A58
    0.00929068f, // 0x82159A5C
    0.0078125f, // 0x82159A60
    0.0065695033f, // 0x82159A64
    0.0055242716f, // 0x82159A68
    0.00464534f, // 0x82159A6C
    },
    {
    1.0f, // 0x82159A70
    0.70710677f, // 0x82159A74
    0.5f, // 0x82159A78
    0.35355338f, // 0x82159A7C
    0.25f, // 0x82159A80
    0.17677669f, // 0x82159A84
    0.125f, // 0x82159A88
    0.088388346f, // 0x82159A8C
    0.0625f, // 0x82159A90
    0.044194173f, // 0x82159A94
    0.03125f, // 0x82159A98
    0.022097087f, // 0x82159A9C
    0.015625f, // 0x82159AA0
    0.011048543f, // 0x82159AA4
    0.0078125f, // 0x82159AA8
    0.0055242716f, // 0x82159AAC
    0.00390625f, // 0x82159AB0
    0.0027621358f, // 0x82159AB4
    0.001953125f, // 0x82159AB8
    0.0013810679f, // 0x82159ABC
    0.0009765625f, // 0x82159AC0
    0.00069053395f, // 0x82159AC4
    0.00048828125f, // 0x82159AC8
    0.00034526698f, // 0x82159ACC
    0.00024414062f, // 0x82159AD0
    0.00017263349f, // 0x82159AD4
    0.00012207031f, // 0x82159AD8
    8.6316744e-05f, // 0x82159ADC
    6.1035156e-05f, // 0x82159AE0
    4.3158372e-05f, // 0x82159AE4
    3.0517578e-05f, // 0x82159AE8
    2.1579186e-05f, // 0x82159AEC
    },
};

} // namespace

// The scale-factor-band table the PDB names CMpegLayer3Base::sfBandIndex[6] (sizeof 0x3C each: 23
// long-block boundaries and 14 short-block boundaries). ARTIST's copy is at 0x82159848; the rows
// are read from the image, in the order the image holds them (sfreq 0..2 are the LSF rates).
const SBI CMpegLayer3Base::sfBandIndex[6] =
{
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 24, 32, 42, 56, 74, 100, 132, 174, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 114, 136, 162, 194, 232, 278, 330, 394, 464, 540, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 136, 180, 192 } },
    { { 0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576 }, { 0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196, 238, 288, 342, 418, 576 }, { 0, 4, 8, 12, 16, 22, 30, 40, 52, 66, 84, 106, 136, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 42, 50, 60, 72, 88, 106, 128, 156, 190, 230, 276, 330, 384, 576 }, { 0, 4, 8, 12, 16, 22, 28, 38, 50, 64, 80, 100, 126, 192 } },
    { { 0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 54, 66, 82, 102, 126, 156, 194, 240, 296, 364, 448, 550, 576 }, { 0, 4, 8, 12, 16, 22, 30, 42, 58, 78, 104, 138, 180, 192 } },
};

// The alias-reduction coefficients (PDB: static AntiAliasCoefficients sAntiAliasCoefficients; ARTIST
// 0x82158F20): cs[8] then ca[8].
AntiAliasCoefficients CMpegLayer3Base::sAntiAliasCoefficients =
{
    {
    0.8574929f, // 0x82158F20
    0.881742f, // 0x82158F24
    0.94962865f, // 0x82158F28
    0.9833146f, // 0x82158F2C
    0.9955178f, // 0x82158F30
    0.9991606f, // 0x82158F34
    0.9998992f, // 0x82158F38
    0.99999315f, // 0x82158F3C
    },
    {
    -0.51449573f, // 0x82158F40
    -0.47173196f, // 0x82158F44
    -0.31337744f, // 0x82158F48
    -0.1819132f, // 0x82158F4C
    -0.09457419f, // 0x82158F50
    -0.040965583f, // 0x82158F54
    -0.014198569f, // 0x82158F58
    -0.0036999746f, // 0x82158F5C
    },
};

class EALayer3Core : public CMpegLayer3Base
{
public:
    explicit EALayer3Core(s32 channels);
    virtual ~EALayer3Core() {}
};

CGS_STATIC_ASSERT(sizeof(HuffTable) == 8, "ARTIST Huffman descriptor stride");
CGS_STATIC_ASSERT(sizeof(GranuleInfo) == 0x18, "PDB GranuleInfo size");
CGS_STATIC_ASSERT(sizeof(Layer3ScaleFactors) == 0x7C, "PDB Layer3ScaleFactors size");
CGS_STATIC_ASSERT(sizeof(CMpegBase) == 0x50, "ARTIST MPEG base layout");
CGS_STATIC_ASSERT(offsetof(CMpegBase, mOpened) == 0x17, "ARTIST MPEG open flag");
CGS_STATIC_ASSERT(offsetof(CMpegBase, mResetSynthRequired) == 0x34, "ARTIST MPEG synth reset");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mHuffTables) == 0x50, "ARTIST Huffman descriptors");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mGranuleInfo) == 0x154, "ARTIST granule side information");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mScaleFactors) == 0x1B4, "ARTIST scale factors");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpTwoToNegativeQuarterPower) == 0x2AC, "ARTIST global gain");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpPrevBlockX4) == 0x2C0, "ARTIST hybrid history");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpIs_pos) == 0x2C8, "ARTIST intensity-stereo positions");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mpK) == 0x2D0, "ARTIST intensity-stereo scale pairs");
CGS_STATIC_ASSERT(offsetof(CMpegLayer3Base, mTwoToNegativeQuarterPowerTableSize) == 0x2D8, "ARTIST Huffman scale");
CGS_STATIC_ASSERT(sizeof(EALayer3Core) == 0x2DC, "ARTIST core instance size");
CGS_STATIC_ASSERT(sizeof(Decoder) == 0x34, "ARTIST decoder base size");
CGS_STATIC_ASSERT(sizeof(EaLayer3DecBase) == 0x58, "ARTIST core table offset");

CMpegBase::CMpegBase()
{
    mResetSynthRequired = 0;
    mOpened = 0;
    muHeaderWord = 0;
    mpPolySynthHistory = 0;
    mpPolySynthWork = 0;
}

// ARTIST 0x82B93A98
CMpegLayer3Base::CMpegLayer3Base()
{
    mpTwoToNegativeQuarterPower = kGlobalGain;
    mTwoToNegativeQuarterPowerTableSize = sizeof(kGlobalGain);
    mpLoadedTwoToNegativeQuarterPower = 0;
    HuffmanTableSetup();
    mpLoadedTableSelect[0] = 0;
    mpLoadedTableSelect[1] = 0;
    mpLoadedTableSelect[2] = 0;
}

// ARTIST 0x82B8C068
void CMpegLayer3Base::HuffmanTableSetup()
{
#define SET_TABLE(slot, table) \
    mHuffTables[slot].tableSize = sizeof(kHuffman##table); \
    mHuffTables[slot].pEntries = kHuffman##table
    mHuffTables[0].tableSize = 0;
    mHuffTables[0].pEntries = 0;
    SET_TABLE(1, 1);
    SET_TABLE(2, 2);
    SET_TABLE(3, 3);
    mHuffTables[4].tableSize = 0;
    mHuffTables[4].pEntries = 0;
    SET_TABLE(5, 5);
    SET_TABLE(6, 6);
    SET_TABLE(7, 7);
    SET_TABLE(8, 8);
    SET_TABLE(9, 9);
    SET_TABLE(10, 10);
    SET_TABLE(11, 11);
    SET_TABLE(12, 12);
    SET_TABLE(13, 13);
    mHuffTables[14].tableSize = 0;
    mHuffTables[14].pEntries = 0;
    SET_TABLE(15, 15);
    SET_TABLE(16, 16);
    SET_TABLE(17, 16);
    SET_TABLE(18, 16);
    SET_TABLE(19, 16);
    SET_TABLE(20, 16);
    SET_TABLE(21, 16);
    SET_TABLE(22, 16);
    SET_TABLE(23, 16);
    SET_TABLE(24, 24);
    SET_TABLE(25, 24);
    SET_TABLE(26, 24);
    SET_TABLE(27, 24);
    SET_TABLE(28, 24);
    SET_TABLE(29, 24);
    SET_TABLE(30, 24);
    SET_TABLE(31, 24);
#undef SET_TABLE
}

// ARTIST 0x82B8C200
s32 CMpegLayer3Base::AllocateHybrid(s32 numChannels)
{
    const s32 bytes = numChannels * 2304;
    mpPrevBlockX4 = static_cast<f32 (*)[8][18][4]>(
        System::GetInstance()->Alloc(bytes, "MP3HybridHistory", 16, 0));
    if (!mpPrevBlockX4)
        return -1;
    XMemSet(mpPrevBlockX4, 0, bytes);
    return 0;
}

// ARTIST 0x82B8C278. The |x|^(4/3) of each 16-bit quantised value is a table lookup plus a line:
// the bit length of the value picks one of nine {offset, slope} pairs (the length is the population
// count of the value with every bit below its top bit set; Hacker's Delight's pop, in its signed form).
// The index is 14 minus that length, capped at 8.
void CMpegLayer3Base::SToPowerOf4over3(s32 SToPowerOf4over3Count, s16 *pSToPowerOf4over3Input,
                                       f32 *pSToPowerOf4over3Results)
{
    for (s32 i = 0; i < SToPowerOf4over3Count; ++i)
    {
        const s32 value = pSToPowerOf4over3Input[i];
        s32 x = value;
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
        s32 SToPowerOf4over3Index = 14 - (x & 0x3F);
        if (SToPowerOf4over3Index > 8)
            SToPowerOf4over3Index = 8;
        *pSToPowerOf4over3Results++ = sToPowerOf4over3Coefficients[SToPowerOf4over3Index][0]
            + sToPowerOf4over3Coefficients[SToPowerOf4over3Index][1] * static_cast<f32>(value);
    }
}

// ARTIST 0x82B8C5A0 (an export hole: the unnamed function Stereo calls).
void CMpegLayer3Base::I_Stereo_K_Values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576])
{
    if (is_pos == 0)
    {
        k[1][i] = 1.0f;
        k[0][i] = 1.0f;
    }
    else if (is_pos & 1)
    {
        k[0][i] = kIsLsfScale[io_type][(is_pos + 1) >> 1];
        k[1][i] = 1.0f;
    }
    else
    {
        k[0][i] = 1.0f;
        k[1][i] = kIsLsfScale[io_type][is_pos >> 1];
    }
}

// ARTIST 0x82B8C368. Long blocks scale the 22 long bands, mixed blocks the first 6 (LSF rates, sfreq
// below 3) or 8, short blocks none; short and mixed blocks then scale each short band's three
// windows. A band whose gain is exactly 1.0 is left alone.
void CMpegLayer3Base::Dequantize(u32 ch, u32 gr, f32 *samples)
{
    const GranuleInfo *gr_info = &mGranuleInfo[ch][gr];
    const Layer3ScaleFactors *scalefac = &mScaleFactors[ch];
    const SBI *sbi = &sfBandIndex[sfreq];
    const f32 *gain = mpLoadedTwoToNegativeQuarterPower + 45;

    s32 longBands;
    if (gr_info->windowSwitchingFlag && gr_info->blockType == 2)
    {
        if (gr_info->mixedBlockFlag)
            longBands = sfreq < 3 ? 6 : 8;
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
        const f32 g = gain[(scale << gr_info->scaleFacScale) * 2];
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
            const f32 g = gain[((scalefac->shortBlock[0][sfb] << gr_info->scaleFacScale)
                                + gr_info->subBlockGain[0] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
        {
            const f32 g = gain[((scalefac->shortBlock[1][sfb] << gr_info->scaleFacScale)
                                + gr_info->subBlockGain[1] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
        {
            const f32 g = gain[((scalefac->shortBlock[2][sfb] << gr_info->scaleFacScale)
                                + gr_info->subBlockGain[2] * 4) * 2];
            if (g != 1.0f)
                ScaleSamples(samples + pos, g, width);
            pos += width;
        }
    }
}

// ARTIST 0x82B8D208. The alias-reduction butterflies across the sub-band boundaries (31 of them, or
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

// Overlap-add four interleaved sub-bands (PDB rw::audio::core::OverlapAddX4Implementation; ARTIST 0x82B8DDC0, 492 B): the first 18 IMDCT
// outputs plus the saved overlap are the sub-band's output, then the overlap becomes the last 18 outputs.
// ARTIST unrolls both 18-line runs inside one counted loop over the four lanes.
void OverlapAddX4Implementation(f32 (*outputBand)[4], f32 (*imdctOutput)[4], f32 (*prevBand)[4])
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

// ARTIST 0x82B8CF98. Reorders the short-block lines of a granule from window-major to frequency-major
// order; long blocks are left alone. A mixed block copies its 36 long lines and reorders short bands 3 to
// 12 one line at a time; a pure short block reorders its first three bands (4 lines wide) in one go and
// the rest, from the reorderMap widths, two lines per pass.
void CMpegLayer3Base::Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples)
{
    // Short-block reorder band widths, bands 3 to 12 for each sfreq row (ARTIST 0x8215A8EC).
    static const u8 reorderMap[6][10] =
    {
            { 6, 6, 8, 10, 14, 18, 26, 32, 42, 18 },
            { 6, 8, 10, 12, 14, 18, 24, 32, 44, 12 },
            { 6, 8, 10, 12, 14, 18, 24, 30, 40, 18 },
            { 4, 6, 8, 10, 12, 14, 18, 22, 30, 56 },
            { 4, 6, 6, 10, 12, 14, 16, 20, 26, 66 },
            { 4, 6, 8, 12, 16, 20, 26, 34, 42, 12 },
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

// ARTIST 0x82B8C628. Joint stereo of granule gr over the left channel samples[0..575] and the right
// channel samples[576..1151], in place: intensity stereo (the ISO is_pos / ratio scheme, with the LSF
// scale pairs from I_Stereo_K_Values) and then mid-side.
void CMpegLayer3Base::Stereo(s32 gr, f32 *samples)
{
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
            mpIs_pos[i] = 7;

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
                            mpIs_pos[i] = scalefac->shortBlock[j][sfb];
                            if (mpIs_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                                else
                                    mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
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
                        mpIs_pos[i] = mpIs_pos[sfb];
                        if (mucIsLsf)
                        {
                            (*mpK)[0][i] = (*mpK)[0][sfb];
                            (*mpK)[1][i] = (*mpK)[1][sfb];
                        }
                        else
                        {
                            mpIs_rat_io[i] = mpIs_rat_io[sfb];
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
                            mpIs_pos[i] = scalefac->longBlock[sfb];
                            if (mpIs_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                                else
                                    mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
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
                            mpIs_pos[i] = scalefac->shortBlock[j][sfb];
                            if (mpIs_pos[i] != 7)
                            {
                                if (mucIsLsf)
                                    I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                                else
                                    mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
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
                        mpIs_pos[i] = mpIs_pos[sfb];
                        if (mucIsLsf)
                        {
                            (*mpK)[0][i] = (*mpK)[0][sfb];
                            (*mpK)[1][i] = (*mpK)[1][sfb];
                        }
                        else
                        {
                            mpIs_rat_io[i] = mpIs_rat_io[sfb];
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
                    mpIs_pos[i] = scalefac->longBlock[sfb];
                    if (mpIs_pos[i] != 7)
                    {
                        if (mucIsLsf)
                            I_Stereo_K_Values(mpIs_pos[i], io_type, i, *mpK);
                        else
                            mpIs_rat_io[i] = TAN12[mpIs_pos[i]];
                    }
                    ++i;
                }
            }
            sfb = sfBandIndex[sfreq].l[20];
            for (sb = 576 - sfBandIndex[sfreq].l[21]; sb > 0 && i < 576; --sb)
            {
                mpIs_pos[i] = mpIs_pos[sfb];
                if (mucIsLsf)
                {
                    (*mpK)[0][i] = (*mpK)[0][sfb];
                    (*mpK)[1][i] = (*mpK)[1][sfb];
                }
                else
                {
                    mpIs_rat_io[i] = mpIs_rat_io[sfb];
                }
                ++i;
            }
        }

        for (sb = 0; sb < 32; ++sb)
        {
            for (ss = 0; ss < 18; ++ss)
            {
                i = sb * 18 + ss;
                if (mpIs_pos[i] == 7)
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
                        samples[576 + i] = (*mpK)[1][i] * xr0;
                        samples[i] = (*mpK)[0][i] * xr0;
                    }
                    else
                    {
                        const f32 xr0 = samples[i];
                        const f32 scale = xr0 / (mpIs_rat_io[i] + 1.0f);
                        samples[576 + i] = scale;
                        samples[i] = mpIs_rat_io[i] * scale;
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

// ARTIST inlines the base cleanup into the derived destructor and its own deleting thunk.
CMpegBase::~CMpegBase()
{
    if (mpPolySynthHistory)
        System::GetInstance()->Free(mpPolySynthHistory, 0);
}

// ARTIST 0x82B93B08
CMpegLayer3Base::~CMpegLayer3Base()
{
    if (mpPrevBlockX4)
        System::GetInstance()->Free(mpPrevBlockX4, 0);
}

// ARTIST 0x82B94F50
EALayer3Core::EALayer3Core(s32 channels)
{
    AllocateSynth(channels);
    AllocateHybrid(channels);
}

// ARTIST 0x82B953A0
s32 EaLayer3DecBase::CreateInstance(u8 version)
{
    mVersion = version;
    mRemainingSamples = 0;
    mpEncodedSample = 0;
    mTotalChannels = mucChannelCount;
    mNumEaLayer3CoreInstances = (mTotalChannels + 1) / 2;
    mppEaLayer3Core = reinterpret_cast<EALayer3Core **>(this + 1);

    const usize stride = AlignCore(sizeof(EALayer3Core));
    const usize bytes = mNumEaLayer3CoreInstances == 0
        ? 0 : (mNumEaLayer3CoreInstances - 1) * stride + sizeof(EALayer3Core);
    u8 *storage = static_cast<u8 *>(
        mpSystemUseGetSystemAccessor->Alloc(bytes, "EALayer3Core Instances", kCoreAlignment, 0));

    for (s32 core = 0; core < mNumEaLayer3CoreInstances; ++core)
    {
        u8 *aligned = reinterpret_cast<u8 *>(AlignCore(reinterpret_cast<usize>(storage)));
        storage = aligned + sizeof(EALayer3Core);
        mppEaLayer3Core[core] = reinterpret_cast<EALayer3Core *>(aligned);
        std::memset(aligned, 0, sizeof(EALayer3Core));
        const s32 channels = core == mTotalChannels / 2 ? 1 : 2;
        mppEaLayer3Core[core] = aligned ? ::new (aligned) EALayer3Core(channels) : 0;
    }

    mNewFeed = 0;
    mSkipSamples = 0;
    mLatency = 1105;
    return 1;
}

} // namespace core
} // namespace audio
} // namespace rw
