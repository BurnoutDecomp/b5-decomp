// On2 VP6 decoder, vector build: block reconstruction and the bilinear sub-pixel prediction filters.
//
// Pixel rows are 8 bytes inside 16-byte vector blocks. The reconstruction kernels pack two rows into
// one vector and store each row with two word-element stores; which half of the vector a store
// takes depends on the destination address, so the pack order follows the destination's alignment
// (8-pixel blocks start on a 16- or an 8-byte boundary). The filters work in float: unaligned rows
// are assembled from a left and a right partial load, widened to words, and combined with fused
// multiply-adds against the tap pair; +0.5 and truncation round the result.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <ppcintrinsics.h>
#include <vectorintrinsics.h>

// Vector constants. HALF, ZERO and BYTES_TO_HALVES have their own address loads in ARTIST (0x82B5C954, 0x82B5C948,
// 0x82B5C340); the byte selectors share an anchor (0x82B5C974, 0x82B5CA30).
extern __declspec(align(16)) const unsigned int KAU_VEC_HALF[4] = { 0x3F000000, 0x3F000000, 0x3F000000, 0x3F000000 };   // 0x82149E00: 0.5f in every word
extern __declspec(align(16)) const unsigned int KAU_VEC_ZERO[4] = { 0, 0, 0, 0 };   // 0x82149E10
static __declspec(align(16)) const unsigned int KAU_VEC_BYTES_0_3[4] = { 0x00000010, 0x00000011, 0x00000012, 0x00000013 };   // 0x82149E20: bytes 0..3 of the second operand as words
static __declspec(align(16)) const unsigned int KAU_VEC_BYTES_4_7[4] = { 0x00000014, 0x00000015, 0x00000016, 0x00000017 };   // 0x82149E30: bytes 4..7 as words
static __declspec(align(16)) const unsigned int KAU_VEC_BYTE_8[4] = { 0x00000018, 0, 0, 0 };   // 0x82149E40: byte 8 as word 0, the other words zero
extern __declspec(align(16)) const unsigned int KAU_VEC_BYTES_TO_HALVES[4] = { 0x00100011, 0x00120013, 0x00140015, 0x00160017 };   // 0x82149E50: bytes 0..7 of the second operand as halfwords
static __declspec(align(16)) const unsigned int KAU_VEC_128_HALVES[4] = { 0x00800080, 0x00800080, 0x00800080, 0x00800080 };   // 0x82149E60: 128 in every halfword

extern "C"
{

// Destination = reference + residual, saturated (no motion vector).
void ScalarReconInter_Xenon(unsigned char* ReconPtr, const unsigned char* RefPtr, const short* ChangePtr,
                            unsigned int LineStep)
{
    __vector4 laVec[4];
    __vector4 lZero;
    __vector4 lUnpack;
    if (reinterpret_cast<unsigned int>(ReconPtr) & 15)
    {
        lUnpack = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_TO_HALVES);
        lZero = *reinterpret_cast<const __vector4*>(KAU_VEC_ZERO);
        laVec[2] = __lvx(ChangePtr, 0);
        laVec[3] = __lvx(ChangePtr, 16);
        laVec[0] = __lvlx(RefPtr, 0);
        laVec[1] = __lvlx(RefPtr, LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laVec[0] = __lvlx(RefPtr, 2 * LineStep);
        laVec[1] = __lvlx(RefPtr, 3 * LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[2] = __lvx(ChangePtr, 32);
        laVec[3] = __lvx(ChangePtr, 48);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laVec[0] = __lvlx(RefPtr, 4 * LineStep);
        laVec[1] = __lvlx(RefPtr, 5 * LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[2] = __lvx(ChangePtr, 64);
        laVec[3] = __lvx(ChangePtr, 80);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laVec[0] = __lvlx(RefPtr, 6 * LineStep);
        laVec[1] = __lvlx(RefPtr, 7 * LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[2] = __lvx(ChangePtr, 96);
        laVec[3] = __lvx(ChangePtr, 112);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
    }
    else
    {
        lUnpack = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_TO_HALVES);
        lZero = *reinterpret_cast<const __vector4*>(KAU_VEC_ZERO);
        laVec[2] = __lvx(ChangePtr, 0);
        laVec[3] = __lvx(ChangePtr, 16);
        laVec[0] = __lvlx(RefPtr, LineStep);
        laVec[1] = __lvlx(RefPtr, 0);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[0] = __vaddshs(laVec[0], laVec[3]);
        laVec[1] = __vaddshs(laVec[1], laVec[2]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laVec[0] = __lvlx(RefPtr, 3 * LineStep);
        laVec[1] = __lvlx(RefPtr, 2 * LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[2] = __lvx(ChangePtr, 48);
        laVec[3] = __lvx(ChangePtr, 32);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laVec[0] = __lvlx(RefPtr, 5 * LineStep);
        laVec[1] = __lvlx(RefPtr, 4 * LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[2] = __lvx(ChangePtr, 80);
        laVec[3] = __lvx(ChangePtr, 64);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laVec[0] = __lvlx(RefPtr, 7 * LineStep);
        laVec[1] = __lvlx(RefPtr, 6 * LineStep);
        laVec[0] = __vperm(lZero, laVec[0], lUnpack);
        laVec[1] = __vperm(lZero, laVec[1], lUnpack);
        laVec[2] = __lvx(ChangePtr, 112);
        laVec[3] = __lvx(ChangePtr, 96);
        laVec[0] = __vaddshs(laVec[0], laVec[2]);
        laVec[1] = __vaddshs(laVec[1], laVec[3]);
        laVec[0] = __vpkshus(laVec[1], laVec[0]);
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
        laVec[0] = __vsldoi(laVec[0], laVec[0], 8);
        ReconPtr += LineStep;
        __stvewx(laVec[0], ReconPtr, 0);
        __stvewx(laVec[0], ReconPtr, 4);
    }
}

// Destination = 128 + residual, saturated (intra block).
void ScalarReconIntra_Xenon(unsigned char* ReconPtr, const short* ChangePtr, unsigned int LineStep)
{
    __vector4 laRow[2];
    __vector4 lBias;
    laRow[0] = __lvx(ChangePtr, 0);
    laRow[1] = __lvx(ChangePtr, 16);
    lBias = *reinterpret_cast<const __vector4*>(KAU_VEC_128_HALVES);
    laRow[0] = __vaddshs(laRow[0], lBias);
    laRow[1] = __vaddshs(laRow[1], lBias);
    if (reinterpret_cast<unsigned int>(ReconPtr) & 15)
    {
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laRow[0] = __lvx(ChangePtr, 32);
        laRow[1] = __lvx(ChangePtr, 48);
        laRow[0] = __vaddshs(laRow[0], lBias);
        laRow[1] = __vaddshs(laRow[1], lBias);
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laRow[0] = __lvx(ChangePtr, 64);
        laRow[1] = __lvx(ChangePtr, 80);
        laRow[0] = __vaddshs(laRow[0], lBias);
        laRow[1] = __vaddshs(laRow[1], lBias);
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laRow[0] = __lvx(ChangePtr, 96);
        laRow[1] = __lvx(ChangePtr, 112);
        laRow[0] = __vaddshs(laRow[0], lBias);
        laRow[1] = __vaddshs(laRow[1], lBias);
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
    }
    else
    {
        laRow[0] = __vpkshus(laRow[0], laRow[1]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laRow[0] = __lvx(ChangePtr, 48);
        laRow[1] = __lvx(ChangePtr, 32);
        laRow[0] = __vaddshs(laRow[0], lBias);
        laRow[1] = __vaddshs(laRow[1], lBias);
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laRow[0] = __lvx(ChangePtr, 80);
        laRow[1] = __lvx(ChangePtr, 64);
        laRow[0] = __vaddshs(laRow[0], lBias);
        laRow[1] = __vaddshs(laRow[1], lBias);
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        ReconPtr += LineStep;
        laRow[0] = __lvx(ChangePtr, 112);
        laRow[1] = __lvx(ChangePtr, 96);
        laRow[0] = __vaddshs(laRow[0], lBias);
        laRow[1] = __vaddshs(laRow[1], lBias);
        laRow[0] = __vpkshus(laRow[1], laRow[0]);
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
        laRow[0] = __vsldoi(laRow[0], laRow[0], 8);
        ReconPtr += LineStep;
        __stvewx(laRow[0], ReconPtr, 0);
        __stvewx(laRow[0], ReconPtr, 4);
    }
}

// Destination = 16-bit prediction + residual, saturated.
void ReconBlock_Xenon(const short* SrcPtr, const short* ChangePtr, unsigned char* DestPtr, unsigned int LineStep)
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
void FilterBlock2dBil_FirstPass_Xenon(const unsigned char* SrcPtr, float* OutputPtr,
                                      unsigned int SrcPixelsPerLine, unsigned int /*PixelStep*/,
                                      unsigned int OutputHeight, unsigned int /*OutputWidth*/,
                                      const float* VpFilter)
{
    __vector4* lpOutput = reinterpret_cast<__vector4*>(OutputPtr);
    const __vector4 lTaps = *reinterpret_cast<const __vector4*>(VpFilter);
    const __vector4 lTap0 = __vspltw(lTaps, 0);
    const __vector4 lTap1 = __vspltw(lTaps, 1);
    if (OutputHeight != 0)
    {
        const __vector4 lZero = *reinterpret_cast<const __vector4*>(KAU_VEC_ZERO);
        const __vector4 lBytes03 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_0_3);
        const __vector4 lBytes47 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_4_7);
        const __vector4 lByte8 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTE_8);
        const __vector4 lHalf = *reinterpret_cast<const __vector4*>(KAU_VEC_HALF);

        do
        {
            __vector4 lPixels = __vor(__lvlx(SrcPtr, 0), __lvrx(SrcPtr, 16));
            SrcPtr += SrcPixelsPerLine;

            __vector4 lPixels03 = __vcfux(__vperm(lZero, lPixels, lBytes03), 0);
            __vector4 lPixels47 = __vcfux(__vperm(lZero, lPixels, lBytes47), 0);
            __vector4 lPixel8 = __vcfux(__vperm(lZero, lPixels, lByte8), 0);
            __vector4 lLeft = __vmaddfp(lPixels03, lTap0, lHalf);
            __vector4 lRight = __vmaddfp(lPixels47, lTap0, lHalf);

            lPixels03 = __vsldoi(lPixels03, lPixels47, 4);
            lPixels47 = __vsldoi(lPixels47, lPixel8, 4);
            lPixels03 = __vrfiz(__vmaddfp(lPixels03, lTap1, lLeft));
            lPixels47 = __vrfiz(__vmaddfp(lPixels47, lTap1, lRight));
            *lpOutput++ = lPixels03;
            *lpOutput++ = lPixels47;
        } while (--OutputHeight != 0);
    }
}

// One-dimensional filter between each row and the row PixelStep bytes on, to 16-bit pixels. The
// output width is fixed at 8.
void FilterBlock1dBilV_Xenon(const unsigned char* SrcPtr, short* OutputPtr, unsigned int SrcPixelsPerLine,
                             unsigned int PixelStep, unsigned int OutputHeight, unsigned int /*OutputWidth*/,
                             const float* VpFilter)
{
    const __vector4 lTaps = *reinterpret_cast<const __vector4*>(VpFilter);
    const __vector4 lTap0 = __vspltw(lTaps, 0);
    const __vector4 lTap1 = __vspltw(lTaps, 1);
    if (OutputHeight != 0)
    {
        const __vector4 lZero = *reinterpret_cast<const __vector4*>(KAU_VEC_ZERO);
        const __vector4 lBytes03 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_0_3);
        const __vector4 lBytes47 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_4_7);
        const __vector4 lHalf = *reinterpret_cast<const __vector4*>(KAU_VEC_HALF);
        const unsigned char* lpNext = SrcPtr + PixelStep;

        do
        {
            __vector4 lPixels = __vor(__lvlx(SrcPtr, 0), __lvrx(SrcPtr, 16));
            SrcPtr += SrcPixelsPerLine;
            __vector4 lNext = __vor(__lvlx(lpNext, 0), __lvrx(lpNext, 16));
            lpNext += SrcPixelsPerLine;

            __vector4 lLeft = __vperm(lZero, lPixels, lBytes03);
            __vector4 lRight = __vperm(lZero, lPixels, lBytes47);
            lPixels = lNext;
            lLeft = __vcfux(lLeft, 0);
            lRight = __vcfux(lRight, 0);
            __vector4 lNext47 = __vperm(lZero, lPixels, lBytes47);
            lPixels = __vperm(lZero, lPixels, lBytes03);
            lNext47 = __vcfux(lNext47, 0);
            lPixels = __vcfux(lPixels, 0);

            lLeft = __vmaddfp(lLeft, lTap0, lHalf);
            lRight = __vmaddfp(lRight, lTap0, lHalf);
            lLeft = __vmaddfp(lPixels, lTap1, lLeft);
            lRight = __vmaddfp(lNext47, lTap1, lRight);
            __stvx(__vpkuwus(__vctuxs(lLeft, 0), __vctuxs(lRight, 0)), OutputPtr, 0);
            OutputPtr += 8;
        } while (--OutputHeight != 0);
    }
}

// Bilinear 8x8 prediction between two reference pointers one pixel, one line or one diagonal step
// apart, to 16-bit pixels; ModX / ModY select the eighth-pel taps.
void FilterBlock_Xenon(const unsigned char* ReconPtr1, const unsigned char* ReconPtr2, short* ReconRefPtr,
                       unsigned int PixelsPerLine, int ModX, int ModY, int /*UseBicubic*/, float* TmpBuffer)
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
        const __vector4 lTaps = *reinterpret_cast<const __vector4*>(VP6_BilinearFiltersXenon[ModX]);
        const __vector4 lTap0 = __vspltw(lTaps, 0);
        const __vector4 lTap1 = __vspltw(lTaps, 1);
        const __vector4 lZero = *reinterpret_cast<const __vector4*>(KAU_VEC_ZERO);
        const __vector4 lBytes03 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_0_3);
        const __vector4 lBytes47 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTES_4_7);
        const __vector4 lByte8 = *reinterpret_cast<const __vector4*>(KAU_VEC_BYTE_8);
        const __vector4 lHalf = *reinterpret_cast<const __vector4*>(KAU_VEC_HALF);

        for (int liRow = 8; liRow != 0; --liRow)
        {
            __vector4 lPixels = __vor(__lvlx(ReconPtr1, 0), __lvrx(ReconPtr1, 16));
            ReconPtr1 += PixelsPerLine;

            __vector4 lPixels03 = __vcfux(__vperm(lZero, lPixels, lBytes03), 0);
            __vector4 lPixels47 = __vcfux(__vperm(lZero, lPixels, lBytes47), 0);
            __vector4 lPixel8 = __vcfux(__vperm(lZero, lPixels, lByte8), 0);
            __vector4 lLeft = __vmaddfp(lPixels03, lTap0, lHalf);
            __vector4 lRight = __vmaddfp(lPixels47, lTap0, lHalf);

            lPixel8 = __vsldoi(lPixels47, lPixel8, 4);
            lPixels03 = __vsldoi(lPixels03, lPixels47, 4);
            lLeft = __vmaddfp(lPixels03, lTap1, lLeft);
            lRight = __vmaddfp(lPixel8, lTap1, lRight);
            __stvx(__vpkuwus(__vctuxs(lLeft, 0), __vctuxs(lRight, 0)), ReconRefPtr, 0);
            ReconRefPtr += 8;
        }
    }
    else
    {
        __dcbt(PixelsPerLine * 8, ReconPtr1);
        __dcbt(PixelsPerLine * 8 + 16, ReconPtr1);

        if (liDiff == static_cast<int>(PixelsPerLine))
        {
            FilterBlock1dBilV_Xenon(ReconPtr1, ReconRefPtr, PixelsPerLine, PixelsPerLine, 8, 8,
                                    VP6_BilinearFiltersXenon[ModY]);
        }
        else
        {
            if (liDiff == static_cast<int>(PixelsPerLine - 1))
                --ReconPtr1;

            // Horizontal pass into nine rows of floats, then the vertical pass between consecutive rows.
            FilterBlock2dBil_FirstPass_Xenon(ReconPtr1, TmpBuffer, PixelsPerLine, 1, 9, 8,
                                             VP6_BilinearFiltersXenon[ModX]);

            const __vector4 lTaps = *reinterpret_cast<const __vector4*>(VP6_BilinearFiltersXenon[ModY]);
            const __vector4 lTap0 = __vspltw(lTaps, 0);
            const __vector4 lTap1 = __vspltw(lTaps, 1);
            const __vector4 lHalf = *reinterpret_cast<const __vector4*>(KAU_VEC_HALF);

            for (int liRow = 8; liRow != 0; --liRow)
            {
                const __vector4 lNextRight = __lvx(TmpBuffer, 48);
                __vector4 lRight = __vmaddfp(__lvx(TmpBuffer, 16), lTap0, lHalf);
                __vector4 lLeft = __vmaddfp(__lvx(TmpBuffer, 0), lTap0, lHalf);
                const __vector4 lNextLeft = __lvx(TmpBuffer, 32);
                lRight = __vmaddfp(lNextRight, lTap1, lRight);
                lLeft = __vmaddfp(lNextLeft, lTap1, lLeft);
                TmpBuffer += 8;
                __stvx(__vpkuwus(__vctuxs(lLeft, 0), __vctuxs(lRight, 0)), ReconRefPtr, 0);
                ReconRefPtr += 8;
            }
        }
    }
}

}
