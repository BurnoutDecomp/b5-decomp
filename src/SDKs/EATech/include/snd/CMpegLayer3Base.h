#ifndef SDKS_EATECH_SND_CMPEGLAYER3BASE_H
#define SDKS_EATECH_SND_CMPEGLAYER3BASE_H

#include "types.hpp"
#include "SDKs/EATech/include/snd/CMpegBase.h"

// ============================================================================
// SDKs/EATech/include/snd/CMpegLayer3Base.h
//
// EATech "Snd" MPEG Layer III decode stages. CMpegLayer3Base sits between the
// frame/bitstream base Snd::CMpegBase and the concrete Snd::CEALayer3 decoder:
// it owns the per-granule side information and scale factors that CEALayer3's
// bitstream readers fill in, and the spectral stages CEALayer3::DecodeMono /
// DecodeStereo run on each granule after the Huffman decode:
//
//   Dequantize -> Stereo (stereo streams) -> Reorder -> AntiAlias -> Hybrid
//
// Bodies and the dumped rodata live in CMpegLayer3Base.cpp.
//
// LAYOUT AND NAMES. The X360 audio PDB declares Snd::CMpegLayer3Base (sizeof 0x1B8, base
// Snd::CMpegBase, 0x54 bytes) with the members and static tables below, and the function
// names and parameter names used in CMpegLayer3Base.cpp; ARTIST's reads agree with every
// offset (Dequantize 0x82B77608, Stereo 0x82B778D0, Reorder 0x82B78270, Hybrid 0x82B79288).
// The PDB is a different build of the library: its code sizes differ from ARTIST's, and
// where the two disagree on a signature (Reorder, Stereo) ARTIST's assembly decides. The
// same classes' twin in rw::audio::core (rw/audio/core/CMpegLayer3Base.h) holds the same
// stages on another layout (ARTIST 0x82B8C278..0x82B8DFB0).
//
// VTABLE. The class's own vtable has the same six slots as CMpegBase (dumped from
// the image): only the scalar deleting destructor is replaced; ProcessHeader,
// Open, Close, Seek and OpenLayer are inherited. CEALayer3 appends its Decode slot.
// ============================================================================

namespace Snd
{

// Layer III granule side information (PDB Snd::GranuleInfo, sizeof 0x18).
struct GranuleInfo
{
    u16 part2And3Length;       // +0x00
    u16 bigValues;             // +0x02
    u16 scaleFacCompress;      // +0x04  bit 0 = LSF intensity-stereo table select
    u8  globalGain;            // +0x06
    u8  windowSwitchingFlag;   // +0x07
    u8  blockType;             // +0x08  2 = short blocks
    u8  mixedBlockFlag;        // +0x09
    u8  region0Count;          // +0x0A
    u8  region1Count;          // +0x0B
    u8  tableSelect[3];        // +0x0C
    u8  count1TableSelect;     // +0x0F
    u8  subBlockGain[3];       // +0x10
    u8  preFlag;               // +0x13  adds the pre-emphasis table
    u32 scaleFacScale;         // +0x14  0 or 1, used as a shift
};

// Scale factors of one channel (PDB Snd::Layer3ScaleFactors, sizeof 0x7C): 23 long-block
// factors followed by three windows of 13 short-block factors.
struct Layer3ScaleFactors
{
    s16 longBlock[23];         // +0x00
    s16 shortBlock[3][13];     // +0x2E
};

// The scale-factor-band table row (PDB Snd::SBI, sizeof 0x3C): 23 long-block boundaries
// (lines) and 14 short-block boundaries (lines per window).
struct SBI
{
    s16 l[23];                 // +0x00
    u8  s[14];                 // +0x2E
};

// One big-values Huffman tree (PDB sizeof 4) and one count1 code table (PDB sizeof 8).
struct HuffTable
{
    const s16 *pEntries;
};

struct HuffEntry
{
    u8 value;
    u8 length;
};

struct HuffCountTable
{
    const HuffEntry *pEntries;
    u16 maxCodeBits;
    u16 maxCodeShifter;
};

// The alias-reduction butterfly coefficients (PDB Snd::AntiAliasCoefficients, sizeof 0x40).
struct AntiAliasCoefficients
{
    f32 cs[8];
    f32 ca[8];
};

// The side-information scratch block the bitstream readers fill (PDB Snd::Layer3Temp, sizeof 12).
struct Layer3Temp;

class CMpegLayer3Base : public CMpegBase
{
public:
    CMpegLayer3Base()
    {
        mpPrevBlockX4 = 0;
    }

    // Free mpPrevBlockX4 through the Snd free hook when it was allocated; the base
    // destructor then closes an open stream.
    virtual ~CMpegLayer3Base();

    // Apply the scale-factor gains (2^(-0.5 * (1 + scalefac_scale) * sf), with the
    // pre-emphasis and sub-block gains) band by band to the dequantised spectrum.
    void Dequantize(u32 ch, u32 gr, f32 *samples);

    // Joint-stereo processing of both channels of granule gr in place
    // (samples = left[576] followed by right[576]): intensity stereo (MPEG-1
    // tangent ratios or the LSF k-values) and/or mid-side.
    void Stereo(s32 gr, f32 (*samples)[32][18]);

    // Reorder short-block lines from window-major to the frequency-interleaved
    // order the IMDCT reads (only for short and mixed blocks).
    void Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples);

    // Alias-reduction butterflies across the sub-band boundaries.
    void AntiAlias(u32 ch, u32 gr, f32 *samples);

    // IMDCT + windowing + overlap-add of the granule, four sub-bands at a time
    // (the spectrum is interleaved in groups of four sub-bands).
    void Hybrid(s32 ch, s32 gr, f32 (*outputSamples)[18][4]);

    // LSF intensity-stereo scale pair for line i from intensity position is_pos and
    // table io_type, written to k[0][i] / k[1][i].
    void i_stereo_k_values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576]);

    static const HuffTable sHuffTables[32];              // ARTIST 0x8214D548
    static const u8 sHuffTableLinearBits[32];            // ARTIST 0x8214D5C8
    static const HuffCountTable sHuffCountTables[2];     // ARTIST 0x8214D688
    static const f32 sTwoToNegativeQuarterPower[256];    // ARTIST 0x8214D718
    static const f32 sToPowerOf4over3[8207];             // ARTIST 0x8214DB18
    static const SBI sfBandIndex[9];
    static const AntiAliasCoefficients sAntiAliasCoefficients;
    static const f32 *spTwoToNegativeQuarterPower2;   // PDB: the gain table's unit entry (&sTwoToNegativeQuarterPower[45])

    Layer3Temp *mpTemp;                  // +0x54
    GranuleInfo mGranuleInfo[2][2];      // +0x58  [channel][granule]
    Layer3ScaleFactors mScaleFactors[2]; // +0xB8  [channel]
    f32 (*mpPrevBlockX4)[8][18][4];      // +0x1B0 IMDCT overlap, 576 f32 per channel
    s32 mFrameStart;                     // +0x1B4
};

} // namespace Snd

#endif // SDKS_EATECH_SND_CMPEGLAYER3BASE_H
