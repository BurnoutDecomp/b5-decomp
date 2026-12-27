// DecodeColourBlock (ARTIST 0x82C075B0) - one DXT1 colour block into sixteen A, R, G, B pixels.
//
// A file of its own: dxt_decode keeps the source pointer in r29 and passes it again for every block (0x82C08124) although
// this function never writes r5, so its body was out of sight there. No build with symbols holds the function: its name
// and the file's are ours.

#include "GameShared/Jobs/DXTDecode/DXTDecodeJob.h"
#include <stdlib.h>   // _byteswap_ushort

void DecodeColourBlock(DecodedPixel* lpDst, s32 liPitch, const u8* lpSrc, s32 lbFiveFiveFive, s32 lbSwapped)
{
    DecodedPixel lauPalette[4];
    u32 luColour0;
    u32 luColour1;
    if (lbSwapped == 0)
    {
        luColour0 = reinterpret_cast<const u16*>(lpSrc)[0];
        luColour1 = reinterpret_cast<const u16*>(lpSrc)[1];
    }
    else
    {
        luColour0 = _byteswap_ushort(reinterpret_cast<const u16*>(lpSrc)[0]);
        luColour1 = _byteswap_ushort(reinterpret_cast<const u16*>(lpSrc)[1]);
    }

    if (lbFiveFiveFive != 0)
    {

        if (luColour0 > luColour1)
        {
            lauPalette[0].muAlpha = 0xFF;
            lauPalette[0].muChannel1 = static_cast<u8>(((luColour0 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[0].muChannel2 = static_cast<u8>((((luColour0 >> 5) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[0].muChannel3 = static_cast<u8>((((luColour0 >> 10) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muAlpha = 0xFF;
            lauPalette[1].muChannel1 = static_cast<u8>(((luColour1 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muChannel2 = static_cast<u8>((((luColour1 >> 5) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muChannel3 = static_cast<u8>((((luColour1 >> 10) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[2].muAlpha = 0xFF;
            lauPalette[2].muChannel1 = static_cast<u8>((lauPalette[0].muChannel1 * 5 + lauPalette[1].muChannel1 * 3) >> 3);
            lauPalette[2].muChannel2 = static_cast<u8>((lauPalette[0].muChannel2 * 5 + lauPalette[1].muChannel2 * 3) >> 3);
            lauPalette[2].muChannel3 = static_cast<u8>((lauPalette[0].muChannel3 * 5 + lauPalette[1].muChannel3 * 3) >> 3);
            lauPalette[3].muAlpha = 0xFF;
            lauPalette[3].muChannel1 = static_cast<u8>((lauPalette[0].muChannel1 * 3 + lauPalette[1].muChannel1 * 5) >> 3);
            lauPalette[3].muChannel2 = static_cast<u8>((lauPalette[0].muChannel2 * 3 + lauPalette[1].muChannel2 * 5) >> 3);
            lauPalette[3].muChannel3 = static_cast<u8>((lauPalette[0].muChannel3 * 3 + lauPalette[1].muChannel3 * 5) >> 3);
        }
        else
        {
            lauPalette[0].muAlpha = 0xFF;
            lauPalette[0].muChannel1 = static_cast<u8>(((luColour0 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[0].muChannel2 = static_cast<u8>((((luColour0 >> 5) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[0].muChannel3 = static_cast<u8>((((luColour0 >> 10) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muAlpha = 0xFF;
            lauPalette[1].muChannel1 = static_cast<u8>(((luColour1 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muChannel2 = static_cast<u8>((((luColour1 >> 5) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muChannel3 = static_cast<u8>((((luColour1 >> 10) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[2].muAlpha = 0xFF;
            lauPalette[2].muChannel1 = static_cast<u8>((lauPalette[0].muChannel1 + lauPalette[1].muChannel1) >> 1);
            lauPalette[2].muChannel2 = static_cast<u8>((lauPalette[0].muChannel2 + lauPalette[1].muChannel2) >> 1);
            lauPalette[2].muChannel3 = static_cast<u8>((lauPalette[0].muChannel3 + lauPalette[1].muChannel3) >> 1);
            lauPalette[3].muAlpha = lauPalette[3].muChannel1 = lauPalette[3].muChannel2 = lauPalette[3].muChannel3 = 0;
        }
    }
    else
    {

        if (luColour0 > luColour1)
        {
            lauPalette[0].muAlpha = 0xFF;
            lauPalette[0].muChannel1 = static_cast<u8>((((luColour0 >> 11) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[0].muChannel2 = static_cast<u8>((((luColour0 >> 5) & 0x3F) * 255 + (63 + 1) / 2) / 63);
            lauPalette[0].muChannel3 = static_cast<u8>(((luColour0 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muAlpha = 0xFF;
            lauPalette[1].muChannel1 = static_cast<u8>((((luColour1 >> 11) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muChannel2 = static_cast<u8>((((luColour1 >> 5) & 0x3F) * 255 + (63 + 1) / 2) / 63);
            lauPalette[1].muChannel3 = static_cast<u8>(((luColour1 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[2].muAlpha = 0xFF;
            lauPalette[2].muChannel1 = static_cast<u8>((lauPalette[0].muChannel1 * 5 + lauPalette[1].muChannel1 * 3) >> 3);
            lauPalette[2].muChannel2 = static_cast<u8>((lauPalette[0].muChannel2 * 5 + lauPalette[1].muChannel2 * 3) >> 3);
            lauPalette[2].muChannel3 = static_cast<u8>((lauPalette[0].muChannel3 * 5 + lauPalette[1].muChannel3 * 3) >> 3);
            lauPalette[3].muAlpha = 0xFF;
            lauPalette[3].muChannel1 = static_cast<u8>((lauPalette[0].muChannel1 * 3 + lauPalette[1].muChannel1 * 5) >> 3);
            lauPalette[3].muChannel2 = static_cast<u8>((lauPalette[0].muChannel2 * 3 + lauPalette[1].muChannel2 * 5) >> 3);
            lauPalette[3].muChannel3 = static_cast<u8>((lauPalette[0].muChannel3 * 3 + lauPalette[1].muChannel3 * 5) >> 3);
        }
        else
        {
            lauPalette[0].muAlpha = 0xFF;
            lauPalette[0].muChannel1 = static_cast<u8>((((luColour0 >> 11) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[0].muChannel2 = static_cast<u8>((((luColour0 >> 5) & 0x3F) * 255 + (63 + 1) / 2) / 63);
            lauPalette[0].muChannel3 = static_cast<u8>(((luColour0 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muAlpha = 0xFF;
            lauPalette[1].muChannel1 = static_cast<u8>((((luColour1 >> 11) & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[1].muChannel2 = static_cast<u8>((((luColour1 >> 5) & 0x3F) * 255 + (63 + 1) / 2) / 63);
            lauPalette[1].muChannel3 = static_cast<u8>(((luColour1 & 0x1F) * 255 + (31 + 1) / 2) / 31);
            lauPalette[2].muAlpha = 0xFF;
            lauPalette[2].muChannel1 = static_cast<u8>((lauPalette[0].muChannel1 + lauPalette[1].muChannel1) >> 1);
            lauPalette[2].muChannel2 = static_cast<u8>((lauPalette[0].muChannel2 + lauPalette[1].muChannel2) >> 1);
            lauPalette[2].muChannel3 = static_cast<u8>((lauPalette[0].muChannel3 + lauPalette[1].muChannel3) >> 1);
            lauPalette[3].muAlpha = lauPalette[3].muChannel1 = lauPalette[3].muChannel2 = lauPalette[3].muChannel3 = 0;
        }
    }

    // One byte of 2-bit indices per row, the first pixel in the low bits; a swapped block is written right to left.
    if (lbSwapped == 0)
    {
        lpDst[0] = lauPalette[lpSrc[4] & 3];
        lpDst[1] = lauPalette[(lpSrc[4] >> 2) & 3];
        lpDst[2] = lauPalette[(lpSrc[4] >> 4) & 3];
        lpDst[3] = lauPalette[lpSrc[4] >> 6];
        lpDst = reinterpret_cast<DecodedPixel*>(reinterpret_cast<u8*>(lpDst) + liPitch);
        lpDst[0] = lauPalette[lpSrc[5] & 3];
        lpDst[1] = lauPalette[(lpSrc[5] >> 2) & 3];
        lpDst[2] = lauPalette[(lpSrc[5] >> 4) & 3];
        lpDst[3] = lauPalette[lpSrc[5] >> 6];
        lpDst = reinterpret_cast<DecodedPixel*>(reinterpret_cast<u8*>(lpDst) + liPitch);
        lpDst[0] = lauPalette[lpSrc[6] & 3];
        lpDst[1] = lauPalette[(lpSrc[6] >> 2) & 3];
        lpDst[2] = lauPalette[(lpSrc[6] >> 4) & 3];
        lpDst[3] = lauPalette[lpSrc[6] >> 6];
        lpDst = reinterpret_cast<DecodedPixel*>(reinterpret_cast<u8*>(lpDst) + liPitch);
        lpDst[0] = lauPalette[lpSrc[7] & 3];
        lpDst[1] = lauPalette[(lpSrc[7] >> 2) & 3];
        lpDst[2] = lauPalette[(lpSrc[7] >> 4) & 3];
        lpDst[3] = lauPalette[lpSrc[7] >> 6];
    }
    else
    {
        lpDst[3] = lauPalette[lpSrc[4] & 3];
        lpDst[2] = lauPalette[(lpSrc[4] >> 2) & 3];
        lpDst[1] = lauPalette[(lpSrc[4] >> 4) & 3];
        lpDst[0] = lauPalette[lpSrc[4] >> 6];
        lpDst = reinterpret_cast<DecodedPixel*>(reinterpret_cast<u8*>(lpDst) + liPitch);
        lpDst[3] = lauPalette[lpSrc[5] & 3];
        lpDst[2] = lauPalette[(lpSrc[5] >> 2) & 3];
        lpDst[1] = lauPalette[(lpSrc[5] >> 4) & 3];
        lpDst[0] = lauPalette[lpSrc[5] >> 6];
        lpDst = reinterpret_cast<DecodedPixel*>(reinterpret_cast<u8*>(lpDst) + liPitch);
        lpDst[3] = lauPalette[lpSrc[6] & 3];
        lpDst[2] = lauPalette[(lpSrc[6] >> 2) & 3];
        lpDst[1] = lauPalette[(lpSrc[6] >> 4) & 3];
        lpDst[0] = lauPalette[lpSrc[6] >> 6];
        lpDst = reinterpret_cast<DecodedPixel*>(reinterpret_cast<u8*>(lpDst) + liPitch);
        lpDst[3] = lauPalette[lpSrc[7] & 3];
        lpDst[2] = lauPalette[(lpSrc[7] >> 2) & 3];
        lpDst[1] = lauPalette[(lpSrc[7] >> 4) & 3];
        lpDst[0] = lauPalette[lpSrc[7] >> 6];
    }
}
