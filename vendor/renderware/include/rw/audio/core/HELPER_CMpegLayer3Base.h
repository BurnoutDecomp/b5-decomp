#pragma once

// rw::audio::core::HELPER_CMpegLayer3Base: the MPEG Layer III decode stages of the older EALayer3 decoder
// (HELPER_CEALayer3): |x|^(4/3) expansion, dequantisation, joint stereo, reordering, alias reduction and hybrid synthesis.
// Layout (sizeof 0x1D0), names and signatures from the X360 audio PDB; ARTIST's reads agree with every offset
// (Dequantize 0x82B888E0, Hybrid 0x82B8A6A0, the constructor 0x82B92DA8).

#include "types.hpp" // u8, u16, u32, s16, s32, f32
#include "rw/audio/core/HELPER_CMpegBase.h"

namespace rw
{
namespace audio
{
namespace core
{

// Layer III granule side information (PDB sizeof 0x18).
struct HELPER_GranuleInfo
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

// Scale factors of one channel (PDB sizeof 0x7C).
struct HELPER_Layer3ScaleFactors
{
    s16 longBlock[23];         // +0x00
    s16 shortBlock[3][13];     // +0x2E
};

// One big-values Huffman tree (PDB sizeof 4) and one count1 code table (PDB sizeof 8).
struct HELPER_HuffTable
{
    const s16 *pEntries;
};

struct HELPER_HuffEntry
{
    u8 value;
    u8 length;
};

struct HELPER_HuffCountTable
{
    const HELPER_HuffEntry *pEntries;
    u16 maxCodeBits;
    u16 maxCodeShifter;
};

// The alias-reduction butterfly coefficients (PDB sizeof 0x40).
struct HELPER_AntiAliasCoefficients
{
    f32 cs[8];
    f32 ca[8];
};

// One scale-factor-band row (PDB sizeof 0x3C): 23 long-block and 14 short-block boundaries.
struct HELPER_SBI
{
    s16 l[23];
    u8 s[14];
};

// The frame's side information a decoder keeps on its stack while decoding (PDB sizeof 0x0C).
struct HELPER_Layer3SideInfo
{
    u32 mainDataBegin;         // +0x00
    struct
    {
        u8 scfsi[4];
    } ch[2];                   // +0x04
};

struct HELPER_Layer3Temp
{
    HELPER_Layer3SideInfo sideInfo; // +0x00
};

class HELPER_CMpegLayer3Base : public HELPER_CMpegBase
{
public:
    static const HELPER_HuffTable sHuffTables[32];              // ARTIST 0x821585E0
    static const u8 sHuffTableLinearBits[32];                   // ARTIST 0x82158660
    static const HELPER_HuffCountTable sHuffCountTables[2];     // ARTIST 0x82158720
    static const char slen[2][16];                              // ARTIST 0x82158730
    static const f32 sTwoToNegativeQuarterPower[256];           // ARTIST 0x821587B0
    static const f32 sToPowerOf4over3Coefficients0To31[32];     // ARTIST 0x82158BF8
    static const HELPER_SBI sfBandIndex[6];                     // ARTIST 0x82158C78

    // ARTIST 0x82B92DA8
    HELPER_CMpegLayer3Base();
    // ARTIST 0x82B92DF0
    virtual ~HELPER_CMpegLayer3Base();

protected:
    // PDB: both are HELPER_CMpegBase's; they stay here until that header takes them.
    static const u8 sNumSfbBlock[6][3][4];                      // ARTIST 0x82158750
    // Refill the accumulator to at least 24 bits (inlined in HELPER_CEALayer3::GetSideInfo 0x82B87358).
    void LoadBitRegister()
    {
        while (miBitsAvailable < 24)
        {
            muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
            miBitsAvailable += 8;
        }
    }

    // One byte into the accumulator.
    void LoadByte()
    {
        muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
        miBitsAvailable += 8;
    }

    static const f32 *spTwoToNegativeQuarterPower2;             // ARTIST 0x82F89320: &sTwoToNegativeQuarterPower[45]
    static const HELPER_AntiAliasCoefficients sAntiAliasCoefficients; // ARTIST 0x82158F20

    // ARTIST 0x82B887F0
    void SToPowerOf4over3(s32 SToPowerOf4over3Count, s16 *pSToPowerOf4over3Input, f32 *pSToPowerOf4over3Results);
    // ARTIST 0x82B888E0
    void Dequantize(u32 ch, u32 gr, f32 *samples);
    // ARTIST 0x82B88B20
    void i_stereo_k_values(u32 is_pos, u32 io_type, u32 i, f32 (*k)[576]);
    // ARTIST 0x82B88BA8
    void Stereo(s32 gr, f32 (*samples)[32][18]);
    // ARTIST 0x82B89550
    void Reorder(u32 ch, u32 gr, f32 *inputSamples, f32 *outputSamples);
    // ARTIST 0x82B897C0
    void AntiAlias(u32 ch, u32 gr, f32 *samples);
    // ARTIST 0x82B8A6A0
    void Hybrid(s32 ch, s32 gr, f32 (*outputSamples)[18][4]);

public:
    const f32 *sToPowerOf4over3Coefficients[9];      // 0x048
    HELPER_Layer3Temp *mpTemp;                       // 0x06C
    HELPER_GranuleInfo mGranuleInfo[2][2];           // 0x070  [channel][granule]
    HELPER_Layer3ScaleFactors mScaleFactors[2];      // 0x0D0  [channel]
    f32 (*mpPrevBlockX4)[8][18][4];                  // 0x1C8  [channel]
    s32 mFrameStart;                                 // 0x1CC
};

// ARTIST 0x82B8A878
void HELPER_FrequencyInversionX4(f32 (*samples)[18][4]);
// ARTIST folds these two with the SND API's copies (0x82B89A28, 0x82B8A9B0).
void HELPER_ReorderForVectoring(f32 *source, f32 (*dest)[18][4]);
void HELPER_ReorderForFPolySynth(f32 (*source)[18][4], f32 (*dest)[32]);

} // namespace core
} // namespace audio
} // namespace rw
