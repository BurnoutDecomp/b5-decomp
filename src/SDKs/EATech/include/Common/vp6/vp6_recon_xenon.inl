// On2 VP6 decoder, vector build: block reconstruction and the bilinear sub-pixel prediction filters.
//
// Pixel rows are 8 bytes inside 16-byte vector blocks. The reconstruction kernels pack two rows into
// one vector and store each row with two word-element stores; which half of the vector a store
// takes depends on the destination address, so the pack order follows the destination's alignment
// (8-pixel blocks start on a 16- or an 8-byte boundary). The filters work in float: unaligned rows
// are assembled from a left and a right partial load, widened to words, and combined with fused
// multiply-adds against the tap pair; +0.5 and truncation round the result.

// Included by vp6_decodeblock.cpp only.

// Vector constants, with the names and types the X360 audio debug data gives this file's data (a union for the integer ones).
// The debug data also marks every pointer parameter of these functions __restrict, so the constants are read once in front of the
// loops (0x82B5C964, 0x82B5CA20) although the loops store.
extern const __declspec(align(128)) __vector4 vHalf = { 0.5f, 0.5f, 0.5f, 0.5f };   // 0x82149E00: the 124 bytes in front of it are empty
extern const Vector4Int vZero = { { 0, 0, 0, 0 } };   // 0x82149E10
static const Vector4Int vPerm0 = { { 0x00000010, 0x00000011, 0x00000012, 0x00000013 } };   // 0x82149E20: bytes 0..3 of the second operand as words
static const Vector4Int vPerm1 = { { 0x00000014, 0x00000015, 0x00000016, 0x00000017 } };   // 0x82149E30: bytes 4..7 as words
static const Vector4Int vPerm2 = { { 0x00000018, 0, 0, 0 } };   // 0x82149E40: byte 8 as word 0, the other words zero
extern const Vector4Int vPerm_UI8UI16 = { { 0x00100011, 0x00120013, 0x00140015, 0x00160017 } };   // 0x82149E50: bytes 0..7 of the second operand as halfwords
extern const Vector4Int v128 = { { 0x00800080, 0x00800080, 0x00800080, 0x00800080 } };   // 0x82149E60: 128 in every halfword
extern const __vector4 v15by32 = { 0.46875f, 0.46875f, 0.46875f, 0.46875f };   // 0x82149E70
// Destination = reference + residual, saturated (no motion vector).
void ScalarReconInter_Xenon(unsigned char* __restrict ReconPtr, unsigned char* __restrict RefPtr, short* __restrict ChangePtr,
                            unsigned int LineStep)
{
    char* pDest = reinterpret_cast<char*>(ReconPtr);   // local of the debug data
    __vector4 lRow0, lRow1, lChange0, lChange1;
    if (reinterpret_cast<unsigned int>(ReconPtr) & 15)
    {
        lChange0 = __lvx(ChangePtr, 0);
        lChange1 = __lvx(ChangePtr, 16);
        lRow0 = __lvlx(RefPtr, 0);
        lRow1 = __lvlx(RefPtr, LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvlx(RefPtr, 2 * LineStep);
        lRow1 = __lvlx(RefPtr, 3 * LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lChange0 = __lvx(ChangePtr, 32);
        lChange1 = __lvx(ChangePtr, 48);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvlx(RefPtr, 4 * LineStep);
        lRow1 = __lvlx(RefPtr, 5 * LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lChange0 = __lvx(ChangePtr, 64);
        lChange1 = __lvx(ChangePtr, 80);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvlx(RefPtr, 6 * LineStep);
        lRow1 = __lvlx(RefPtr, 7 * LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lChange0 = __lvx(ChangePtr, 96);
        lChange1 = __lvx(ChangePtr, 112);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
    }
    else
    {
        lChange0 = __lvx(ChangePtr, 0);
        lChange1 = __lvx(ChangePtr, 16);
        lRow0 = __lvlx(RefPtr, LineStep);
        lRow1 = __lvlx(RefPtr, 0);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lRow0 = __vaddshs(lRow0, lChange1);
        lRow1 = __vaddshs(lRow1, lChange0);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvlx(RefPtr, 3 * LineStep);
        lRow1 = __lvlx(RefPtr, 2 * LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lChange0 = __lvx(ChangePtr, 48);
        lChange1 = __lvx(ChangePtr, 32);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvlx(RefPtr, 5 * LineStep);
        lRow1 = __lvlx(RefPtr, 4 * LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lChange0 = __lvx(ChangePtr, 80);
        lChange1 = __lvx(ChangePtr, 64);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvlx(RefPtr, 7 * LineStep);
        lRow1 = __lvlx(RefPtr, 6 * LineStep);
        lRow0 = __vperm(vZero.mVec, lRow0, vPerm_UI8UI16.mVec);
        lRow1 = __vperm(vZero.mVec, lRow1, vPerm_UI8UI16.mVec);
        lChange0 = __lvx(ChangePtr, 112);
        lChange1 = __lvx(ChangePtr, 96);
        lRow0 = __vaddshs(lRow0, lChange0);
        lRow1 = __vaddshs(lRow1, lChange1);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
    }
}

// Destination = 128 + residual, saturated (intra block).
void ScalarReconIntra_Xenon(unsigned char* __restrict ReconPtr, unsigned short* __restrict ChangePtr, unsigned int LineStep)
{
    unsigned char* pDest = ReconPtr;   // local of the debug data
    __vector4 lRow0, lRow1;
    if (reinterpret_cast<unsigned int>(ReconPtr) & 15)
    {
        lRow0 = __lvx(ChangePtr, 0);
        lRow1 = __lvx(ChangePtr, 16);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvx(ChangePtr, 32);
        lRow1 = __lvx(ChangePtr, 48);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvx(ChangePtr, 64);
        lRow1 = __lvx(ChangePtr, 80);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvx(ChangePtr, 96);
        lRow1 = __lvx(ChangePtr, 112);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
    }
    else
    {
        lRow0 = __lvx(ChangePtr, 16);
        lRow1 = __lvx(ChangePtr, 0);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvx(ChangePtr, 48);
        lRow1 = __lvx(ChangePtr, 32);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvx(ChangePtr, 80);
        lRow1 = __lvx(ChangePtr, 64);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        pDest += LineStep;
        lRow0 = __lvx(ChangePtr, 112);
        lRow1 = __lvx(ChangePtr, 96);
        lRow0 = __vaddshs(lRow0, v128.mVec);
        lRow1 = __vaddshs(lRow1, v128.mVec);
        lRow0 = __vpkshus(lRow1, lRow0);
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
        lRow0 = __vsldoi(lRow0, lRow0, 8);
        pDest += LineStep;
        __stvewx(lRow0, pDest, 0);
        __stvewx(lRow0, pDest, 4);
    }
}

// Destination = 16-bit prediction + residual, saturated.
void ReconBlock_Xenon(short* __restrict SrcPtr, short* __restrict ChangePtr, unsigned char* __restrict DestPtr, unsigned int LineStep)
{
    __vector4 laRow[3];
    const __vector4* lapRow[2];   // prediction, residual
    lapRow[0] = reinterpret_cast<const __vector4*>(SrcPtr);
    lapRow[1] = reinterpret_cast<const __vector4*>(ChangePtr);
    laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
    lapRow[0]++;
    lapRow[1]++;
    laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
    lapRow[0]++;
    lapRow[1]++;
    if (reinterpret_cast<unsigned int>(DestPtr) & 15)
    {
        laRow[2] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        DestPtr += LineStep;
        laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[2] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        DestPtr += LineStep;
        laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[2] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        DestPtr += LineStep;
        laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[2] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
    }
    else
    {
        laRow[2] = __vpkshus(laRow[0], laRow[1]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        DestPtr += LineStep;
        laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[2] = __vpkshus(laRow[0], laRow[1]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        DestPtr += LineStep;
        laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[2] = __vpkshus(laRow[0], laRow[1]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        DestPtr += LineStep;
        laRow[0] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[1] = __vaddshs(*lapRow[0], *lapRow[1]);
        lapRow[0]++;
        lapRow[1]++;
        laRow[2] = __vpkshus(laRow[0], laRow[1]);
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
        laRow[2] = __vsldoi(laRow[2], laRow[2], 8);
        DestPtr += LineStep;
        __stvewx(laRow[2], DestPtr, 0);
        __stvewx(laRow[2], DestPtr, 4);
    }
}

// Horizontal pass of the 2-D filter: OutputHeight rows of eight rounded floats (two 16-byte halves
// per row). The pixel step and output width are fixed at 1 and 8.
void FilterBlock2dBil_FirstPass_Xenon(unsigned char* __restrict SrcPtr, int* __restrict OutputPtr,
                                      unsigned int SrcPixelsPerLine, unsigned int /*PixelStep*/,
                                      unsigned int OutputHeight, unsigned int /*OutputWidth*/,
                                      int* __restrict VpFilter)
{
    __vector4* __restrict lpOutput = reinterpret_cast<__vector4*>(OutputPtr);
    const __vector4 lTaps = *reinterpret_cast<const __vector4*>(VpFilter);
    const __vector4 lTap0 = __vspltw(lTaps, 0);
    const __vector4 lTap1 = __vspltw(lTaps, 1);
    if (OutputHeight != 0)
    {

        do
        {
            __vector4 lPixels = __vor(__lvlx(SrcPtr, 0), __lvrx(SrcPtr, 16));
            SrcPtr += SrcPixelsPerLine;
            __vector4 lPixels03 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm0.mVec), 0);
            __vector4 lPixels47 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm1.mVec), 0);
            __vector4 lPixel8 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm2.mVec), 0);
            __vector4 lLeft = __vmaddfp(lPixels03, lTap0, vHalf);
            __vector4 lRight = __vmaddfp(lPixels47, lTap0, vHalf);
            lLeft = __vmaddfp(__vsldoi(lPixels03, lPixels47, 4), lTap1, lLeft);
            lRight = __vmaddfp(__vsldoi(lPixels47, lPixel8, 4), lTap1, lRight);
            *lpOutput++ = __vrfiz(lLeft);
            *lpOutput++ = __vrfiz(lRight);
        } while (--OutputHeight != 0);
    }
}

// One-dimensional filter between each row and the row PixelStep bytes on, to 16-bit pixels. The
// output width is fixed at 8.
void FilterBlock1dBilV_Xenon(unsigned char* __restrict SrcPtr, unsigned short* __restrict OutputPtr, unsigned int SrcPixelsPerLine,
                             unsigned int PixelStep, unsigned int OutputHeight, unsigned int /*OutputWidth*/,
                             int* __restrict VpFilter)
{
    const __vector4 lTaps = *reinterpret_cast<const __vector4*>(VpFilter);
    const __vector4 lTap0 = __vspltw(lTaps, 0);
    const __vector4 lTap1 = __vspltw(lTaps, 1);
    // The next row is addressed from SrcPtr; ARTIST steps that address beside it (0x82B5CA1C, 0x82B5CA50).
    for (unsigned int luRow = 0; luRow < OutputHeight; luRow++)
    {
        __vector4 lPixels = __vor(__lvlx(SrcPtr, 0), __lvrx(SrcPtr, 16));
        __vector4 lPixels03 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm0.mVec), 0);
        __vector4 lPixels47 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm1.mVec), 0);
        __vector4 lLeft = __vmaddfp(lPixels03, lTap0, vHalf);
        __vector4 lRight = __vmaddfp(lPixels47, lTap0, vHalf);

        lPixels = __vor(__lvlx(SrcPtr + PixelStep, 0), __lvrx(SrcPtr + PixelStep, 16));
        lPixels03 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm0.mVec), 0);
        lPixels47 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm1.mVec), 0);
        lLeft = __vmaddfp(lPixels03, lTap1, lLeft);
        lRight = __vmaddfp(lPixels47, lTap1, lRight);
        __stvx(__vpkuwus(__vctuxs(lLeft, 0), __vctuxs(lRight, 0)), OutputPtr, 0);
        OutputPtr += 8;
        SrcPtr += SrcPixelsPerLine;
    }
}

// The horizontal filter alone, to 16-bit pixels, then the vertical pass of the 2-D filter (floats two rows apart) and the 2-D filter.
// Names and parameters are the audio debug data's; ARTIST expands all three into FilterBlock_Xenon (0x82B5CB20, 0x82B5CC18, 0x82B5CC48).
static inline void FilterBlock1dBilH_Xenon(unsigned char* __restrict SrcPtr, unsigned short* __restrict OutputPtr, unsigned int SrcPixelsPerLine, unsigned int /*PixelStep*/, unsigned int OutputHeight,
                                    unsigned int /*OutputWidth*/, int* __restrict Filter)
{
    const __vector4 lTaps = *reinterpret_cast<const __vector4*>(Filter);
    const __vector4 lTap0 = __vspltw(lTaps, 0);
    const __vector4 lTap1 = __vspltw(lTaps, 1);
    if (OutputHeight != 0)
    {
        do
        {
            __vector4 lPixels = __vor(__lvlx(SrcPtr, 0), __lvrx(SrcPtr, 16));
            SrcPtr += SrcPixelsPerLine;
            __vector4 lPixels03 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm0.mVec), 0);
            __vector4 lPixels47 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm1.mVec), 0);
            __vector4 lPixel8 = __vcfux(__vperm(vZero.mVec, lPixels, vPerm2.mVec), 0);
            __vector4 lLeft = __vmaddfp(lPixels03, lTap0, vHalf);
            __vector4 lRight = __vmaddfp(lPixels47, lTap0, vHalf);
            lLeft = __vmaddfp(__vsldoi(lPixels03, lPixels47, 4), lTap1, lLeft);
            lRight = __vmaddfp(__vsldoi(lPixels47, lPixel8, 4), lTap1, lRight);
            __stvx(__vpkuwus(__vctuxs(lLeft, 0), __vctuxs(lRight, 0)), OutputPtr, 0);
            OutputPtr += 8;
        } while (--OutputHeight != 0);
    }
}

static inline void FilterBlock2dBil_SecondPass_Xenon(int* __restrict SrcPtr, unsigned short* __restrict OutputPtr, unsigned int SrcPixelsPerLine, unsigned int PixelStep, unsigned int OutputHeight,
                                    unsigned int /*OutputWidth*/, int* __restrict Filter)
{
    const __vector4 lTaps = *reinterpret_cast<const __vector4*>(Filter);
    const __vector4 lTap0 = __vspltw(lTaps, 0);
    const __vector4 lTap1 = __vspltw(lTaps, 1);
    for (unsigned int luRow = 0; luRow < OutputHeight; luRow++)
    {
        __vector4 lLeft = __vmaddfp(__lvx(SrcPtr, 0), lTap0, vHalf);
        __vector4 lRight = __vmaddfp(__lvx(SrcPtr, 16), lTap0, vHalf);
        lLeft = __vmaddfp(__lvx(SrcPtr + PixelStep, 0), lTap1, lLeft);
        lRight = __vmaddfp(__lvx(SrcPtr + PixelStep, 16), lTap1, lRight);
        __stvx(__vpkuwus(__vctuxs(lLeft, 0), __vctuxs(lRight, 0)), OutputPtr, 0);
        SrcPtr += SrcPixelsPerLine;
        OutputPtr += 8;
    }
}

static inline void FilterBlock2dBil_Xenon(unsigned char* __restrict SrcPtr, unsigned short* __restrict OutputPtr, unsigned int SrcPixelsPerLine,
                                   int* __restrict HFilter, int* __restrict VFilter, int* __restrict TempBufferPtr)
{
    FilterBlock2dBil_FirstPass_Xenon(SrcPtr, TempBufferPtr, SrcPixelsPerLine, 1, 9, 8, HFilter);
    FilterBlock2dBil_SecondPass_Xenon(TempBufferPtr, OutputPtr, 8, 8, 8, 8, VFilter);
}

// Bilinear 8x8 prediction between two reference pointers one pixel, one line or one diagonal step
// apart, to 16-bit pixels; ModX / ModY select the eighth-pel taps.
void FilterBlock_Xenon(unsigned char* __restrict ReconPtr1, unsigned char* __restrict ReconPtr2, unsigned short* __restrict ReconRefPtr,
                       unsigned int PixelsPerLine, int ModX, int ModY, int /*UseBicubic*/, int* __restrict TmpBuffer)
{
    const int liDiff = ReconPtr2 - ReconPtr1;

    __dcbt(PixelsPerLine * 4, ReconPtr1);
    __dcbt(PixelsPerLine * 5, ReconPtr1);
    __dcbt(PixelsPerLine * 6, ReconPtr1);
    __dcbt(PixelsPerLine * 7, ReconPtr1);
    __dcbt(PixelsPerLine * 4 + 16, ReconPtr1);
    __dcbt(PixelsPerLine * 5 + 16, ReconPtr1);
    __dcbt(PixelsPerLine * 6 + 16, ReconPtr1);
    __dcbt(PixelsPerLine * 7 + 16, ReconPtr1);

    if (liDiff == 1)
    {
        FilterBlock1dBilH_Xenon(ReconPtr1, ReconRefPtr, PixelsPerLine, 1, 8, 8, reinterpret_cast<int*>(const_cast<float*>(VP6_BilinearFiltersXenon[ModX])));
    }
    else
    {
        if (liDiff == static_cast<int>(PixelsPerLine))
        {
            __dcbt(PixelsPerLine * 8, ReconPtr1);
            __dcbt(PixelsPerLine * 8 + 16, ReconPtr1);
            FilterBlock1dBilV_Xenon(ReconPtr1, ReconRefPtr, PixelsPerLine, PixelsPerLine, 8, 8, reinterpret_cast<int*>(const_cast<float*>(VP6_BilinearFiltersXenon[ModY])));
        }
        else
        {
            __dcbt(PixelsPerLine * 8, ReconPtr1);
            __dcbt(PixelsPerLine * 8 + 16, ReconPtr1);
            if (liDiff == static_cast<int>(PixelsPerLine - 1))
                --ReconPtr1;
            FilterBlock2dBil_Xenon(ReconPtr1, ReconRefPtr, PixelsPerLine, reinterpret_cast<int*>(const_cast<float*>(VP6_BilinearFiltersXenon[ModX])),
                                   reinterpret_cast<int*>(const_cast<float*>(VP6_BilinearFiltersXenon[ModY])), TmpBuffer);
        }
    }
}
