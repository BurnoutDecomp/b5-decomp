// On2 VP6 decoder: one 8x8 block - its coefficient tokens (Huffman or arithmetic coded), DC
// prediction, the inverse transform and the reconstruction into the current frame.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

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

    const unsigned int KU_ZERO_TOKEN = 0;
    const unsigned int KU_DCT_EOB_TOKEN = 11;


    // Reference frame codes of VP6_Mode2Frame.
    const int KI_GOLDEN_FRAME = 2;

    // ---- the Huffman partition's bit reader ------------------------------------------------

    // Peek the next 6 or 8 bits without consuming them (may look into the next word).
    inline unsigned int HuffPeekBits(const HUFF_BIT_READER* br, int liBits)
    {
        const unsigned int luValid = br->Value & (Vp6Slw(1u, static_cast<unsigned int>(br->BitsLeft)) - 1u);
        if (static_cast<unsigned int>(br->BitsLeft) >= static_cast<unsigned int>(liBits))
            return Vp6Srw(luValid, static_cast<unsigned int>(br->BitsLeft - liBits));
        return Vp6Srw((luValid << 8) | *br->Position, static_cast<unsigned int>(br->BitsLeft + 8 - liBits));
    }

    inline void HuffConsume(HUFF_BIT_READER* br, int liBits)
    {
        br->BitsLeft -= liBits;
        if (br->BitsLeft < 0)
        {
            const unsigned char* lpWord = br->Position;
            br->BitsLeft += 32;
            br->Position = lpWord + 4;
            br->Value = Vp6ReadBigEndian32(lpWord);
        }
    }

    inline unsigned int HuffReadBit(HUFF_BIT_READER* br)
    {
        if (br->BitsLeft != 0)
        {
            --br->BitsLeft;
            return (br->Value >> br->BitsLeft) & 1;
        }

        const unsigned char* lpWord = br->Position;
        br->BitsLeft = 31;
        br->Position = lpWord + 4;
        br->Value = Vp6ReadBigEndian32(lpWord);
        return br->Value >> 31;
    }

    inline unsigned int HuffReadBits(HUFF_BIT_READER* br, int liBits)
    {
        br->Value &= VP6_LoMaskTbl[br->BitsLeft];

        unsigned int luHighBits = 0;
        int liMissing = liBits - br->BitsLeft;
        if (liMissing > 0)
        {
            luHighBits = br->Value << liMissing;
            liMissing -= 32;
            const unsigned char* lpWord = br->Position;
            br->Position = lpWord + 4;
            br->Value = Vp6ReadBigEndian32(lpWord);
        }

        br->BitsLeft = -liMissing;
        return (br->Value >> br->BitsLeft) | luHighBits;
    }

    // One token: six-bit look-ahead, then a bit-by-bit tree walk when the code is longer.
    unsigned int HuffDecodeToken(HUFF_BIT_READER* br, const unsigned short* lpTable, const HUFF_NODE* lpTree)
    {
        const unsigned int lEntry = lpTable[HuffPeekBits(br, 6)];
        HuffConsume(br, (lEntry >> 12));
        if ((lEntry & 1))
            return ((lEntry >> 1) & 0x7FF) & 0x1F;

        HUFF_CHILD lNode;
        lNode.Value = ((lEntry >> 1) & 0x7FF) & 0x1F;
        do
        {
            const unsigned int luBit = HuffReadBit(br);
            const unsigned int luIndex = lNode.Value;
            lNode = luBit ? lpTree[luIndex].Right : lpTree[luIndex].Left;
        } while (!lNode.Leaf);
        return lNode.Value;
    }

    // Length of a run of blocks: 1..74 in a short prefix code.
    int HuffReadRunLength(HUFF_BIT_READER* br)
    {
        int liRun = static_cast<int>(HuffReadBits(br, 2)) + 1;
        if (liRun == 3)
        {
            liRun = static_cast<int>(HuffReadBits(br, 2)) + 3;
        }
        else if (liRun == 4)
        {
            if (HuffReadBit(br))
                liRun = static_cast<int>(HuffReadBits(br, 6)) + 11;
            else
                liRun = static_cast<int>(HuffReadBits(br, 2)) + 7;
        }
        return liRun;
    }

    // Magnitude of a value token: its smallest value plus the extra bits.
    int HuffReadTokenValue(HUFF_BIT_READER* br, unsigned int luToken)
    {
        int liValue = VP6_DctRangeMinVals[luToken];
        if (luToken > 4)
        {
            if (luToken <= 9)
                liValue += static_cast<int>(HuffReadBits(br, static_cast<int>(luToken) - 4));
            else
                liValue += static_cast<int>(HuffReadBits(br, 11));
        }
        return liValue;
    }

    // Huffman-coded tokens of one block, returning the end-of-block position. Runs of blocks with a
    // zero DC, or with no AC coefficient at all, are carried across blocks per plane.
    unsigned char HuffReadTokens(PB_INSTANCE* pbi, short* Coeffs, int liPlane)
    {
        HUFF_BIT_READER* br = &pbi->br3;
        int liPrec;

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
                const unsigned int luToken = HuffDecodeToken(br, pbi->DcHuffLUT[liPlane], pbi->DcHuffTree[liPlane]);
                if (luToken == KU_DCT_EOB_TOKEN)
                    return pbi->EobOffsetTable[0];

                if (luToken == KU_ZERO_TOKEN)
                {
                    pbi->CurrentDcRunLen[liPlane] = HuffReadRunLength(br) - 1;
                    liPrec = 0;
                }
                else
                {
                    const int liValue = HuffReadTokenValue(br, luToken);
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

        int liPosition = 1;
        do
        {
            const int liBand = VP6_CoeffToHuffBand[liPosition];
            const unsigned int luToken = HuffDecodeToken(br, pbi->AcHuffLUT[liPrec][liPlane][liBand],
                                                         pbi->AcHuffTree[liPrec][liPlane][liBand]);

            if (luToken == KU_ZERO_TOKEN)
            {
                const int liRunClass = (liPosition >= 6) ? 1 : 0;
                const unsigned int luRunToken =
                    HuffDecodeToken(br, pbi->ZeroHuffLUT[liRunClass], pbi->ZeroHuffTree[liRunClass]);
                if (luRunToken < 8)
                    liPosition = static_cast<int>(luRunToken) + liPosition + 1;
                else
                    liPosition = static_cast<int>(HuffReadBits(br, 6)) + liPosition + 8 + 1;
                liPrec = 0;
            }
            else if (luToken == KU_DCT_EOB_TOKEN)
            {
                if (liPosition == 1)
                    pbi->CurrentAc1RunLen[liPlane] = HuffReadRunLength(br) - 1;
                break;
            }
            else
            {
                const int liValue = HuffReadTokenValue(br, luToken);
                const int liSign = static_cast<int>(HuffReadBit(br));
                Coeffs[pbi->ScanOrder[liPosition]] = static_cast<short>((liValue ^ -liSign) + liSign);
                liPrec = (liValue > 1) ? 2 : 1;
                ++liPosition;
            }
        } while (liPosition < 64);

        return pbi->EobOffsetTable[liPosition - 1];
    }
}

extern "C"
{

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

void VP6_DecodeBlock(PB_INSTANCE* pbi, unsigned int /*MBrow*/, unsigned int /*MBcol*/, unsigned int bp)
{
    short* lpCoeffs = pbi->Coeffs + bp * 64;

    unsigned char lucEob;
    if (pbi->UseHuffman)
    {
        lucEob = HuffReadTokens(pbi, lpCoeffs, pbi->CurrentPlane != 0 ? 1 : 0);
    }
    else
    {
        lucEob = VP6_ReadTokensPredictA(pbi, lpCoeffs, pbi->CurrentPlane != 0 ? 1u : 0u,
                                        &pbi->AboveContext->Token, &pbi->LeftContext->Token);
    }

    VP6_PredictDC(pbi, bp, pbi->LastDc, pbi->AboveContext, pbi->LeftContext);

    // Leave this block's context for its neighbours.
    pbi->LeftContext->BlockMode = pbi->BlockMode[bp];
    pbi->AboveContext->BlockMode = pbi->LeftContext->BlockMode;
    pbi->LeftContext->Dc = lpCoeffs[0];
    pbi->AboveContext->Dc = pbi->LeftContext->Dc;
    pbi->LeftContext->Frame = static_cast<unsigned short>(VP6_Mode2Frame[pbi->Mode]);
    pbi->AboveContext->Frame = pbi->LeftContext->Frame;

    // Inverse transform into the residual, sized by how far the coefficients reach.
    const unsigned int luPlane = VP6_BlockToPlane[bp];
    if (lucEob <= 1)
    {
        IDct1_Xenon(lpCoeffs, pbi->quantizer->DequantCoeffs[luPlane], pbi->ReconDataBuffer);
    }
    else if (lucEob <= 10)
    {
        IDct10_Xenon(lpCoeffs, pbi->quantizer->FloatDequantCoeffs[luPlane], pbi->ReconDataBuffer,
                     static_cast<unsigned char*>(pbi->FilterTmpBuffer));
    }
    else
    {
        IDctSlow_Xenon(lpCoeffs, pbi->quantizer->FloatDequantCoeffs[luPlane], pbi->ReconDataBuffer,
                       static_cast<unsigned char*>(pbi->FilterTmpBuffer));
    }

    // Reconstruction.
    const int liMode = pbi->Mode;
    unsigned char* lpDest = pbi->ThisFrameRecon + pbi->ReconOffset;

    if (liMode == KI_CODE_INTER_NO_MV)
    {
        ScalarReconInter_Xenon(lpDest, pbi->LastFrameRecon + pbi->ReconOffset, pbi->ReconDataBuffer,
                               pbi->ReconStride);
    }
    else if (VP6_ModeUsesMC[liMode])
    {
        unsigned char* lpReference = (VP6_Mode2Frame[liMode] == KI_GOLDEN_FRAME) ? pbi->GoldenFrame : pbi->LastFrameRecon;
        const int liStride = pbi->CurrentStride;
        const int liMask = pbi->MvMask;
        const int liShift = pbi->MvShift;

        // Whole-pixel part of the vector (rounded toward zero) and its sub-pixel fraction.
        const int liMvX = pbi->Mv[bp].x;
        const int liMvY = pbi->Mv[bp].y;
        const int liPixelX = (liMvX + ((liMvX >> 31) & liMask)) >> liShift;
        const int liPixelY = (liMvY + ((liMvY >> 31) & liMask)) >> liShift;
        int liFractionX = liMvX & liMask;
        int liFractionY = liMvY & liMask;

        const unsigned char* lpSource = lpReference + liPixelY * liStride + liPixelX + pbi->ReconOffset;

        // Offset of the second reference sample towards the fraction.
        int liFilterOffset = 0;
        if (liFractionX)
            liFilterOffset = (pbi->Mv[bp].x > 0 ? 1 : 0) * 2 - 1;
        if (liFractionY)
            liFilterOffset += ((pbi->Mv[bp].y > 0 ? 1 : 0) * 2 - 1) * liStride;

        if (liFilterOffset != 0)
        {
            // Luma vectors are quarter-pel: double them to the eighth-pel tap index.
            if (bp < 4)
            {
                liFractionX <<= 1;
                liFractionY <<= 1;
            }

            const unsigned char* lpFirst;
            const unsigned char* lpSecond;
            if (liFilterOffset > 0)
            {
                lpFirst = lpSource;
                lpSecond = lpSource + liFilterOffset;
            }
            else
            {
                lpFirst = lpSource + liFilterOffset;
                lpSecond = lpSource;
            }

            FilterBlock_Xenon(lpFirst, lpSecond, pbi->PredictionBuffer, liStride, liFractionX, liFractionY, 0,
                              static_cast<float*>(pbi->FilterTmpBuffer));
        }
        else
        {
            UnpackBlock_C(const_cast<unsigned char*>(lpSource), pbi->PredictionBuffer, liStride);
        }

        ReconBlock_Xenon(pbi->PredictionBuffer, pbi->ReconDataBuffer, lpDest, pbi->ReconStride);
    }
    else if (liMode == KI_CODE_USING_GOLDEN)
    {
        ScalarReconInter_Xenon(lpDest, pbi->GoldenFrame + pbi->ReconOffset, pbi->ReconDataBuffer, pbi->ReconStride);
    }
    else
    {
        ScalarReconIntra_Xenon(lpDest, pbi->ReconDataBuffer, pbi->ReconStride);
    }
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
