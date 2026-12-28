// On2 VP6 decoder: one 8x8 block - its coefficient tokens (Huffman or arithmetic coded), DC
// prediction, the inverse transform and the reconstruction into the current frame.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <ppcintrinsics.h>
#include <vectorintrinsics.h>

// This object's own tables: ARTIST reaches them and the vector constants from one anchor (r31 = 0x8214A150).
// 0x82149B38: band of each scan position for the Huffman-coded tokens.
static const int KAI_COEFF_TO_HUFF_BAND[64] =
{
    -1, 0, 1, 1, 1, 2, 2, 2,
    2, 2, 2, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
};

// 0x82149D00: (1 << n) - 1 for n = 0..32.
static const unsigned int KAU_LO_MASK[33] =
{
    0x00000000u, 0x00000001u, 0x00000003u, 0x00000007u, 0x0000000Fu, 0x0000001Fu, 0x0000003Fu, 0x0000007Fu,
    0x000000FFu, 0x000001FFu, 0x000003FFu, 0x000007FFu, 0x00000FFFu, 0x00001FFFu, 0x00003FFFu, 0x00007FFFu,
    0x0000FFFFu, 0x0001FFFFu, 0x0003FFFFu, 0x0007FFFFu, 0x000FFFFFu, 0x001FFFFFu, 0x003FFFFFu, 0x007FFFFFu,
    0x00FFFFFFu, 0x01FFFFFFu, 0x03FFFFFFu, 0x07FFFFFFu, 0x0FFFFFFFu, 0x1FFFFFFFu, 0x3FFFFFFFu, 0x7FFFFFFFu,
    0xFFFFFFFFu,
};

// Vector constants of the inverse transforms. The cosine factors are cos(n * pi / 16) * 65536; the ROW masks take
// a half row of the raster block (A columns 0-3, B columns 4-7) out of the zigzag-ordered coefficient vectors.
static __declspec(align(16)) const unsigned int KAU_IDCT_ZERO[4] = { 0x00000000, 0x00000000, 0x00000000, 0x00000000 };   // 0x82149E80
static __declspec(align(16)) const unsigned int KAU_IDCT_DC_ROUND[4] = { 0x0000000F, 0x0000000F, 0x0000000F, 0x0000000F };   // 0x82149E90: 15, the rounding of a lone DC
static __declspec(align(16)) const unsigned int KAU_IDCT_FACTOR_SHIFT[4] = { 0x00000010, 0x00000010, 0x00000010, 0x00000010 };   // 0x82149EA0: 16, after a multiplication by a cosine
static __declspec(align(16)) const unsigned int KAU_IDCT_RESULT_SHIFT[4] = { 0x00000004, 0x00000004, 0x00000004, 0x00000004 };   // 0x82149EB0: 4, after the second pass
static __declspec(align(16)) const unsigned int KAU_IDCT_DC_SHIFT[4] = { 0x00000005, 0x00000005, 0x00000005, 0x00000005 };   // 0x82149EC0: 5, after a lone DC
static __declspec(align(16)) const unsigned int KAU_IDCT_RESULT_ROUND[4] = { 0x00000008, 0x00000008, 0x00000008, 0x00000008 };   // 0x82149ED0: 8, the rounding of the second pass
static __declspec(align(16)) const unsigned int KAU_IDCT_C1S7[4] = { 0x0000FB15, 0x0000FB15, 0x0000FB15, 0x0000FB15 };   // 0x82149EE0: 64277
static __declspec(align(16)) const unsigned int KAU_IDCT_C2S6[4] = { 0x0000EC83, 0x0000EC83, 0x0000EC83, 0x0000EC83 };   // 0x82149EF0: 60547
static __declspec(align(16)) const unsigned int KAU_IDCT_C3S5[4] = { 0x0000D4DB, 0x0000D4DB, 0x0000D4DB, 0x0000D4DB };   // 0x82149F00: 54491
static __declspec(align(16)) const unsigned int KAU_IDCT_C4S4[4] = { 0x0000B505, 0x0000B505, 0x0000B505, 0x0000B505 };   // 0x82149F10: 46341
static __declspec(align(16)) const unsigned int KAU_IDCT_C5S3[4] = { 0x00008E3A, 0x00008E3A, 0x00008E3A, 0x00008E3A };   // 0x82149F20: 36410
static __declspec(align(16)) const unsigned int KAU_IDCT_C6S2[4] = { 0x000061F8, 0x000061F8, 0x000061F8, 0x000061F8 };   // 0x82149F30: 25080
static __declspec(align(16)) const unsigned int KAU_IDCT_C7S1[4] = { 0x000031F1, 0x000031F1, 0x000031F1, 0x000031F1 };   // 0x82149F40: 12785
static __declspec(align(16)) const unsigned int KAU_IDCT_HIGH_DOUBLES[4] = { 0x00010203, 0x04050607, 0x10111213, 0x14151617 };   // 0x82149F50: transpose: the high halves of both operands
static __declspec(align(16)) const unsigned int KAU_IDCT_LOW_DOUBLES[4] = { 0x08090A0B, 0x0C0D0E0F, 0x18191A1B, 0x1C1D1E1F };   // 0x82149F60: transpose: the low halves
static __declspec(align(16)) const unsigned int KAU_IDCT_JOIN[4] = { 0x00010203, 0x04050607, 0x18191A1B, 0x1C1D1E1F };   // 0x82149F70: the high half of the first operand, the low half of the second
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW0A[4] = { 0x00010203, 0x08090A0B, 0x0C0D0E0F, 0x14151617 };   // 0x82149F80
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW0B_0[4] = { 0x08090A0B, 0x10111213, 0x14151617, 0x00000000 };   // 0x82149F90
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW0B_1[4] = { 0x00010203, 0x04050607, 0x08090A0B, 0x1C1D1E1F };   // 0x82149FA0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW1A_0[4] = { 0x04050607, 0x00000000, 0x10111213, 0x1C1D1E1F };   // 0x82149FB0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW1A_1[4] = { 0x00010203, 0x10111213, 0x08090A0B, 0x0C0D0E0F };   // 0x82149FC0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW1B_0[4] = { 0x0C0D0E0F, 0x18191A1B, 0x00000000, 0x00000000 };   // 0x82149FD0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW1B_1[4] = { 0x00000000, 0x00000000, 0x08090A0B, 0x10111213 };   // 0x82149FE0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW2A_0[4] = { 0x04050607, 0x0C0D0E0F, 0x10111213, 0x00000000 };   // 0x82149FF0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW2A_1[4] = { 0x00010203, 0x04050607, 0x08090A0B, 0x18191A1B };   // 0x8214A000
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW2B_0[4] = { 0x0C0D0E0F, 0x14151617, 0x00000000, 0x00000000 };   // 0x8214A010
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW2B_1[4] = { 0x00000000, 0x00000000, 0x04050607, 0x10111213 };   // 0x8214A020
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW3A_0[4] = { 0x08090A0B, 0x14151617, 0x00000000, 0x00000000 };   // 0x8214A030
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW3A_1[4] = { 0x00000000, 0x00000000, 0x04050607, 0x10111213 };   // 0x8214A040
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW3B_0[4] = { 0x00010203, 0x18191A1B, 0x00000000, 0x00000000 };   // 0x8214A050
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW3B_1[4] = { 0x00000000, 0x00000000, 0x0C0D0E0F, 0x14151617 };   // 0x8214A060
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW4A_0[4] = { 0x08090A0B, 0x10111213, 0x00000000, 0x00000000 };   // 0x8214A070
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW4A_1[4] = { 0x00000000, 0x00000000, 0x04050607, 0x1C1D1E1F };   // 0x8214A080
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW4B_0[4] = { 0x0C0D0E0F, 0x18191A1B, 0x00000000, 0x00000000 };   // 0x8214A090
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW4B_1[4] = { 0x00000000, 0x00000000, 0x08090A0B, 0x14151617 };   // 0x8214A0A0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW5A_0[4] = { 0x0C0D0E0F, 0x18191A1B, 0x00000000, 0x00000000 };   // 0x8214A0B0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW5A_1[4] = { 0x00000000, 0x00000000, 0x08090A0B, 0x10111213 };   // 0x8214A0C0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW5B_0[4] = { 0x04050607, 0x00000000, 0x10111213, 0x18191A1B };   // 0x8214A0D0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW5B_1[4] = { 0x00010203, 0x1C1D1E1F, 0x08090A0B, 0x0C0D0E0F };   // 0x8214A0E0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW6A_0[4] = { 0x0C0D0E0F, 0x14151617, 0x00000000, 0x00000000 };   // 0x8214A0F0
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW6A_1[4] = { 0x00000000, 0x00000000, 0x04050607, 0x10111213 };   // 0x8214A100
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW6B_0[4] = { 0x00010203, 0x0C0D0E0F, 0x1C1D1E1F, 0x00000000 };   // 0x8214A110
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW6B_1[4] = { 0x00010203, 0x04050607, 0x08090A0B, 0x18191A1B };   // 0x8214A120
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW7A_0[4] = { 0x00010203, 0x18191A1B, 0x1C1D1E1F, 0x00000000 };   // 0x8214A130
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW7A_1[4] = { 0x00010203, 0x04050607, 0x08090A0B, 0x14151617 };   // 0x8214A140
static __declspec(align(16)) const unsigned int KAU_IDCT_ROW7B[4] = { 0x08090A0B, 0x10111213, 0x14151617, 0x1C1D1E1F };   // 0x8214A150

namespace
{
    // This file's inlined copies of the bool decoders: VP6_DecodeBool128 (signs, block modes) and
    // VP6_DecodeBool (modes and vectors).
    // ARTIST expands it twice in VP6_DecodeBlockMode, 0x82B5B1C8-0x82B5B2A8.
    __forceinline int DecodeBool128(BOOL_CODER* br)
    {
        unsigned int luRange = br->range;
        unsigned int luValue = br->value;
        int liCount = br->count;

        const unsigned int luSplit = (luRange + 1) >> 1;
        const unsigned int luBigSplit = luSplit << 24;
        int liBit;

        if (luValue >= luBigSplit)
        {
            luRange = (luRange - luSplit) << 1;
            luValue = (luValue - luBigSplit) << 1;
            liBit = 1;
        }
        else
        {
            luRange = luSplit << 1;
            luValue = luValue << 1;
            liBit = 0;
        }

        if (--liCount == 0)
        {
            liCount = 8;
            luValue |= br->buffer[br->pos++];
        }

        br->count = liCount;
        br->value = luValue;
        br->range = luRange;
        return liBit;
    }

    // ARTIST expands it at each use, 0x82B5B2E8-0x82B5C1CC.
    __forceinline int DecodeBool(BOOL_CODER* br, int probability)
    {
        int liBit = 0;
        unsigned int luRange = br->range;
        unsigned int luValue = br->value;
        int liCount = br->count;

        unsigned int luSplit = 1 + (((br->range - 1) * probability) >> 8);
        const unsigned int luBigSplit = luSplit << 24;

        luRange = luSplit;
        if (luValue >= luBigSplit)
        {
            luRange = br->range - luSplit;
            luValue = luValue - luBigSplit;
            liBit = 1;
        }

        if (luRange >= 0x80)
        {
            br->value = luValue;
            br->range = luRange;
            return liBit;
        }
        else
        {
            do
            {
                --liCount;
                luRange <<= 1;
                luValue <<= 1;
                if (liCount == 0)
                {
                    liCount = 8;
                    luValue |= br->buffer[br->pos++];
                }
            } while (luRange < 0x80);
            br->count = liCount;
        }

        br->value = luValue;
        br->range = luRange;
        return liBit;
    }

    const int KI_ZERO_TOKEN = 0;
    const int KI_DCT_EOB_TOKEN = 11;

    // Reference frame codes of VP6_Mode2Frame.
    const int KI_GOLDEN_FRAME = 2;

    // ---- the Huffman partition's bit reader ------------------------------------------------

    // Peek the next 6 or 8 bits without consuming them (may look into the next word). With 32 bits left the
    // console's shift gives 0 and the mask covers the whole word (slw, 0x82B5CD48).
    __forceinline unsigned int HuffPeekBits(const HUFF_BIT_READER* br, int liBits)
    {
        const unsigned int luValid = br->Value & ((1u << br->BitsLeft) - 1u);
        if (static_cast<unsigned int>(br->BitsLeft) >= static_cast<unsigned int>(liBits))
            return luValid >> (br->BitsLeft - liBits);
        return ((luValid << 8) | *br->Position) >> (br->BitsLeft + 8 - liBits);
    }

    __forceinline void HuffConsume(HUFF_BIT_READER* br, int liBits)
    {
        br->BitsLeft -= liBits;
        if (br->BitsLeft < 0)
        {
            br->Value = Vp6ReadBigEndian32(br->Position);
            br->BitsLeft += 32;
            br->Position += 4;
        }
    }

    __forceinline unsigned int HuffReadBit(HUFF_BIT_READER* br)
    {
        if (br->BitsLeft != 0)
        {
            --br->BitsLeft;
            return (br->Value >> br->BitsLeft) & 1;
        }

        br->Value = Vp6ReadBigEndian32(br->Position);
        br->BitsLeft = 31;
        br->Position += 4;
        return br->Value >> 31;
    }

    __forceinline unsigned int HuffReadBits(HUFF_BIT_READER* br, int liBits)
    {
        unsigned int luHighBits = 0;
        br->Value &= KAU_LO_MASK[br->BitsLeft];
        int liMissing = liBits - br->BitsLeft;
        if (liMissing > 0)
        {
            luHighBits = br->Value << liMissing;
            liMissing -= 32;
            br->Value = Vp6ReadBigEndian32(br->Position);
            br->Position += 4;
        }

        br->BitsLeft = -liMissing;
        return (br->Value >> br->BitsLeft) | luHighBits;
    }

    // One token: six-bit look-ahead, then a bit-by-bit tree walk when the code is longer.
    __forceinline unsigned int HuffDecodeToken(HUFF_BIT_READER* br, const unsigned short* lpTable, const HUFF_NODE* lpTree)
    {
        const unsigned int luCode = HuffPeekBits(br, 6);
        HuffConsume(br, lpTable[luCode] >> 12);
        if (lpTable[luCode] & 1)
            return (lpTable[luCode] >> 1) & 0x1F;

        HUFF_CHILD lNode;
        lNode.Value = (lpTable[luCode] >> 1) & 0x1F;
        do
        {
            const unsigned int luBit = HuffReadBit(br);
            if (luBit)
                lNode = lpTree[lNode.Value].Right;
            else
                lNode = lpTree[lNode.Value].Left;
        } while (!lNode.Leaf);
        return lNode.Value;
    }

    // Length of a run of blocks: 1..74 in a short prefix code.
    __forceinline unsigned int HuffReadRunLength(HUFF_BIT_READER* br)
    {
        unsigned int luRun = HuffReadBits(br, 2) + 1;
        if (luRun == 3)
        {
            luRun = HuffReadBits(br, 2) + 3;
        }
        else if (luRun == 4)
        {
            if (HuffReadBit(br))
                luRun = HuffReadBits(br, 6) + 11;
            else
                luRun = HuffReadBits(br, 2) + 7;
        }
        return luRun;
    }

    // Magnitude of a value token: its smallest value plus the extra bits.
    __forceinline int HuffReadExtraBits(HUFF_BIT_READER* br, int liToken, int liValue)
    {
        if (liToken > 4)
        {
            if (liToken <= 9)
                liValue += HuffReadBits(br, liToken - 4);
            else
                liValue += HuffReadBits(br, 11);
        }
        return liValue;
    }

    // Huffman-coded tokens of one block, returning the end-of-block position. Runs of blocks with a
    // zero DC, or with no AC coefficient at all, are carried across blocks per plane.
    __forceinline unsigned char HuffReadTokens(PB_INSTANCE* pbi, short* Coeffs, int liPlane)
    {
        HUFF_BIT_READER* br = &pbi->br3;
        int liPrec;
        int liPosition = 1;

        if (pbi->CurrentDcRunLen[liPlane] > 0)
        {
            --pbi->CurrentDcRunLen[liPlane];
            liPrec = 0;
        }
        else
        {
            const TOKEN_LUT_ENTRY& lEntry = pbi->DcTokenLUT[liPlane][HuffPeekBits(br, 8)];
            if (lEntry.Bits)
            {
                HuffConsume(br, lEntry.Bits);
                if (lEntry.Eob)
                    return pbi->EobOffsetTable[0];

                pbi->CurrentDcRunLen[liPlane] = lEntry.Run;
                Coeffs[0] = lEntry.Value;
                liPrec = lEntry.Context;
            }
            else
            {
                const int liToken = HuffDecodeToken(br, pbi->DcHuffLUT[liPlane], pbi->DcHuffTree[liPlane]);
                int liValue = VP6_DctRangeMinVals[liToken];
                if (liToken == KI_DCT_EOB_TOKEN)
                    return pbi->EobOffsetTable[0];

                if (liToken == KI_ZERO_TOKEN)
                {
                    pbi->CurrentDcRunLen[liPlane] = HuffReadRunLength(br) - 1;
                    liPrec = 0;
                }
                else
                {
                    liValue = HuffReadExtraBits(br, liToken, liValue);
                    const int liSign = static_cast<int>(HuffReadBit(br));
                    Coeffs[0] = static_cast<short>((liValue ^ -liSign) + liSign);
                    liPrec = (liValue > 1) ? 2 : 1;
                }
            }
        }

        if (pbi->CurrentAc1RunLen[liPlane] > 0)
        {
            --pbi->CurrentAc1RunLen[liPlane];
            return pbi->EobOffsetTable[0];
        }

        do
        {
            const int liBand = KAI_COEFF_TO_HUFF_BAND[liPosition];
            const int liToken = HuffDecodeToken(br, pbi->AcHuffLUT[liPrec][liPlane][liBand],
                                                pbi->AcHuffTree[liPrec][liPlane][liBand]);
            int liValue = VP6_DctRangeMinVals[liToken];

            if (liToken == KI_ZERO_TOKEN)
            {
                const int liRunClass = (liPosition >= 6) ? 1 : 0;
                const unsigned int luRunToken =
                    HuffDecodeToken(br, pbi->ZeroHuffLUT[liRunClass], pbi->ZeroHuffTree[liRunClass]);
                if (luRunToken < 8)
                    liPosition += luRunToken;
                else
                    liPosition += 8 + HuffReadBits(br, 6);
                liPrec = 0;
                ++liPosition;
            }
            else if (liToken == KI_DCT_EOB_TOKEN)
            {
                if (liPosition == 1)
                    pbi->CurrentAc1RunLen[liPlane] = HuffReadRunLength(br) - 1;
                break;
            }
            else
            {
                liValue = HuffReadExtraBits(br, liToken, liValue);
                const int liSign = static_cast<int>(HuffReadBit(br));
                Coeffs[pbi->ScanOrder[liPosition]] = static_cast<short>((liValue ^ -liSign) + liSign);
                liPrec = (liValue > 1) ? 2 : 1;
                ++liPosition;
            }
        } while (liPosition < 64);

        return pbi->EobOffsetTable[liPosition - 1];
    }

    // ---- the inverse transforms ------------------------------------------------------------
    // ARTIST has no copy of them: it expands all three in VP6_DecodeBlock (0x82B5DC50-0x82B5DCF0,
    // 0x82B5DD04-0x82B5E36C, 0x82B5E3D4-0x82B5F1F0).

    __forceinline __vector4 IdctConstant(const unsigned int* lpWords)
    {
        return *reinterpret_cast<const __vector4*>(lpWords);
    }

    // The product with a 16.16 cosine factor, taken in float and truncated.
    __forceinline __vector4 IdctScale(__vector4 lFactor, __vector4 lValue, __vector4 lShift)
    {
        return __vsraw(__vctsxs(__vmulfp(lFactor, __vcfsx(lValue, 0)), 0), lShift);
    }

    // One row of eight coefficients times its factors, as two vectors. The two offsets are references: ARTIST
    // keeps them in stack slots across the dcbz128 that clears the scratch buffer (0x82B5DD28-0x82B5DD60).
    __forceinline void IdctDequantise(const short* Coeffs, const float* Dequant, int& liCoeff, int& liDequant,
                                      __vector4& lHigh, __vector4& lLow)
    {
        const float* lpDequant = reinterpret_cast<const float*>(reinterpret_cast<const char*>(Dequant) + liDequant);
        lHigh = __lvx(Coeffs, liCoeff);
        lLow = lHigh;
        lHigh = __vupkhsh(lHigh);
        lLow = __vupklsh(lLow);
        lHigh = __vcfsx(lHigh, 0);
        lLow = __vcfsx(lLow, 0);
        lHigh = __vmulfp(lHigh, __lvx(lpDequant, 0));
        lLow = __vmulfp(lLow, __lvx(lpDequant, 16));
        lHigh = __vctsxs(lHigh, 0);
        lLow = __vctsxs(lLow, 0);
        liCoeff += 16;
        liDequant += 32;
    }

    struct IDCT_FACTORS
    {
        __vector4 C1S7;
        __vector4 C2S6;
        __vector4 C3S5;
        __vector4 C4S4;
        __vector4 C5S3;
        __vector4 C6S2;
        __vector4 C7S1;
        __vector4 Shift;
    };

    __forceinline void IdctLoadFactors(IDCT_FACTORS& lC)
    {
        lC.C1S7 = __vcfsx(IdctConstant(KAU_IDCT_C1S7), 0);
        lC.C7S1 = __vcfsx(IdctConstant(KAU_IDCT_C7S1), 0);
        lC.C3S5 = __vcfsx(IdctConstant(KAU_IDCT_C3S5), 0);
        lC.C5S3 = __vcfsx(IdctConstant(KAU_IDCT_C5S3), 0);
        lC.C4S4 = __vcfsx(IdctConstant(KAU_IDCT_C4S4), 0);
        lC.C2S6 = __vcfsx(IdctConstant(KAU_IDCT_C2S6), 0);
        lC.C6S2 = __vcfsx(IdctConstant(KAU_IDCT_C6S2), 0);
        lC.Shift = IdctConstant(KAU_IDCT_FACTOR_SHIFT);
    }

    // One pass over four columns, eight input rows; the results go two vectors apart (A and B halves).
    __forceinline void IdctPassFull(const IDCT_FACTORS& lC, const __vector4* Ip, __vector4* Op)
    {
        const __vector4 A = __vaddsws(IdctScale(lC.C1S7, Ip[1], lC.Shift), IdctScale(lC.C7S1, Ip[7], lC.Shift));
        const __vector4 B = __vsubsws(IdctScale(lC.C7S1, Ip[1], lC.Shift), IdctScale(lC.C1S7, Ip[7], lC.Shift));
        const __vector4 C = __vaddsws(IdctScale(lC.C3S5, Ip[3], lC.Shift), IdctScale(lC.C5S3, Ip[5], lC.Shift));
        const __vector4 D = __vsubsws(IdctScale(lC.C3S5, Ip[5], lC.Shift), IdctScale(lC.C5S3, Ip[3], lC.Shift));

        const __vector4 Ad = IdctScale(lC.C4S4, __vsubsws(A, C), lC.Shift);
        const __vector4 Bd = IdctScale(lC.C4S4, __vsubsws(B, D), lC.Shift);
        const __vector4 Cd = __vaddsws(A, C);
        const __vector4 Dd = __vaddsws(B, D);

        const __vector4 E = IdctScale(lC.C4S4, __vaddsws(Ip[0], Ip[4]), lC.Shift);
        const __vector4 F = IdctScale(lC.C4S4, __vsubsws(Ip[0], Ip[4]), lC.Shift);
        const __vector4 G = __vaddsws(IdctScale(lC.C2S6, Ip[2], lC.Shift), IdctScale(lC.C6S2, Ip[6], lC.Shift));
        const __vector4 H = __vsubsws(IdctScale(lC.C6S2, Ip[2], lC.Shift), IdctScale(lC.C2S6, Ip[6], lC.Shift));

        const __vector4 Ed = __vsubsws(E, G);
        const __vector4 Gd = __vaddsws(E, G);
        const __vector4 Add = __vaddsws(F, Ad);
        const __vector4 Bdd = __vsubsws(Bd, H);
        const __vector4 Fd = __vsubsws(F, Ad);
        const __vector4 Hd = __vaddsws(Bd, H);

        Op[0] = __vaddsws(Gd, Cd);
        Op[14] = __vsubsws(Gd, Cd);
        Op[2] = __vaddsws(Add, Hd);
        Op[4] = __vsubsws(Add, Hd);
        Op[6] = __vaddsws(Ed, Dd);
        Op[8] = __vsubsws(Ed, Dd);
        Op[10] = __vaddsws(Fd, Bdd);
        Op[12] = __vsubsws(Fd, Bdd);
    }

    // The same for inputs whose rows 4-7 are zero, in place (ARTIST stores the rows first, 0x82B5DE04-0x82B5DE7C).
    __forceinline void IdctPassShort(const IDCT_FACTORS& lC, __vector4* Ip)
    {
        const __vector4 A = IdctScale(lC.C1S7, Ip[2], lC.Shift);
        const __vector4 B = IdctScale(lC.C7S1, Ip[2], lC.Shift);
        const __vector4 C = IdctScale(lC.C3S5, Ip[6], lC.Shift);
        const __vector4 D = IdctScale(lC.C5S3, Ip[6], lC.Shift);

        const __vector4 Ad = IdctScale(lC.C4S4, __vsubsws(A, C), lC.Shift);
        const __vector4 Bd = IdctScale(lC.C4S4, __vaddsws(B, D), lC.Shift);
        const __vector4 Cd = __vaddsws(A, C);
        const __vector4 Dd = __vsubsws(B, D);

        const __vector4 E = IdctScale(lC.C4S4, Ip[0], lC.Shift);
        const __vector4 G = IdctScale(lC.C2S6, Ip[4], lC.Shift);
        const __vector4 H = IdctScale(lC.C6S2, Ip[4], lC.Shift);

        const __vector4 Ed = __vsubsws(E, G);
        const __vector4 Gd = __vaddsws(E, G);
        const __vector4 Add = __vaddsws(E, Ad);
        const __vector4 Bdd = __vsubsws(Bd, H);
        const __vector4 Fd = __vsubsws(E, Ad);
        const __vector4 Hd = __vaddsws(Bd, H);

        Ip[0] = __vaddsws(Gd, Cd);
        Ip[14] = __vsubsws(Gd, Cd);
        Ip[2] = __vaddsws(Add, Hd);
        Ip[4] = __vsubsws(Add, Hd);
        Ip[6] = __vaddsws(Ed, Dd);
        Ip[8] = __vsubsws(Ed, Dd);
        Ip[10] = __vaddsws(Fd, Bdd);
        Ip[12] = __vsubsws(Fd, Bdd);
    }

    // The second passes work in place, round and scale down by sixteen.
    __forceinline void IdctSecondPassFull(const IDCT_FACTORS& lC, __vector4* Ip)
    {
        const __vector4 A = __vaddsws(IdctScale(lC.C1S7, Ip[2], lC.Shift), IdctScale(lC.C7S1, Ip[14], lC.Shift));
        const __vector4 B = __vsubsws(IdctScale(lC.C7S1, Ip[2], lC.Shift), IdctScale(lC.C1S7, Ip[14], lC.Shift));
        const __vector4 C = __vaddsws(IdctScale(lC.C3S5, Ip[6], lC.Shift), IdctScale(lC.C5S3, Ip[10], lC.Shift));
        const __vector4 D = __vsubsws(IdctScale(lC.C3S5, Ip[10], lC.Shift), IdctScale(lC.C5S3, Ip[6], lC.Shift));

        const __vector4 Ad = IdctScale(lC.C4S4, __vsubsws(A, C), lC.Shift);
        const __vector4 Bd = IdctScale(lC.C4S4, __vsubsws(B, D), lC.Shift);
        const __vector4 Cd = __vaddsws(A, C);
        const __vector4 Dd = __vaddsws(B, D);

        const __vector4 lRound = IdctConstant(KAU_IDCT_RESULT_ROUND);
        const __vector4 lShift = IdctConstant(KAU_IDCT_RESULT_SHIFT);
        const __vector4 E = IdctScale(lC.C4S4, __vaddsws(Ip[0], Ip[8]), lC.Shift);
        const __vector4 F = IdctScale(lC.C4S4, __vsubsws(Ip[0], Ip[8]), lC.Shift);
        const __vector4 G = __vaddsws(IdctScale(lC.C2S6, Ip[4], lC.Shift), IdctScale(lC.C6S2, Ip[12], lC.Shift));
        const __vector4 H = __vsubsws(IdctScale(lC.C6S2, Ip[4], lC.Shift), IdctScale(lC.C2S6, Ip[12], lC.Shift));

        const __vector4 Ed = __vaddsws(__vsubsws(E, G), lRound);
        const __vector4 Gd = __vaddsws(__vaddsws(E, G), lRound);
        const __vector4 Add = __vaddsws(__vaddsws(F, Ad), lRound);
        const __vector4 Bdd = __vsubsws(Bd, H);
        const __vector4 Fd = __vaddsws(__vsubsws(F, Ad), lRound);
        const __vector4 Hd = __vaddsws(Bd, H);

        Ip[0] = __vsraw(__vaddsws(Gd, Cd), lShift);
        Ip[14] = __vsraw(__vsubsws(Gd, Cd), lShift);
        Ip[2] = __vsraw(__vaddsws(Add, Hd), lShift);
        Ip[4] = __vsraw(__vsubsws(Add, Hd), lShift);
        Ip[6] = __vsraw(__vaddsws(Ed, Dd), lShift);
        Ip[8] = __vsraw(__vsubsws(Ed, Dd), lShift);
        Ip[10] = __vsraw(__vaddsws(Fd, Bdd), lShift);
        Ip[12] = __vsraw(__vsubsws(Fd, Bdd), lShift);
    }

    __forceinline void IdctSecondPassShort(const IDCT_FACTORS& lC, __vector4* Ip)
    {
        const __vector4 A = IdctScale(lC.C1S7, Ip[2], lC.Shift);
        const __vector4 B = IdctScale(lC.C7S1, Ip[2], lC.Shift);
        const __vector4 C = IdctScale(lC.C3S5, Ip[6], lC.Shift);
        const __vector4 D = IdctScale(lC.C5S3, Ip[6], lC.Shift);

        const __vector4 Ad = IdctScale(lC.C4S4, __vsubsws(A, C), lC.Shift);
        const __vector4 Bd = IdctScale(lC.C4S4, __vaddsws(B, D), lC.Shift);
        const __vector4 Cd = __vaddsws(A, C);
        const __vector4 Dd = __vsubsws(B, D);

        const __vector4 lRound = IdctConstant(KAU_IDCT_RESULT_ROUND);
        const __vector4 lShift = IdctConstant(KAU_IDCT_RESULT_SHIFT);
        const __vector4 E = IdctScale(lC.C4S4, Ip[0], lC.Shift);
        const __vector4 G = IdctScale(lC.C2S6, Ip[4], lC.Shift);
        const __vector4 H = IdctScale(lC.C6S2, Ip[4], lC.Shift);

        const __vector4 Ed = __vaddsws(__vsubsws(E, G), lRound);
        const __vector4 Gd = __vaddsws(__vaddsws(E, G), lRound);
        const __vector4 Add = __vaddsws(__vaddsws(E, Ad), lRound);
        const __vector4 Bdd = __vsubsws(Bd, H);
        const __vector4 Fd = __vaddsws(__vsubsws(E, Ad), lRound);
        const __vector4 Hd = __vaddsws(Bd, H);

        Ip[0] = __vsraw(__vaddsws(Gd, Cd), lShift);
        Ip[14] = __vsraw(__vsubsws(Gd, Cd), lShift);
        Ip[2] = __vsraw(__vaddsws(Add, Hd), lShift);
        Ip[4] = __vsraw(__vsubsws(Add, Hd), lShift);
        Ip[6] = __vsraw(__vaddsws(Ed, Dd), lShift);
        Ip[8] = __vsraw(__vsubsws(Ed, Dd), lShift);
        Ip[10] = __vsraw(__vaddsws(Fd, Bdd), lShift);
        Ip[12] = __vsraw(__vsubsws(Fd, Bdd), lShift);
    }

    // Four rows of four words, two vectors apart, turned into columns.
    __forceinline void IdctTranspose(const __vector4* Ip, __vector4* Op)
    {
        const __vector4 lHigh = IdctConstant(KAU_IDCT_HIGH_DOUBLES);
        const __vector4 lLow = IdctConstant(KAU_IDCT_LOW_DOUBLES);
        __vector4 lFirst = __vmrghw(Ip[0], Ip[2]);
        __vector4 lSecond = __vmrghw(Ip[4], Ip[6]);
        Op[0] = __vperm(lFirst, lSecond, lHigh);
        Op[2] = __vperm(lFirst, lSecond, lLow);
        lFirst = __vmrglw(Ip[0], Ip[2]);
        lSecond = __vmrglw(Ip[4], Ip[6]);
        Op[4] = __vperm(lFirst, lSecond, lHigh);
        Op[6] = __vperm(lFirst, lSecond, lLow);
    }

    __forceinline void IdctPack(const __vector4* Ip, short* ReconData)
    {
        __vector4* lpOutput = reinterpret_cast<__vector4*>(ReconData);
        lpOutput[0] = __vpkswss(Ip[0], Ip[1]);
        lpOutput[1] = __vpkswss(Ip[2], Ip[3]);
        lpOutput[2] = __vpkswss(Ip[4], Ip[5]);
        lpOutput[3] = __vpkswss(Ip[6], Ip[7]);
        lpOutput[4] = __vpkswss(Ip[8], Ip[9]);
        lpOutput[5] = __vpkswss(Ip[10], Ip[11]);
        lpOutput[6] = __vpkswss(Ip[12], Ip[13]);
        lpOutput[7] = __vpkswss(Ip[14], Ip[15]);
    }

    // A block with a DC only.
    __forceinline void IDct1(const short* Coeffs, const short* Dequant, short* ReconData)
    {
        __vector4 lDc = __vmulfp(__vcfsx(__vupkhsh(__lvx(Coeffs, 0)), 0), __vcfsx(__vupkhsh(__lvx(Dequant, 0)), 0));
        lDc = __vaddsws(__vctsxs(lDc, 0), IdctConstant(KAU_IDCT_DC_ROUND));
        lDc = __vspltw(__vsraw(lDc, IdctConstant(KAU_IDCT_DC_SHIFT)), 0);
        lDc = __vpkswss(lDc, lDc);
        __stvx(lDc, ReconData, 0);
        __stvx(lDc, ReconData, 16);
        __stvx(lDc, ReconData, 32);
        __stvx(lDc, ReconData, 48);
        __stvx(lDc, ReconData, 64);
        __stvx(lDc, ReconData, 80);
        __stvx(lDc, ReconData, 96);
        __stvx(lDc, ReconData, 112);
    }

    // A block whose coefficients end within the first ten scan positions.
    __forceinline void IDct10(const short* Coeffs, const float* Dequant, short* ReconData, void* TmpBuffer)
    {
        int liCoeff = 0;
        int liDequant = 0;
        __vector4* lpTmp = static_cast<__vector4*>(TmpBuffer);
        __dcbz128(0, lpTmp);
        __dcbz128(128, lpTmp);

        __vector4 laQ[4];
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[0], laQ[1]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[2], laQ[3]);

        lpTmp[0] = __vperm(laQ[0], laQ[2], IdctConstant(KAU_IDCT_ROW0A));
        lpTmp[2] = __vperm(__vperm(laQ[0], laQ[2], IdctConstant(KAU_IDCT_ROW1A_0)), laQ[1], IdctConstant(KAU_IDCT_ROW1A_1));
        lpTmp[4] = __vperm(laQ[1], IdctConstant(KAU_IDCT_ZERO), IdctConstant(KAU_IDCT_ROW2A_0));
        lpTmp[6] = __vperm(laQ[1], IdctConstant(KAU_IDCT_ZERO), IdctConstant(KAU_IDCT_ROW3A_0));

        IDCT_FACTORS lC;
        IdctLoadFactors(lC);
        IdctPassShort(lC, lpTmp);

        __vector4* lpOut = lpTmp + 16;
        IdctTranspose(lpTmp, lpOut);
        IdctTranspose(lpTmp + 8, lpOut + 1);
        IdctSecondPassShort(lC, lpOut);
        IdctSecondPassShort(lC, lpOut + 1);
        IdctPack(lpOut, ReconData);
    }

    __forceinline void IDctSlow(const short* Coeffs, const float* Dequant, short* ReconData, void* TmpBuffer)
    {
        int liCoeff = 0;
        int liDequant = 0;
        __vector4* lpTmp = static_cast<__vector4*>(TmpBuffer);
        __dcbz128(0, lpTmp);
        __dcbz128(128, lpTmp);

        __vector4 laQ[16];
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[0], laQ[1]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[2], laQ[3]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[4], laQ[5]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[6], laQ[7]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[8], laQ[9]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[10], laQ[11]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[12], laQ[13]);
        IdctDequantise(Coeffs, Dequant, liCoeff, liDequant, laQ[14], laQ[15]);

        const __vector4 lJoin = IdctConstant(KAU_IDCT_JOIN);
        __vector4 laIpA[8];
        __vector4 laIpB[8];
        laIpA[0] = __vperm(laQ[0], laQ[2], IdctConstant(KAU_IDCT_ROW0A));
        laIpB[0] = __vperm(__vperm(laQ[2], laQ[5], IdctConstant(KAU_IDCT_ROW0B_0)), laQ[8], IdctConstant(KAU_IDCT_ROW0B_1));
        laIpA[1] = __vperm(__vperm(laQ[0], laQ[2], IdctConstant(KAU_IDCT_ROW1A_0)), laQ[1], IdctConstant(KAU_IDCT_ROW1A_1));
        laIpB[1] = __vperm(__vperm(laQ[4], laQ[5], IdctConstant(KAU_IDCT_ROW1B_0)), __vperm(laQ[8], laQ[9], IdctConstant(KAU_IDCT_ROW1B_1)), lJoin);
        laIpA[2] = __vperm(__vperm(laQ[1], laQ[3], IdctConstant(KAU_IDCT_ROW2A_0)), laQ[4], IdctConstant(KAU_IDCT_ROW2A_1));
        laIpB[2] = __vperm(__vperm(laQ[5], laQ[8], IdctConstant(KAU_IDCT_ROW2B_0)), __vperm(laQ[9], laQ[12], IdctConstant(KAU_IDCT_ROW2B_1)), lJoin);
        laIpA[3] = __vperm(__vperm(laQ[1], laQ[3], IdctConstant(KAU_IDCT_ROW3A_0)), __vperm(laQ[4], laQ[6], IdctConstant(KAU_IDCT_ROW3A_1)), lJoin);
        laIpB[3] = __vperm(__vperm(laQ[8], laQ[9], IdctConstant(KAU_IDCT_ROW3B_0)), __vperm(laQ[11], laQ[12], IdctConstant(KAU_IDCT_ROW3B_1)), lJoin);
        laIpA[4] = __vperm(__vperm(laQ[3], laQ[4], IdctConstant(KAU_IDCT_ROW4A_0)), __vperm(laQ[6], laQ[7], IdctConstant(KAU_IDCT_ROW4A_1)), lJoin);
        laIpB[4] = __vperm(__vperm(laQ[9], laQ[11], IdctConstant(KAU_IDCT_ROW4B_0)), __vperm(laQ[12], laQ[14], IdctConstant(KAU_IDCT_ROW4B_1)), lJoin);
        laIpA[5] = __vperm(__vperm(laQ[3], laQ[6], IdctConstant(KAU_IDCT_ROW5A_0)), __vperm(laQ[7], laQ[10], IdctConstant(KAU_IDCT_ROW5A_1)), lJoin);
        laIpB[5] = __vperm(__vperm(laQ[11], laQ[14], IdctConstant(KAU_IDCT_ROW5B_0)), laQ[12], IdctConstant(KAU_IDCT_ROW5B_1));
        laIpA[6] = __vperm(__vperm(laQ[6], laQ[7], IdctConstant(KAU_IDCT_ROW6A_0)), __vperm(laQ[10], laQ[11], IdctConstant(KAU_IDCT_ROW6A_1)), lJoin);
        laIpB[6] = __vperm(__vperm(laQ[13], laQ[14], IdctConstant(KAU_IDCT_ROW6B_0)), laQ[15], IdctConstant(KAU_IDCT_ROW6B_1));
        laIpA[7] = __vperm(__vperm(laQ[7], laQ[10], IdctConstant(KAU_IDCT_ROW7A_0)), laQ[13], IdctConstant(KAU_IDCT_ROW7A_1));
        laIpB[7] = __vperm(laQ[13], laQ[15], IdctConstant(KAU_IDCT_ROW7B));

        IDCT_FACTORS lC;
        IdctLoadFactors(lC);
        IdctPassFull(lC, laIpA, lpTmp);
        IdctPassFull(lC, laIpB, lpTmp + 1);

        __vector4* lpOut = lpTmp + 16;
        IdctTranspose(lpTmp, lpOut);
        IdctTranspose(lpTmp + 1, lpOut + 8);
        IdctTranspose(lpTmp + 8, lpOut + 1);
        IdctTranspose(lpTmp + 9, lpOut + 9);
        IdctSecondPassFull(lC, lpOut);
        IdctSecondPassFull(lC, lpOut + 1);
        IdctPack(lpOut, ReconData);
    }
    // ---- reconstruction --------------------------------------------------------------------

    // Touch the eight lines of a reference block.
    __forceinline void PrefetchReference(const unsigned char* lpReference, unsigned int luStride)
    {
        __dcbt(0, lpReference);
        __dcbt(luStride, lpReference);
        __dcbt(luStride * 2, lpReference);
        __dcbt(luStride * 3, lpReference);
        __dcbt(luStride * 4, lpReference);
        __dcbt(luStride * 5, lpReference);
        __dcbt(luStride * 6, lpReference);
        __dcbt(luStride * 7, lpReference);
    }

    // Motion-compensated prediction. The PS3 build keeps VP6_PredictFilteredBlock out of line (0xE5B5D4).
    __forceinline void VP6_PredictFilteredBlock(PB_INSTANCE* pbi, short* OutputPtr, unsigned int bp)
    {
        const int MvShift = pbi->MvShift;
        const int MvModMask = pbi->MvMask;
        unsigned char* ReferenceFrame = pbi->LastFrameRecon;
        if (VP6_Mode2Frame[pbi->Mode] == KI_GOLDEN_FRAME)
            ReferenceFrame = pbi->GoldenFrame;

        const int Stride = pbi->CurrentStride;
        int MotionOffset = 0;

        // Whole-pixel part of the vector (rounded toward zero) and its sub-pixel fraction.
        const int MvX = pbi->Mv[bp].x;
        const int MvY = pbi->Mv[bp].y;
        int ModX = MvX & MvModMask;
        int ModY = MvY & MvModMask;
        unsigned char* ReferencePtr = ReferenceFrame + ((MvY + ((MvY >> 31) & MvModMask)) >> MvShift) * Stride +
                                      ((MvX + ((MvX >> 31) & MvModMask)) >> MvShift) + pbi->ReconOffset;

        // Offset of the second reference sample towards the fraction.
        if (ModX)
            MotionOffset = (pbi->Mv[bp].x > 0 ? 1 : 0) * 2 - 1;
        if (ModY)
            MotionOffset += ((pbi->Mv[bp].y > 0 ? 1 : 0) * 2 - 1) * Stride;

        if (MotionOffset)
        {
            // Luma vectors are quarter-pel: double them to the eighth-pel tap index.
            if (bp < 4)
            {
                ModX <<= 1;
                ModY <<= 1;
            }

            const unsigned char* FirstPtr;
            const unsigned char* SecondPtr;
            if (MotionOffset > 0)
            {
                FirstPtr = ReferencePtr;
                SecondPtr = ReferencePtr + MotionOffset;
            }
            else
            {
                FirstPtr = ReferencePtr + MotionOffset;
                SecondPtr = ReferencePtr;
            }

            __dcbt(0, FirstPtr);
            __dcbt(Stride, FirstPtr);
            __dcbt(Stride * 2, FirstPtr);
            __dcbt(Stride * 3, FirstPtr);
            __dcbt(16, FirstPtr);
            __dcbt(Stride + 16, FirstPtr);
            __dcbt(Stride * 2 + 16, FirstPtr);
            __dcbt(Stride * 3 + 16, FirstPtr);
            FilterBlock_Xenon(FirstPtr, SecondPtr, OutputPtr, Stride, ModX, ModY, 0, static_cast<float*>(pbi->FilterTmpBuffer));
        }
        else
        {
            UnpackBlock_C(ReferencePtr, OutputPtr, Stride);
        }
    }

    // The PS3 build keeps VP6_ReconstructBlock out of line (0xE5B8E8).
    __forceinline void VP6_ReconstructBlock(PB_INSTANCE* pbi, unsigned int bp)
    {
        if (pbi->Mode == KI_CODE_INTER_NO_MV)
        {
            const unsigned char* lpLastFrame = pbi->LastFrameRecon;
            PrefetchReference(lpLastFrame + pbi->ReconOffset, pbi->ReconStride);
            ScalarReconInter_Xenon(pbi->ThisFrameRecon + pbi->ReconOffset, lpLastFrame + pbi->ReconOffset,
                                   pbi->ReconDataBuffer, pbi->ReconStride);
        }
        else if (VP6_ModeUsesMC[pbi->Mode])
        {
            VP6_PredictFilteredBlock(pbi, pbi->PredictionBuffer, bp);
            ReconBlock_Xenon(pbi->PredictionBuffer, pbi->ReconDataBuffer, pbi->ThisFrameRecon + pbi->ReconOffset,
                             pbi->ReconStride);
        }
        else if (pbi->Mode == KI_CODE_USING_GOLDEN)
        {
            const unsigned char* lpGoldenFrame = pbi->GoldenFrame;
            PrefetchReference(lpGoldenFrame + pbi->ReconOffset, pbi->ReconStride);
            ScalarReconInter_Xenon(pbi->ThisFrameRecon + pbi->ReconOffset, lpGoldenFrame + pbi->ReconOffset,
                                   pbi->ReconDataBuffer, pbi->ReconStride);
        }
        else
        {
            ScalarReconIntra_Xenon(pbi->ThisFrameRecon + pbi->ReconOffset, pbi->ReconDataBuffer, pbi->ReconStride);
        }
    }
}

extern "C"
{

// The bool decoders stand in this object: ARTIST 0x82B5AF98-0x82B5B11C, directly before VP6_PredictDC, as in
// the PS3 build (0xE5B0C0-0xE5B2C8). VP6_LoadFrameHeader calls them.

// Decode one bool of the given probability (of a 0, in 1/256).
int VP6_DecodeBool(BOOL_CODER* br, int probability)
{
    int liBit = 0;
    unsigned int luRange = br->range;
    unsigned int luValue = br->value;
    int liCount = br->count;

    const unsigned int luSplit = 1 + (((luRange - 1) * probability) >> 8);
    const unsigned int luBigSplit = luSplit << 24;

    if (luValue >= luBigSplit)
    {
        luRange = luRange - luSplit;
        luValue = luValue - luBigSplit;
        liBit = 1;
    }
    else
    {
        luRange = luSplit;
    }

    if (luRange < 0x80)
    {
        do
        {
            --liCount;
            luRange <<= 1;
            luValue <<= 1;
            if (liCount == 0)
            {
                liCount = 8;
                luValue |= br->buffer[br->pos++];
            }
        } while (luRange < 0x80);
        br->count = liCount;
    }

    br->range = luRange;
    br->value = luValue;
    return liBit;
}

// Decode one bool of probability one half; the range always needs exactly one shift.
int VP6_DecodeBool128(BOOL_CODER* br)
{
    int liBit;
    unsigned int luRange = br->range;
    unsigned int luValue = br->value;
    int liCount = br->count;

    const unsigned int luSplit = (luRange + 1) >> 1;
    const unsigned int luBigSplit = luSplit << 24;

    if (luValue >= luBigSplit)
    {
        luRange = (luRange - luSplit) << 1;
        luValue = (luValue - luBigSplit) << 1;
        liBit = 1;
    }
    else
    {
        luRange = luSplit << 1;
        luValue = luValue << 1;
        liBit = 0;
    }

    if (--liCount == 0)
    {
        liCount = 8;
        luValue |= br->buffer[br->pos++];
    }

    br->count = liCount;
    br->value = luValue;
    br->range = luRange;
    return liBit;
}

// The token decoder's copy of VP6_DecodeBool.
int nDecodeBool(BOOL_CODER* br, int probability)
{
    int liBit = 0;
    unsigned int luRange = br->range;
    unsigned int luValue = br->value;
    int liCount = br->count;

    const unsigned int luSplit = 1 + (((luRange - 1) * probability) >> 8);
    const unsigned int luBigSplit = luSplit << 24;

    if (luValue >= luBigSplit)
    {
        luRange = luRange - luSplit;
        luValue = luValue - luBigSplit;
        liBit = 1;
    }
    else
    {
        luRange = luSplit;
    }

    while (luRange < 0x80)
    {
        --liCount;
        luRange <<= 1;
        luValue <<= 1;
        if (liCount == 0)
        {
            liCount = 8;
            luValue |= br->buffer[br->pos++];
        }
    }

    br->count = liCount;
    br->value = luValue;
    br->range = luRange;
    return liBit;
}

// Add the predicted DC (from the left and above blocks that share the reference frame, else the
// last DC of that frame) and remember the result.
void VP6_PredictDC(PB_INSTANCE* pbi, unsigned int bp, short* LastDc, BLOCK_CONTEXT* Above, BLOCK_CONTEXT* Left)
{
    const unsigned char Frame = static_cast<unsigned char>(VP6_Mode2Frame[pbi->Mode]);
    unsigned char Count = 0;
    int Acc = 0;

    if (Frame == Left->Frame)
    {
        Acc = Left->Dc;
        Count++;
    }
    if (Frame == Above->Frame)
    {
        Acc += Above->Dc;
        Count++;
    }

    if (Count == 0)
        Acc = LastDc[Frame];
    if (Count == 2)
    {
        Acc += static_cast<unsigned short>(Acc) >> 15;
        Acc >>= 1;
    }

    pbi->Coeffs[bp * 64] += static_cast<short>(Acc);
    LastDc[Frame] = pbi->Coeffs[bp * 64];
}

// Mode of one luma block of a four-vector macroblock.
int VP6_DecodeBlockMode(PB_INSTANCE* pbi)
{
    unsigned int Choice;

    Choice = DecodeBool128(&pbi->br) << 1;
    Choice += DecodeBool128(&pbi->br);

    switch (Choice)
    {
    case 0:
        return KI_CODE_INTER_NO_MV;
    case 1:
        return KI_CODE_INTER_PLUS_MV;
    case 2:
        return KI_CODE_INTER_NEAREST_MV;
    case 3:
        return KI_CODE_INTER_NEAR_MV;
    }
    return KI_CODE_INTER_NO_MV;
}

// Mode of an inter macroblock: either the previous macroblock's mode again, or one of the other
// nine through the context's mode tree.
int VP6_DecodeMode(PB_INSTANCE* pbi, int LastMode, int Context)
{
    int Mode;

    if (!DecodeBool(&pbi->br, pbi->ProbModeSame[Context][LastMode]))
    {
        const unsigned char* Probs = pbi->ProbMode[Context][LastMode];

        if (DecodeBool(&pbi->br, Probs[0]))
        {
            if (DecodeBool(&pbi->br, Probs[2]))
            {
                if (DecodeBool(&pbi->br, Probs[6]))
                    Mode = KI_CODE_GOLD_NEAREST_MV + DecodeBool(&pbi->br, Probs[8]);
                else
                    Mode = KI_CODE_USING_GOLDEN + DecodeBool(&pbi->br, Probs[7]);
            }
            else
            {
                Mode = KI_CODE_INTRA;
                if (DecodeBool(&pbi->br, Probs[5]))
                    Mode = KI_CODE_INTER_FOURMV;
            }
        }
        else
        {
            if (DecodeBool(&pbi->br, Probs[1]))
            {
                Mode = KI_CODE_INTER_NEAREST_MV + DecodeBool(&pbi->br, Probs[4]);
            }
            else
            {
                // KI_CODE_INTER_NO_MV or KI_CODE_INTER_PLUS_MV (0x82B5B828).
                Mode = DecodeBool(&pbi->br, Probs[3]) << 1;
            }
        }
    }
    else
    {
        Mode = LastMode;
    }

    return Mode;
}

// A motion vector coded relative to the nearest vector of the mode's reference frame (when that
// came from one of the two closest neighbours).
void VP6_decodeMotionVector(PB_INSTANCE* pbi, MOTION_VECTOR* mv, int Mode)
{
    int BaseX = 0;
    int BaseY = 0;

    if (Mode == KI_CODE_INTER_PLUS_MV)
    {
        if (pbi->NearestMvIndex < 2)
        {
            BaseX = pbi->NearestInterMv.x;
            BaseY = pbi->NearestInterMv.y;
        }
    }
    else
    {
        if (pbi->NearestGoldMvIndex < 2)
        {
            BaseX = pbi->NearestGoldMv.x;
            BaseY = pbi->NearestGoldMv.y;
        }
    }

    for (unsigned int i = 0; i < 2; ++i)
    {
        int Delta = 0;

        if (DecodeBool(&pbi->br, pbi->IsMvShortProb[i]) == 0)
        {
            if (DecodeBool(&pbi->br, pbi->MvShortProbs[i][0]))
            {
                if (DecodeBool(&pbi->br, pbi->MvShortProbs[i][4]))
                    Delta = 6 + DecodeBool(&pbi->br, pbi->MvShortProbs[i][6]);
                else
                    Delta = 4 + DecodeBool(&pbi->br, pbi->MvShortProbs[i][5]);
            }
            else
            {
                if (DecodeBool(&pbi->br, pbi->MvShortProbs[i][1]))
                    Delta = 2 + DecodeBool(&pbi->br, pbi->MvShortProbs[i][3]);
                else
                    Delta = DecodeBool(&pbi->br, pbi->MvShortProbs[i][2]);
            }
        }
        else
        {
            // Long form: eight magnitude bits; bit 3 is implied when no higher bit is set.
            Delta = DecodeBool(&pbi->br, pbi->MvSizeProbs[i][0]);
            Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][1]) << 1;
            Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][2]) << 2;
            Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][7]) << 7;
            Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][6]) << 6;
            Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][5]) << 5;
            Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][4]) << 4;

            if (Delta & 0xF0)
                Delta += DecodeBool(&pbi->br, pbi->MvSizeProbs[i][3]) << 3;
            else
                Delta += 8;
        }

        if (Delta && DecodeBool(&pbi->br, pbi->MvSignProbs[i]))
            Delta = -Delta;

        if (i)
            mv->y = static_cast<short>(Delta + BaseY);
        else
            mv->x = static_cast<short>(Delta + BaseX);
    }
}

// The first two distinct non-zero vectors among the neighbours that use reference Frame. Type is
// 0 when both exist, 2 when only the nearest does and 1 when neither does.
void VP6_FindNearestandNextNearest(PB_INSTANCE* pbi, unsigned int MBrow, unsigned int MBcol,
                                   unsigned char Frame, int* Type)
{
    int i;
    unsigned int Offset;
    const unsigned int BaseMB = MBrow * pbi->MBCols + MBcol;
    MOTION_VECTOR ThisMv;
    MOTION_VECTOR Nearest;
    MOTION_VECTOR Near;
    int NearestIndex;
    int ThisType;

    Nearest.AsInt = 0;
    Near.AsInt = 0;
    ThisType = 1;

    for (i = 0; i < 12; i++)
    {
        Offset = pbi->mvNearOffset[i] + BaseMB;
        if (VP6_Mode2Frame[pbi->MbModes[Offset]] == Frame)
        {
            ThisMv.AsInt = pbi->MbMotionVectors[Offset].AsInt;
            if (ThisMv.AsInt)
            {
                Nearest.AsInt = ThisMv.AsInt;
                ThisType = 2;
                break;
            }
        }
    }

    NearestIndex = i;

    for (i = i + 1; i < 12; i++)
    {
        Offset = BaseMB + pbi->mvNearOffset[i];
        if (VP6_Mode2Frame[pbi->MbModes[Offset]] == Frame)
        {
            ThisMv.AsInt = pbi->MbMotionVectors[Offset].AsInt;
            if (ThisMv.AsInt != Nearest.AsInt && ThisMv.AsInt != 0)
            {
                Near.AsInt = ThisMv.AsInt;
                ThisType = 0;
                break;
            }
        }
    }

    if (Frame == 1)
    {
        *Type = ThisType;
        pbi->NearestMvIndex = NearestIndex;
        pbi->NearestInterMv.AsInt = Nearest.AsInt;
        pbi->NearInterMv.AsInt = Near.AsInt;
    }
    else
    {
        pbi->NearestGoldMvIndex = NearestIndex;
        pbi->NearestGoldMv.AsInt = Nearest.AsInt;
        pbi->NearGoldMv.AsInt = Near.AsInt;
    }
}

// ARTIST 0x82B5CCC0, 10,204 bytes: the Huffman token reader, the three transforms and the reconstruction are
// expanded here. Not exact: the order of the vector instructions in the transforms and the bit reader's reloads
// of its word still differ. The helper names HuffRead*, Idct* and PrefetchReference are ours.
void VP6_DecodeBlock(PB_INSTANCE* pbi, unsigned int /*MBrow*/, unsigned int /*MBcol*/, unsigned int bp)
{
    int Eob;
    const unsigned int CoeffOffset = bp * 64;

    if (pbi->UseHuffman)
        Eob = HuffReadTokens(pbi, pbi->Coeffs + CoeffOffset, pbi->CurrentPlane != 0);
    else
        Eob = VP6_ReadTokensPredictA(pbi, pbi->Coeffs + CoeffOffset, pbi->CurrentPlane != 0, &pbi->AboveContext->Token,
                                     &pbi->LeftContext->Token);

    VP6_PredictDC(pbi, bp, pbi->LastDc, pbi->AboveContext, pbi->LeftContext);

    // Leave this block's context for its neighbours.
    pbi->LeftContext->BlockMode = pbi->BlockMode[bp];
    pbi->AboveContext->BlockMode = pbi->LeftContext->BlockMode;
    pbi->LeftContext->Dc = pbi->Coeffs[CoeffOffset];
    pbi->AboveContext->Dc = pbi->LeftContext->Dc;
    pbi->LeftContext->Frame = static_cast<unsigned short>(VP6_Mode2Frame[pbi->Mode]);
    pbi->AboveContext->Frame = pbi->LeftContext->Frame;

    // Inverse transform into the residual, sized by how far the coefficients reach; then clear what was used.
    if (Eob <= 1)
    {
        IDct1(pbi->Coeffs + CoeffOffset, pbi->quantizer->DequantCoeffs[VP6_BlockToPlane[bp]], pbi->ReconDataBuffer);
        pbi->Coeffs[CoeffOffset] = 0;
    }
    else if (Eob <= 10)
    {
        __dcbt(0, KAU_IDCT_ZERO);
        IDct10(pbi->Coeffs + CoeffOffset, pbi->quantizer->FloatDequantCoeffs[VP6_BlockToPlane[bp]], pbi->ReconDataBuffer,
               pbi->FilterTmpBuffer);
        __int64* lpCoeffs = reinterpret_cast<__int64*>(pbi->Coeffs + CoeffOffset);
        lpCoeffs[0] = 0;
        lpCoeffs[1] = 0;
        reinterpret_cast<__int64*>(pbi->Coeffs + CoeffOffset)[2] = 0;
        reinterpret_cast<__int64*>(pbi->Coeffs + CoeffOffset)[4] = 0;
        reinterpret_cast<__int64*>(pbi->Coeffs + CoeffOffset)[6] = 0;
        pbi->Coeffs[CoeffOffset + 32] = 0;
    }
    else
    {
        IDctSlow(pbi->Coeffs + CoeffOffset, pbi->quantizer->FloatDequantCoeffs[VP6_BlockToPlane[bp]], pbi->ReconDataBuffer,
                 pbi->FilterTmpBuffer);
        __dcbz128(0, pbi->Coeffs + CoeffOffset);
    }

    VP6_ReconstructBlock(pbi, bp);
}

void VP6_DecodeMacroBlock(PB_INSTANCE* pbi, unsigned int MBrow, unsigned int MBcol)
{
    // Field coding flag, its probability skewed by the previous macroblock's choice.
    if (pbi->Configuration.Interlaced)
    {
        unsigned char lucProb = static_cast<unsigned char>(pbi->ProbInterlaced);
        if (MBcol > 3)
        {
            if (pbi->MbInterlaced)
                lucProb = static_cast<unsigned char>(lucProb - ((lucProb >> 1) & 0x7F));
            else
                lucProb = static_cast<unsigned char>(lucProb + ((256 - lucProb) >> 1));
        }
        pbi->MbInterlaced = nDecodeBool(&pbi->br, lucProb);
    }
    else
    {
        pbi->MbInterlaced = 0;
    }

    if (pbi->FrameType == 0)
    {
        pbi->Mode = KI_CODE_INTRA;
    }
    else
    {
        int liType;
        VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 1, &liType);

        const int liMode = VP6_DecodeMode(pbi, pbi->LastMode, liType);
        pbi->LastMode = liMode;
        pbi->MbModes[MBrow * pbi->MBCols + MBcol] = static_cast<signed char>(liMode);
        pbi->Mode = liMode;

        if (liMode == KI_CODE_INTER_FOURMV)
        {
            pbi->BlockMode[0] = VP6_DecodeBlockMode(pbi);
            pbi->BlockMode[1] = VP6_DecodeBlockMode(pbi);
            pbi->BlockMode[2] = VP6_DecodeBlockMode(pbi);
            pbi->BlockMode[3] = VP6_DecodeBlockMode(pbi);
            pbi->BlockMode[4] = KI_CODE_INTER_FOURMV;
            pbi->BlockMode[5] = KI_CODE_INTER_FOURMV;

            int liX = 0;
            int liY = 0;
            for (int liBlock = 0; liBlock < 4; ++liBlock)
            {
                if (pbi->BlockMode[liBlock] == KI_CODE_INTER_NO_MV)
                {
                    pbi->Mv[liBlock].x = 0;
                    pbi->Mv[liBlock].y = 0;
                }
                else if (pbi->BlockMode[liBlock] == KI_CODE_INTER_NEAREST_MV)
                {
                    pbi->Mv[liBlock].x = pbi->NearestInterMv.x;
                    pbi->Mv[liBlock].y = pbi->NearestInterMv.y;
                    liX += pbi->NearestInterMv.x;
                    liY += pbi->NearestInterMv.y;
                }
                else if (pbi->BlockMode[liBlock] == KI_CODE_INTER_NEAR_MV)
                {
                    pbi->Mv[liBlock].x = pbi->NearInterMv.x;
                    pbi->Mv[liBlock].y = pbi->NearInterMv.y;
                    liX += pbi->NearInterMv.x;
                    liY += pbi->NearInterMv.y;
                }
                else if (pbi->BlockMode[liBlock] == KI_CODE_INTER_PLUS_MV)
                {
                    MOTION_VECTOR lMv;
                    VP6_decodeMotionVector(pbi, &lMv, KI_CODE_INTER_PLUS_MV);
                    pbi->Mv[liBlock].x = lMv.x;
                    pbi->Mv[liBlock].y = lMv.y;
                    liX += lMv.x;
                    liY += lMv.y;
                }
            }

            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].x = pbi->Mv[3].x;
            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].y = pbi->Mv[3].y;

            // Chroma uses the rounded average of the four luma vectors.
            liX = (liX + (liX >= 0) + 1) >> 2;
            liY = (liY + (liY >= 0) + 1) >> 2;
            pbi->Mv[4].x = static_cast<short>(liX);
            pbi->Mv[4].y = static_cast<short>(liY);
            pbi->Mv[5].x = static_cast<short>(liX);
            pbi->Mv[5].y = static_cast<short>(liY);
        }
        else
        {
            MOTION_VECTOR lMv;
            int liX;
            int liY;
            switch (liMode)
            {
            case KI_CODE_INTER_PLUS_MV:
                VP6_decodeMotionVector(pbi, &lMv, KI_CODE_INTER_PLUS_MV);
                liX = lMv.x;
                liY = lMv.y;
                break;
            case KI_CODE_INTER_NEAREST_MV:
                liX = pbi->NearestInterMv.x;
                liY = pbi->NearestInterMv.y;
                break;
            case KI_CODE_INTER_NEAR_MV:
                liX = pbi->NearInterMv.x;
                liY = pbi->NearInterMv.y;
                break;
            case KI_CODE_GOLDEN_MV:
                VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 2, &liType);
                VP6_decodeMotionVector(pbi, &lMv, KI_CODE_GOLDEN_MV);
                liX = lMv.x;
                liY = lMv.y;
                break;
            case KI_CODE_GOLD_NEAREST_MV:
                VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 2, &liType);
                liX = pbi->NearestGoldMv.x;
                liY = pbi->NearestGoldMv.y;
                break;
            case KI_CODE_GOLD_NEAR_MV:
                VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 2, &liType);
                liX = pbi->NearGoldMv.x;
                liY = pbi->NearGoldMv.y;
                break;
            default:
                liX = 0;
                liY = 0;
                break;
            }

            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].x = static_cast<short>(liX);
            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].y = static_cast<short>(liY);
            for (int liBlock = 0; liBlock < 6; ++liBlock)
            {
                pbi->Mv[liBlock].x = static_cast<short>(liX);
                pbi->Mv[liBlock].y = static_cast<short>(liY);
                pbi->BlockMode[liBlock] = liMode;
            }
        }
    }

    // Luma: four 8x8 blocks; a field-coded macroblock interleaves its two fields, so the lower
    // blocks start one line down and every block steps two lines.
    int liLowerRowOffset;
    if (pbi->MbInterlaced == 0)
    {
        liLowerRowOffset = 8;
        pbi->ReconStride = pbi->Configuration.YStride;
    }
    else
    {
        pbi->ReconStride = pbi->Configuration.YStride * 2;
        liLowerRowOffset = 1;
    }

    pbi->CurrentStride = pbi->Configuration.YStride;
    pbi->CurrentPlane = 0;
    pbi->PixelRow = MBrow * 16;
    pbi->PixelColumn = MBcol * 16;
    const int liYOffset = pbi->PixelRow * pbi->CurrentStride + pbi->ReconYDataOffset + pbi->PixelColumn;
    pbi->ReconOffset = liYOffset;
    pbi->LastDc = pbi->LastDcValues[0];
    pbi->AboveContext = &pbi->AboveBlockContexts[0][MBcol * 2];
    pbi->LeftContext = &pbi->LeftBlockContexts[0];
    pbi->MvShift = 2;
    pbi->MvMask = 3;
    VP6_DecodeBlock(pbi, MBrow, MBcol, 0);

    pbi->LeftContext = &pbi->LeftBlockContexts[0];
    pbi->AboveContext = &pbi->AboveBlockContexts[0][MBcol * 2 + 1];
    pbi->ReconOffset += 8;
    pbi->PixelColumn += 8;
    VP6_DecodeBlock(pbi, MBrow, MBcol, 1);

    pbi->LeftContext = &pbi->LeftBlockContexts[1];
    pbi->ReconOffset = pbi->Configuration.YStride * liLowerRowOffset + liYOffset;
    pbi->AboveContext = &pbi->AboveBlockContexts[0][MBcol * 2];
    pbi->PixelColumn -= 8;
    pbi->PixelRow += liLowerRowOffset;
    VP6_DecodeBlock(pbi, MBrow, MBcol, 2);

    pbi->LeftContext = &pbi->LeftBlockContexts[1];
    pbi->AboveContext = &pbi->AboveBlockContexts[0][MBcol * 2 + 1];
    pbi->ReconOffset += 8;
    pbi->PixelColumn += 8;
    VP6_DecodeBlock(pbi, MBrow, MBcol, 3);

    // Chroma: one 8x8 block per plane.
    pbi->MvShift = 3;
    pbi->MvMask = 7;
    pbi->CurrentPlane = 1;
    pbi->CurrentStride = pbi->Configuration.UVStride;
    pbi->PixelRow = MBrow * 8;
    pbi->AboveContext = &pbi->AboveBlockContexts[1][MBcol];
    pbi->LeftContext = &pbi->LeftBlockContexts[2];
    pbi->LastDc = pbi->LastDcValues[1];
    pbi->PixelColumn = MBcol * 8;
    pbi->ReconStride = pbi->Configuration.UVStride;
    pbi->ReconOffset = pbi->PixelRow * pbi->Configuration.UVStride + pbi->ReconUDataOffset + pbi->PixelColumn;
    VP6_DecodeBlock(pbi, MBrow, MBcol, 4);

    pbi->LeftContext = &pbi->LeftBlockContexts[3];
    pbi->LastDc = pbi->LastDcValues[2];
    pbi->CurrentPlane = 2;
    pbi->AboveContext = &pbi->AboveBlockContexts[2][MBcol];
    pbi->ReconOffset = pbi->PixelRow * pbi->Configuration.UVStride + pbi->ReconVDataOffset + pbi->PixelColumn;
    VP6_DecodeBlock(pbi, MBrow, MBcol, 5);
}

}
