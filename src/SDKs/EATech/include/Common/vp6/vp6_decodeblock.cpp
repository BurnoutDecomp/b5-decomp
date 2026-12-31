// On2 VP6 decoder: one 8x8 block - its coefficient tokens (Huffman or arithmetic coded), DC
// prediction, the inverse transform and the reconstruction into the current frame.

// First: the library's kTimeoutNone (0x82149B00: 0xFFFFFFFF) stands in front of this object's tables. The word decides the padding
// between loMaskTbl_VP60 and the constants on the 128-byte line behind it.
#include "SDKs/EATech/eathread/eathread.h"
#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <ppcintrinsics.h>
#include <vectorintrinsics.h>

// This object's own tables: ARTIST reaches them and the vector constants from one anchor (r31 = 0x8214A150), so
// everything from 0x82149B38 on is one object. The compiler takes the last constant as the anchor only when a table
// stands before the band table, as VP6_DctRangeMinVals does at 0x82149B04.
extern "C"
{

// Smallest magnitude coded by each DCT token.
const unsigned int VP6_DctRangeMinVals[12] =
{
    0, 1, 2, 3, 4, 5, 7, 11,
    19, 35, 67, 0,
};

}

// 0x82149B38: band of each scan position for the Huffman-coded tokens.
static const int VP6_CoeffToHuffBand[65] =
{
    -1, 0, 1, 1, 1, 2, 2, 2,
    2, 2, 2, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3,
    3,
};

extern "C"
{

// Default coefficient band of each scan position, progressive frames.
const unsigned char VP6_DefaultScanBands[64] =
{
    0, 0, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 4, 4, 4,
    5, 5, 5, 5, 6, 6, 7, 7, 7, 7, 7, 8, 8, 9, 9, 9,
    9, 9, 9, 10, 10, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 12,
    12, 13, 13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15,
};

// Default coefficient band of each scan position, interlaced frames.
const unsigned char VP6_DefaultInterlacedScanBands[64] =
{
    0, 1, 0, 1, 1, 2, 5, 3, 2, 2, 2, 2, 4, 7, 8, 10,
    9, 7, 5, 4, 2, 3, 5, 6, 8, 9, 11, 12, 13, 12, 11, 10,
    9, 7, 5, 4, 6, 7, 9, 11, 12, 12, 13, 13, 14, 12, 11, 9,
    7, 9, 11, 12, 14, 14, 14, 15, 13, 11, 13, 15, 15, 15, 15, 15,
};

// Reference frame of each macroblock coding mode (0 intra, 1 previous, 2 golden).
const int VP6_Mode2Frame[16] =
{
    1, 0, 1, 1, 1, 2, 2, 1,
    2, 2,
};

}

// 0x82149D00: (1 << n) - 1 for n = 0..32.
static const unsigned int loMaskTbl_VP60[33] =
{
    0x00000000u, 0x00000001u, 0x00000003u, 0x00000007u, 0x0000000Fu, 0x0000001Fu, 0x0000003Fu, 0x0000007Fu,
    0x000000FFu, 0x000001FFu, 0x000003FFu, 0x000007FFu, 0x00000FFFu, 0x00001FFFu, 0x00003FFFu, 0x00007FFFu,
    0x0000FFFFu, 0x0001FFFFu, 0x0003FFFFu, 0x0007FFFFu, 0x000FFFFFu, 0x001FFFFFu, 0x003FFFFFu, 0x007FFFFFu,
    0x00FFFFFFu, 0x01FFFFFFu, 0x03FFFFFFu, 0x07FFFFFFu, 0x0FFFFFFFu, 0x1FFFFFFFu, 0x3FFFFFFFu, 0x7FFFFFFFu,
    0xFFFFFFFFu,
};

// An integer vector constant by its words: name and type of the X360 audio debug data.
union Vector4Int
{
    int mInt[4];
    __vector4 mVec;
};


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

    // The next big-endian word. An expression, not a function: a call's temporaries would turn the operands of
    // ARTIST's last addition round (0x82B5CDE0, 0x82B5CEC8, 0x82B5CF48). The name is ours.
    #define HUFF_LOAD_WORD(lpBytes) \
        ((((((lpBytes)[0] << 8) + (lpBytes)[1]) << 8) + (lpBytes)[2]) << 8) + (lpBytes)[3]

    // Peek the next 6 or 8 bits without consuming them (may look into the next word). With 32 bits left the
    // console's shift gives 0 and the mask covers the whole word (slw, 0x82B5CD48).
    __forceinline unsigned int HuffPeekBits(const HUFF_BIT_READER* br, unsigned int liBits)
    {
        unsigned int luCode = br->Value & ((1u << br->BitsLeft) - 1u);
        if (static_cast<unsigned int>(br->BitsLeft) >= liBits)
            return luCode >> (br->BitsLeft - liBits);
        luCode <<= 8;
        luCode |= *br->Position;
        return luCode >> (br->BitsLeft + 8 - liBits);
    }

    __forceinline void HuffConsume(HUFF_BIT_READER* br, int liBits)
    {
        br->BitsLeft -= liBits;
        if (br->BitsLeft < 0)
        {
            br->Value = HUFF_LOAD_WORD(br->Position);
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

        br->Value = HUFF_LOAD_WORD(br->Position);
        br->BitsLeft = 31;
        br->Position += 4;
        return br->Value >> 31;
    }

    // The bits still missing are counted down in the parameter: ARTIST keeps one register for both (0x82B5CFAC-0x82B5D018).
    __forceinline unsigned int HuffReadBits(HUFF_BIT_READER* br, int liBits)
    {
        unsigned int luHighBits = 0;
        br->Value &= loMaskTbl_VP60[br->BitsLeft];
        liBits -= br->BitsLeft;
        if (liBits > 0)
        {
            luHighBits = br->Value << liBits;
            liBits -= 32;
            br->Value = HUFF_LOAD_WORD(br->Position);
            br->Position += 4;
        }
        br->BitsLeft = -liBits;
        return (br->Value >> br->BitsLeft) | luHighBits;
    }

    // One token: six-bit look-ahead, then a bit-by-bit tree walk when the code is longer.
    __forceinline int HuffDecodeToken(HUFF_BIT_READER* br, const unsigned short* lpTable, const HUFF_NODE* lpTree)
    {
        const unsigned int luCode = HuffPeekBits(br, 6);
        HuffConsume(br, lpTable[luCode] >> 12);
        if (lpTable[luCode] & 1)
            return (lpTable[luCode] >> 1) & 0x1F;

        HUFF_CHILD lNode;
        lNode.Value = (lpTable[luCode] >> 1) & 0x1F;
        do
        {
            if (HuffReadBit(br))
                lNode = lpTree[lNode.Value].Right;
            else
                lNode = lpTree[lNode.Value].Left;
        } while (!lNode.Leaf);
        return lNode.Value;
    }

    // Huffman-coded tokens of one block, returning the end-of-block position. Runs of blocks with a
    // zero DC, or with no AC coefficient at all, are carried across blocks per plane.
    // A run is 1..74 in a short prefix code. The X360 audio debug data has no function for it: it is written
    // out in both places.
    __forceinline unsigned char HuffReadTokens(PB_INSTANCE* pbi, short* Coeffs, unsigned int liPlane)
    {
        HUFF_BIT_READER* br = &pbi->br3;
        unsigned int liPrec;
        int liPosition = 1;

        if (pbi->CurrentDcRunLen[liPlane] > 0)
        {
            --pbi->CurrentDcRunLen[liPlane];
            liPrec = 0;
        }
        else
        {
            const _DcUnpackLut& lEntry = pbi->DcUnpackLUT[liPlane][HuffPeekBits(br, 8)];
            if (lEntry.NumBitsToConsume)
            {
                HuffConsume(br, lEntry.NumBitsToConsume);
                if (lEntry.DctEobToken)
                    return pbi->EobOffsetTable[0];

                pbi->CurrentDcRunLen[liPlane] = lEntry.CurrentDcRunLen;
                liPrec = lEntry.Prec;
                Coeffs[0] = lEntry.Coeff;
            }
            else
            {
                const int liToken = HuffDecodeToken(br, pbi->DcHuffLUT[liPlane], pbi->DcHuffTree[liPlane]);
                int liValue = VP6_DctRangeMinVals[liToken];
                if (liToken == KI_DCT_EOB_TOKEN)
                    return pbi->EobOffsetTable[0];

                if (liToken == KI_ZERO_TOKEN)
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
                    pbi->CurrentDcRunLen[liPlane] = luRun - 1;
                    liPrec = 0;
                }
                else
                {
                    if (liToken > 4)
                    {
                        if (liToken <= 9)
                            liValue += HuffReadBits(br, liToken - 4);
                        else
                            liValue += HuffReadBits(br, 11);
                    }
                    const unsigned int luSign = HuffReadBit(br);
                    Coeffs[0] = static_cast<short>((liValue ^ -luSign) + luSign);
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
            const int liBand = VP6_CoeffToHuffBand[liPosition];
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
                    pbi->CurrentAc1RunLen[liPlane] = luRun - 1;
                }
                break;
            }
            else
            {
                if (liToken > 4)
                {
                    if (liToken <= 9)
                        liValue += HuffReadBits(br, liToken - 4);
                    else
                        liValue += HuffReadBits(br, 11);
                }
                const unsigned int luSign = HuffReadBit(br);
                Coeffs[pbi->ScanOrder[liPosition]] = static_cast<short>((liValue ^ -luSign) + luSign);
                liPrec = (liValue > 1) ? 2 : 1;
                ++liPosition;
            }
        } while (liPosition < 64);

        return pbi->EobOffsetTable[liPosition - 1];
    }

    // The three clearing functions: names and parameters from the X360 audio debug data.
    __forceinline void MemClear128(void* dest)
    {
        __dcbz128(0, dest);
    }

    __forceinline void MemClear16(void* dest)
    {
        static_cast<__int64*>(dest)[0] = 0;
        static_cast<__int64*>(dest)[1] = 0;
    }

    __forceinline void MemClear8(void* dest)
    {
        *static_cast<__int64*>(dest) = 0;
    }


}

// The reconstruction, the transforms and their constants stand behind the block decoder, as in the original: the X360 audio debug data lists the
// constants of the token readers first, then those of the reconstruction, then these, and the transforms at global scope.
__forceinline void VP6_ReconstructBlock(PB_INSTANCE* pbi, BLOCK_POSITION bp);
__forceinline void IDct1_Xenon(short* __restrict InputData, short* __restrict QuantCoeff, short* __restrict OutputData);
__forceinline void IDct10_Xenon(short* __restrict InputData, float* __restrict QuantMatrix, short* __restrict OutputData, int* __restrict TempBuffer);
__forceinline void IDctSlow_Xenon(short* __restrict InputData, float* __restrict QuantMatrix, short* __restrict OutputData, int* __restrict TempBuffer);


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
void VP6_PredictDC(PB_INSTANCE* pbi, BLOCK_POSITION bp, short* LastDc, BLOCK_CONTEXT* Above, BLOCK_CONTEXT* Left)
{
    const unsigned char Frame = static_cast<unsigned char>(VP6_Mode2Frame[pbi->mbi.Mode]);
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

    pbi->mbi.Coeffs[bp][0] += static_cast<short>(Acc);
    LastDc[Frame] = pbi->mbi.Coeffs[bp][0];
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
    unsigned int BaseX = 0;
    unsigned int BaseY = 0;

    if (Mode == KI_CODE_INTER_PLUS_MV)
    {
        if (pbi->mbi.NearestMvIndex < 2)
        {
            BaseX = pbi->mbi.NearestInterMVect.x;
            BaseY = pbi->mbi.NearestInterMVect.y;
        }
    }
    else
    {
        if (pbi->mbi.NearestGMvIndex < 2)
        {
            BaseX = pbi->mbi.NearestGoldMVect.x;
            BaseY = pbi->mbi.NearestGoldMVect.y;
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

        // The predicted component first, then the coded difference: ARTIST's additions 0x82B5C1E0 and 0x82B5C1EC name the
        // prediction first.
        if (i)
        {
            mv->y = static_cast<short>(BaseY);
            mv->y += static_cast<short>(Delta);
        }
        else
        {
            mv->x = static_cast<short>(BaseX);
            mv->x += static_cast<short>(Delta);
        }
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
        pbi->mbi.NearestMvIndex = NearestIndex;
        pbi->mbi.NearestInterMVect.AsInt = Nearest.AsInt;
        pbi->mbi.NearInterMVect.AsInt = Near.AsInt;
    }
    else
    {
        pbi->mbi.NearestGMvIndex = NearestIndex;
        pbi->mbi.NearestGoldMVect.AsInt = Nearest.AsInt;
        pbi->mbi.NearGoldMVect.AsInt = Near.AsInt;
    }
}

}

// ARTIST 0x82B5CCC0, 10,204 bytes: the Huffman token reader, the three transforms and the reconstruction are expanded here.
// The operand orders follow the
// amount of source the function holds, not the spelling of the expressions. The helper names HuffRead* and Idct* are ours, and so
// are the locals.
void VP6_DecodeBlock(PB_INSTANCE* pbi, unsigned int /*MBrow*/, unsigned int /*MBcol*/, BLOCK_POSITION bp)
{
    int Eob;
    _MACROBLOCK_INFO* mbi = &pbi->mbi;   // local of the debug data

    if (pbi->UseHuffman)
        Eob = HuffReadTokens(pbi, mbi->Coeffs[bp], mbi->Plane != 0);
    else
        Eob = VP6_ReadTokensPredictA(pbi, mbi->Coeffs[bp], mbi->Plane != 0, &mbi->Above->Token,
                                     &mbi->Left->Token);

    VP6_PredictDC(pbi, bp, mbi->LastDc, mbi->Above, mbi->Left);

    // Leave this block's context for its neighbours.
    mbi->Left->BlockMode = mbi->BlockMode[bp];
    mbi->Above->BlockMode = mbi->Left->BlockMode;
    mbi->Left->Dc = mbi->Coeffs[bp][0];
    mbi->Above->Dc = mbi->Left->Dc;
    mbi->Left->Frame = static_cast<unsigned short>(VP6_Mode2Frame[mbi->Mode]);
    mbi->Above->Frame = mbi->Left->Frame;

    // Inverse transform into the residual, sized by how far the coefficients reach; then clear what was used.
    if (Eob <= 1)
    {
        IDct1_Xenon(mbi->Coeffs[bp], pbi->quantizer->DequantCoeffs[VP6_BlockToPlane[bp]], pbi->ReconDataBuffer);
        mbi->Coeffs[bp][0] = 0;
    }
    else if (Eob <= 10)
    {
        extern const Vector4Int vZero_IDCT;
        __dcbt(0, &vZero_IDCT);
        IDct10_Xenon(mbi->Coeffs[bp], pbi->quantizer->FloatDequantCoeffs[VP6_BlockToPlane[bp]], pbi->ReconDataBuffer,
               pbi->tempAlignedBuffer);
        MemClear16(mbi->Coeffs[bp]);
        MemClear8(&mbi->Coeffs[bp][8]);
        MemClear8(&mbi->Coeffs[bp][16]);
        MemClear8(&mbi->Coeffs[bp][24]);
        mbi->Coeffs[bp][32] = 0;
    }
    else
    {
        IDctSlow_Xenon(mbi->Coeffs[bp], pbi->quantizer->FloatDequantCoeffs[VP6_BlockToPlane[bp]], pbi->ReconDataBuffer,
                 pbi->tempAlignedBuffer);
        MemClear128(mbi->Coeffs[bp]);
    }

    VP6_ReconstructBlock(pbi, bp);
}

extern "C"
{

void VP6_DecodeMacroBlock(PB_INSTANCE* pbi, unsigned int MBrow, unsigned int MBcol)
{
    // One set of locals for the whole function: with a second liX, liY, lMv and liBlock in the inner blocks the operands
    // of ARTIST's product at 0x82B5F92C come out the other way round.
    MOTION_VECTOR lMv;
    int liType;
    int liMode;
    int liBlock;
    int liX;
    int liY;
    int liLowerRowOffset;
    int liYOffset;

    // Field coding flag, its probability skewed by the previous macroblock's choice.
    if (pbi->Configuration.Interlaced)
    {
        unsigned char lucProb = static_cast<unsigned char>(pbi->ProbInterlaced);
        if (MBcol > 3)
        {
            if (pbi->mbi.Interlaced)
                lucProb = static_cast<unsigned char>(lucProb - ((lucProb >> 1) & 0x7F));
            else
                lucProb = static_cast<unsigned char>(lucProb + ((256 - lucProb) >> 1));
        }
        pbi->mbi.Interlaced = nDecodeBool(&pbi->br, lucProb);
    }
    else
    {
        pbi->mbi.Interlaced = 0;
    }

    if (pbi->FrameType == 0)
    {
        pbi->mbi.Mode = KI_CODE_INTRA;
    }
    else
    {
        VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 1, &liType);

        liMode = VP6_DecodeMode(pbi, pbi->LastMode, liType);
        pbi->LastMode = liMode;
        pbi->MbModes[MBrow * pbi->MBCols + MBcol] = static_cast<signed char>(liMode);
        pbi->mbi.Mode = liMode;

        if (liMode == KI_CODE_INTER_FOURMV)
        {
            pbi->mbi.BlockMode[0] = VP6_DecodeBlockMode(pbi);
            pbi->mbi.BlockMode[1] = VP6_DecodeBlockMode(pbi);
            pbi->mbi.BlockMode[2] = VP6_DecodeBlockMode(pbi);
            pbi->mbi.BlockMode[3] = VP6_DecodeBlockMode(pbi);
            pbi->mbi.BlockMode[4] = KI_CODE_INTER_FOURMV;
            pbi->mbi.BlockMode[5] = KI_CODE_INTER_FOURMV;

            liX = 0;
            liY = 0;
            for (liBlock = 0; liBlock < 4; ++liBlock)
            {
                if (pbi->mbi.BlockMode[liBlock] == KI_CODE_INTER_NO_MV)
                {
                    pbi->mbi.Mv[liBlock].x = 0;
                    pbi->mbi.Mv[liBlock].y = 0;
                }
                else if (pbi->mbi.BlockMode[liBlock] == KI_CODE_INTER_NEAREST_MV)
                {
                    pbi->mbi.Mv[liBlock].x = pbi->mbi.NearestInterMVect.x;
                    pbi->mbi.Mv[liBlock].y = pbi->mbi.NearestInterMVect.y;
                    liX += pbi->mbi.NearestInterMVect.x;
                    liY += pbi->mbi.NearestInterMVect.y;
                }
                else if (pbi->mbi.BlockMode[liBlock] == KI_CODE_INTER_NEAR_MV)
                {
                    pbi->mbi.Mv[liBlock].x = pbi->mbi.NearInterMVect.x;
                    pbi->mbi.Mv[liBlock].y = pbi->mbi.NearInterMVect.y;
                    liX += pbi->mbi.NearInterMVect.x;
                    liY += pbi->mbi.NearInterMVect.y;
                }
                else if (pbi->mbi.BlockMode[liBlock] == KI_CODE_INTER_PLUS_MV)
                {
                    VP6_decodeMotionVector(pbi, &lMv, KI_CODE_INTER_PLUS_MV);
                    pbi->mbi.Mv[liBlock].x = lMv.x;
                    pbi->mbi.Mv[liBlock].y = lMv.y;
                    liX += lMv.x;
                    liY += lMv.y;
                }
            }

            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].x = pbi->mbi.Mv[3].x;
            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].y = pbi->mbi.Mv[3].y;

            // Chroma uses the rounded average of the four luma vectors.
            liX = (liX + (liX >= 0) + 1) >> 2;
            liY = (liY + (liY >= 0) + 1) >> 2;
            pbi->mbi.Mv[4].x = static_cast<short>(liX);
            pbi->mbi.Mv[4].y = static_cast<short>(liY);
            pbi->mbi.Mv[5].x = static_cast<short>(liX);
            pbi->mbi.Mv[5].y = static_cast<short>(liY);
        }
        else
        {
            switch (liMode)
            {
            case KI_CODE_INTER_PLUS_MV:
                VP6_decodeMotionVector(pbi, &lMv, KI_CODE_INTER_PLUS_MV);
                liX = lMv.x;
                liY = lMv.y;
                break;
            case KI_CODE_INTER_NEAREST_MV:
                liX = pbi->mbi.NearestInterMVect.x;
                liY = pbi->mbi.NearestInterMVect.y;
                break;
            case KI_CODE_INTER_NEAR_MV:
                liX = pbi->mbi.NearInterMVect.x;
                liY = pbi->mbi.NearInterMVect.y;
                break;
            case KI_CODE_GOLDEN_MV:
                VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 2, &liType);
                VP6_decodeMotionVector(pbi, &lMv, KI_CODE_GOLDEN_MV);
                liX = lMv.x;
                liY = lMv.y;
                break;
            case KI_CODE_GOLD_NEAREST_MV:
                VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 2, &liType);
                liX = pbi->mbi.NearestGoldMVect.x;
                liY = pbi->mbi.NearestGoldMVect.y;
                break;
            case KI_CODE_GOLD_NEAR_MV:
                VP6_FindNearestandNextNearest(pbi, MBrow, MBcol, 2, &liType);
                liX = pbi->mbi.NearGoldMVect.x;
                liY = pbi->mbi.NearGoldMVect.y;
                break;
            default:
                liX = 0;
                liY = 0;
                break;
            }

            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].x = static_cast<short>(liX);
            pbi->MbMotionVectors[MBrow * pbi->MBCols + MBcol].y = static_cast<short>(liY);
            for (liBlock = 0; liBlock < 6; ++liBlock)
            {
                pbi->mbi.Mv[liBlock].x = static_cast<short>(liX);
                pbi->mbi.Mv[liBlock].y = static_cast<short>(liY);
                pbi->mbi.BlockMode[liBlock] = liMode;
            }
        }
    }

    // Luma: four 8x8 blocks; a field-coded macroblock interleaves its two fields, so the lower
    // blocks start one line down and every block steps two lines.
    if (pbi->mbi.Interlaced == 0)
    {
        liLowerRowOffset = 8;
        pbi->mbi.CurrentReconStride = pbi->Configuration.YStride;
    }
    else
    {
        pbi->mbi.CurrentReconStride = pbi->Configuration.YStride * 2;
        liLowerRowOffset = 1;
    }

    pbi->mbi.FrameReconStride = pbi->Configuration.YStride;
    pbi->mbi.Plane = 0;
    pbi->mbi.SourceY = MBrow * 16;
    pbi->mbi.SourceX = MBcol * 16;
    liYOffset = pbi->mbi.SourceY * pbi->mbi.FrameReconStride + pbi->ReconYDataOffset + pbi->mbi.SourceX;
    pbi->mbi.Recon = liYOffset;
    pbi->mbi.LastDc = pbi->LastDcValues[0];
    pbi->mbi.Above = &pbi->AboveBlockContexts[0][MBcol * 2];
    pbi->mbi.Left = &pbi->LeftBlockContexts[0];
    pbi->mbi.MvShift = 2;
    pbi->mbi.MvModMask = 3;
    VP6_DecodeBlock(pbi, MBrow, MBcol, TOP_LEFT_Y_BLOCK);

    pbi->mbi.Left = &pbi->LeftBlockContexts[0];
    pbi->mbi.Above = &pbi->AboveBlockContexts[0][MBcol * 2 + 1];
    pbi->mbi.Recon += 8;
    pbi->mbi.SourceX += 8;
    VP6_DecodeBlock(pbi, MBrow, MBcol, TOP_RIGHT_Y_BLOCK);

    pbi->mbi.Left = &pbi->LeftBlockContexts[1];
    pbi->mbi.Recon = pbi->Configuration.YStride * liLowerRowOffset + liYOffset;
    pbi->mbi.Above = &pbi->AboveBlockContexts[0][MBcol * 2];
    pbi->mbi.SourceX -= 8;
    pbi->mbi.SourceY += liLowerRowOffset;
    VP6_DecodeBlock(pbi, MBrow, MBcol, BOTTOM_LEFT_Y_BLOCK);

    pbi->mbi.Left = &pbi->LeftBlockContexts[1];
    pbi->mbi.Above = &pbi->AboveBlockContexts[0][MBcol * 2 + 1];
    pbi->mbi.Recon += 8;
    pbi->mbi.SourceX += 8;
    VP6_DecodeBlock(pbi, MBrow, MBcol, BOTTOM_RIGHT_Y_BLOCK);

    // Chroma: one 8x8 block per plane.
    pbi->mbi.MvShift = 3;
    pbi->mbi.MvModMask = 7;
    pbi->mbi.Plane = 1;
    pbi->mbi.Left = &pbi->LeftBlockContexts[2];
    pbi->mbi.FrameReconStride = pbi->Configuration.UVStride;
    pbi->mbi.SourceY = MBrow * 8;
    pbi->mbi.Above = &pbi->AboveBlockContexts[1][MBcol];
    pbi->mbi.LastDc = pbi->LastDcValues[1];
    pbi->mbi.SourceX = MBcol * 8;
    pbi->mbi.CurrentReconStride = pbi->Configuration.UVStride;
    pbi->mbi.Recon = pbi->mbi.SourceY * pbi->Configuration.UVStride + pbi->ReconUDataOffset + pbi->mbi.SourceX;
    VP6_DecodeBlock(pbi, MBrow, MBcol, U_BLOCK);

    pbi->mbi.Left = &pbi->LeftBlockContexts[3];
    pbi->mbi.LastDc = pbi->LastDcValues[2];
    pbi->mbi.Plane = 2;
    pbi->mbi.Above = &pbi->AboveBlockContexts[2][MBcol];
    pbi->mbi.Recon = pbi->mbi.SourceY * pbi->Configuration.UVStride + pbi->ReconVDataOffset + pbi->mbi.SourceX;
    VP6_DecodeBlock(pbi, MBrow, MBcol, V_BLOCK);
}

}

// Motion-compensated prediction. The PS3 build keeps VP6_PredictFilteredBlock out of line (0xE5B5D4).
__forceinline void VP6_PredictFilteredBlock(PB_INSTANCE* pbi, short* OutputPtr, BLOCK_POSITION bp)
{
    const int MvShift = pbi->mbi.MvShift;
    const int MvModMask = pbi->mbi.MvModMask;
    unsigned char* ReferenceFrame = pbi->LastFrameRecon;
    if (VP6_Mode2Frame[pbi->mbi.Mode] == KI_GOLDEN_FRAME)
        ReferenceFrame = pbi->GoldenFrame;
    const int Stride = pbi->mbi.FrameReconStride;
    // Whole-pixel part of the vector (rounded toward zero) and its sub-pixel fraction. ARTIST rounds the vector in
    // place and masks a copy (0x82B5F2D8-0x82B5F2FC).
    int MvX = pbi->mbi.Mv[bp].x;
    int MvY = pbi->mbi.Mv[bp].y;
    int ModX = MvX & MvModMask;
    int ModY = MvY & MvModMask;
    MvX += (MvX >> 31) & MvModMask;
    MvY += (MvY >> 31) & MvModMask;
    // Two locals for the whole-pixel steps (names ours): ARTIST finishes x before y (0x82B5F2D8 to 0x82B5F304).
    int liX = MvX >> MvShift;
    int liY = MvY >> MvShift;
    unsigned char* ReferencePtr = ReferenceFrame + liY * Stride + liX + pbi->mbi.Recon;
    int MotionOffset = 0;   // set behind the pointer: the compiler numbers the locals so, and adds the offset first (0x82B5F388)

    // Offset of the second reference sample towards the fraction.
    if (ModX)
        MotionOffset = (pbi->mbi.Mv[bp].x > 0 ? 1 : 0) * 2 - 1;
    if (ModY)
        MotionOffset += ((pbi->mbi.Mv[bp].y > 0 ? 1 : 0) * 2 - 1) * Stride;

    if (MotionOffset)
    {
        // Luma vectors are quarter-pel: double them to the eighth-pel tap index.
        if (bp < 4)
        {
            ModX <<= 1;
            ModY <<= 1;
        }

        unsigned char* FirstPtr;
        // The second pointer is the reference pointer itself, moved (0x82B5F384-0x82B5F390).
        if (MotionOffset > 0)
        {
            FirstPtr = ReferencePtr;
            ReferencePtr += MotionOffset;
        }
        else
        {
            FirstPtr = ReferencePtr + MotionOffset;
        }

        __dcbt(0, FirstPtr);
        __dcbt(Stride, FirstPtr);
        __dcbt(Stride * 2, FirstPtr);
        __dcbt(Stride * 3, FirstPtr);
        __dcbt(16, FirstPtr);
        __dcbt(Stride + 16, FirstPtr);
        __dcbt(Stride * 2 + 16, FirstPtr);
        __dcbt(Stride * 3 + 16, FirstPtr);
        FilterBlock_Xenon(FirstPtr, ReferencePtr, reinterpret_cast<unsigned short*>(OutputPtr), Stride, ModX, ModY, 0, pbi->tempAlignedBuffer);
    }
    else
    {
        UnpackBlock_C(ReferencePtr, OutputPtr, Stride);
    }
}

// The PS3 build keeps VP6_ReconstructBlock out of line (0xE5B8E8). It stands behind the block decoder and in front of the kernels,
// as in the original: ARTIST has the decoders (0x82B5AF98 to 0x82B5C208) in front of the kernels (0x82B5C330 to 0x82B5CAB0), and the
// X360 audio debug data has the same order. ARTIST keeps the two copying arms apart although they are alike (0x82B5F218,
// 0x82B5F418); our compiler does so only when each arm declares ScalarReconInter_Xenon itself. That place is inferred.
__forceinline void VP6_ReconstructBlock(PB_INSTANCE* pbi, BLOCK_POSITION bp)
{
    if (pbi->mbi.Mode == KI_CODE_INTER_NO_MV)
    {
        void ScalarReconInter_Xenon(unsigned char* __restrict ReconPtr, unsigned char* __restrict RefPtr, short* __restrict ChangePtr, unsigned int LineStep);
        unsigned int luRecon = pbi->mbi.Recon;   // the call below reads it again (0x82B5F260)
        __dcbt(0, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 2, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 3, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 4, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 5, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 6, pbi->LastFrameRecon + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 7, pbi->LastFrameRecon + luRecon);
        ScalarReconInter_Xenon(pbi->ThisFrameRecon + pbi->mbi.Recon, pbi->LastFrameRecon + pbi->mbi.Recon, pbi->ReconDataBuffer, pbi->mbi.CurrentReconStride);
    }
    else if (VP6_ModeUsesMC[pbi->mbi.Mode])
    {
        VP6_PredictFilteredBlock(pbi, pbi->PredictionBuffer, bp);
        ReconBlock_Xenon(pbi->PredictionBuffer, pbi->ReconDataBuffer, pbi->ThisFrameRecon + pbi->mbi.Recon,
                         pbi->mbi.CurrentReconStride);
    }
    else if (pbi->mbi.Mode == KI_CODE_USING_GOLDEN)
    {
        void ScalarReconInter_Xenon(unsigned char* __restrict ReconPtr, unsigned char* __restrict RefPtr, short* __restrict ChangePtr, unsigned int LineStep);
        unsigned int luRecon = pbi->mbi.Recon;   // read again at 0x82B5F460
        __dcbt(0, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 2, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 3, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 4, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 5, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 6, pbi->GoldenFrame + luRecon);
        __dcbt(pbi->mbi.CurrentReconStride * 7, pbi->GoldenFrame + luRecon);
        ScalarReconInter_Xenon(pbi->ThisFrameRecon + pbi->mbi.Recon, pbi->GoldenFrame + pbi->mbi.Recon, pbi->ReconDataBuffer, pbi->mbi.CurrentReconStride);
    }
    else
    {
        ScalarReconIntra_Xenon(pbi->ThisFrameRecon + pbi->mbi.Recon, reinterpret_cast<unsigned short*>(pbi->ReconDataBuffer), pbi->mbi.CurrentReconStride);
    }
}

// The vector filters and the reconstruction stand in this object too: ARTIST addresses their constants (0x82149E00-0x82149E70)
// and those of the transforms from one anchor, and the X360 audio debug data lists all of them in one module.
#include "SDKs/EATech/include/Common/vp6/vp6_recon_xenon.inl"

// Vector constants of the inverse transforms. ZERO has its own address load and is read twice (0x82B5DE48, 0x82B5DE6C,
// 0x82B5DE80): it is not static.
// The cosine factors are cos(n * pi / 16) * 65536; the ROW masks take
// a half row of the raster block (A columns 0-3, B columns 4-7) out of the zigzag-ordered coefficient vectors.
extern const Vector4Int vZero_IDCT = { { 0x00000000, 0x00000000, 0x00000000, 0x00000000 } };   // 0x82149E80
static const Vector4Int vConst15 = { { 0x0000000F, 0x0000000F, 0x0000000F, 0x0000000F } };   // 0x82149E90: 15, the rounding of a lone DC
static const Vector4Int vConst16 = { { 0x00000010, 0x00000010, 0x00000010, 0x00000010 } };   // 0x82149EA0: 16, after a multiplication by a cosine
static const Vector4Int vConst4 = { { 0x00000004, 0x00000004, 0x00000004, 0x00000004 } };   // 0x82149EB0: 4, after the second pass
static const Vector4Int vConst5 = { { 0x00000005, 0x00000005, 0x00000005, 0x00000005 } };   // 0x82149EC0: 5, after a lone DC
static const Vector4Int vIDCTAdjust = { { 0x00000008, 0x00000008, 0x00000008, 0x00000008 } };   // 0x82149ED0: 8, the rounding of the second pass
static const Vector4Int vC1S7 = { { 0x0000FB15, 0x0000FB15, 0x0000FB15, 0x0000FB15 } };   // 0x82149EE0: 64277
static const Vector4Int vC2S6 = { { 0x0000EC83, 0x0000EC83, 0x0000EC83, 0x0000EC83 } };   // 0x82149EF0: 60547
static const Vector4Int vC3S5 = { { 0x0000D4DB, 0x0000D4DB, 0x0000D4DB, 0x0000D4DB } };   // 0x82149F00: 54491
static const Vector4Int vC4S4 = { { 0x0000B505, 0x0000B505, 0x0000B505, 0x0000B505 } };   // 0x82149F10: 46341
static const Vector4Int vC5S3 = { { 0x00008E3A, 0x00008E3A, 0x00008E3A, 0x00008E3A } };   // 0x82149F20: 36410
static const Vector4Int vC6S2 = { { 0x000061F8, 0x000061F8, 0x000061F8, 0x000061F8 } };   // 0x82149F30: 25080
static const Vector4Int vC7S1 = { { 0x000031F1, 0x000031F1, 0x000031F1, 0x000031F1 } };   // 0x82149F40: 12785
static const Vector4Int vPermIndex1 = { { 0x00010203, 0x04050607, 0x10111213, 0x14151617 } };   // 0x82149F50: transpose: the high halves of both operands
static const Vector4Int vPermIndex2 = { { 0x08090A0B, 0x0C0D0E0F, 0x18191A1B, 0x1C1D1E1F } };   // 0x82149F60: transpose: the low halves
static const Vector4Int vPermCoeff_01_67 = { { 0x00010203, 0x04050607, 0x18191A1B, 0x1C1D1E1F } };   // 0x82149F70: the high half of the first operand, the low half of the second
static const Vector4Int vPermCoeff_row0_block0_1 = { { 0x00010203, 0x08090A0B, 0x0C0D0E0F, 0x14151617 } };   // 0x82149F80
static const Vector4Int vPermCoeff_row0_block1_1 = { { 0x08090A0B, 0x10111213, 0x14151617, 0x00000000 } };   // 0x82149F90
static const Vector4Int vPermCoeff_row0_block1_2 = { { 0x00010203, 0x04050607, 0x08090A0B, 0x1C1D1E1F } };   // 0x82149FA0
static const Vector4Int vPermCoeff_row1_block0_1 = { { 0x04050607, 0x00000000, 0x10111213, 0x1C1D1E1F } };   // 0x82149FB0
static const Vector4Int vPermCoeff_row1_block0_2 = { { 0x00010203, 0x10111213, 0x08090A0B, 0x0C0D0E0F } };   // 0x82149FC0
static const Vector4Int vPermCoeff_row1_block1_1 = { { 0x0C0D0E0F, 0x18191A1B, 0x00000000, 0x00000000 } };   // 0x82149FD0
static const Vector4Int vPermCoeff_row1_block1_2 = { { 0x00000000, 0x00000000, 0x08090A0B, 0x10111213 } };   // 0x82149FE0
static const Vector4Int vPermCoeff_row2_block0_1 = { { 0x04050607, 0x0C0D0E0F, 0x10111213, 0x00000000 } };   // 0x82149FF0
static const Vector4Int vPermCoeff_row2_block0_2 = { { 0x00010203, 0x04050607, 0x08090A0B, 0x18191A1B } };   // 0x8214A000
static const Vector4Int vPermCoeff_row2_block1_1 = { { 0x0C0D0E0F, 0x14151617, 0x00000000, 0x00000000 } };   // 0x8214A010
static const Vector4Int vPermCoeff_row2_block1_2 = { { 0x00000000, 0x00000000, 0x04050607, 0x10111213 } };   // 0x8214A020
static const Vector4Int vPermCoeff_row3_block0_1 = { { 0x08090A0B, 0x14151617, 0x00000000, 0x00000000 } };   // 0x8214A030
static const Vector4Int vPermCoeff_row3_block0_2 = { { 0x00000000, 0x00000000, 0x04050607, 0x10111213 } };   // 0x8214A040
static const Vector4Int vPermCoeff_row3_block1_1 = { { 0x00010203, 0x18191A1B, 0x00000000, 0x00000000 } };   // 0x8214A050
static const Vector4Int vPermCoeff_row3_block1_2 = { { 0x00000000, 0x00000000, 0x0C0D0E0F, 0x14151617 } };   // 0x8214A060
static const Vector4Int vPermCoeff_row4_block0_1 = { { 0x08090A0B, 0x10111213, 0x00000000, 0x00000000 } };   // 0x8214A070
static const Vector4Int vPermCoeff_row4_block0_2 = { { 0x00000000, 0x00000000, 0x04050607, 0x1C1D1E1F } };   // 0x8214A080
static const Vector4Int vPermCoeff_row4_block1_1 = { { 0x0C0D0E0F, 0x18191A1B, 0x00000000, 0x00000000 } };   // 0x8214A090
static const Vector4Int vPermCoeff_row4_block1_2 = { { 0x00000000, 0x00000000, 0x08090A0B, 0x14151617 } };   // 0x8214A0A0
static const Vector4Int vPermCoeff_row5_block0_1 = { { 0x0C0D0E0F, 0x18191A1B, 0x00000000, 0x00000000 } };   // 0x8214A0B0
static const Vector4Int vPermCoeff_row5_block0_2 = { { 0x00000000, 0x00000000, 0x08090A0B, 0x10111213 } };   // 0x8214A0C0
static const Vector4Int vPermCoeff_row5_block1_1 = { { 0x04050607, 0x00000000, 0x10111213, 0x18191A1B } };   // 0x8214A0D0
static const Vector4Int vPermCoeff_row5_block1_2 = { { 0x00010203, 0x1C1D1E1F, 0x08090A0B, 0x0C0D0E0F } };   // 0x8214A0E0
static const Vector4Int vPermCoeff_row6_block0_1 = { { 0x0C0D0E0F, 0x14151617, 0x00000000, 0x00000000 } };   // 0x8214A0F0
static const Vector4Int vPermCoeff_row6_block0_2 = { { 0x00000000, 0x00000000, 0x04050607, 0x10111213 } };   // 0x8214A100
static const Vector4Int vPermCoeff_row6_block1_1 = { { 0x00010203, 0x0C0D0E0F, 0x1C1D1E1F, 0x00000000 } };   // 0x8214A110
static const Vector4Int vPermCoeff_row6_block1_2 = { { 0x00010203, 0x04050607, 0x08090A0B, 0x18191A1B } };   // 0x8214A120
static const Vector4Int vPermCoeff_row7_block0_1 = { { 0x00010203, 0x18191A1B, 0x1C1D1E1F, 0x00000000 } };   // 0x8214A130
static const Vector4Int vPermCoeff_row7_block0_2 = { { 0x00010203, 0x04050607, 0x08090A0B, 0x14151617 } };   // 0x8214A140
static const Vector4Int vPermCoeff_row7_block1_1 = { { 0x08090A0B, 0x10111213, 0x14151617, 0x1C1D1E1F } };   // 0x8214A150

// ---- the inverse transforms ------------------------------------------------------------
// ARTIST has no copy of them: it expands all three in VP6_DecodeBlock (0x82B5DC50-0x82B5DCF0,
// 0x82B5DD04-0x82B5E36C, 0x82B5E3D4-0x82B5F1F0).


// The products with the 16.16 cosine factors, taken in float and truncated: names and parameters from the X360 audio
// debug data (a_times_b_shifted, .._plus_.., .._minus_..).
__forceinline __vector4 a_times_b_shifted(__vector4 a, __vector4 b)
{
    return __vsraw(__vctsxs(__vmulfp(__vcfsx(a, 0), __vcfsx(b, 0)), 0), vConst16.mVec);
}

// Both are written with a_times_b_shifted: the debug data gives each a single line (:308, :313), and only then does the block decoder
// hold enough for ARTIST's operand orders.
__forceinline __vector4 a_times_b_plus_c_times_d_shifted(__vector4 a, __vector4 b, __vector4 c, __vector4 d)
{
    return __vaddsws(a_times_b_shifted(a, b), a_times_b_shifted(c, d));
}

__forceinline __vector4 a_times_b_minus_c_times_d_shifted(__vector4 a, __vector4 b, __vector4 c, __vector4 d)
{
    return __vsubsws(a_times_b_shifted(a, b), a_times_b_shifted(c, d));
}

// Every vector access of the transforms goes through __lvx / __stvx. Plausible, not proven: the X360 audio debug data types the
// parameters int*, short* and float*, not __vector4*, and the exact kernels of this object use the intrinsics on such pointers. The
// instructions are the same with vector pointers.
__forceinline void IdctPack(const __vector4* Ip, short* ReconData)
{
    __stvx(__vpkswss(__lvx(Ip, 0), __lvx(Ip, 16)), ReconData, 0);
    __stvx(__vpkswss(__lvx(Ip, 32), __lvx(Ip, 48)), ReconData, 16);
    __stvx(__vpkswss(__lvx(Ip, 64), __lvx(Ip, 80)), ReconData, 32);
    __stvx(__vpkswss(__lvx(Ip, 96), __lvx(Ip, 112)), ReconData, 48);
    __stvx(__vpkswss(__lvx(Ip, 128), __lvx(Ip, 144)), ReconData, 64);
    __stvx(__vpkswss(__lvx(Ip, 160), __lvx(Ip, 176)), ReconData, 80);
    __stvx(__vpkswss(__lvx(Ip, 192), __lvx(Ip, 208)), ReconData, 96);
    __stvx(__vpkswss(__lvx(Ip, 224), __lvx(Ip, 240)), ReconData, 112);
}

// A block with a DC only.
__forceinline void IDct1_Xenon(short* __restrict InputData, short* __restrict QuantCoeff, short* __restrict OutputData)
{
    __vector4 lDc = __lvx(InputData, 0);
    __vector4 lQuant = __lvx(QuantCoeff, 0);
    lDc = __vupkhsh(lDc);
    lQuant = __vupkhsh(lQuant);
    lDc = __vcfsx(lDc, 0);
    lQuant = __vcfsx(lQuant, 0);
    lDc = __vmulfp(lDc, lQuant);
    lDc = __vctsxs(lDc, 0);
    lDc = __vaddsws(lDc, vConst15.mVec);
    lDc = __vsraw(lDc, vConst5.mVec);
    lDc = __vspltw(lDc, 0);
    lDc = __vpkswss(lDc, lDc);
    __stvx(lDc, OutputData, 0);
    __stvx(lDc, OutputData, 16);
    __stvx(lDc, OutputData, 32);
    __stvx(lDc, OutputData, 48);
    __stvx(lDc, OutputData, 64);
    __stvx(lDc, OutputData, 80);
    __stvx(lDc, OutputData, 96);
    __stvx(lDc, OutputData, 112);
}

// The four rows that the ten-coefficient transform fills, turned into eight: two blocks of four words. Name and order of the
// statements from the X360 audio debug data (Matrix_Transpose_IDCT10, two blocks of eight statements); the locals' names are ours.
// The second block sets its pointers from the parameters again, as Matrix_Transpose does (0x82B5DFB8, 0x82B5DFEC).
__forceinline void Matrix_Transpose_IDCT10(int* __restrict lpSource, int* __restrict lpDest)
{
    int* lpIn = lpSource;
    int* lpOut = lpDest;
    __vector4 lFirst;
    __vector4 lSecond;
    lFirst = __vmrghw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrghw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 0);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 32);
    lFirst = __vmrglw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrglw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 64);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 96);
    lpIn = lpSource + 32;
    lpOut = lpDest + 4;
    lFirst = __vmrghw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrghw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 0);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 32);
    lFirst = __vmrglw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrglw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 64);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 96);
}

// The dequantisation of the first ten coefficients: name, parameters and the two dcbz128 inside from the X360 audio debug data
// (dequant_10_Xenon, :566, :567). Compiled alone it has the debug data's 192 bytes and its line tags at the same offsets.
__forceinline void dequant_10_Xenon(float* __restrict dequant_coeffs, short* __restrict quantized_list, int* __restrict DCT_block)
{
    int liCoeff = 0;
    int liDequant = 0;
    __dcbz128(0, DCT_block);
    __dcbz128(128, DCT_block);

    // Row by row with the variables of IDctSlow_Xenon: one for the loaded row and one pair each for the unpacked halves, the converted
    // ones and the factors, set again for the second row, and one for every product. ARTIST copies the row for each half that it
    // unpacks (0x82B5DD70, 0x82B5DD74, 0x82B5DD80), and only this set gives its registers from there to 0x82B5DDE0. The names are ours.
    __vector4 lRow;
    __vector4 lUnpackedHigh, lUnpackedLow;
    __vector4 lFloatHigh, lFloatLow;
    __vector4 lQuantHigh, lQuantLow;
    __vector4 lScaled0, lScaled1, lScaled2;
    __vector4 lCoeff0, lCoeff1, lCoeff2;
    lRow = __lvx(quantized_list, liCoeff);
    liCoeff += 16;
    lUnpackedLow = __vupklsh(lRow);
    lUnpackedHigh = __vupkhsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled0 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled1 = __vmulfp(lFloatLow, lQuantLow);
    liDequant += 32;
    lCoeff0 = __vctsxs(lScaled0, 0);
    lCoeff1 = __vctsxs(lScaled1, 0);

    lRow = __lvx(quantized_list, liCoeff);
    liCoeff += 16;
    lUnpackedHigh = __vupkhsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lScaled2 = __vmulfp(lFloatHigh, lQuantHigh);
    liDequant += 32;
    lCoeff2 = __vctsxs(lScaled2, 0);

    __stvx(__vperm(lCoeff0, lCoeff2, vPermCoeff_row0_block0_1.mVec), DCT_block, 0);
    __stvx(__vperm(__vperm(lCoeff0, lCoeff2, vPermCoeff_row1_block0_1.mVec), lCoeff1, vPermCoeff_row1_block0_2.mVec), DCT_block, 32);
    __stvx(__vperm(lCoeff1, vZero_IDCT.mVec, vPermCoeff_row2_block0_1.mVec), DCT_block, 64);
    __stvx(__vperm(lCoeff1, vZero_IDCT.mVec, vPermCoeff_row3_block0_1.mVec), DCT_block, 96);
}

// A block whose coefficients end within the first ten scan positions.
__forceinline void IDct10_Xenon(short* __restrict InputData, float* __restrict QuantMatrix, short* __restrict OutputData, int* __restrict TempBuffer)
{
    int* lpTmp = TempBuffer;
    dequant_10_Xenon(QuantMatrix, InputData, lpTmp);
    // Both passes are written out here: the X360 audio debug data gives IDct10_Xenon their lines (:654 to :784) and its module
    // has no function for them. Rows 4 to 7 are zero. The names are ours.
    __vector4 A, B, C, D, Ad, Bd, Cd, Dd, E, G, H, Ed, Gd, Add, Bdd, Fd, Hd;
    A = a_times_b_shifted(vC1S7.mVec, __lvx(lpTmp, 32));
    B = a_times_b_shifted(vC7S1.mVec, __lvx(lpTmp, 32));
    C = a_times_b_shifted(vC3S5.mVec, __lvx(lpTmp, 96));
    D = a_times_b_shifted(vC5S3.mVec, __lvx(lpTmp, 96));

    Ad = a_times_b_shifted(vC4S4.mVec, __vsubsws(A, C));
    Bd = a_times_b_shifted(vC4S4.mVec, __vaddsws(B, D));
    Cd = __vaddsws(A, C);
    Dd = __vsubsws(B, D);

    E = a_times_b_shifted(vC4S4.mVec, __lvx(lpTmp, 0));
    G = a_times_b_shifted(vC2S6.mVec, __lvx(lpTmp, 64));
    H = a_times_b_shifted(vC6S2.mVec, __lvx(lpTmp, 64));

    Ed = __vsubsws(E, G);
    Gd = __vaddsws(E, G);
    Add = __vaddsws(E, Ad);
    Bdd = __vsubsws(Bd, H);
    Fd = __vsubsws(E, Ad);
    Hd = __vaddsws(Bd, H);

    __stvx(__vaddsws(Gd, Cd), lpTmp, 0);
    __stvx(__vsubsws(Gd, Cd), lpTmp, 224);
    __stvx(__vaddsws(Add, Hd), lpTmp, 32);
    __stvx(__vsubsws(Add, Hd), lpTmp, 64);
    __stvx(__vaddsws(Ed, Dd), lpTmp, 96);
    __stvx(__vsubsws(Ed, Dd), lpTmp, 128);
    __stvx(__vaddsws(Fd, Bdd), lpTmp, 160);
    __stvx(__vsubsws(Fd, Bdd), lpTmp, 192);

    Matrix_Transpose_IDCT10(TempBuffer, TempBuffer + 64);
    int* lpOut = TempBuffer + 64;

    // The second pass rounds and scales down by sixteen, in place. The four roundings stand behind the last sum: the X360 audio
    // debug data has the outputs of these two passes five lines later than those of the first pass (:779 for the output 15), and
    // only that place gives ARTIST's order from 0x82B5E178 on.
    A = a_times_b_shifted(vC1S7.mVec, __lvx(lpOut, 32));
    B = a_times_b_shifted(vC7S1.mVec, __lvx(lpOut, 32));
    C = a_times_b_shifted(vC3S5.mVec, __lvx(lpOut, 96));
    D = a_times_b_shifted(vC5S3.mVec, __lvx(lpOut, 96));

    Ad = a_times_b_shifted(vC4S4.mVec, __vsubsws(A, C));
    Bd = a_times_b_shifted(vC4S4.mVec, __vaddsws(B, D));
    Cd = __vaddsws(A, C);
    Dd = __vsubsws(B, D);

    E = a_times_b_shifted(vC4S4.mVec, __lvx(lpOut, 0));
    G = a_times_b_shifted(vC2S6.mVec, __lvx(lpOut, 64));
    H = a_times_b_shifted(vC6S2.mVec, __lvx(lpOut, 64));

    Ed = __vsubsws(E, G);
    Gd = __vaddsws(E, G);
    Add = __vaddsws(E, Ad);
    Bdd = __vsubsws(Bd, H);
    Fd = __vsubsws(E, Ad);
    Hd = __vaddsws(Bd, H);

    // The rounding of the four sums, in statements of their own.
    Gd = __vaddsws(Gd, vIDCTAdjust.mVec);
    Add = __vaddsws(Add, vIDCTAdjust.mVec);
    Ed = __vaddsws(Ed, vIDCTAdjust.mVec);
    Fd = __vaddsws(Fd, vIDCTAdjust.mVec);

    __stvx(__vsraw(__vaddsws(Gd, Cd), vConst4.mVec), lpOut, 0);
    __stvx(__vsraw(__vsubsws(Gd, Cd), vConst4.mVec), lpOut, 224);
    __stvx(__vsraw(__vaddsws(Add, Hd), vConst4.mVec), lpOut, 32);
    __stvx(__vsraw(__vsubsws(Add, Hd), vConst4.mVec), lpOut, 64);
    __stvx(__vsraw(__vaddsws(Ed, Dd), vConst4.mVec), lpOut, 96);
    __stvx(__vsraw(__vsubsws(Ed, Dd), vConst4.mVec), lpOut, 128);
    __stvx(__vsraw(__vaddsws(Fd, Bdd), vConst4.mVec), lpOut, 160);
    __stvx(__vsraw(__vsubsws(Fd, Bdd), vConst4.mVec), lpOut, 192);

    A = a_times_b_shifted(vC1S7.mVec, __lvx(lpOut, 48));
    B = a_times_b_shifted(vC7S1.mVec, __lvx(lpOut, 48));
    C = a_times_b_shifted(vC3S5.mVec, __lvx(lpOut, 112));
    D = a_times_b_shifted(vC5S3.mVec, __lvx(lpOut, 112));

    Ad = a_times_b_shifted(vC4S4.mVec, __vsubsws(A, C));
    Bd = a_times_b_shifted(vC4S4.mVec, __vaddsws(B, D));
    Cd = __vaddsws(A, C);
    Dd = __vsubsws(B, D);

    E = a_times_b_shifted(vC4S4.mVec, __lvx(lpOut, 16));
    G = a_times_b_shifted(vC2S6.mVec, __lvx(lpOut, 80));
    H = a_times_b_shifted(vC6S2.mVec, __lvx(lpOut, 80));

    Ed = __vsubsws(E, G);
    Gd = __vaddsws(E, G);
    Add = __vaddsws(E, Ad);
    Bdd = __vsubsws(Bd, H);
    Fd = __vsubsws(E, Ad);
    Hd = __vaddsws(Bd, H);

    // The rounding of the four sums, in statements of their own.
    Gd = __vaddsws(Gd, vIDCTAdjust.mVec);
    Add = __vaddsws(Add, vIDCTAdjust.mVec);
    Ed = __vaddsws(Ed, vIDCTAdjust.mVec);
    Fd = __vaddsws(Fd, vIDCTAdjust.mVec);

    __stvx(__vsraw(__vaddsws(Gd, Cd), vConst4.mVec), lpOut, 16);
    __stvx(__vsraw(__vsubsws(Gd, Cd), vConst4.mVec), lpOut, 240);
    __stvx(__vsraw(__vaddsws(Add, Hd), vConst4.mVec), lpOut, 48);
    __stvx(__vsraw(__vsubsws(Add, Hd), vConst4.mVec), lpOut, 80);
    __stvx(__vsraw(__vaddsws(Ed, Dd), vConst4.mVec), lpOut, 112);
    __stvx(__vsraw(__vsubsws(Ed, Dd), vConst4.mVec), lpOut, 144);
    __stvx(__vsraw(__vaddsws(Fd, Bdd), vConst4.mVec), lpOut, 176);
    __stvx(__vsraw(__vsubsws(Fd, Bdd), vConst4.mVec), lpOut, 208);
    IdctPack(reinterpret_cast<const __vector4*>(lpOut), OutputData);
}

// Eight rows of eight words, in four blocks of four words. Name and order of the statements from the X360 audio debug data
// (Matrix_Transpose, four blocks of eight statements); the locals' names are ours. Each block sets its pointers from the
// parameters again (0x82B5ECBC, 0x82B5ECF0, 0x82B5ED24, 0x82B5ED44).
__forceinline void Matrix_Transpose(int* __restrict lpSource, int* __restrict lpDest)
{
    int* lpIn = lpSource;
    int* lpOut = lpDest;
    __vector4 lFirst;
    __vector4 lSecond;
    lFirst = __vmrghw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrghw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 0);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 32);
    lFirst = __vmrglw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrglw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 64);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 96);
    lpIn = lpSource + 4;
    lpOut = lpDest + 32;
    lFirst = __vmrghw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrghw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 0);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 32);
    lFirst = __vmrglw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrglw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 64);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 96);
    lpIn = lpSource + 32;
    lpOut = lpDest + 4;
    lFirst = __vmrghw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrghw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 0);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 32);
    lFirst = __vmrglw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrglw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 64);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 96);
    lpIn = lpSource + 36;
    lpOut = lpDest + 36;
    lFirst = __vmrghw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrghw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 0);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 32);
    lFirst = __vmrglw(__lvx(lpIn, 0), __lvx(lpIn, 32));
    lSecond = __vmrglw(__lvx(lpIn, 64), __lvx(lpIn, 96));
    __stvx(__vperm(lFirst, lSecond, vPermIndex1.mVec), lpOut, 64);
    __stvx(__vperm(lFirst, lSecond, vPermIndex2.mVec), lpOut, 96);
}

// The dequantisation of all 64 coefficients (dequant_slow_Xenon of the X360 audio debug data).
__forceinline void dequant_slow_Xenon(float* __restrict dequant_coeffs, short* __restrict quantized_list, int* __restrict DCT_block)
{
    int liCoeff = 0;
    int liDequant = 0;
    __dcbz128(0, DCT_block);
    __dcbz128(128, DCT_block);

    // Row by row: the line tags of dequant_slow_Xenon in the X360 audio debug data stand six lines apart (:158 :164 :170 :176 :188),
    // then in pairs from :214 to :242, which fits eight rows and the sixteen outputs behind them. One row variable and one pair each
    // for the unpacked halves, the converted ones and the factors, set again for every row: ARTIST copies a row for each half it
    // unpacks (0x82B5E43C, 0x82B5E458, 0x82B5E4D0, 0x82B5E508, 0x82B5E5CC). It begins outputs 1, 8 and 0 between rows 5 and 6
    // (0x82B5E5AC to 0x82B5E60C), which only this set of variables gives, with one for every product. The names are ours.
    __vector4 lRow;
    __vector4 lUnpackedHigh, lUnpackedLow;
    __vector4 lFloatHigh, lFloatLow;
    __vector4 lQuantHigh, lQuantLow;
    __vector4 lScaled0, lScaled1, lScaled2, lScaled3, lScaled4, lScaled5, lScaled6, lScaled7, lScaled8, lScaled9, lScaled10, lScaled11, lScaled12, lScaled13, lScaled14, lScaled15;
    __vector4 lCoeff0, lCoeff1, lCoeff2, lCoeff3, lCoeff4, lCoeff5, lCoeff6, lCoeff7, lCoeff8, lCoeff9, lCoeff10, lCoeff11, lCoeff12, lCoeff13, lCoeff14, lCoeff15;
    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled0 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled1 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff0 = __vctsxs(lScaled0, 0);
    lCoeff1 = __vctsxs(lScaled1, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled2 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled3 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff2 = __vctsxs(lScaled2, 0);
    lCoeff3 = __vctsxs(lScaled3, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled4 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled5 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff4 = __vctsxs(lScaled4, 0);
    lCoeff5 = __vctsxs(lScaled5, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled6 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled7 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff6 = __vctsxs(lScaled6, 0);
    lCoeff7 = __vctsxs(lScaled7, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled8 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled9 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff8 = __vctsxs(lScaled8, 0);
    lCoeff9 = __vctsxs(lScaled9, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled10 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled11 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff10 = __vctsxs(lScaled10, 0);
    lCoeff11 = __vctsxs(lScaled11, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled12 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled13 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff12 = __vctsxs(lScaled12, 0);
    lCoeff13 = __vctsxs(lScaled13, 0);
    liCoeff += 16;
    liDequant += 32;

    lRow = __lvx(quantized_list, liCoeff);
    lUnpackedHigh = __vupkhsh(lRow);
    lUnpackedLow = __vupklsh(lRow);
    lFloatHigh = __vcfsx(lUnpackedHigh, 0);
    lFloatLow = __vcfsx(lUnpackedLow, 0);
    lQuantHigh = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 0);
    lQuantLow = __lvx(reinterpret_cast<const char*>(dequant_coeffs) + liDequant, 16);
    lScaled14 = __vmulfp(lFloatHigh, lQuantHigh);
    lScaled15 = __vmulfp(lFloatLow, lQuantLow);
    lCoeff14 = __vctsxs(lScaled14, 0);
    lCoeff15 = __vctsxs(lScaled15, 0);
    liCoeff += 16;
    liDequant += 32;

    // Each output is stored; the dequantisation of the debug data takes the scratch buffer itself (dequant_slow_Xenon).
    __stvx(__vperm(lCoeff0, lCoeff2, vPermCoeff_row0_block0_1.mVec), DCT_block, 0);
    __stvx(__vperm(__vperm(lCoeff2, lCoeff5, vPermCoeff_row0_block1_1.mVec), lCoeff8, vPermCoeff_row0_block1_2.mVec), DCT_block, 16);
    __stvx(__vperm(__vperm(lCoeff0, lCoeff2, vPermCoeff_row1_block0_1.mVec), lCoeff1, vPermCoeff_row1_block0_2.mVec), DCT_block, 32);
    __stvx(__vperm(__vperm(lCoeff4, lCoeff5, vPermCoeff_row1_block1_1.mVec), __vperm(lCoeff8, lCoeff9, vPermCoeff_row1_block1_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 48);
    __stvx(__vperm(__vperm(lCoeff1, lCoeff3, vPermCoeff_row2_block0_1.mVec), lCoeff4, vPermCoeff_row2_block0_2.mVec), DCT_block, 64);
    __stvx(__vperm(__vperm(lCoeff5, lCoeff8, vPermCoeff_row2_block1_1.mVec), __vperm(lCoeff9, lCoeff12, vPermCoeff_row2_block1_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 80);
    __stvx(__vperm(__vperm(lCoeff1, lCoeff3, vPermCoeff_row3_block0_1.mVec), __vperm(lCoeff4, lCoeff6, vPermCoeff_row3_block0_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 96);
    __stvx(__vperm(__vperm(lCoeff8, lCoeff9, vPermCoeff_row3_block1_1.mVec), __vperm(lCoeff11, lCoeff12, vPermCoeff_row3_block1_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 112);
    __stvx(__vperm(__vperm(lCoeff3, lCoeff4, vPermCoeff_row4_block0_1.mVec), __vperm(lCoeff6, lCoeff7, vPermCoeff_row4_block0_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 128);
    __stvx(__vperm(__vperm(lCoeff9, lCoeff11, vPermCoeff_row4_block1_1.mVec), __vperm(lCoeff12, lCoeff14, vPermCoeff_row4_block1_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 144);
    __stvx(__vperm(__vperm(lCoeff3, lCoeff6, vPermCoeff_row5_block0_1.mVec), __vperm(lCoeff7, lCoeff10, vPermCoeff_row5_block0_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 160);
    __stvx(__vperm(__vperm(lCoeff11, lCoeff14, vPermCoeff_row5_block1_1.mVec), lCoeff12, vPermCoeff_row5_block1_2.mVec), DCT_block, 176);
    __stvx(__vperm(__vperm(lCoeff6, lCoeff7, vPermCoeff_row6_block0_1.mVec), __vperm(lCoeff10, lCoeff11, vPermCoeff_row6_block0_2.mVec), vPermCoeff_01_67.mVec), DCT_block, 192);
    __stvx(__vperm(__vperm(lCoeff13, lCoeff14, vPermCoeff_row6_block1_1.mVec), lCoeff15, vPermCoeff_row6_block1_2.mVec), DCT_block, 208);
    __stvx(__vperm(__vperm(lCoeff7, lCoeff10, vPermCoeff_row7_block0_1.mVec), lCoeff13, vPermCoeff_row7_block0_2.mVec), DCT_block, 224);
    __stvx(__vperm(lCoeff13, lCoeff15, vPermCoeff_row7_block1_1.mVec), DCT_block, 240);
}

__forceinline void IDctSlow_Xenon(short* __restrict InputData, float* __restrict QuantMatrix, short* __restrict OutputData, int* __restrict TempBuffer)
{
    int* lpTmp = TempBuffer;
    dequant_slow_Xenon(QuantMatrix, InputData, lpTmp);
    // Both passes are written out here, as in IDct10_Xenon.
    __vector4 A, B, C, D, Ad, Bd, Cd, Dd, E, F, G, H, Ed, Gd, Add, Bdd, Fd, Hd;
    A = a_times_b_plus_c_times_d_shifted(vC1S7.mVec, __lvx(lpTmp, 32), vC7S1.mVec, __lvx(lpTmp, 224));
    B = a_times_b_minus_c_times_d_shifted(vC7S1.mVec, __lvx(lpTmp, 32), vC1S7.mVec, __lvx(lpTmp, 224));
    C = a_times_b_plus_c_times_d_shifted(vC3S5.mVec, __lvx(lpTmp, 96), vC5S3.mVec, __lvx(lpTmp, 160));
    D = a_times_b_minus_c_times_d_shifted(vC3S5.mVec, __lvx(lpTmp, 160), vC5S3.mVec, __lvx(lpTmp, 96));

    Ad = a_times_b_shifted(vC4S4.mVec, __vsubsws(A, C));
    Bd = a_times_b_shifted(vC4S4.mVec, __vsubsws(B, D));
    Cd = __vaddsws(A, C);
    Dd = __vaddsws(B, D);

    E = a_times_b_shifted(vC4S4.mVec, __vaddsws(__lvx(lpTmp, 0), __lvx(lpTmp, 128)));
    F = a_times_b_shifted(vC4S4.mVec, __vsubsws(__lvx(lpTmp, 0), __lvx(lpTmp, 128)));
    G = a_times_b_plus_c_times_d_shifted(vC2S6.mVec, __lvx(lpTmp, 64), vC6S2.mVec, __lvx(lpTmp, 192));
    H = a_times_b_minus_c_times_d_shifted(vC6S2.mVec, __lvx(lpTmp, 64), vC2S6.mVec, __lvx(lpTmp, 192));

    Ed = __vsubsws(E, G);
    Gd = __vaddsws(E, G);
    Add = __vaddsws(F, Ad);
    Bdd = __vsubsws(Bd, H);
    Fd = __vsubsws(F, Ad);
    Hd = __vaddsws(Bd, H);

    __stvx(__vaddsws(Gd, Cd), lpTmp, 0);
    __stvx(__vsubsws(Gd, Cd), lpTmp, 224);
    __stvx(__vaddsws(Add, Hd), lpTmp, 32);
    __stvx(__vsubsws(Add, Hd), lpTmp, 64);
    __stvx(__vaddsws(Ed, Dd), lpTmp, 96);
    __stvx(__vsubsws(Ed, Dd), lpTmp, 128);
    __stvx(__vaddsws(Fd, Bdd), lpTmp, 160);
    __stvx(__vsubsws(Fd, Bdd), lpTmp, 192);
    A = a_times_b_plus_c_times_d_shifted(vC1S7.mVec, __lvx(lpTmp, 48), vC7S1.mVec, __lvx(lpTmp, 240));
    B = a_times_b_minus_c_times_d_shifted(vC7S1.mVec, __lvx(lpTmp, 48), vC1S7.mVec, __lvx(lpTmp, 240));
    C = a_times_b_plus_c_times_d_shifted(vC3S5.mVec, __lvx(lpTmp, 112), vC5S3.mVec, __lvx(lpTmp, 176));
    D = a_times_b_minus_c_times_d_shifted(vC3S5.mVec, __lvx(lpTmp, 176), vC5S3.mVec, __lvx(lpTmp, 112));

    Ad = a_times_b_shifted(vC4S4.mVec, __vsubsws(A, C));
    Bd = a_times_b_shifted(vC4S4.mVec, __vsubsws(B, D));
    Cd = __vaddsws(A, C);
    Dd = __vaddsws(B, D);

    E = a_times_b_shifted(vC4S4.mVec, __vaddsws(__lvx(lpTmp, 16), __lvx(lpTmp, 144)));
    F = a_times_b_shifted(vC4S4.mVec, __vsubsws(__lvx(lpTmp, 16), __lvx(lpTmp, 144)));
    G = a_times_b_plus_c_times_d_shifted(vC2S6.mVec, __lvx(lpTmp, 80), vC6S2.mVec, __lvx(lpTmp, 208));
    H = a_times_b_minus_c_times_d_shifted(vC6S2.mVec, __lvx(lpTmp, 80), vC2S6.mVec, __lvx(lpTmp, 208));

    Ed = __vsubsws(E, G);
    Gd = __vaddsws(E, G);
    Add = __vaddsws(F, Ad);
    Bdd = __vsubsws(Bd, H);
    Fd = __vsubsws(F, Ad);
    Hd = __vaddsws(Bd, H);

    __stvx(__vaddsws(Gd, Cd), lpTmp, 16);
    __stvx(__vsubsws(Gd, Cd), lpTmp, 240);
    __stvx(__vaddsws(Add, Hd), lpTmp, 48);
    __stvx(__vsubsws(Add, Hd), lpTmp, 80);
    __stvx(__vaddsws(Ed, Dd), lpTmp, 112);
    __stvx(__vsubsws(Ed, Dd), lpTmp, 144);
    __stvx(__vaddsws(Fd, Bdd), lpTmp, 176);
    __stvx(__vsubsws(Fd, Bdd), lpTmp, 208);
    Matrix_Transpose(TempBuffer, TempBuffer + 64);
    int* lpOut = TempBuffer + 64;
    // The passes behind the transpose have variables of their own (plausible: only then is every word ARTIST's).
    __vector4 A2, B2, C2, D2, Ad2, Bd2, Cd2, Dd2, E2, F2, G2, H2, Ed2, Gd2, Add2, Bdd2, Fd2, Hd2;
    A2 = a_times_b_plus_c_times_d_shifted(vC1S7.mVec, __lvx(lpOut, 32), vC7S1.mVec, __lvx(lpOut, 224));
    B2 = a_times_b_minus_c_times_d_shifted(vC7S1.mVec, __lvx(lpOut, 32), vC1S7.mVec, __lvx(lpOut, 224));
    C2 = a_times_b_plus_c_times_d_shifted(vC3S5.mVec, __lvx(lpOut, 96), vC5S3.mVec, __lvx(lpOut, 160));
    D2 = a_times_b_minus_c_times_d_shifted(vC3S5.mVec, __lvx(lpOut, 160), vC5S3.mVec, __lvx(lpOut, 96));

    Ad2 = a_times_b_shifted(vC4S4.mVec, __vsubsws(A2, C2));
    Bd2 = a_times_b_shifted(vC4S4.mVec, __vsubsws(B2, D2));
    Cd2 = __vaddsws(A2, C2);
    Dd2 = __vaddsws(B2, D2);

    E2 = a_times_b_shifted(vC4S4.mVec, __vaddsws(__lvx(lpOut, 0), __lvx(lpOut, 128)));
    F2 = a_times_b_shifted(vC4S4.mVec, __vsubsws(__lvx(lpOut, 0), __lvx(lpOut, 128)));
    G2 = a_times_b_plus_c_times_d_shifted(vC2S6.mVec, __lvx(lpOut, 64), vC6S2.mVec, __lvx(lpOut, 192));
    H2 = a_times_b_minus_c_times_d_shifted(vC6S2.mVec, __lvx(lpOut, 64), vC2S6.mVec, __lvx(lpOut, 192));

    Ed2 = __vsubsws(E2, G2);
    Gd2 = __vaddsws(E2, G2);
    Add2 = __vaddsws(F2, Ad2);
    Bdd2 = __vsubsws(Bd2, H2);
    Fd2 = __vsubsws(F2, Ad2);
    Hd2 = __vaddsws(Bd2, H2);

    // The rounding of the four sums, in statements of their own.
    Gd2 = __vaddsws(Gd2, vIDCTAdjust.mVec);
    Add2 = __vaddsws(Add2, vIDCTAdjust.mVec);
    Ed2 = __vaddsws(Ed2, vIDCTAdjust.mVec);
    Fd2 = __vaddsws(Fd2, vIDCTAdjust.mVec);

    __stvx(__vsraw(__vaddsws(Gd2, Cd2), vConst4.mVec), lpOut, 0);
    __stvx(__vsraw(__vsubsws(Gd2, Cd2), vConst4.mVec), lpOut, 224);
    __stvx(__vsraw(__vaddsws(Add2, Hd2), vConst4.mVec), lpOut, 32);
    __stvx(__vsraw(__vsubsws(Add2, Hd2), vConst4.mVec), lpOut, 64);
    __stvx(__vsraw(__vaddsws(Ed2, Dd2), vConst4.mVec), lpOut, 96);
    __stvx(__vsraw(__vsubsws(Ed2, Dd2), vConst4.mVec), lpOut, 128);
    __stvx(__vsraw(__vaddsws(Fd2, Bdd2), vConst4.mVec), lpOut, 160);
    __stvx(__vsraw(__vsubsws(Fd2, Bdd2), vConst4.mVec), lpOut, 192);
    A2 = a_times_b_plus_c_times_d_shifted(vC1S7.mVec, __lvx(lpOut, 48), vC7S1.mVec, __lvx(lpOut, 240));
    B2 = a_times_b_minus_c_times_d_shifted(vC7S1.mVec, __lvx(lpOut, 48), vC1S7.mVec, __lvx(lpOut, 240));
    C2 = a_times_b_plus_c_times_d_shifted(vC3S5.mVec, __lvx(lpOut, 112), vC5S3.mVec, __lvx(lpOut, 176));
    D2 = a_times_b_minus_c_times_d_shifted(vC3S5.mVec, __lvx(lpOut, 176), vC5S3.mVec, __lvx(lpOut, 112));

    Ad2 = a_times_b_shifted(vC4S4.mVec, __vsubsws(A2, C2));
    Bd2 = a_times_b_shifted(vC4S4.mVec, __vsubsws(B2, D2));
    Cd2 = __vaddsws(A2, C2);
    Dd2 = __vaddsws(B2, D2);

    E2 = a_times_b_shifted(vC4S4.mVec, __vaddsws(__lvx(lpOut, 16), __lvx(lpOut, 144)));
    F2 = a_times_b_shifted(vC4S4.mVec, __vsubsws(__lvx(lpOut, 16), __lvx(lpOut, 144)));
    G2 = a_times_b_plus_c_times_d_shifted(vC2S6.mVec, __lvx(lpOut, 80), vC6S2.mVec, __lvx(lpOut, 208));
    H2 = a_times_b_minus_c_times_d_shifted(vC6S2.mVec, __lvx(lpOut, 80), vC2S6.mVec, __lvx(lpOut, 208));

    Ed2 = __vsubsws(E2, G2);
    Gd2 = __vaddsws(E2, G2);
    Add2 = __vaddsws(F2, Ad2);
    Bdd2 = __vsubsws(Bd2, H2);
    Fd2 = __vsubsws(F2, Ad2);
    Hd2 = __vaddsws(Bd2, H2);

    // The rounding of the four sums, in statements of their own.
    Gd2 = __vaddsws(Gd2, vIDCTAdjust.mVec);
    Add2 = __vaddsws(Add2, vIDCTAdjust.mVec);
    Ed2 = __vaddsws(Ed2, vIDCTAdjust.mVec);
    Fd2 = __vaddsws(Fd2, vIDCTAdjust.mVec);

    __stvx(__vsraw(__vaddsws(Gd2, Cd2), vConst4.mVec), lpOut, 16);
    __stvx(__vsraw(__vsubsws(Gd2, Cd2), vConst4.mVec), lpOut, 240);
    __stvx(__vsraw(__vaddsws(Add2, Hd2), vConst4.mVec), lpOut, 48);
    __stvx(__vsraw(__vsubsws(Add2, Hd2), vConst4.mVec), lpOut, 80);
    __stvx(__vsraw(__vaddsws(Ed2, Dd2), vConst4.mVec), lpOut, 112);
    __stvx(__vsraw(__vsubsws(Ed2, Dd2), vConst4.mVec), lpOut, 144);
    __stvx(__vsraw(__vaddsws(Fd2, Bdd2), vConst4.mVec), lpOut, 176);
    __stvx(__vsraw(__vsubsws(Fd2, Bdd2), vConst4.mVec), lpOut, 208);
    IdctPack(reinterpret_cast<const __vector4*>(lpOut), OutputData);
}
