// On2 VP6 decoder: generic block kernels, the bilinear sub-pixel filters, frame border extension
// and the machine-specific kernel selection.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <cstring>

extern "C"
{

void (*FilterBlockBil_8)(unsigned char* ReconPtr1, unsigned char* ReconPtr2, unsigned char* ReconRefPtr,
                         unsigned int PixelsPerLine, int ModX, int ModY);
void (*ClearSysState)(void);
void (*SubtractBlock)(unsigned char* SrcPtr, short* DestPtr, unsigned int SrcPixelsPerLine);

// Widen an 8x8 block of pixels to 16 bits.
void UnpackBlock_C(unsigned char* ReconPtr, short* ReconRefPtr, unsigned int ReconPixelsPerLine)
{
    for (int liRow = 8; liRow != 0; --liRow)
    {
        ReconRefPtr[0] = ReconPtr[0];
        ReconRefPtr[1] = ReconPtr[1];
        ReconRefPtr[2] = ReconPtr[2];
        ReconRefPtr[3] = ReconPtr[3];
        ReconRefPtr[4] = ReconPtr[4];
        ReconRefPtr[5] = ReconPtr[5];
        ReconRefPtr[6] = ReconPtr[6];
        ReconRefPtr[7] = ReconPtr[7];

        ReconPtr += ReconPixelsPerLine;
        ReconRefPtr += 8;
    }
}

// Replace each 16-bit prediction with the difference between the source pixel and it.
void SubtractBlock_C(unsigned char* SrcPtr, short* DestPtr, unsigned int SrcPixelsPerLine)
{
    for (int liRow = 8; liRow != 0; --liRow)
    {
        DestPtr[0] = SrcPtr[0] - DestPtr[0];
        DestPtr[1] = SrcPtr[1] - DestPtr[1];
        DestPtr[2] = SrcPtr[2] - DestPtr[2];
        DestPtr[3] = SrcPtr[3] - DestPtr[3];
        DestPtr[4] = SrcPtr[4] - DestPtr[4];
        DestPtr[5] = SrcPtr[5] - DestPtr[5];
        DestPtr[6] = SrcPtr[6] - DestPtr[6];
        DestPtr[7] = SrcPtr[7] - DestPtr[7];

        SrcPtr += SrcPixelsPerLine;
        DestPtr += 8;
    }
}

void ClearSysState_C(void);

void InitVPUtil(void)
{
    ClearSysState_C();
    UtilMachineSpecificConfig();
}

// First (horizontal or vertical) pass of a 2-D bilinear filter into 32-bit intermediates.
void FilterBlock2dBil_FirstPass(unsigned char* SrcPtr, int* OutputPtr, unsigned int SrcPixelsPerLine,
                                unsigned int PixelStep, unsigned int OutputHeight,
                                unsigned int OutputWidth, const int* VpFilter)
{
    for (; OutputHeight != 0; --OutputHeight)
    {
        for (unsigned int luColumn = 0; luColumn < OutputWidth; ++luColumn)
        {
            OutputPtr[luColumn] = (static_cast<int>(SrcPtr[PixelStep]) * VpFilter[1] +
                                   static_cast<int>(SrcPtr[0]) * VpFilter[0] + 64) >> 7;
            ++SrcPtr;
        }

        SrcPtr += SrcPixelsPerLine - OutputWidth;
        OutputPtr += OutputWidth;
    }
}

// One-dimensional bilinear filter straight to pixels.
void FilterBlock1dBil_8(unsigned char* SrcPtr, unsigned char* OutputPtr, unsigned int SrcPixelsPerLine,
                        unsigned int PixelStep, unsigned int OutputHeight,
                        unsigned int OutputWidth, const int* VpFilter)
{
    for (unsigned int luRow = 0; luRow < OutputHeight; ++luRow)
    {
        for (unsigned int luColumn = 0; luColumn < OutputWidth; ++luColumn)
        {
            OutputPtr[luColumn] = static_cast<unsigned char>(
                (static_cast<int>(SrcPtr[PixelStep]) * VpFilter[1] + static_cast<int>(SrcPtr[0]) * VpFilter[0] + 64) >> 7);
            ++SrcPtr;
        }

        SrcPtr += SrcPixelsPerLine - OutputWidth;
        OutputPtr += OutputWidth;
    }
}

// Second pass of a 2-D bilinear filter, from the 32-bit intermediates to pixels.
void FilterBlock2dBil_SecondPass_8(int* SrcPtr, unsigned char* OutputPtr, unsigned int SrcPixelsPerLine,
                                   unsigned int PixelStep, unsigned int OutputHeight,
                                   unsigned int OutputWidth, const int* VpFilter)
{
    for (; OutputHeight != 0; --OutputHeight)
    {
        for (unsigned int luColumn = 0; luColumn < OutputWidth; ++luColumn)
        {
            OutputPtr[luColumn] = static_cast<unsigned char>(
                (SrcPtr[PixelStep] * VpFilter[1] + SrcPtr[0] * VpFilter[0] + 64) >> 7);
            ++SrcPtr;
        }

        SrcPtr += SrcPixelsPerLine - OutputWidth;
        OutputPtr += OutputWidth;
    }
}

void FilterBlock2dBil_8(unsigned char* SrcPtr, unsigned char* OutputPtr, unsigned int SrcPixelsPerLine,
                        const int* HFilter, const int* VFilter)
{
    // The vendor PDB describes the intermediate as an 88-element int array.
    int laIntermediate[11 * 8];

    FilterBlock2dBil_FirstPass(SrcPtr, laIntermediate, SrcPixelsPerLine, 1, 9, 8, HFilter);
    FilterBlock2dBil_SecondPass_8(laIntermediate, OutputPtr, 8, 8, 8, 8, VFilter);
}

// Bilinear prediction of an 8x8 block between two reference pointers one pixel, one line or one
// diagonal step apart; ModX / ModY select the eighth-pel taps.
void FilterBlockBil_8_C(unsigned char* ReconPtr1, unsigned char* ReconPtr2, unsigned char* ReconRefPtr,
                        unsigned int PixelsPerLine, int ModX, int ModY)
{
    ptrdiff_t liDiff = ReconPtr2 - ReconPtr1;
    if (liDiff < 0)
    {
        unsigned char* lpOriginalFirst = ReconPtr1;
        ReconPtr1 = ReconPtr2;
        ReconPtr2 = lpOriginalFirst;
        liDiff = ReconPtr2 - ReconPtr1;
    }

    const ptrdiff_t liStride = static_cast<int>(PixelsPerLine);

    if (liDiff == 1)
    {
        FilterBlock1dBil_8(ReconPtr1, ReconRefPtr, PixelsPerLine, 1, 8, 8, VP6_BilinearFilters[ModX]);
    }
    else if (liDiff == liStride)
    {
        FilterBlock1dBil_8(ReconPtr1, ReconRefPtr, PixelsPerLine, PixelsPerLine, 8, 8, VP6_BilinearFilters[ModY]);
    }
    else if (liDiff == liStride - 1)
    {
        FilterBlock2dBil_8(ReconPtr1 - 1, ReconRefPtr, PixelsPerLine, VP6_BilinearFilters[ModX], VP6_BilinearFilters[ModY]);
    }
    else if (liDiff == liStride + 1)
    {
        FilterBlock2dBil_8(ReconPtr1, ReconRefPtr, PixelsPerLine, VP6_BilinearFilters[ModX], VP6_BilinearFilters[ModY]);
    }
}

// Replicate the edge pixels of the three planes into their borders (straight code at 0x82B597D8).
void UpdateUMVBorder(FRAME_INFO* FrameInfo, unsigned char* DestReconPtr)
{
    unsigned char* SrcPtr1;
    unsigned char* SrcPtr2;
    unsigned char* DestPtr1;
    unsigned char* DestPtr2;
    int i;
    int PlaneHeight = FrameInfo->VFragments * 8;
    unsigned int Border = FrameInfo->UMVBorder;
    int PlaneStride = FrameInfo->YStride;

    // Luma plane: each row's first and last pixel sideways, then the first and last rows up and down.
    SrcPtr1 = DestReconPtr + FrameInfo->YDataOffset;
    SrcPtr2 = SrcPtr1 + FrameInfo->HFragments * 8 - 1;
    DestPtr1 = SrcPtr1 - Border;
    DestPtr2 = SrcPtr2 + 1;
    for (i = 0; i < PlaneHeight; ++i)
    {
        memset(DestPtr1, SrcPtr1[0], Border);
        memset(DestPtr2, SrcPtr2[0], Border);
        SrcPtr1 += PlaneStride;
        SrcPtr2 += PlaneStride;
        DestPtr1 += PlaneStride;
        DestPtr2 += PlaneStride;
    }

    SrcPtr1 = DestReconPtr + PlaneStride * Border;
    SrcPtr2 = SrcPtr1 + PlaneStride * (FrameInfo->VFragments * 8 - 1);
    DestPtr1 = DestReconPtr;
    DestPtr2 = SrcPtr2 + PlaneStride;
    for (i = 0; i < static_cast<int>(Border); ++i)
    {
        memcpy(DestPtr1, SrcPtr1, PlaneStride);
        memcpy(DestPtr2, SrcPtr2, PlaneStride);
        DestPtr1 += PlaneStride;
        DestPtr2 += PlaneStride;
    }

    PlaneHeight = FrameInfo->VFragments * 4;
    unsigned int UVBorder = Border >> 1;
    PlaneStride = FrameInfo->UVStride;

    // Chroma plane: each row's first and last pixel sideways, then the first and last rows up and down.
    SrcPtr1 = DestReconPtr + FrameInfo->UDataOffset;
    SrcPtr2 = SrcPtr1 + FrameInfo->HFragments * 4 - 1;
    DestPtr1 = SrcPtr1 - UVBorder;
    DestPtr2 = SrcPtr2 + 1;
    for (i = 0; i < PlaneHeight; ++i)
    {
        memset(DestPtr1, SrcPtr1[0], UVBorder);
        memset(DestPtr2, SrcPtr2[0], UVBorder);
        SrcPtr1 += PlaneStride;
        SrcPtr2 += PlaneStride;
        DestPtr1 += PlaneStride;
        DestPtr2 += PlaneStride;
    }

    SrcPtr1 = DestReconPtr + FrameInfo->UDataOffset - UVBorder;
    SrcPtr2 = SrcPtr1 + PlaneStride * (FrameInfo->VFragments * 4 - 1);
    DestPtr1 = SrcPtr1 - static_cast<int>(UVBorder) * PlaneStride;
    DestPtr2 = SrcPtr2 + PlaneStride;
    for (i = 0; i < static_cast<int>(UVBorder); ++i)
    {
        memcpy(DestPtr1, SrcPtr1, PlaneStride);
        memcpy(DestPtr2, SrcPtr2, PlaneStride);
        DestPtr1 += PlaneStride;
        DestPtr2 += PlaneStride;
    }

    // Chroma plane: each row's first and last pixel sideways, then the first and last rows up and down.
    SrcPtr1 = DestReconPtr + FrameInfo->VDataOffset;
    SrcPtr2 = SrcPtr1 + FrameInfo->HFragments * 4 - 1;
    DestPtr1 = SrcPtr1 - UVBorder;
    DestPtr2 = SrcPtr2 + 1;
    for (i = 0; i < PlaneHeight; ++i)
    {
        memset(DestPtr1, SrcPtr1[0], UVBorder);
        memset(DestPtr2, SrcPtr2[0], UVBorder);
        SrcPtr1 += PlaneStride;
        SrcPtr2 += PlaneStride;
        DestPtr1 += PlaneStride;
        DestPtr2 += PlaneStride;
    }

    SrcPtr1 = DestReconPtr + FrameInfo->VDataOffset - UVBorder;
    SrcPtr2 = SrcPtr1 + PlaneStride * (FrameInfo->VFragments * 4 - 1);
    DestPtr1 = SrcPtr1 - static_cast<int>(UVBorder) * PlaneStride;
    DestPtr2 = SrcPtr2 + PlaneStride;
    for (i = 0; i < static_cast<int>(UVBorder); ++i)
    {
        memcpy(DestPtr1, SrcPtr1, PlaneStride);
        memcpy(DestPtr2, SrcPtr2, PlaneStride);
        DestPtr1 += PlaneStride;
        DestPtr2 += PlaneStride;
    }
}

}
