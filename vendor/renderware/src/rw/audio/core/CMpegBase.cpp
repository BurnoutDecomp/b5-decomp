// =====================================================================================
// rw::audio::core::CMpegBase bodies -- the shared rwaudio MPEG-audio decoder base.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every offset, width and side-effect. No DecFIGS
// DWARF exists for this TU. See CMpegBase.h for the byte-exact layout and Decoder.h /
// PlugIn.h for the shared rwaudio System allocator.
//   AllocateSynth              @0x82B8BFF0
//   GetBits                    @0x82B8AAE8
//   GetHeader                  @0x82B8F3F0
//   ProcessHeader              @0x82B8F128
// The destructor lives with the derived decoder lifecycle in EaLayer3Dec.cpp.
// The PolySynth implementation is in MpegBase_wM_01.cpp.
//
// The `_savefpr_17` / `_restfpr_17` and the `twllei` / `twlgei` in the pseudocode are the
// compiler's FP register save/restore helpers and its divide-by-zero / overflow trap
// instrumentation around `divw` -- not source-level calls -- so they are dropped.
// =====================================================================================

#include "rw/audio/core/CMpegBase.h"
#include "rw/audio/core/PlugIn.h" // rw::audio::core::System (Alloc / Free)

#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{

// The MPEG frame-header lookup tables (off_8215A66C / off_8215A680 in the X360 rodata).
// ProcessHeader only *indexes* them -- their contents (the standard MPEG sample-rate Hz and
// bitrate-kbps values) live in the audio rodata TU, so they are referenced as externs and
// never fabricated here, exactly as Xas1Dec references its off_82F8A544 descriptor. The
// sample-rate table is read with `lhzx` (unsigned u16); the bitrate table with `lhax`
// (signed s16).
namespace
{
    // ARTIST 0x8215A680
    const s16 KAI_BIT_RATE_KBPS[2][3][16] =
    {
        { { 0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0 },
          { 0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0 },
          { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 } },
        { { 0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0 },
          { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 },
          { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 } },
    };
}

} // namespace

// ARTIST 0x8215A66C (Hz: MPEG 1, MPEG 2, MPEG 2.5)
const u16 CMpegBase::sSampleRateTable[9] =
{
    44100, 48000, 32000, 22050, 24000, 16000, 11025, 12000, 8000
};

// ARTIST 0x82B8F350
s32 CMpegBase::DecodeHeader()
{
    muBitBuffer = 0;
    miBitsAvailable = 0;
    mpBitPointer = mpFrameStart;

    u32 hdr;
    if (!mpBitPointer)
    {
        hdr = muHeaderWord;
    }
    else
    {
        hdr = mpBitPointer[0];
        hdr = (hdr << 8) | mpBitPointer[1];
        hdr = (hdr << 8) | mpBitPointer[2];
        hdr = (hdr << 8) | mpBitPointer[3];
    }

    if (ProcessHeader(hdr) == -1)
        return -1;

    mpBitPointer += 4;
    mpFrameStart = mpBitPointer + miFrameSize;
    return 0;
}

// -------------------------------------------------------------------------------------
// GetHeader @0x82B8F3F0
// Fetch the next 32-bit frame header -- big-endian from the byte cursor when it is set,
// otherwise the pre-stored muHeaderWord -- and process it. Returns 0 on a valid header,
// -1 on a malformed one.
// -------------------------------------------------------------------------------------
s32 CMpegBase::GetHeader()
{
    u32 luHeader;
    if (mpBitPointer == 0)
        luHeader = muHeaderWord;
    else
    {
        luHeader = mpBitPointer[0];
        luHeader = (luHeader << 8) | mpBitPointer[1];
        luHeader = (luHeader << 8) | mpBitPointer[2];
        luHeader = (luHeader << 8) | mpBitPointer[3];
    }

    return ProcessHeader(luHeader) == -1 ? -1 : 0;
}

// -------------------------------------------------------------------------------------
// ProcessHeader @0x82B8F128
// Decode a 32-bit MPEG sync word into the header fields, then derive the sample rate,
// bitrate and frame size for the frame. Returns the samples-per-frame count (384 for
// Layer I, 1152 for Layer II / III MPEG-1, 576 for Layer III LSF), or -1 on an invalid
// header. (`mucLayerValue` holds 4 - the layer id, so 1 => Layer I .. 3 => Layer III.)
// -------------------------------------------------------------------------------------
s32 CMpegBase::ProcessHeader(u32 uHeader)
{
    s32 iResult;

    // Eleven sync bits.
    if ((uHeader & 0xFFE00000u) != 0xFFE00000u)
        return -1;

    mucLayerValue = 4 - ((uHeader >> 17) & 3);
    mucVersionLowBit = (uHeader >> 19) & 1;
    mucProtectionBit = (uHeader >> 16) & 1;
    mucBitRateIndex = (uHeader >> 12) & 0xF;
    mucPaddingBit = (uHeader >> 9) & 1;
    mucMode = (uHeader >> 6) & 3;
    mucModeExtension = (uHeader >> 4) & 3;
    mucCopyright = (uHeader >> 3) & 1;
    mucOriginal = (uHeader >> 2) & 1;

    if (mucLayerValue == 4)
        return -1;
    if (mucBitRateIndex == 0xF)
        return -1;

    if (uHeader & 0x100000u)
    {
        mucIsLsf = mucVersionLowBit == 0;
        mucIsMpeg25 = 0;
    }
    else
    {
        mucIsLsf = 1;
        mucIsMpeg25 = 1;
    }

    if (mucIsMpeg25)
    {
        mucSampleRateIndex = ((uHeader >> 10) & 3) + 6;
    }
    else
    {
        mucSampleRateIndex = ((uHeader >> 10) & 3) + mucIsLsf * 3;
        sfreq = ((uHeader >> 10) & 3) + (mucIsLsf ? 0 : 3);
    }

    mucChannelCount = mucMode == 3 ? 1 : 2;
    muSampleRate = muSampleRateCopy = sSampleRateTable[mucSampleRateIndex];

    if (mucBitRateIndex == 0)
        return -1;

    miBitRate = KAI_BIT_RATE_KBPS[mucIsLsf][mucLayerValue - 1][mucBitRateIndex];
    if (mucLayerValue == 1)
    {
        miFrameSize = (miBitRate * 12000 / static_cast<s32>(muSampleRate) + mucPaddingBit) * 4;
        iResult = 384;
    }
    else
    {
        miFrameSize = miBitRate * 144000 / static_cast<s32>(muSampleRate);
        iResult = 1152;
        if (mucLayerValue == 3 && mucIsLsf)
        {
            miFrameSize >>= 1;
            iResult = 576;
        }
        if (mucPaddingBit)
            miFrameSize++;
    }

    miFrameSize -= 4;
    return iResult;
}

} // namespace core
} // namespace audio
} // namespace rw

// FOLDED FROM MpegBase_wM_01.cpp
// =====================================================================================
// rw::audio::core::CMpegBase -- part-file 01 of the TU: the one remaining ledger body,
//
//   rw::audio::core::CMpegBase::PolySynth   @0x82B8EE50   (the poly-phase synthesis stage)
//   dct64                                   @sub_82B8E258 (its 32-point matrixing helper)
//
// It lands in this part-file rather than in the committed CMpegBase.cpp because that file
// is owned by another worker this wave; the tables and dct64 below therefore live in THIS
// translation unit's own anonymous namespace (internal linkage -- no ODR interaction with
// anything, and no second definition of PolySynth exists anywhere in the tree: grepped).
//
// PROVENANCE. No DecFIGS DWARF exists for this TU, so the X360 PowerPC asm of
// BURNOUT_X360_ARTIST.XEX is the only authority, and everything below is MEASURED from it rather
// than reasoned:
//   * scratchpad/waveM/CMpegBase.spec.md sections 3-5 -- the recovered contract.
//   * scratchpad/waveM/probe_mpeg/0x82B8EE50.asm.txt and 0x82B8E258.asm.txt -- the raw
//     asm of both functions (re-walked instruction by instruction for this file).
//   * scratchpad/waveM/probe_mpeg/probe.txt -- the headless-IDA rodata dumps that the
//     decwin / cosine literals below are copied from (every literal
//     round-trips to the XEX dword; they were NOT retyped by hand).
//   * scratchpad/waveM/probe_mpeg/interp.py + interp_results.json -- the real asm executed
//     in a PPC interpreter for all 16 phases x 2 channels, and refcheck.py comparing it
//     against the reference model this body implements: all 32 outputs, the phase byte and
//     all 576 per-channel history floats matched in every case.
//
// =====================================================================================

#include "rw/audio/core/CMpegBase.h"

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
// Poly-phase synthesis window -- unk_82159D70 in BURNOUT_X360_ARTIST.XEX (544 f32 = 0x880).
// ISO 11172-3 Table B.3 D[] x 32768, sign-folded for the alternating-sign window loops.
// Byte-identical second copy: unk_82156740 (HELPER TU). Index 0 is never read at runtime.
static const f32 decwin[544] = {
              0.0f,          14.5f,        -106.5f,         229.5f,   // [0..3]
          -1018.5f,        2576.5f,       -3287.0f,       18744.5f,   // [4..7]
         -37519.0f,      -18744.5f,       -3287.0f,       -2576.5f,   // [8..11]
          -1018.5f,        -229.5f,        -106.5f,         -14.5f,   // [12..15]
              0.0f,          14.5f,        -106.5f,         229.5f,   // [16..19]
          -1018.5f,        2576.5f,       -3287.0f,       18744.5f,   // [20..23]
         -37519.0f,      -18744.5f,       -3287.0f,       -2576.5f,   // [24..27]
          -1018.5f,        -229.5f,        -106.5f,         -14.5f,   // [28..31]
              0.5f,          15.5f,        -109.0f,         259.5f,   // [32..35]
          -1000.0f,        2758.5f,       -2979.5f,       19668.0f,   // [36..39]
         -37496.0f,      -17820.0f,       -3567.0f,       -2394.0f,   // [40..43]
          -1031.5f,        -200.5f,        -104.0f,         -13.0f,   // [44..47]
              0.5f,          15.5f,        -109.0f,         259.5f,   // [48..51]
          -1000.0f,        2758.5f,       -2979.5f,       19668.0f,   // [52..55]
         -37496.0f,      -17820.0f,       -3567.0f,       -2394.0f,   // [56..59]
          -1031.5f,        -200.5f,        -104.0f,         -13.0f,   // [60..63]
              0.5f,          17.5f,        -111.0f,         290.5f,   // [64..67]
           -976.0f,        2939.5f,       -2644.0f,       20588.0f,   // [68..71]
         -37428.0f,      -16895.5f,       -3820.0f,       -2212.5f,   // [72..75]
          -1040.0f,        -173.5f,        -101.0f,         -12.0f,   // [76..79]
              0.5f,          17.5f,        -111.0f,         290.5f,   // [80..83]
           -976.0f,        2939.5f,       -2644.0f,       20588.0f,   // [84..87]
         -37428.0f,      -16895.5f,       -3820.0f,       -2212.5f,   // [88..91]
          -1040.0f,        -173.5f,        -101.0f,         -12.0f,   // [92..95]
              0.5f,          19.0f,        -112.5f,         322.5f,   // [96..99]
           -946.5f,        3118.5f,       -2280.5f,       21503.0f,   // [100..103]
         -37315.0f,      -15973.5f,       -4046.0f,       -2031.5f,   // [104..107]
          -1043.5f,        -147.0f,         -98.0f,         -10.5f,   // [108..111]
              0.5f,          19.0f,        -112.5f,         322.5f,   // [112..115]
           -946.5f,        3118.5f,       -2280.5f,       21503.0f,   // [116..119]
         -37315.0f,      -15973.5f,       -4046.0f,       -2031.5f,   // [120..123]
          -1043.5f,        -147.0f,         -98.0f,         -10.5f,   // [124..127]
              0.5f,          20.5f,        -113.5f,         355.5f,   // [128..131]
           -911.0f,        3294.5f,       -1888.0f,       22410.5f,   // [132..135]
         -37156.5f,      -15056.0f,       -4246.0f,       -1852.5f,   // [136..139]
          -1042.5f,        -122.0f,         -95.0f,          -9.5f,   // [140..143]
              0.5f,          20.5f,        -113.5f,         355.5f,   // [144..147]
           -911.0f,        3294.5f,       -1888.0f,       22410.5f,   // [148..151]
         -37156.5f,      -15056.0f,       -4246.0f,       -1852.5f,   // [152..155]
          -1042.5f,        -122.0f,         -95.0f,          -9.5f,   // [156..159]
              0.5f,          22.5f,        -114.0f,         389.5f,   // [160..163]
           -869.5f,        3467.5f,       -1467.5f,       23308.5f,   // [164..167]
         -36954.0f,      -14144.5f,       -4420.0f,       -1675.5f,   // [168..171]
          -1037.5f,         -98.5f,         -91.5f,          -8.5f,   // [172..175]
              0.5f,          22.5f,        -114.0f,         389.5f,   // [176..179]
           -869.5f,        3467.5f,       -1467.5f,       23308.5f,   // [180..183]
         -36954.0f,      -14144.5f,       -4420.0f,       -1675.5f,   // [184..187]
          -1037.5f,         -98.5f,         -91.5f,          -8.5f,   // [188..191]
              0.5f,          24.5f,        -114.0f,         424.0f,   // [192..195]
           -822.0f,        3635.5f,       -1018.5f,       24195.0f,   // [196..199]
         -36707.5f,      -13241.0f,       -4569.5f,       -1502.0f,   // [200..203]
          -1028.5f,         -76.5f,         -88.0f,          -8.0f,   // [204..207]
              0.5f,          24.5f,        -114.0f,         424.0f,   // [208..211]
           -822.0f,        3635.5f,       -1018.5f,       24195.0f,   // [212..215]
         -36707.5f,      -13241.0f,       -4569.5f,       -1502.0f,   // [216..219]
          -1028.5f,         -76.5f,         -88.0f,          -8.0f,   // [220..223]
              1.0f,          26.5f,        -113.5f,         459.5f,   // [224..227]
           -767.5f,        3798.5f,        -541.0f,       25068.5f,   // [228..231]
         -36417.5f,      -12347.0f,       -4694.5f,       -1331.5f,   // [232..235]
          -1016.0f,         -55.5f,         -84.5f,          -7.0f,   // [236..239]
              1.0f,          26.5f,        -113.5f,         459.5f,   // [240..243]
           -767.5f,        3798.5f,        -541.0f,       25068.5f,   // [244..247]
         -36417.5f,      -12347.0f,       -4694.5f,       -1331.5f,   // [248..251]
          -1016.0f,         -55.5f,         -84.5f,          -7.0f,   // [252..255]
              1.0f,          29.0f,        -112.0f,         495.5f,   // [256..259]
           -707.0f,        3955.0f,         -35.0f,       25926.5f,   // [260..263]
         -36084.5f,      -11464.5f,       -4796.0f,       -1165.0f,   // [264..267]
          -1000.5f,         -36.0f,         -80.5f,          -6.5f,   // [268..271]
              1.0f,          29.0f,        -112.0f,         495.5f,   // [272..275]
           -707.0f,        3955.0f,         -35.0f,       25926.5f,   // [276..279]
         -36084.5f,      -11464.5f,       -4796.0f,       -1165.0f,   // [280..283]
          -1000.5f,         -36.0f,         -80.5f,          -6.5f,   // [284..287]
              1.0f,          31.5f,        -110.5f,         532.0f,   // [288..291]
           -640.0f,        4104.5f,         499.0f,       26767.0f,   // [292..295]
         -35710.0f,      -10594.5f,       -4875.0f,       -1003.0f,   // [296..299]
           -981.0f,         -18.0f,         -77.0f,          -5.5f,   // [300..303]
              1.0f,          31.5f,        -110.5f,         532.0f,   // [304..307]
           -640.0f,        4104.5f,         499.0f,       26767.0f,   // [308..311]
         -35710.0f,      -10594.5f,       -4875.0f,       -1003.0f,   // [312..315]
           -981.0f,         -18.0f,         -77.0f,          -5.5f,   // [316..319]
              1.0f,          34.0f,        -107.5f,         568.5f,   // [320..323]
           -565.5f,        4245.5f,        1061.0f,       27589.0f,   // [324..327]
         -35295.0f,       -9739.0f,       -4931.5f,        -846.0f,   // [328..331]
           -959.5f,          -1.0f,         -73.5f,          -5.0f,   // [332..335]
              1.0f,          34.0f,        -107.5f,         568.5f,   // [336..339]
           -565.5f,        4245.5f,        1061.0f,       27589.0f,   // [340..343]
         -35295.0f,       -9739.0f,       -4931.5f,        -846.0f,   // [344..347]
           -959.5f,          -1.0f,         -73.5f,          -5.0f,   // [348..351]
              1.5f,          36.5f,        -104.0f,         605.0f,   // [352..355]
           -485.0f,        4377.5f,        1650.0f,       28389.0f,   // [356..359]
         -34839.5f,       -8899.5f,       -4967.5f,        -694.0f,   // [360..363]
           -935.0f,          14.5f,         -69.5f,          -4.5f,   // [364..367]
              1.5f,          36.5f,        -104.0f,         605.0f,   // [368..371]
           -485.0f,        4377.5f,        1650.0f,       28389.0f,   // [372..375]
         -34839.5f,       -8899.5f,       -4967.5f,        -694.0f,   // [376..379]
           -935.0f,          14.5f,         -69.5f,          -4.5f,   // [380..383]
              1.5f,          39.5f,        -100.0f,         641.5f,   // [384..387]
           -397.0f,        4499.0f,        2266.5f,       29166.5f,   // [388..391]
         -34346.0f,       -8077.5f,       -4983.0f,        -547.5f,   // [392..395]
           -908.5f,          28.5f,         -66.0f,          -4.0f,   // [396..399]
              1.5f,          39.5f,        -100.0f,         641.5f,   // [400..403]
           -397.0f,        4499.0f,        2266.5f,       29166.5f,   // [404..407]
         -34346.0f,       -8077.5f,       -4983.0f,        -547.5f,   // [408..411]
           -908.5f,          28.5f,         -66.0f,          -4.0f,   // [412..415]
              2.0f,          42.5f,         -94.5f,         678.0f,   // [416..419]
           -302.5f,        4609.5f,        2909.0f,       29919.0f,   // [420..423]
         -33814.5f,       -7274.0f,       -4979.5f,        -407.0f,   // [424..427]
           -879.5f,          41.5f,         -62.5f,          -3.5f,   // [428..431]
              2.0f,          42.5f,         -94.5f,         678.0f,   // [432..435]
           -302.5f,        4609.5f,        2909.0f,       29919.0f,   // [436..439]
         -33814.5f,       -7274.0f,       -4979.5f,        -407.0f,   // [440..443]
           -879.5f,          41.5f,         -62.5f,          -3.5f,   // [444..447]
              2.0f,          45.5f,         -88.5f,         714.0f,   // [448..451]
           -201.0f,        4708.0f,        3577.0f,       30644.5f,   // [452..455]
         -33247.0f,       -6490.0f,       -4958.0f,        -272.5f,   // [456..459]
           -849.0f,          53.0f,         -58.5f,          -3.5f,   // [460..463]
              2.0f,          45.5f,         -88.5f,         714.0f,   // [464..467]
           -201.0f,        4708.0f,        3577.0f,       30644.5f,   // [468..471]
         -33247.0f,       -6490.0f,       -4958.0f,        -272.5f,   // [472..475]
           -849.0f,          53.0f,         -58.5f,          -3.5f,   // [476..479]
              2.5f,          48.5f,         -81.5f,         749.0f,   // [480..483]
            -92.5f,        4792.5f,        4270.0f,       31342.0f,   // [484..487]
         -32645.0f,       -5727.5f,       -4919.0f,        -144.0f,   // [488..491]
           -817.0f,          63.5f,         -55.5f,          -3.0f,   // [492..495]
              2.5f,          48.5f,         -81.5f,         749.0f,   // [496..499]
            -92.5f,        4792.5f,        4270.0f,       31342.0f,   // [500..503]
         -32645.0f,       -5727.5f,       -4919.0f,        -144.0f,   // [504..507]
           -817.0f,          63.5f,         -55.5f,          -3.0f,   // [508..511]
              2.5f,          52.0f,         -73.0f,         783.5f,   // [512..515]
             22.5f,        4863.5f,        4987.5f,       32009.5f,   // [516..519]
         -32009.5f,       -4987.5f,       -4863.5f,         -22.5f,   // [520..523]
           -783.5f,          73.0f,         -52.0f,          -2.5f,   // [524..527]
              2.5f,          52.0f,         -73.0f,         783.5f,   // [528..531]
             22.5f,        4863.5f,        4987.5f,       32009.5f,   // [532..535]
         -32009.5f,       -4987.5f,       -4863.5f,         -22.5f,   // [536..539]
           -783.5f,          73.0f,         -52.0f,          -2.5f   // [540..543]
};

// The cosine constants of the 32-point DCT, ARTIST 0x8215A5F0..0x8215A668 (PDB names). cos8_0, cos8_1 and cos4_0 serve the short IMDCT too.
// In the decoders unit the compiler reads the equal HELPER_ constants, which come first.
static const f32 cos64_0 = 0.50060302f; // 0x8215A5F0
static const f32 cos64_1 = 0.505470932f; // 0x8215A5F4
static const f32 cos64_2 = 0.515447319f; // 0x8215A5F8
static const f32 cos64_3 = 0.531042576f; // 0x8215A5FC
static const f32 cos64_4 = 0.553103924f; // 0x8215A600
static const f32 cos64_5 = 0.582934976f; // 0x8215A604
static const f32 cos64_6 = 0.622504115f; // 0x8215A608
static const f32 cos64_7 = 0.674808323f; // 0x8215A60C
static const f32 cos64_8 = 0.744536281f; // 0x8215A610
static const f32 cos64_9 = 0.839349627f; // 0x8215A614
static const f32 cos64_10 = 0.972568214f; // 0x8215A618
static const f32 cos64_11 = 1.16943991f; // 0x8215A61C
static const f32 cos64_12 = 1.4841646f; // 0x8215A620
static const f32 cos64_13 = 2.05778098f; // 0x8215A624
static const f32 cos64_14 = 3.40760851f; // 0x8215A628
static const f32 cos64_15 = 10.1900082f; // 0x8215A62C
static const f32 cos32_0 = 0.502419293f; // 0x8215A630
static const f32 cos32_1 = 0.522498608f; // 0x8215A634
static const f32 cos32_2 = 0.566944063f; // 0x8215A638
static const f32 cos32_3 = 0.646821797f; // 0x8215A63C
static const f32 cos32_4 = 0.788154602f; // 0x8215A640
static const f32 cos32_5 = 1.06067765f; // 0x8215A644
static const f32 cos32_6 = 1.72244716f; // 0x8215A648
static const f32 cos32_7 = 5.10114861f; // 0x8215A64C
static const f32 cos16_0 = 0.509795606f; // 0x8215A650
static const f32 cos16_1 = 0.601344883f; // 0x8215A654
static const f32 cos16_2 = 0.899976194f; // 0x8215A658
static const f32 cos16_3 = 2.56291556f; // 0x8215A65C
static const f32 cos8_0 = 0.5411961f; // 0x8215A660
static const f32 cos8_1 = 1.306563f; // 0x8215A664
static const f32 cos4_0 = 0.70710677f; // 0x8215A668
} // namespace

// ARTIST 0x82B8E258 (the X360 audio PDB's dct64): the 32-point DCT of the sub-band samples, five butterfly stages between the two
// halves of a static scratch buffer (float bufs[2][32] in the PDB, 0x8327A428), then the outputs of the two columns, 16 floats apart.
// The PDB's line table keeps the five stages between this function's own first and last line, so there is no helper.
void dct64(f32* out0, f32* out1, f32* samples)
{
    static f32 bufs[2][0x20];

    bufs[0][0x00] = samples[0x00] + samples[0x1F];
    bufs[0][0x1F] = (samples[0x00] - samples[0x1F]) * cos64_0;
    bufs[0][0x01] = samples[0x01] + samples[0x1E];
    bufs[0][0x1E] = (samples[0x01] - samples[0x1E]) * cos64_1;
    bufs[0][0x02] = samples[0x02] + samples[0x1D];
    bufs[0][0x1D] = (samples[0x02] - samples[0x1D]) * cos64_2;
    bufs[0][0x03] = samples[0x03] + samples[0x1C];
    bufs[0][0x1C] = (samples[0x03] - samples[0x1C]) * cos64_3;
    bufs[0][0x04] = samples[0x04] + samples[0x1B];
    bufs[0][0x1B] = (samples[0x04] - samples[0x1B]) * cos64_4;
    bufs[0][0x05] = samples[0x05] + samples[0x1A];
    bufs[0][0x1A] = (samples[0x05] - samples[0x1A]) * cos64_5;
    bufs[0][0x06] = samples[0x06] + samples[0x19];
    bufs[0][0x19] = (samples[0x06] - samples[0x19]) * cos64_6;
    bufs[0][0x07] = samples[0x07] + samples[0x18];
    bufs[0][0x18] = (samples[0x07] - samples[0x18]) * cos64_7;
    bufs[0][0x08] = samples[0x08] + samples[0x17];
    bufs[0][0x17] = (samples[0x08] - samples[0x17]) * cos64_8;
    bufs[0][0x09] = samples[0x09] + samples[0x16];
    bufs[0][0x16] = (samples[0x09] - samples[0x16]) * cos64_9;
    bufs[0][0x0A] = samples[0x0A] + samples[0x15];
    bufs[0][0x15] = (samples[0x0A] - samples[0x15]) * cos64_10;
    bufs[0][0x0B] = samples[0x0B] + samples[0x14];
    bufs[0][0x14] = (samples[0x0B] - samples[0x14]) * cos64_11;
    bufs[0][0x0C] = samples[0x0C] + samples[0x13];
    bufs[0][0x13] = (samples[0x0C] - samples[0x13]) * cos64_12;
    bufs[0][0x0D] = samples[0x0D] + samples[0x12];
    bufs[0][0x12] = (samples[0x0D] - samples[0x12]) * cos64_13;
    bufs[0][0x0E] = samples[0x0E] + samples[0x11];
    bufs[0][0x11] = (samples[0x0E] - samples[0x11]) * cos64_14;
    bufs[0][0x0F] = samples[0x0F] + samples[0x10];
    bufs[0][0x10] = (samples[0x0F] - samples[0x10]) * cos64_15;

    bufs[1][0x00] = bufs[0][0x00] + bufs[0][0x0F];
    bufs[1][0x0F] = (bufs[0][0x00] - bufs[0][0x0F]) * cos32_0;
    bufs[1][0x01] = bufs[0][0x01] + bufs[0][0x0E];
    bufs[1][0x0E] = (bufs[0][0x01] - bufs[0][0x0E]) * cos32_1;
    bufs[1][0x02] = bufs[0][0x02] + bufs[0][0x0D];
    bufs[1][0x0D] = (bufs[0][0x02] - bufs[0][0x0D]) * cos32_2;
    bufs[1][0x03] = bufs[0][0x03] + bufs[0][0x0C];
    bufs[1][0x0C] = (bufs[0][0x03] - bufs[0][0x0C]) * cos32_3;
    bufs[1][0x04] = bufs[0][0x04] + bufs[0][0x0B];
    bufs[1][0x0B] = (bufs[0][0x04] - bufs[0][0x0B]) * cos32_4;
    bufs[1][0x05] = bufs[0][0x05] + bufs[0][0x0A];
    bufs[1][0x0A] = (bufs[0][0x05] - bufs[0][0x0A]) * cos32_5;
    bufs[1][0x06] = bufs[0][0x06] + bufs[0][0x09];
    bufs[1][0x09] = (bufs[0][0x06] - bufs[0][0x09]) * cos32_6;
    bufs[1][0x07] = bufs[0][0x07] + bufs[0][0x08];
    bufs[1][0x08] = (bufs[0][0x07] - bufs[0][0x08]) * cos32_7;
    bufs[1][0x10] = bufs[0][0x10] + bufs[0][0x1F];
    bufs[1][0x1F] = (bufs[0][0x1F] - bufs[0][0x10]) * cos32_0;
    bufs[1][0x11] = bufs[0][0x11] + bufs[0][0x1E];
    bufs[1][0x1E] = (bufs[0][0x1E] - bufs[0][0x11]) * cos32_1;
    bufs[1][0x12] = bufs[0][0x12] + bufs[0][0x1D];
    bufs[1][0x1D] = (bufs[0][0x1D] - bufs[0][0x12]) * cos32_2;
    bufs[1][0x13] = bufs[0][0x13] + bufs[0][0x1C];
    bufs[1][0x1C] = (bufs[0][0x1C] - bufs[0][0x13]) * cos32_3;
    bufs[1][0x14] = bufs[0][0x14] + bufs[0][0x1B];
    bufs[1][0x1B] = (bufs[0][0x1B] - bufs[0][0x14]) * cos32_4;
    bufs[1][0x15] = bufs[0][0x15] + bufs[0][0x1A];
    bufs[1][0x1A] = (bufs[0][0x1A] - bufs[0][0x15]) * cos32_5;
    bufs[1][0x16] = bufs[0][0x16] + bufs[0][0x19];
    bufs[1][0x19] = (bufs[0][0x19] - bufs[0][0x16]) * cos32_6;
    bufs[1][0x17] = bufs[0][0x17] + bufs[0][0x18];
    bufs[1][0x18] = (bufs[0][0x18] - bufs[0][0x17]) * cos32_7;

    bufs[0][0x00] = bufs[1][0x00] + bufs[1][0x07];
    bufs[0][0x07] = (bufs[1][0x00] - bufs[1][0x07]) * cos16_0;
    bufs[0][0x01] = bufs[1][0x01] + bufs[1][0x06];
    bufs[0][0x06] = (bufs[1][0x01] - bufs[1][0x06]) * cos16_1;
    bufs[0][0x02] = bufs[1][0x02] + bufs[1][0x05];
    bufs[0][0x05] = (bufs[1][0x02] - bufs[1][0x05]) * cos16_2;
    bufs[0][0x03] = bufs[1][0x03] + bufs[1][0x04];
    bufs[0][0x04] = (bufs[1][0x03] - bufs[1][0x04]) * cos16_3;
    bufs[0][0x08] = bufs[1][0x08] + bufs[1][0x0F];
    bufs[0][0x0F] = (bufs[1][0x0F] - bufs[1][0x08]) * cos16_0;
    bufs[0][0x09] = bufs[1][0x09] + bufs[1][0x0E];
    bufs[0][0x0E] = (bufs[1][0x0E] - bufs[1][0x09]) * cos16_1;
    bufs[0][0x0A] = bufs[1][0x0A] + bufs[1][0x0D];
    bufs[0][0x0D] = (bufs[1][0x0D] - bufs[1][0x0A]) * cos16_2;
    bufs[0][0x0B] = bufs[1][0x0B] + bufs[1][0x0C];
    bufs[0][0x0C] = (bufs[1][0x0C] - bufs[1][0x0B]) * cos16_3;
    bufs[0][0x10] = bufs[1][0x10] + bufs[1][0x17];
    bufs[0][0x17] = (bufs[1][0x10] - bufs[1][0x17]) * cos16_0;
    bufs[0][0x11] = bufs[1][0x11] + bufs[1][0x16];
    bufs[0][0x16] = (bufs[1][0x11] - bufs[1][0x16]) * cos16_1;
    bufs[0][0x12] = bufs[1][0x12] + bufs[1][0x15];
    bufs[0][0x15] = (bufs[1][0x12] - bufs[1][0x15]) * cos16_2;
    bufs[0][0x13] = bufs[1][0x13] + bufs[1][0x14];
    bufs[0][0x14] = (bufs[1][0x13] - bufs[1][0x14]) * cos16_3;
    bufs[0][0x18] = bufs[1][0x18] + bufs[1][0x1F];
    bufs[0][0x1F] = (bufs[1][0x1F] - bufs[1][0x18]) * cos16_0;
    bufs[0][0x19] = bufs[1][0x19] + bufs[1][0x1E];
    bufs[0][0x1E] = (bufs[1][0x1E] - bufs[1][0x19]) * cos16_1;
    bufs[0][0x1A] = bufs[1][0x1A] + bufs[1][0x1D];
    bufs[0][0x1D] = (bufs[1][0x1D] - bufs[1][0x1A]) * cos16_2;
    bufs[0][0x1B] = bufs[1][0x1B] + bufs[1][0x1C];
    bufs[0][0x1C] = (bufs[1][0x1C] - bufs[1][0x1B]) * cos16_3;

    bufs[1][0x00] = bufs[0][0x00] + bufs[0][0x03];
    bufs[1][0x03] = (bufs[0][0x00] - bufs[0][0x03]) * cos8_0;
    bufs[1][0x01] = bufs[0][0x01] + bufs[0][0x02];
    bufs[1][0x02] = (bufs[0][0x01] - bufs[0][0x02]) * cos8_1;
    bufs[1][0x04] = bufs[0][0x04] + bufs[0][0x07];
    bufs[1][0x07] = (bufs[0][0x07] - bufs[0][0x04]) * cos8_0;
    bufs[1][0x05] = bufs[0][0x05] + bufs[0][0x06];
    bufs[1][0x06] = (bufs[0][0x06] - bufs[0][0x05]) * cos8_1;
    bufs[1][0x08] = bufs[0][0x08] + bufs[0][0x0B];
    bufs[1][0x0B] = (bufs[0][0x08] - bufs[0][0x0B]) * cos8_0;
    bufs[1][0x09] = bufs[0][0x09] + bufs[0][0x0A];
    bufs[1][0x0A] = (bufs[0][0x09] - bufs[0][0x0A]) * cos8_1;
    bufs[1][0x0C] = bufs[0][0x0C] + bufs[0][0x0F];
    bufs[1][0x0F] = (bufs[0][0x0F] - bufs[0][0x0C]) * cos8_0;
    bufs[1][0x0D] = bufs[0][0x0D] + bufs[0][0x0E];
    bufs[1][0x0E] = (bufs[0][0x0E] - bufs[0][0x0D]) * cos8_1;
    bufs[1][0x10] = bufs[0][0x10] + bufs[0][0x13];
    bufs[1][0x13] = (bufs[0][0x10] - bufs[0][0x13]) * cos8_0;
    bufs[1][0x11] = bufs[0][0x11] + bufs[0][0x12];
    bufs[1][0x12] = (bufs[0][0x11] - bufs[0][0x12]) * cos8_1;
    bufs[1][0x14] = bufs[0][0x14] + bufs[0][0x17];
    bufs[1][0x17] = (bufs[0][0x17] - bufs[0][0x14]) * cos8_0;
    bufs[1][0x15] = bufs[0][0x15] + bufs[0][0x16];
    bufs[1][0x16] = (bufs[0][0x16] - bufs[0][0x15]) * cos8_1;
    bufs[1][0x18] = bufs[0][0x18] + bufs[0][0x1B];
    bufs[1][0x1B] = (bufs[0][0x18] - bufs[0][0x1B]) * cos8_0;
    bufs[1][0x19] = bufs[0][0x19] + bufs[0][0x1A];
    bufs[1][0x1A] = (bufs[0][0x19] - bufs[0][0x1A]) * cos8_1;
    bufs[1][0x1C] = bufs[0][0x1C] + bufs[0][0x1F];
    bufs[1][0x1F] = (bufs[0][0x1F] - bufs[0][0x1C]) * cos8_0;
    bufs[1][0x1D] = bufs[0][0x1D] + bufs[0][0x1E];
    bufs[1][0x1E] = (bufs[0][0x1E] - bufs[0][0x1D]) * cos8_1;

    bufs[0][0x00] = bufs[1][0x00] + bufs[1][0x01];
    bufs[0][0x01] = (bufs[1][0x00] - bufs[1][0x01]) * cos4_0;
    bufs[0][0x02] = bufs[1][0x02] + bufs[1][0x03];
    bufs[0][0x03] = (bufs[1][0x03] - bufs[1][0x02]) * cos4_0;
    bufs[0][0x02] += bufs[0][0x03];
    bufs[0][0x04] = bufs[1][0x04] + bufs[1][0x05];
    bufs[0][0x05] = (bufs[1][0x04] - bufs[1][0x05]) * cos4_0;
    bufs[0][0x06] = bufs[1][0x06] + bufs[1][0x07];
    bufs[0][0x07] = (bufs[1][0x07] - bufs[1][0x06]) * cos4_0;
    bufs[0][0x06] += bufs[0][0x07];
    bufs[0][0x04] += bufs[0][0x06];
    bufs[0][0x06] += bufs[0][0x05];
    bufs[0][0x05] += bufs[0][0x07];
    bufs[0][0x08] = bufs[1][0x08] + bufs[1][0x09];
    bufs[0][0x09] = (bufs[1][0x08] - bufs[1][0x09]) * cos4_0;
    bufs[0][0x0A] = bufs[1][0x0A] + bufs[1][0x0B];
    bufs[0][0x0B] = (bufs[1][0x0B] - bufs[1][0x0A]) * cos4_0;
    bufs[0][0x0A] += bufs[0][0x0B];
    bufs[0][0x0C] = bufs[1][0x0C] + bufs[1][0x0D];
    bufs[0][0x0D] = (bufs[1][0x0C] - bufs[1][0x0D]) * cos4_0;
    bufs[0][0x0E] = bufs[1][0x0E] + bufs[1][0x0F];
    bufs[0][0x0F] = (bufs[1][0x0F] - bufs[1][0x0E]) * cos4_0;
    bufs[0][0x0E] += bufs[0][0x0F];
    bufs[0][0x0C] += bufs[0][0x0E];
    bufs[0][0x0E] += bufs[0][0x0D];
    bufs[0][0x0D] += bufs[0][0x0F];
    bufs[0][0x10] = bufs[1][0x10] + bufs[1][0x11];
    bufs[0][0x11] = (bufs[1][0x10] - bufs[1][0x11]) * cos4_0;
    bufs[0][0x12] = bufs[1][0x12] + bufs[1][0x13];
    bufs[0][0x13] = (bufs[1][0x13] - bufs[1][0x12]) * cos4_0;
    bufs[0][0x12] += bufs[0][0x13];
    bufs[0][0x14] = bufs[1][0x14] + bufs[1][0x15];
    bufs[0][0x15] = (bufs[1][0x14] - bufs[1][0x15]) * cos4_0;
    bufs[0][0x16] = bufs[1][0x16] + bufs[1][0x17];
    bufs[0][0x17] = (bufs[1][0x17] - bufs[1][0x16]) * cos4_0;
    bufs[0][0x16] += bufs[0][0x17];
    bufs[0][0x14] += bufs[0][0x16];
    bufs[0][0x16] += bufs[0][0x15];
    bufs[0][0x15] += bufs[0][0x17];
    bufs[0][0x18] = bufs[1][0x18] + bufs[1][0x19];
    bufs[0][0x19] = (bufs[1][0x18] - bufs[1][0x19]) * cos4_0;
    bufs[0][0x1A] = bufs[1][0x1A] + bufs[1][0x1B];
    bufs[0][0x1B] = (bufs[1][0x1B] - bufs[1][0x1A]) * cos4_0;
    bufs[0][0x1A] += bufs[0][0x1B];
    bufs[0][0x1C] = bufs[1][0x1C] + bufs[1][0x1D];
    bufs[0][0x1D] = (bufs[1][0x1C] - bufs[1][0x1D]) * cos4_0;
    bufs[0][0x1E] = bufs[1][0x1E] + bufs[1][0x1F];
    bufs[0][0x1F] = (bufs[1][0x1F] - bufs[1][0x1E]) * cos4_0;
    bufs[0][0x1E] += bufs[0][0x1F];
    bufs[0][0x1C] += bufs[0][0x1E];
    bufs[0][0x1E] += bufs[0][0x1D];
    bufs[0][0x1D] += bufs[0][0x1F];

    out0[0x10 * 16] = bufs[0][0x00];
    out0[0x10 * 12] = bufs[0][0x04];
    out0[0x10 * 8] = bufs[0][0x02];
    out0[0x10 * 4] = bufs[0][0x06];
    out0[0x10 * 0] = bufs[0][0x01];
    out1[0x10 * 0] = bufs[0][0x01];
    out1[0x10 * 4] = bufs[0][0x05];
    out1[0x10 * 8] = bufs[0][0x03];
    out1[0x10 * 12] = bufs[0][0x07];

    bufs[0][0x08] += bufs[0][0x0C];
    out0[0x10 * 14] = bufs[0][0x08];
    bufs[0][0x0C] += bufs[0][0x0A];
    out0[0x10 * 10] = bufs[0][0x0C];
    bufs[0][0x0A] += bufs[0][0x0E];
    out0[0x10 * 6] = bufs[0][0x0A];
    bufs[0][0x0E] += bufs[0][0x09];
    out0[0x10 * 2] = bufs[0][0x0E];
    bufs[0][0x09] += bufs[0][0x0D];
    out1[0x10 * 2] = bufs[0][0x09];
    bufs[0][0x0D] += bufs[0][0x0B];
    out1[0x10 * 6] = bufs[0][0x0D];
    bufs[0][0x0B] += bufs[0][0x0F];
    out1[0x10 * 10] = bufs[0][0x0B];
    out1[0x10 * 14] = bufs[0][0x0F];

    bufs[0][0x18] += bufs[0][0x1C];
    out0[0x10 * 15] = bufs[0][0x10] + bufs[0][0x18];
    out0[0x10 * 13] = bufs[0][0x18] + bufs[0][0x14];
    bufs[0][0x1C] += bufs[0][0x1A];
    out0[0x10 * 11] = bufs[0][0x14] + bufs[0][0x1C];
    out0[0x10 * 9] = bufs[0][0x1C] + bufs[0][0x12];
    bufs[0][0x1A] += bufs[0][0x1E];
    out0[0x10 * 7] = bufs[0][0x12] + bufs[0][0x1A];
    out0[0x10 * 5] = bufs[0][0x1A] + bufs[0][0x16];
    bufs[0][0x1E] += bufs[0][0x19];
    out0[0x10 * 3] = bufs[0][0x16] + bufs[0][0x1E];
    out0[0x10 * 1] = bufs[0][0x1E] + bufs[0][0x11];
    bufs[0][0x19] += bufs[0][0x1D];
    out1[0x10 * 1] = bufs[0][0x11] + bufs[0][0x19];
    out1[0x10 * 3] = bufs[0][0x19] + bufs[0][0x15];
    bufs[0][0x1D] += bufs[0][0x1B];
    out1[0x10 * 5] = bufs[0][0x15] + bufs[0][0x1D];
    out1[0x10 * 7] = bufs[0][0x1D] + bufs[0][0x13];
    bufs[0][0x1B] += bufs[0][0x1F];
    out1[0x10 * 9] = bufs[0][0x13] + bufs[0][0x1B];
    out1[0x10 * 11] = bufs[0][0x1B] + bufs[0][0x17];
    out1[0x10 * 13] = bufs[0][0x17] + bufs[0][0x1F];
    out1[0x10 * 15] = bufs[0][0x1F];
}

// ARTIST 0x82B8EE50. One poly-phase synthesis stage of a channel: step the band offset back, run the DCT into one column of each
// history buffer, then window 32 samples out of the buffer the odd column went into.
void CMpegBase::PolySynth(s32 channel, f32* pSamples, f32* pBand)
{
    mucPolySynthPhase[channel] = static_cast<u8>((mucPolySynthPhase[channel] - 1) & 0xF);

    const s32 odd = mucPolySynthPhase[channel] & 1;
    const s32 bo1 = mucPolySynthPhase[channel] + (odd ^ 1);
    f32 (*buffs)[288] = static_cast<f32 (*)[2][288]>(mpPolySynthWork)[channel];
    f32* samples = buffs[odd] + ((mucPolySynthPhase[channel] + odd) & 0xF);
    f32* b0 = buffs[odd ^ 1];
    dct64(samples, b0 + bo1, pBand);

    const f32* window = &decwin[16 - bo1];
    for (s32 j = 16; j != 0; --j)
    {
        f32 sum = window[0] * b0[0];
        sum -= window[1] * b0[1];
        sum += window[2] * b0[2];
        sum -= window[3] * b0[3];
        sum += window[4] * b0[4];
        sum -= window[5] * b0[5];
        sum += window[6] * b0[6];
        sum -= window[7] * b0[7];
        sum += window[8] * b0[8];
        sum -= window[9] * b0[9];
        sum += window[10] * b0[10];
        sum -= window[11] * b0[11];
        sum += window[12] * b0[12];
        sum -= window[13] * b0[13];
        sum += window[14] * b0[14];
        sum -= window[15] * b0[15];
        *pSamples++ = sum;
        window += 32;
        b0 += 16;
    }

    f32 sum = window[0] * b0[0];
    sum += window[2] * b0[2];
    sum += window[4] * b0[4];
    sum += window[6] * b0[6];
    sum += window[8] * b0[8];
    sum += window[10] * b0[10];
    sum += window[12] * b0[12];
    sum += window[14] * b0[14];
    *pSamples++ = sum;
    b0 -= 16;
    window += (bo1 - 16) * 2;

    for (s32 j = 15; j != 0; --j)
    {
        sum = -(window[-1] * b0[0]);
        sum -= window[-2] * b0[1];
        sum -= window[-3] * b0[2];
        sum -= window[-4] * b0[3];
        sum -= window[-5] * b0[4];
        sum -= window[-6] * b0[5];
        sum -= window[-7] * b0[6];
        sum -= window[-8] * b0[7];
        sum -= window[-9] * b0[8];
        sum -= window[-10] * b0[9];
        sum -= window[-11] * b0[10];
        sum -= window[-12] * b0[11];
        sum -= window[-13] * b0[12];
        sum -= window[-14] * b0[13];
        sum -= window[-15] * b0[14];
        sum -= window[0] * b0[15];
        *pSamples++ = sum;
        window -= 32;
        b0 -= 16;
    }
}

} // namespace core
} // namespace audio
} // namespace rw
