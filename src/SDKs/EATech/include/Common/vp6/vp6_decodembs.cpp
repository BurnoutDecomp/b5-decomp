// On2 VP6 decoder: the scan order, the frame's coefficient probabilities, the block contexts, the
// arithmetic-coded coefficient tokens and the macroblock loop. ARTIST holds them together at
// 0x82B59AE0-0x82B5ABF0: VP6_DecodeFrameMbs keeps the row it published through VP6_DecodeMbRow in a
// register across VP6_ResetLeftContext (0x82B5ABA8), which only a callee of the same object allows.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <cstring>

namespace
{
    const int KI_DCT_TOKENS = 12;        // ZERO, ONE .. CATEGORY6, end-of-block
    const int KI_ZERO_RUN_TOKENS = 9;

}

extern "C"
{

// ARTIST 0x82B59A60: this object's own copy of VP6_DecodeBool128, for the coefficient signs.
int nDecodeBool128(BOOL_CODER* br)
{
    unsigned int luRange = br->range;
    unsigned int luValue = br->value;
    int liCount = br->count;

    const unsigned int luSplit = (luRange + 1) >> 1;
    const unsigned int luBigSplit = luSplit << 24;
    const unsigned int liBit = (luValue >= luBigSplit);

    luRange = liBit ? luRange - luSplit : luSplit;
    luValue = liBit ? luValue - luBigSplit : luValue;
    luValue <<= 1;
    luRange <<= 1;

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

// Scan order from the band of each coefficient (bands in order, raster order within a band), and
// the end-of-block position each scan position implies.
void BuildScanOrder(PB_INSTANCE* pbi, const unsigned char* ScanBands)
{
    unsigned int luScanPosition = 1;
    pbi->ModifiedScanOrder[0] = 0;
    for (unsigned int luBand = 0; luBand < 16; ++luBand)
    {
        for (unsigned int luCoeff = 1; luCoeff < 64; ++luCoeff)
        {
            if (ScanBands[luCoeff] == luBand)
                pbi->ModifiedScanOrder[luScanPosition++] = static_cast<unsigned char>(luCoeff);
        }
    }

    unsigned int luHighest = 0;
    for (int liScanPosition = 0; liScanPosition < 64; ++liScanPosition)
    {
        if (pbi->ModifiedScanOrder[liScanPosition] > luHighest)
            luHighest = pbi->ModifiedScanOrder[liScanPosition];
        pbi->EobOffsetTable[liScanPosition] = static_cast<unsigned char>(luHighest + 1);
    }
}

// Token frequencies (in 1/256) of the DCT token tree from its eleven node probabilities.
void BoolTreeToHuffCodes(const unsigned char* BoolTreeProbs, unsigned int* HuffProbs)
{
    // Two running unsigned node probabilities (ARTIST keeps them in r11 / r10 across the
    // stores and shifts with srwi; the leading products are unsigned too, 0x82B59B64).
    unsigned int Prob;
    unsigned int Prob1;

    HuffProbs[11] = ((unsigned int)BoolTreeProbs[0] * (unsigned int)BoolTreeProbs[1]) >> 8;
    HuffProbs[0]  = ((unsigned int)BoolTreeProbs[0] * (255 - (unsigned int)BoolTreeProbs[1])) >> 8;

    Prob = 255 - BoolTreeProbs[0];
    HuffProbs[1] = (BoolTreeProbs[2] * Prob) >> 8;

    Prob  = ((255 - BoolTreeProbs[2]) * Prob) >> 8;
    Prob1 = (BoolTreeProbs[3] * Prob) >> 8;
    HuffProbs[2] = (BoolTreeProbs[4] * Prob1) >> 8;

    Prob1 = ((255 - BoolTreeProbs[4]) * Prob1) >> 8;
    HuffProbs[3] = (BoolTreeProbs[5] * Prob1) >> 8;
    HuffProbs[4] = ((255 - BoolTreeProbs[5]) * Prob1) >> 8;

    Prob  = ((255 - BoolTreeProbs[3]) * Prob) >> 8;
    Prob1 = (BoolTreeProbs[6] * Prob) >> 8;
    HuffProbs[5] = (BoolTreeProbs[7] * Prob1) >> 8;
    HuffProbs[6] = ((255 - BoolTreeProbs[7]) * Prob1) >> 8;

    Prob  = ((255 - BoolTreeProbs[6]) * Prob) >> 8;
    Prob1 = (BoolTreeProbs[8] * Prob) >> 8;
    HuffProbs[7] = (BoolTreeProbs[9] * Prob1) >> 8;
    HuffProbs[8] = ((255 - BoolTreeProbs[9]) * Prob1) >> 8;

    Prob = ((255 - BoolTreeProbs[8]) * Prob) >> 8;
    HuffProbs[9]  = (BoolTreeProbs[10] * Prob) >> 8;
    HuffProbs[10] = ((255 - BoolTreeProbs[10]) * Prob) >> 8;
}

// Run frequencies (in 1/256) of the zero-run tree from its node probabilities.
void ZerosBoolTreeToHuffCodes(const unsigned char* BoolTreeProbs, unsigned int* HuffProbs)
{
    const unsigned char* p = BoolTreeProbs;

    const unsigned int luRoot = p[0];
    const unsigned int luNode1 = (luRoot * p[1]) >> 8;
    HuffProbs[0] = (p[2] * luNode1) >> 8;
    HuffProbs[1] = ((255u - p[2]) * luNode1) >> 8;

    const unsigned int luNode3 = ((255u - p[1]) * p[0]) >> 8;
    HuffProbs[2] = (p[3] * luNode3) >> 8;
    HuffProbs[3] = ((255u - p[3]) * luNode3) >> 8;

    const unsigned int luNode5 = ((((255u - p[0]) * p[4]) >> 8) * p[5]) >> 8;
    HuffProbs[4] = (p[6] * luNode5) >> 8;
    HuffProbs[5] = ((255u - p[6]) * luNode5) >> 8;

    const unsigned int luNode7 = ((((255u - p[0]) * p[4]) >> 8) * (255u - p[5])) >> 8;
    HuffProbs[6] = (p[7] * luNode7) >> 8;
    HuffProbs[7] = ((255u - p[7]) * luNode7) >> 8;

    HuffProbs[8] = ((255u - p[0]) * (255u - p[4])) >> 8;
}

// Rebuild every Huffman tree and look-up table from the current probabilities.
void ConvertBoolTrees(PB_INSTANCE* pbi)
{
    if (pbi->CreateCodeArrays)
    {
        for (int liPlane = 0; liPlane < 2; ++liPlane)
        {
            BoolTreeToHuffCodes(pbi->DcProbs[liPlane], pbi->DcHuffProbs[liPlane]);
            VP6_BuildHuffTree(pbi->DcHuffTree[liPlane], pbi->DcHuffProbs[liPlane], KI_DCT_TOKENS);
            VP6_BuildHuffLookupTable(pbi->DcHuffTree[liPlane], pbi->DcHuffLUT[liPlane]);
            VP6_BuildDCUnpackLookupTable(pbi->DcHuffTree[liPlane], pbi->DcUnpackLUT[liPlane]);
            VP6_CreateCodeArray(pbi->DcHuffTree[liPlane], 0, pbi->DcHuffCode[liPlane], pbi->DcHuffLength[liPlane], 0, 0);
        }

        for (int liPlane = 0; liPlane < 2; ++liPlane)
        {
            ZerosBoolTreeToHuffCodes(pbi->ZeroRunProbs[liPlane], pbi->ZeroHuffProbs[liPlane]);
            VP6_BuildHuffTree(pbi->ZeroHuffTree[liPlane], pbi->ZeroHuffProbs[liPlane], KI_ZERO_RUN_TOKENS);
            VP6_BuildHuffLookupTable(pbi->ZeroHuffTree[liPlane], pbi->ZeroHuffLUT[liPlane]);
            VP6_CreateCodeArray(pbi->ZeroHuffTree[liPlane], 0, pbi->ZeroHuffCode[liPlane], pbi->ZeroHuffLength[liPlane], 0, 0);
        }

        for (int liPrec = 0; liPrec < 3; ++liPrec)
        {
            for (int liPlane = 0; liPlane < 2; ++liPlane)
            {
                for (int liBand = 0; liBand < 6; ++liBand)
                {
                    BoolTreeToHuffCodes(pbi->AcProbs[liPlane][liPrec][liBand], pbi->AcHuffProbs[liPrec][liPlane][liBand]);
                    VP6_BuildHuffTree(pbi->AcHuffTree[liPrec][liPlane][liBand], pbi->AcHuffProbs[liPrec][liPlane][liBand],
                                      KI_DCT_TOKENS);
                    VP6_BuildHuffLookupTable(pbi->AcHuffTree[liPrec][liPlane][liBand], pbi->AcHuffLUT[liPrec][liPlane][liBand]);
                    VP6_CreateCodeArray(pbi->AcHuffTree[liPrec][liPlane][liBand], 0, pbi->AcHuffCode[liPrec][liPlane][liBand],
                                        pbi->AcHuffLength[liPrec][liPlane][liBand], 0, 0);
                }
            }
        }
    }
    else
    {
        for (int liPlane = 0; liPlane < 2; ++liPlane)
        {
            BoolTreeToHuffCodes(pbi->DcProbs[liPlane], pbi->DcHuffProbs[liPlane]);
            VP6_BuildHuffTree(pbi->DcHuffTree[liPlane], pbi->DcHuffProbs[liPlane], KI_DCT_TOKENS);
            VP6_BuildHuffLookupTable(pbi->DcHuffTree[liPlane], pbi->DcHuffLUT[liPlane]);
            VP6_BuildDCUnpackLookupTable(pbi->DcHuffTree[liPlane], pbi->DcUnpackLUT[liPlane]);
        }

        for (int liPlane = 0; liPlane < 2; ++liPlane)
        {
            ZerosBoolTreeToHuffCodes(pbi->ZeroRunProbs[liPlane], pbi->ZeroHuffProbs[liPlane]);
            VP6_BuildHuffTree(pbi->ZeroHuffTree[liPlane], pbi->ZeroHuffProbs[liPlane], KI_ZERO_RUN_TOKENS);
            VP6_BuildHuffLookupTable(pbi->ZeroHuffTree[liPlane], pbi->ZeroHuffLUT[liPlane]);
        }

        for (int liPrec = 0; liPrec < 3; ++liPrec)
        {
            for (int liPlane = 0; liPlane < 2; ++liPlane)
            {
                for (int liBand = 0; liBand < 6; ++liBand)
                {
                    BoolTreeToHuffCodes(pbi->AcProbs[liPlane][liPrec][liBand], pbi->AcHuffProbs[liPrec][liPlane][liBand]);
                    VP6_BuildHuffTree(pbi->AcHuffTree[liPrec][liPlane][liBand], pbi->AcHuffProbs[liPrec][liPlane][liBand],
                                      KI_DCT_TOKENS);
                    VP6_BuildHuffLookupTable(pbi->AcHuffTree[liPrec][liPlane][liBand], pbi->AcHuffLUT[liPrec][liPlane][liBand]);
                }
            }
        }
    }
}

// Read the frame's coefficient probability updates. On a key frame a probability that is not
// updated takes the last value read for the same node.
void VP6_ConfigureEntropyDecoder(PB_INSTANCE* pbi, unsigned char FrameType)
{
    unsigned char laPrevProb[11];
    memset(laPrevProb, 0x80, sizeof(laPrevProb));

    for (unsigned int luPlane = 0; luPlane < 2; ++luPlane)
    {
        for (unsigned int luNode = 0; luNode < 11; ++luNode)
        {
            if (nDecodeBool(&pbi->br, VP6_DcUpdateProbs[luPlane][luNode]))
            {
                unsigned int luValue = 0;
                for (int liBit = 6; liBit >= 0; --liBit)
                    luValue |= VP6_DecodeBool128(&pbi->br) << liBit;

                unsigned char lucProb = static_cast<unsigned char>(luValue << 1);
                lucProb += (lucProb == 0);
                laPrevProb[luNode] = lucProb;
                pbi->DcProbs[luPlane][luNode] = lucProb;
            }
            else if (FrameType == 0)
            {
                pbi->DcProbs[luPlane][luNode] = laPrevProb[luNode];
            }
        }
    }

    if (FrameType == 0)
        memcpy(pbi->ZeroRunProbs, VP6_DefaultZeroRunProbs, sizeof(pbi->ZeroRunProbs));

    if (nDecodeBool(&pbi->br, 128))
    {
        for (unsigned int luCoeff = 1; luCoeff < 64; ++luCoeff)
        {
            if (nDecodeBool(&pbi->br, VP6_ScanBandUpdateProbs[luCoeff]))
            {
                unsigned int luBand = 0;
                for (int liBit = 3; liBit >= 0; --liBit)
                    luBand |= VP6_DecodeBool128(&pbi->br) << liBit;
                pbi->ScanBands[luCoeff] = static_cast<unsigned char>(luBand);
            }
        }
        BuildScanOrder(pbi, pbi->ScanBands);
    }

    for (unsigned int luPlane = 0; luPlane < 2; ++luPlane)
    {
        for (unsigned int luNode = 0; luNode < 14; ++luNode)
        {
            if (nDecodeBool(&pbi->br, VP6_ZeroRunUpdateProbs[luPlane][luNode]))
            {
                unsigned int luValue = 0;
                for (int liBit = 6; liBit >= 0; --liBit)
                    luValue |= VP6_DecodeBool128(&pbi->br) << liBit;

                unsigned char lucProb = static_cast<unsigned char>(luValue << 1);
                lucProb += (lucProb == 0);
                pbi->ZeroRunProbs[luPlane][luNode] = lucProb;
            }
        }
    }

    for (int liPrec = 0; liPrec < 3; ++liPrec)
    {
        for (unsigned int luPlane = 0; luPlane < 2; ++luPlane)
        {
            for (unsigned int luBand = 0; luBand < 6; ++luBand)
            {
                for (unsigned int luNode = 0; luNode < 11; ++luNode)
                {
                    if (nDecodeBool(&pbi->br, VP6_AcUpdateProbs[liPrec][luPlane][luBand][luNode]))
                    {
                        unsigned int luValue = 0;
                        for (int liBit = 6; liBit >= 0; --liBit)
                            luValue |= VP6_DecodeBool128(&pbi->br) << liBit;

                        unsigned char lucProb = static_cast<unsigned char>(luValue << 1);
                        lucProb += (lucProb == 0);
                        laPrevProb[luNode] = lucProb;
                        pbi->AcProbs[luPlane][liPrec][luBand][luNode] = lucProb;
                    }
                    else if (FrameType == 0)
                    {
                        pbi->AcProbs[luPlane][liPrec][luBand][luNode] = laPrevProb[luNode];
                    }
                }
            }
        }
    }

    VP6_ConfigureContexts(pbi);
}

void VP6_ResetLeftContext(PB_INSTANCE* pbi)
{
    // ARTIST calls memset four times (0x82B5A3AC-0x82B5A3E8). Through the plain pointer the compiler
    // knows the alignment and stores the sixteen bytes as words; void* hides it.
    memset((void*)&pbi->LeftBlockContexts[0], 0, sizeof(BLOCK_CONTEXT));
    memset((void*)&pbi->LeftBlockContexts[1], 0, sizeof(BLOCK_CONTEXT));
    memset((void*)&pbi->LeftBlockContexts[2], 0, sizeof(BLOCK_CONTEXT));
    memset((void*)&pbi->LeftBlockContexts[3], 0, sizeof(BLOCK_CONTEXT));

    pbi->LeftBlockContexts[0].BlockMode = -1;
    pbi->LeftBlockContexts[1].BlockMode = -1;
    pbi->LeftBlockContexts[2].BlockMode = -1;
    pbi->LeftBlockContexts[3].BlockMode = -1;

    pbi->LeftBlockContexts[0].Frame = 4;
    pbi->LeftBlockContexts[1].Frame = 4;
    pbi->LeftBlockContexts[2].Frame = 4;
    pbi->LeftBlockContexts[3].Frame = 4;
}

void VP6_ResetAboveContext(PB_INSTANCE* pbi)
{
    unsigned int luBlock;

    for (luBlock = 0; luBlock < pbi->HFragments + 8; luBlock++)
    {
        pbi->AboveBlockContexts[0][luBlock].BlockMode = -1;
        pbi->AboveBlockContexts[0][luBlock].Frame = 4;
        pbi->AboveBlockContexts[0][luBlock].Dc = 0;
        pbi->AboveBlockContexts[0][luBlock].Token = 0;
    }

    for (luBlock = 0; luBlock < pbi->HFragments / 2 + 8; luBlock++)
    {
        pbi->AboveBlockContexts[1][luBlock].BlockMode = -1;
        pbi->AboveBlockContexts[1][luBlock].Frame = 4;
        pbi->AboveBlockContexts[1][luBlock].Token = 0;
        pbi->AboveBlockContexts[1][luBlock].Dc = 0;
        pbi->AboveBlockContexts[2][luBlock].BlockMode = -1;
        pbi->AboveBlockContexts[2][luBlock].Frame = 4;
        pbi->AboveBlockContexts[2][luBlock].Token = 0;
        pbi->AboveBlockContexts[2][luBlock].Dc = 0;
    }

    pbi->LastDcValues[0][0] = 0;
    pbi->LastDcValues[1][0] = 128;
    pbi->LastDcValues[2][0] = 128;
    for (int liFrame = 1; liFrame < 3; ++liFrame)
    {
        pbi->LastDcValues[0][liFrame] = 0;
        pbi->LastDcValues[1][liFrame] = 0;
        pbi->LastDcValues[2][liFrame] = 0;
    }
}

// Points at the macroblock row being decoded, for the debugger.
unsigned int* VP6_DecodeMbRow;

void VP6_DecodeFrameMbs(PB_INSTANCE* pbi)
{
    unsigned int luMbRow;
    unsigned int luMbRows = pbi->MBRows;
    unsigned int luMbCols = pbi->MBCols;
    VP6_DecodeMbRow = &luMbRow;

    if (pbi->FrameType != 0)
    {
        VP6_DecodeModeProbs(pbi);
        VP6_ConfigureMvEntropyDecoder(pbi, pbi->FrameType);
        pbi->LastMode = KI_CODE_INTER_NO_MV;
    }
    else
    {
        memcpy(pbi->ModeProbs, VP6_DefaultModeProbs, sizeof(pbi->ModeProbs));
        memcpy(pbi->IsMvShortProb, VP6_DefaultIsShortProbs, sizeof(pbi->IsMvShortProb));
        memcpy(pbi->MvShortProbs, VP6_DefaultMvShortProbs, sizeof(pbi->MvShortProbs));
        memcpy(pbi->MvSignProbs, VP6_DefaultSignProbs, sizeof(pbi->MvSignProbs));
        memcpy(pbi->MvSizeProbs, VP6_DefaultMvLongProbs, sizeof(pbi->MvSizeProbs));
        memset(pbi->MbModes, KI_CODE_INTRA, pbi->MacroBlocks);

        if (pbi->Configuration.Interlaced == 1)
            memcpy(pbi->ScanBands, VP6_DefaultInterlacedScanBands, sizeof(pbi->ScanBands));
        else
            memcpy(pbi->ScanBands, VP6_DefaultScanBands, sizeof(pbi->ScanBands));
        BuildScanOrder(pbi, pbi->ScanBands);
    }

    VP6_ConfigureEntropyDecoder(pbi, pbi->FrameType);
    for (int liCoeff = 0; liCoeff < 64; ++liCoeff)
        pbi->ScanOrder[liCoeff] = pbi->ModifiedScanOrder[liCoeff];

    if (pbi->UseHuffman)
        ConvertBoolTrees(pbi);

    if (pbi->Configuration.Interlaced == 1)
    {
        unsigned int luProb = 0;
        for (int liBit = 7; liBit >= 0; --liBit)
            luProb |= VP6_DecodeBool128(&pbi->br) << liBit;
        pbi->ProbInterlaced = luProb & 0xFF;
    }

    VP6_ResetAboveContext(pbi);
    memset(pbi->mbi.Coeffs, 0, 6 * 64 * sizeof(short));

    pbi->CurrentDcRunLen[0] = 0;
    pbi->CurrentDcRunLen[1] = 0;
    pbi->CurrentAc1RunLen[0] = 0;
    pbi->CurrentAc1RunLen[1] = 0;

    // The outer three macroblocks of every side are border.
    for (luMbRow = 3; luMbRow < luMbRows - 3; ++luMbRow)
    {
        VP6_ResetLeftContext(pbi);
        for (unsigned int luMbCol = 3; luMbCol < luMbCols - 3; ++luMbCol)
            VP6_DecodeMacroBlock(pbi, luMbRow, luMbCol);
    }
}

// Arithmetic-coded tokens of one block (DC with its neighbour context, then the AC run), returning
// the end-of-block position.
unsigned char VP6_ReadTokensPredictA(PB_INSTANCE* pbi, short* Coeffs, unsigned int Plane,
                                     unsigned char* AboveToken, unsigned char* LeftToken)
{
    BOOL_CODER* br = &pbi->br2;
    const unsigned char* AcProbs = pbi->AcProbs[Plane][0][0];
    const unsigned char* DcContexts = pbi->DcNodeContexts[Plane][*AboveToken + *LeftToken];
    const unsigned char* DcProbs = pbi->DcProbs[Plane];
    const unsigned char* Probs;
    unsigned char Position;
    unsigned char Prec;
    int Value;
    int Sign;

    if (nDecodeBool(br, DcContexts[0]) == 0)
    {
        Prec = 0;
        *LeftToken = 0;
        *AboveToken = 0;
    }
    else
    {
        *LeftToken = 1;
        *AboveToken = 1;

        if (nDecodeBool(br, DcContexts[2]))
        {
            Prec = 2;
            if (nDecodeBool(br, DcContexts[3]))
            {
                int Token;
                int BitsLeft;

                if (nDecodeBool(br, DcProbs[6]))
                {
                    if (nDecodeBool(br, DcProbs[8]))
                        Token = 9 + nDecodeBool(br, DcProbs[10]);
                    else
                        Token = 7 + nDecodeBool(br, DcProbs[9]);
                }
                else
                {
                    Token = 5 + nDecodeBool(br, DcProbs[7]);
                }

                Value = VP6_DctExtraBits[Token].MinVal;
                BitsLeft = VP6_DctExtraBits[Token].Length;
                do
                {
                    Value += nDecodeBool(br, VP6_DctExtraBits[Token].Probs[BitsLeft]) << BitsLeft;
                    BitsLeft--;
                } while (BitsLeft >= 0);

                Sign = nDecodeBool128(br);
                Coeffs[0] = static_cast<short>((Value ^ -Sign) + Sign);
            }
            else
            {
                if (nDecodeBool(br, DcContexts[4]))
                    Value = 3 + nDecodeBool(br, DcProbs[5]);
                else
                    Value = 2;

                Sign = nDecodeBool128(br);
                Coeffs[0] = static_cast<short>((Value ^ -Sign) + Sign);
            }
        }
        else
        {
            Prec = 1;
            Sign = nDecodeBool128(br);
            Coeffs[0] = static_cast<short>((1 ^ -Sign) + Sign);
        }
    }

    Position = 1;
    do
    {
        Probs = AcProbs + (Prec * 6 + VP6_CoeffToBand[Position]) * 11;

        // After a zero run the next token cannot be another zero or the end of block.
        if (Position <= 1 || Prec != 0)
        {
            if (nDecodeBool(br, Probs[0]) == 0)
            {
                int ZeroRun;

                if (nDecodeBool(br, Probs[1]) == 0)
                {
                    Position++;
                    break;
                }

                Prec = 0;
                Probs = pbi->ZeroRunProbs[Position >= 6];
                if (nDecodeBool(br, Probs[0]) == 0)
                {
                    if (nDecodeBool(br, Probs[1]) == 0)
                        ZeroRun = 1 + nDecodeBool(br, Probs[2]);
                    else
                        ZeroRun = 3 + nDecodeBool(br, Probs[3]);
                }
                else if (nDecodeBool(br, Probs[4]) == 0)
                {
                    if (nDecodeBool(br, Probs[5]) == 0)
                        ZeroRun = 5 + nDecodeBool(br, Probs[6]);
                    else
                        ZeroRun = 7 + nDecodeBool(br, Probs[7]);
                }
                else
                {
                    ZeroRun = nDecodeBool(br, Probs[8]);
                    ZeroRun += nDecodeBool(br, Probs[9]) << 1;
                    ZeroRun += nDecodeBool(br, Probs[10]) << 2;
                    ZeroRun += nDecodeBool(br, Probs[11]) << 3;
                    ZeroRun += nDecodeBool(br, Probs[12]) << 4;
                    ZeroRun += nDecodeBool(br, Probs[13]) << 5;
                    ZeroRun += 9;
                }

                Position = static_cast<unsigned char>(Position + ZeroRun);
                continue;
            }
        }

        if (nDecodeBool(br, Probs[2]))
        {
            Prec = 2;
            if (nDecodeBool(br, Probs[3]))
            {
                int Token;
                int BitsLeft;

                if (nDecodeBool(br, Probs[6]))
                {
                    if (nDecodeBool(br, Probs[8]))
                        Token = 9 + nDecodeBool(br, Probs[10]);
                    else
                        Token = 7 + nDecodeBool(br, Probs[9]);
                }
                else
                {
                    Token = 5 + nDecodeBool(br, Probs[7]);
                }

                Value = VP6_DctExtraBits[Token].MinVal;
                BitsLeft = VP6_DctExtraBits[Token].Length;
                do
                {
                    Value += nDecodeBool(br, VP6_DctExtraBits[Token].Probs[BitsLeft]) << BitsLeft;
                    BitsLeft--;
                } while (BitsLeft >= 0);

                Sign = nDecodeBool128(br);
                Coeffs[pbi->ModifiedScanOrder[Position]] = static_cast<short>((Value ^ -Sign) + Sign);
            }
            else
            {
                if (nDecodeBool(br, Probs[4]))
                    Value = 3 + nDecodeBool(br, Probs[5]);
                else
                    Value = 2;

                Sign = nDecodeBool128(br);
                Coeffs[pbi->ModifiedScanOrder[Position]] = static_cast<short>((Value ^ -Sign) + Sign);
            }
        }
        else
        {
            Prec = 1;
            Sign = nDecodeBool128(br);
            Coeffs[pbi->ModifiedScanOrder[Position]] = static_cast<short>((1 ^ -Sign) + Sign);
        }

        Position++;
    } while (Position < 64);

    return pbi->EobOffsetTable[static_cast<unsigned char>(Position - 1)];
}

}
