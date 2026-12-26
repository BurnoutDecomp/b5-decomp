#pragma once

// =====================================================================================
// rw::audio::core::CMpegLayer3Base
//
// The MPEG Layer III decode stages shared by rw::audio::core::Layer3Dec and
// rw::audio::core::EALayer3Core: Huffman table setup, the |x|^(4/3) expansion, scale-factor
// dequantisation, joint stereo, short-block reordering, alias reduction and the hybrid
// (IMDCT + overlap-add) synthesis.
//
// LAYOUT AND NAMES. The X360 audio PDB declares this class (sizeof 0x2DC, base
// rw::audio::core::CMpegBase, 0x50 bytes) with the member names below and the function names
// and parameter names used in CMpegLayer3Base.cpp; ARTIST's reads agree with every offset
// (HuffmanTableSetup 0x82B8C068, Dequantize 0x82B8C368, Stereo 0x82B8C628, Hybrid 0x82B8DFB0).
// The PDB is a different build of the library: its code sizes differ from ARTIST's, and
// where the two disagree on a signature (Reorder) ARTIST's assembly decides.
// =====================================================================================

#include "types.hpp" // u8, u16, u32, s16, s32, f32
#include "rw/audio/core/CMpegBase.h"

namespace rw
{
namespace audio
{
namespace core
{

// One Huffman table descriptor (PDB rw::audio::core::HuffTable, sizeof 8).
struct HuffTable
{
    u16 tableSize;
    s16 *pEntries;
};

// One count1 code (PDB sizeof 2) and one count1 code table (PDB sizeof 8).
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

// Layer III granule side information (PDB rw::audio::core::GranuleInfo, sizeof 0x18).
struct GranuleInfo
{
    u16 part2And3Length;       // +0x00
    u16 bigValues;             // +0x02
    u16 scaleFacCompress;      // +0x04
    u8 globalGain;             // +0x06
    u8 windowSwitchingFlag;    // +0x07
    u8 blockType;              // +0x08
    u8 mixedBlockFlag;         // +0x09
    u8 region0Count;           // +0x0A
    u8 region1Count;           // +0x0B
    u8 tableSelect[3];         // +0x0C
    u8 count1TableSelect;      // +0x0F
    u8 subBlockGain[3];        // +0x10
    u8 preFlag;                // +0x13
    u32 scaleFacScale;         // +0x14
};

// Scale factors of one channel (PDB rw::audio::core::Layer3ScaleFactors, sizeof 0x7C).
struct Layer3ScaleFactors
{
    s16 longBlock[23];         // +0x00
    s16 shortBlock[3][13];     // +0x2E
};

// The alias-reduction butterfly coefficients (PDB rw::audio::core::AntiAliasCoefficients, sizeof 0x40).
struct AntiAliasCoefficients
{
    f32 cs[8];
    f32 ca[8];
};

// The scale-factor-band table row (PDB rw::audio::core::SBI, sizeof 0x3C): 23 long-block boundaries and 14
// short-block boundaries.
struct SBI
{
    s16 l[23];
    u8 s[14];
};

// The frame's side information a decoder keeps on its stack while decoding (PDB rw::audio::core::Layer3SideInfo,
// sizeof 0x0C, and Layer3Temp, which holds just that).
struct Layer3SideInfo
{
    u32 mainDataBegin;         // +0x00
    struct
    {
        u8 scfsi[4];
    } ch[2];                   // +0x04
};

struct Layer3Temp
{
    Layer3SideInfo sideInfo;   // +0x00
};

class CMpegLayer3Base : public CMpegBase
{
public:
    // Scale-factor bit lengths per scaleFacCompress (PDB: slen[][16] of char; ARTIST 0x82159700).
    static const char slen[2][16];
    static const SBI sfBandIndex[6];
    static const f32 sTwoToNegativeQuarterPower[256];           // ARTIST 0x82159300
    static const u8 sHuffTableLinearBits[32];                   // ARTIST 0x82159290
    static const f32 sToPowerOf4over3Coefficients0To31[32];     // ARTIST 0x821597C8
    static HuffCountTable sHuffCountTables[2];                  // ARTIST 0x82F89378
    static const AntiAliasCoefficients sAntiAliasCoefficients;

    CMpegLayer3Base();
    virtual ~CMpegLayer3Base();

    s32 AllocateHybrid(s32 numChannels);
    void SToPowerOf4over3(s32 SToPowerOf4over3Count, s16 *pSToPowerOf4over3Input, f32 *pSToPowerOf4over3Results);
    void I_Stereo_K_Values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576]);
    void Dequantize(u32 ch, u32 gr, f32 *samples);
    void Stereo(s32 gr, f32 (*samples)[32][18]);
    void Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples);
    void AntiAlias(u32 ch, u32 gr, f32 *samples);
    // ARTIST 0x82B8DFB0 (368 bytes). Calls three file-static kernels the PDB names rw::audio::core::Imdct12X1 0x82B8D470
    // (972 B), Imdct36X1 0x82B8D840 (1408 B) and the global OverlapAddX4Implementation 0x82B8DDC0 (492 B); all three are
    // defined beside it in EaLayer3Dec.cpp.
    void Hybrid(s32 ch, s32 gr, f32 (*outputSamples)[18][4]);

private:
    void HuffmanTableSetup();

public:
    HuffTable mHuffTables[32];                       // 0x050
    Layer3Temp *mpTemp;                              // 0x150
    GranuleInfo mGranuleInfo[2][2];                  // 0x154  [channel][granule]
    Layer3ScaleFactors mScaleFactors[2];             // 0x1B4  [channel]
    const f32 *mpTwoToNegativeQuarterPower;          // 0x2AC
    const f32 *mpLoadedTwoToNegativeQuarterPower;    // 0x2B0
    s16 *mpLoadedTableSelect[3];                     // 0x2B4
    f32 (*mpPrevBlockX4)[8][18][4];                  // 0x2C0
    f32 (*mpLoadedPrevBlockX4)[8][18][4];            // 0x2C4
    u32 *mpIs_pos;                                   // 0x2C8
    f32 *mpIs_rat_io;                                // 0x2CC
    f32 (*mpK)[2][576];                              // 0x2D0
    s32 mFrameStart;                                 // 0x2D4
    u16 mTwoToNegativeQuarterPowerTableSize;         // 0x2D8
};

// ARTIST 0x821591F0, 0x82159270
extern const HuffEntry gHuffTableCount0[64];
extern const HuffEntry gHuffTableCount1[16];

// ARTIST folds these two with the SND API's copies (0x82B89A28, 0x82B8A9B0).
void ReorderForVectoring(f32 *source, f32 (*dest)[18][4]);
void ReorderForFPolySynth(f32 (*source)[18][4], f32 (*dest)[32]);

// ARTIST 0x82B8E120
void FrequencyInversionX4(f32 (*samples)[18][4]);

} // namespace core
} // namespace audio
} // namespace rw
