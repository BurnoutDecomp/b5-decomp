// ============================================================================
// SDKs/EATech/include/snd/CMpegBase.cpp
//
// Out-of-line bodies for the Snd MPEG-audio decoder base declared in CMpegBase.h.
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for
// every offset, width and side-effect. No DecFIGS DWARF exists for this TU.
//
//   ~CMpegBase       @0x82B7E688  (scalar deleting destructor)
//   ProcessHeader    @0x82B74A28
//   OpenLayer        @0x82B74C98
//   Open             @0x82B7E6F0
//   GetHeader        @0x82B74C18
//   OpenSynth        @0x82B749C0
//   Seek             @0x82B749A0
//   PolySynth        @0x82B771D8
//   Close            @0x82B74CF0 (vtable slot +0x0C)
//
// The `twllei` / `twlgei` in the ProcessHeader asm are the compiler's divide-by-
// zero / overflow trap instrumentation around `divw`, not source-level calls, so
// they are dropped.
// ============================================================================

#include "SDKs/EATech/include/snd/CMpegBase.h"
#include "SDKs/EATech/include/snd/sndmix.h"

#include <cstring> // std::memset (the X360 XMemSet)

namespace Snd
{

// ARTIST 0x83277C9C. The startup initializer at 0x82C73B80 stores zero.
int MPEGuse_MMX = 0;

// ARTIST 0x8214B6A8.
const u16 CMpegBase::sSampleRateTable[10] =
{
    44100, 48000, 32000, 22050, 24000, 16000, 11025, 12000, 8000, 0
};

// ----------------------------------------------------------------------------
// ~CMpegBase @0x82B7E688
// Close the stream if one is open. The vtable reinstall and the conditional
// operator-delete of the "scalar deleting destructor" thunk are compiler-emitted;
// the Close() call here dispatches statically to CMpegBase::Close (a virtual call
// in a destructor resolves to the current class), matching the direct X360 call.
// ----------------------------------------------------------------------------
CMpegBase::~CMpegBase()
{
    if (mucIsOpen)
        Close();
}

// ----------------------------------------------------------------------------
// GetHeader @0x82B74C18
// Fetch the next 32-bit frame header -- big-endian from the byte cursor when it is
// set, otherwise the pre-stored muHeaderWord -- and process it (virtual dispatch).
// Returns 0 on a valid header, -1 on a malformed one.
// ----------------------------------------------------------------------------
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

    return (ProcessHeader(luHeader) == -1) ? -1 : 0;
}

// ----------------------------------------------------------------------------
// ProcessHeader @0x82B74A28 (virtual)
// Decode a 32-bit MPEG sync word into the header fields, then derive the sample
// rate, bitrate and frame size. Returns 0 on a valid header, -1 when the 11-bit
// frame sync is absent or the bitrate index is "free format" (0). `mucLayerValue`
// holds 4 - the layer id, so 1 => Layer I .. 3 => Layer III.
// ----------------------------------------------------------------------------
s32 CMpegBase::ProcessHeader(u32 hdr)
{
    // ARTIST 0x8214B5E8
    static const s16 tabsel_123[2][3][16] =
    {
        { { 0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0 },
          { 0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0 },
          { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 } },
        { { 0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0 },
          { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 },
          { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 } },
    };

    if ((hdr & 0xFFE00000) != 0xFFE00000)
        return -1;

    mucLayerValue = static_cast<u8>(4 - ((hdr >> 17) & 3));
    mucVersionLowBit = static_cast<u8>((hdr >> 19) & 1);
    mucProtectionBit = static_cast<u8>((hdr >> 16) & 1);
    mucBitRateIndex = static_cast<u8>((hdr >> 12) & 0xF);
    mucPaddingBit = static_cast<u8>((hdr >> 9) & 1);
    mucMode = static_cast<u8>((hdr >> 6) & 3);
    mucModeExtension = static_cast<u8>((hdr >> 4) & 3);
    mucCopyright = static_cast<u8>((hdr >> 3) & 1);
    mucOriginal = static_cast<u8>((hdr >> 2) & 1);

    if (hdr & (1 << 20))
    {
        mucIsLsf = mucVersionLowBit ? 0 : 1;
        mucIsMpeg25 = 0;
    }
    else
    {
        mucIsLsf = 1;
        mucIsMpeg25 = 1;
    }

    const s32 sampleRateBits = (hdr >> 10) & 3; // read before the test (ARTIST 0x82B74AC4)
    if (mucIsMpeg25)
    {
        mucSampleRateIndex = static_cast<u8>(6 + sampleRateBits);
        sfreq = static_cast<u8>(6 + sampleRateBits);
    }
    else
    {
        mucSampleRateIndex = static_cast<u8>(sampleRateBits + mucIsLsf * 3);
        sfreq = static_cast<u8>(sampleRateBits + (mucIsLsf ? 3 : 0));
    }

    mucChannelCount = mucMode == 3 ? 1 : 2;
    muSampleRate = muSampleRateCopy = sSampleRateTable[mucSampleRateIndex];

    // A "free format" stream (bit rate index 0) is not supported.
    if (!mucBitRateIndex)
        return -1;

    miBitRate = tabsel_123[mucIsLsf][mucLayerValue - 1][mucBitRateIndex];
    if (mucLayerValue == 1)
    {
        miFrameSize = (miBitRate * 12000 / static_cast<s32>(muSampleRate) + mucPaddingBit) * 4 - 4;
    }
    else
    {
        miFrameSize = miBitRate * 144000 / static_cast<s32>(muSampleRate);
        if (mucLayerValue == 3 && mucIsLsf)
            miFrameSize >>= 1;
        if (mucPaddingBit)
            ++miFrameSize;
        miFrameSize -= 4;
    }
    return 0;
}

// ----------------------------------------------------------------------------
// OpenLayer @0x82B74C98 (virtual)
// Size the per-frame PCM output buffer from the layer id and channel count and
// prime the two poly-synth phase counters. Layer I => 768 bytes/channel; Layer
// II / III => 2304 bytes/channel, halved for Layer III LSF. Always returns 0.
// ----------------------------------------------------------------------------
s32 CMpegBase::OpenLayer()
{
    if (mucLayerValue == 1)
    {
        miDecodeSize = 768 * mucChannelCount;
    }
    else
    {
        miDecodeSize = 2304 * mucChannelCount;
        if (mucLayerValue == 3 && mucIsLsf)
            miDecodeSize = (2304 * mucChannelCount) >> 1;
    }

    mBandOffset[0] = 1;
    mBandOffset[1] = 1;
    return 0;
}

// ----------------------------------------------------------------------------
// OpenSynth @0x82B749C0
// Allocate the poly-phase synthesis history block (2304 bytes per channel) through
// the shared Snd allocator hook, store it at mpPolySynthHistoryF and zero it. When
// the MMX flag is set the whole thing is skipped.
// ----------------------------------------------------------------------------
void CMpegBase::OpenSynth()
{
    if (!MPEGuse_MMX)
    {
        // CODANew returns raw memory; the PDB declares the history as float (*)[2][288], one element per channel.
        mpPolySynthHistoryF = static_cast<f32 (*)[2][288]>(CODANew(sizeof(f32[2][288]) * mucChannelCount));
        std::memset(mpPolySynthHistoryF, 0, sizeof(f32[2][288]) * mucChannelCount);
    }
}

// ----------------------------------------------------------------------------
// Open @0x82B7E6F0
// Open a byte stream. If one is already open, Close it first (virtual). Latch the
// stream pointer, read+process the first header, allocate the synth history, size
// the output (virtual OpenLayer) and reset the bit reader. Returns 0 on success,
// -1 on a null stream or a malformed first header.
// ----------------------------------------------------------------------------
s32 CMpegBase::Open(void* mybuf, s32)
{
    if (mucIsOpen)
        Close();

    mpBitPointer = static_cast<u8*>(mybuf);
    mpStreamStart = static_cast<u8*>(mybuf);
    mucIsOpen = 1;

    if (!mybuf)
        return -1;
    if (GetHeader() != 0)
        return -1;

    OpenSynth();
    OpenLayer();

    mpFrameStart = mpBitPointer;
    muBitBuffer = 0;
    miBitsAvailable = 0;
    return 0;
}

// ----------------------------------------------------------------------------
// Seek @0x82B749A0
// Reposition the bit reader onto `apPos` (cursor + both saved copies) and clear
// the bit accumulator. Returns `this`.
// ----------------------------------------------------------------------------
CMpegBase* CMpegBase::Seek(u8* apPos)
{
    mpBitPointer = apPos;
    mpStreamStart = apPos;
    mpFrameStart = apPos;
    muBitBuffer = 0;
    miBitsAvailable = 0;
    return this;
}

} // namespace Snd

namespace Snd
{

namespace
{
// -------------------------------------------------------------------------------------
// Poly-phase synthesis window -- unk_8214B6C0 in BURNOUT_X360_ARTIST.XEX (544 f32 =
// 0x880 bytes; the next rodata object, the DCT row flt_8214BF40, starts at +544).
// ISO 11172-3 Annex B Table B.3 D[] x 32768, sign-folded for the alternating-sign
// windowing loops -- NOT the textbook fractional D[], which is why it must never be
// filled in from the standard. Byte-identical second copy at unk_82159D70 (the
// rw::audio::core twin; compared dword-for-dword in the image). Only consumer:
// Snd::CMpegBase::PolySynth. Index 0 is never read at runtime (the window pointer is
// decwin + 16 - odd column, and the odd column is >= 1).
// -------------------------------------------------------------------------------------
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

} // namespace

// ARTIST 0x82B765E0 (the X360 audio PDB's dct64): the 32-point DCT of the sub-band samples, five butterfly stages between the two
// halves of a static scratch buffer (float bufs[2][32] in the PDB, 0x83277CC0), then the outputs of the two columns, 16 floats apart.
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

// ----------------------------------------------------------------------------
// PolySynth @0x82B771D8. One poly-phase synthesis stage of a channel: step the band offset back, run the 32-point DCT into
// one column of each of the two history buffers, then window 32 samples out of the buffer the odd column went into. The
// second half of the output walks the window backwards; its last tap reads window[0] (0x82B773D4), as in the console code.
// ----------------------------------------------------------------------------
void CMpegBase::PolySynth(s32 channel, f32* pSamples, f32* pBand)
{
    mBandOffset[channel] = static_cast<u8>((mBandOffset[channel] - 1) & 0xF);

    const s32 odd = mBandOffset[channel] & 1;
    const s32 bo1 = mBandOffset[channel] + (odd ^ 1);
    f32 (*buffs)[288] = mpPolySynthHistoryF[channel];
    f32* samples = buffs[odd] + ((mBandOffset[channel] + odd) & 0xF);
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

// ----------------------------------------------------------------------------
// Close @0x82B74CF0 (virtual, X360 vtable slot +0x0C)
//
// Release the poly-synth history through the paired Snd free hook and mark the stream
// shut. Always returns 0. Full disassembly (dumped this wave -- the address is absent
// from .ida-exports):
//
//   mflr r12; stw r12, var_8(r1); stwu r1, back_chain(r1)
//   mr     r11, r3
//   lbz    r10, 0x47(r11)              ; mucIsOpen
//   cmplwi r10, 0
//   beq    loc_82B74D2C
//   li     r9, 0
//   lwz    r3, 0x50(r11)               ; mpPolySynthHistory -> free arg
//   lis    r10, dword_83277834@ha
//   stw    r9, 0x4C(r11)               ; muHeaderWord = 0
//   stb    r9, 0x47(r11)               ; mucIsOpen = 0
//   lwz    r11, dword_83277834@l(r10)  ; the Snd free hook
//   mtctr  r11; bctrl                  ; free(history)
//   loc_82B74D2C: li r3, 0 ; ...       ; return 0
//
// MEASURED and deliberately preserved: the history pointer is loaded into the call
// argument BEFORE the two stores, and mpPolySynthHistory is NOT nulled afterwards --
// the member is left dangling. Only mucIsOpen (which OpenSynth/Open gate on) is
// cleared, so a re-Open reallocates and overwrites it.
// ----------------------------------------------------------------------------
s32 CMpegBase::Close()
{
    if (mucIsOpen)
    {
        void* const lpHistory = mpPolySynthHistoryF;
        muHeaderWord = 0;
        mucIsOpen = 0;
        CODADelete(lpHistory);
    }

    return 0;
}

} // namespace Snd
