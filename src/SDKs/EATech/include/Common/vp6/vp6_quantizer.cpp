// On2 VP6 decoder: dequantisation tables.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <vectorintrinsics.h>
#include <cstring>

extern "C"
{

void (*VP6_BuildQuantIndex)(QUANTIZER* pbi);

// ARTIST reaches the chroma AC table from the chroma DC table's anchor (0x82B58FB4, 0x82B58FBC): file statics.
// AC quantiser value per frame quantiser index, luma.
const int VP6_QThreshTable[64] =
{
    94, 92, 90, 88, 86, 82, 78, 74,
    70, 66, 62, 58, 54, 53, 52, 51,
    50, 49, 48, 47, 46, 45, 44, 43,
    42, 40, 39, 37, 36, 35, 34, 33,
    32, 31, 30, 29, 28, 27, 26, 25,
    24, 23, 22, 21, 20, 19, 18, 17,
    16, 15, 14, 13, 12, 11, 10, 9,
    8, 7, 6, 5, 4, 3, 2, 1,
};

// AC quantiser value per frame quantiser index, chroma.
static const int VP6_UvQThreshTable[64] =
{
    94, 92, 90, 88, 86, 82, 78, 74,
    70, 66, 62, 58, 54, 53, 52, 51,
    50, 49, 48, 47, 46, 45, 44, 43,
    42, 40, 39, 37, 36, 35, 34, 33,
    32, 31, 30, 29, 28, 27, 26, 25,
    24, 23, 22, 21, 20, 19, 18, 17,
    16, 15, 14, 13, 12, 11, 10, 9,
    8, 7, 6, 5, 4, 3, 2, 1,
};

// DC quantiser value per frame quantiser index, luma.
const short VP6_DcQuant[64] =
{
    47, 47, 47, 47, 45, 43, 43, 43,
    43, 43, 42, 41, 41, 40, 40, 40,
    40, 35, 35, 35, 35, 33, 33, 33,
    33, 32, 32, 32, 27, 27, 26, 26,
    25, 25, 24, 24, 23, 23, 19, 19,
    19, 19, 18, 18, 17, 16, 16, 16,
    16, 16, 15, 11, 11, 11, 10, 10,
    9, 8, 7, 5, 3, 3, 2, 2,
};

// DC quantiser value per frame quantiser index, chroma.
static const short VP6_UvDcQuant[64] =
{
    47, 47, 47, 47, 45, 43, 43, 43,
    43, 43, 42, 41, 41, 40, 40, 40,
    40, 35, 35, 35, 35, 33, 33, 33,
    33, 32, 32, 32, 27, 27, 26, 26,
    25, 25, 24, 24, 23, 23, 19, 19,
    19, 19, 18, 18, 17, 16, 16, 16,
    16, 16, 15, 11, 11, 11, 10, 10,
    9, 8, 7, 5, 3, 3, 2, 2,
};

// Scan position of every raster coefficient.
void VP6_BuildQuantIndex_Generic(QUANTIZER* pbi)
{
    for (int liScanPosition = 0; liScanPosition < 64; ++liScanPosition)
    {
        pbi->QuantIndex[VP6_ZigZag[liScanPosition]] = static_cast<unsigned char>(liScanPosition);
    }
}

// Build the luma and chroma dequantisation factors of the current quantiser index (scaled by 4),
// stored in raster order through QuantIndex, then the same factors as floats for the vector
// transform.
void VP6_init_dequantizer(QUANTIZER* pbi)
{
    for (int liCoeff = 1; liCoeff < 64; ++liCoeff)
    {
        pbi->DequantCoeffs[0][pbi->QuantIndex[liCoeff]] =
            static_cast<short>(VP6_QThreshTable[pbi->FrameQIndex] << 2);
    }
    pbi->DequantCoeffs[0][0] = static_cast<short>(VP6_DcQuant[pbi->FrameQIndex] << 2);

    for (int liCoeff = 1; liCoeff < 64; ++liCoeff)
    {
        pbi->DequantCoeffs[1][pbi->QuantIndex[liCoeff]] =
            static_cast<short>(VP6_UvQThreshTable[pbi->FrameQIndex] << 2);
    }
    pbi->DequantCoeffs[1][0] = static_cast<short>(VP6_UvDcQuant[pbi->FrameQIndex] << 2);

    for (int liRow = 0; liRow < 8; ++liRow)
    {
        __vector4 lRow = __lvx(pbi->DequantCoeffs[0], liRow * 16);
        __vector4 lLow = __vupklsh(lRow);
        __vector4 lHigh = __vcfsx(__vupkhsh(lRow), 0);
        lLow = __vcfsx(lLow, 0);
        __stvx(lHigh, pbi->FloatDequantCoeffs[0], liRow * 32);
        __stvx(lLow, pbi->FloatDequantCoeffs[0] + liRow * 8, 16);

        lRow = __lvx(pbi->DequantCoeffs[1], liRow * 16);
        lLow = __vupklsh(lRow);
        lHigh = __vcfsx(__vupkhsh(lRow), 0);
        lLow = __vcfsx(lLow, 0);
        __stvx(lHigh, pbi->FloatDequantCoeffs[1], liRow * 32);
        __stvx(lLow, pbi->FloatDequantCoeffs[1] + liRow * 8, 16);
    }
}

// Rebuild the tables when the quantiser changed since they were last built.
void VP6_UpdateQ(QUANTIZER* pbi)
{
    if (static_cast<unsigned int>(VP6_QThreshTable[pbi->FrameQIndex]) !=
        static_cast<unsigned int>(pbi->LastFrameQuantizerValue))
    {
        pbi->LastFrameQuantizerValue = pbi->ThisFrameQuantizerValue;
        VP6_BuildQuantIndex(pbi);
        VP6_init_dequantizer(pbi);
    }
}

static void DeleteQuantizerTables(QUANTIZER* pbi)
{
    if (pbi->DequantCoeffs[0])
        duck_freeAlign(pbi->DequantCoeffs[0]);
    pbi->DequantCoeffs[0] = 0;

    if (pbi->DequantCoeffs[1])
        duck_freeAlign(pbi->DequantCoeffs[1]);
    pbi->DequantCoeffs[1] = 0;

    if (pbi->FloatDequantCoeffs[0])
        duck_freeAlign(pbi->FloatDequantCoeffs[0]);
    pbi->FloatDequantCoeffs[0] = 0;

    if (pbi->FloatDequantCoeffs[1])
        duck_freeAlign(pbi->FloatDequantCoeffs[1]);
    pbi->FloatDequantCoeffs[1] = 0;
}

static int AllocateQuantizerTables(QUANTIZER* pbi)
{
    DeleteQuantizerTables(pbi);

    pbi->DequantCoeffs[0] = static_cast<short*>(duck_mallocAlign(64 * sizeof(short), 128, 0));
    if (!pbi->DequantCoeffs[0])
    {
        DeleteQuantizerTables(pbi);
        return 0;
    }

    pbi->DequantCoeffs[1] = static_cast<short*>(duck_mallocAlign(64 * sizeof(short), 128, 0));
    if (!pbi->DequantCoeffs[1])
    {
        DeleteQuantizerTables(pbi);
        return 0;
    }

    pbi->FloatDequantCoeffs[0] = static_cast<float*>(duck_mallocAlign(64 * sizeof(float), 128, 0));
    pbi->FloatDequantCoeffs[1] = static_cast<float*>(duck_mallocAlign(64 * sizeof(float), 128, 0));
    return 1;
}

void VP6_DeleteQuantizer(QUANTIZER** pbi)
{
    if (*pbi)
    {
        DeleteQuantizerTables(*pbi);
        duck_free(*pbi);
        *pbi = 0;
    }
}

QUANTIZER* VP6_CreateQuantizer(void)
{
    QUANTIZER* pbi = static_cast<QUANTIZER*>(duck_malloc(sizeof(QUANTIZER), 0));
    if (!pbi)
        return 0;

    memset(pbi, 0, sizeof(QUANTIZER));
    if (!AllocateQuantizerTables(pbi))
    {
        VP6_DeleteQuantizer(&pbi);
    }
    return pbi;
}

}
