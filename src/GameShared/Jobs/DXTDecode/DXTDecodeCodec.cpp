// dxt_decode - the DXT1 decoder the network texture decode job runs.
//
// Each block's two endpoints are widened to 8 bits per channel; a four-colour block (colour 0
// the greater) interpolates its middle entries at 3/8 and 5/8, a three-colour block takes the
// midpoint and transparent black. Every pixel is written as the four bytes A, R, G, B.

#include "GameShared/Jobs/DXTDecode/DXTDecodeJob.h"

s32 dxt_decode(char* lpDecodedPixels, const char* lpCompressedPixels, s32 liWidth, s32 liHeight)
{
    const s32 liPitch     = liWidth * 4;
    const s32 liRowStride = liPitch * 4;

    const u8* lpSrc = reinterpret_cast<const u8*>(lpCompressedPixels);

    for (s32 liRow = 0; liRow < liHeight; liRow += 4)
    {
        u8* lpDst = reinterpret_cast<u8*>(lpDecodedPixels);
        for (s32 liColumn = 0; liColumn < liWidth; liColumn += 4)
        {
            DecodeColourBlock(reinterpret_cast<DecodedPixel*>(lpDst), liPitch, lpSrc, 0, 0);
            lpDst += 16;
            lpSrc += 8;
        }
        lpDecodedPixels += liRowStride;
    }
    return 0;
}
