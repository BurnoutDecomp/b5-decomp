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

// The encoder's zero-bin and rounding tables: VP6_init_quantizer reads them in the PS3 build (0xE52BE0),
// which gives the names. The linker dropped that function from ARTIST and kept its tables. Which pair is the
// zero bin and which the rounding is taken from their size against the quantiser: no code in ARTIST says.
// AC zero bin, luma. ARTIST 0x82148DB0.
extern const int VP6_ZBinTable[64] =
{
    330, 314, 298, 284, 264, 246, 228, 213,
    201, 190, 178, 167, 156, 153, 149, 146,
    144, 141, 138, 135, 132, 130, 127, 124,
    121, 115, 110, 104, 99, 96, 94, 90,
    85, 82, 79, 76, 74, 71, 69, 66,
    63, 61, 58, 55, 53, 50, 47, 45,
    43, 40, 38, 36, 33, 31, 28, 24,
    21, 18, 16, 13, 10, 7, 4, 2,
};

// AC zero bin, chroma. ARTIST 0x82148EB0.
extern const int VP6_UvZBinTable[64] =
{
    330, 314, 298, 284, 264, 246, 228, 213,
    201, 190, 178, 167, 156, 153, 149, 146,
    144, 141, 138, 135, 132, 130, 127, 124,
    121, 115, 110, 104, 99, 96, 94, 90,
    85, 82, 79, 76, 74, 71, 69, 66,
    63, 61, 58, 55, 53, 50, 47, 45,
    43, 40, 38, 36, 33, 31, 28, 24,
    21, 18, 16, 13, 10, 7, 4, 2,
};

// AC rounding, luma. ARTIST 0x82148FB0.
extern const int VP6_RTable[64] =
{
    48, 56, 64, 70, 78, 82, 86, 88,
    91, 92, 94, 94, 99, 103, 102, 100,
    99, 97, 95, 93, 91, 89, 87, 85,
    83, 79, 77, 73, 71, 69, 67, 65,
    64, 62, 60, 58, 56, 54, 52, 50,
    48, 46, 44, 42, 40, 38, 36, 34,
    32, 30, 28, 26, 24, 22, 20, 18,
    16, 14, 12, 10, 8, 6, 4, 2,
};

// AC rounding, chroma. ARTIST 0x821490B0.
extern const int VP6_UvRTable[64] =
{
    48, 56, 64, 70, 78, 82, 86, 88,
    91, 92, 94, 94, 99, 103, 102, 100,
    99, 97, 95, 93, 91, 89, 87, 85,
    83, 79, 77, 73, 71, 69, 67, 65,
    64, 62, 60, 58, 56, 54, 52, 50,
    48, 46, 44, 42, 40, 38, 36, 34,
    32, 30, 28, 26, 24, 22, 20, 18,
    16, 14, 12, 10, 8, 6, 4, 2,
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

// DC zero bin, luma. ARTIST 0x821492B0.
extern const int VP6_DcZBinTable[64] =
{
    170, 162, 152, 150, 140, 130, 125, 121,
    121, 118, 113, 111, 110, 108, 108, 106,
    105, 96, 93, 87, 86, 83, 83, 83,
    83, 78, 78, 78, 66, 66, 63, 63,
    61, 61, 58, 58, 56, 56, 46, 46,
    46, 46, 43, 43, 41, 38, 38, 38,
    38, 38, 35, 24, 24, 24, 23, 23,
    20, 19, 16, 13, 6, 6, 4, 4,
};

// DC zero bin, chroma. ARTIST 0x821493B0.
extern const int VP6_UvDcZBinTable[64] =
{
    170, 162, 152, 150, 140, 130, 125, 121,
    121, 118, 113, 111, 110, 108, 108, 106,
    105, 96, 93, 87, 86, 83, 83, 83,
    83, 78, 78, 78, 66, 66, 63, 63,
    61, 61, 58, 58, 56, 56, 46, 46,
    46, 46, 43, 43, 41, 38, 38, 38,
    38, 38, 35, 24, 24, 24, 23, 23,
    20, 19, 16, 13, 6, 6, 4, 4,
};

// DC rounding, luma. ARTIST 0x821494B0.
extern const int VP6_DcRTable[64] =
{
    20, 28, 38, 40, 44, 46, 50, 50,
    51, 57, 59, 61, 62, 64, 66, 67,
    67, 62, 63, 64, 64, 62, 62, 62,
    62, 62, 62, 62, 54, 54, 52, 52,
    50, 50, 48, 48, 46, 46, 38, 38,
    38, 38, 36, 36, 34, 32, 32, 32,
    32, 32, 30, 22, 22, 22, 20, 20,
    18, 16, 14, 10, 6, 6, 4, 4,
};

// DC rounding, chroma. ARTIST 0x821495B0.
extern const int VP6_UvDcRTable[64] =
{
    20, 30, 38, 40, 44, 46, 50, 50,
    51, 57, 59, 61, 62, 64, 66, 67,
    67, 62, 63, 64, 64, 62, 62, 62,
    62, 62, 62, 62, 54, 54, 52, 52,
    50, 50, 48, 48, 46, 46, 38, 38,
    38, 38, 36, 36, 34, 32, 32, 32,
    32, 32, 30, 22, 22, 22, 20, 20,
    18, 16, 14, 10, 6, 6, 4, 4,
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

    // The coefficients as floats, two vectors to a row. ARTIST unpacks the low half first and converts it only
    // after the high half is stored (0x82B59018-0x82B59028): the row and its low half share one local array.
    __vector4 laRow[2];
    int liFloatOffset = 0;
    for (int liOffset = 0; liOffset < 128; liOffset += 16)
    {
        laRow[0] = __lvx(pbi->DequantCoeffs[0], liOffset);
        laRow[1] = __vupklsh(laRow[0]);
        __stvx(__vcfsx(__vupkhsh(laRow[0]), 0), pbi->FloatDequantCoeffs[0], liFloatOffset);
        __stvx(__vcfsx(laRow[1], 0), reinterpret_cast<char*>(pbi->FloatDequantCoeffs[0]) + liFloatOffset, 16);

        laRow[0] = __lvx(pbi->DequantCoeffs[1], liOffset);
        laRow[1] = __vupklsh(laRow[0]);
        __stvx(__vcfsx(__vupkhsh(laRow[0]), 0), pbi->FloatDequantCoeffs[1], liFloatOffset);
        __stvx(__vcfsx(laRow[1], 0), reinterpret_cast<char*>(pbi->FloatDequantCoeffs[1]) + liFloatOffset, 16);
        liFloatOffset += 32;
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
