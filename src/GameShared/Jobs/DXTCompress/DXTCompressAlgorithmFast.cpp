// fdxt - the fast DXT block compressor the network texture job runs, and its helpers.
//
// A block is read as sixteen 32-bit A,R,G,B pixels. Formats other than 32-bit ARGB are first
// expanded into a 64-byte scratch block. The colour endpoints start as the block's bounding-box
// corners; above quality 4 FindColourEndpoints searches around them, scoring each candidate
// pair with the index error of a full encode and caching the pairs it has already tried. The
// search effort is set by liQuality (5, 10, 20, 25, 30, 50, 60, 70 and 100 are the steps).
//
// Pixels and blocks are read and written as native big-endian words (ARTIST: `lwz` at 0x82AD0BE4, 0x82AD128C).

#include "GameShared/Jobs/DXTCompress/DXTCompressAlgorithmFast.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"

#include "GameShared/Jobs/CgsJobAssert.h"   // CGS_ASSERT_STREAM_AT, the job form

namespace
{
    // Source formats fdxt accepts.
    const s32 KI_FORMAT_A1R5G5B5 = static_cast<s32>(renderengine::PIXELFORMAT_A1R5G5B5);
    const s32 KI_FORMAT_YUY2     = static_cast<s32>(renderengine::PIXELFORMAT_G8B8);   // the camera's packed 4:2:2 plane
    const s32 KI_FORMAT_ARGB32   = static_cast<s32>(renderengine::PIXELFORMAT_X8R8G8B8);

    // Block selection flags: ARTIST tests them as signed (cmpwi, 0x82AD1F14, 0x82AD1F34, 0x82AD1F88).
    const s32 KI_FLAG_EXPLICIT_ALPHA     = 0x100;
    const s32 KI_FLAG_INTERPOLATED_ALPHA = 0x200;
    const s32 KI_FLAG_ALPHA_MASK         = 0x300;
    const s32 KI_FLAG_NO_COLOUR_BLOCK    = 0x10;

    const u32 KU_WORST_ERROR = 0x7FFFFFFF;

    // Interpolated-alpha code for each of the eight evenly spaced steps between the block's
    // minimum and maximum alpha (step 0 is the minimum, which is code 1).
    const u32 KAU_ALPHA_STEP_CODES[8] = { 1, 7, 6, 5, 4, 3, 2, 0 };

    // -------------------------------------------------------------------------------------
    // The four-entry palette of a 5:6:5 endpoint pair, as 0xAARRGGBB words. Four colours
    // (two interpolated at thirds) when colour 0 is the greater, else three colours and
    // transparent black. The same expansion is inlined in every endpoint scorer and in the
    // block encoder.
    // -------------------------------------------------------------------------------------
    // __forceinline: ARTIST expands it in all four users (0x82AD0A34, 0x82AD0C2C, 0x82AD0EC0, 0x82AD10D8) and has no copy.
    __forceinline void BuildColourPalette(u32 luColour0, u32 luColour1, u32* lpuPalette)
    {
        const u32 luR0 = (((luColour0 >> 11) & 0x1F) * 255 + 16) / 31;
        const u32 luG0 = (((luColour0 >> 5) & 0x3F) * 255 + 32) / 63;
        const u32 luB0 = ((luColour0 & 0x1F) * 255 + 16) / 31;
        const u32 luR1 = (((luColour1 >> 11) & 0x1F) * 255 + 16) / 31;
        const u32 luG1 = (((luColour1 >> 5) & 0x3F) * 255 + 32) / 63;
        const u32 luB1 = ((luColour1 & 0x1F) * 255 + 16) / 31;

        const u32 luEntry0 = ((0xFFFF0000u | ((luR0 & 0xFF) << 8) | luG0) << 8) | luB0;
        const u32 luEntry1 = ((0xFFFF0000u | ((luR1 & 0xFF) << 8) | luG1) << 8) | luB1;
        lpuPalette[0] = luEntry0;
        lpuPalette[1] = luEntry1;

        if (luColour0 > luColour1)
        {
            lpuPalette[2] = ((0xFFFF0000u | ((((2 * ((luEntry0 >> 16) & 0xFF) + ((luEntry1 >> 16) & 0xFF)) / 3) & 0xFF) << 8) |
                              ((2 * ((luEntry0 >> 8) & 0xFF) + ((luEntry1 >> 8) & 0xFF)) / 3)) << 8) | ((2 * (luEntry0 & 0xFF) + (luEntry1 & 0xFF)) / 3);
            lpuPalette[3] = ((0xFFFF0000u | ((((2 * ((luEntry1 >> 16) & 0xFF) + ((luEntry0 >> 16) & 0xFF)) / 3) & 0xFF) << 8) |
                              ((2 * ((luEntry1 >> 8) & 0xFF) + ((luEntry0 >> 8) & 0xFF)) / 3)) << 8) | ((2 * (luEntry1 & 0xFF) + (luEntry0 & 0xFF)) / 3);
        }
        else
        {
            const u32 luR0E = (luEntry0 >> 16) & 0xFF;
            const u32 luG0E = (luEntry0 >> 8) & 0xFF;
            const u32 luB0E = luEntry0 & 0xFF;
            const u32 luR1E = (luEntry1 >> 16) & 0xFF;
            const u32 luG1E = (luEntry1 >> 8) & 0xFF;
            const u32 luB1E = luEntry1 & 0xFF;
            lpuPalette[2] = ((0xFFFF0000u | ((((luR0E + luR1E) / 2) & 0xFF) << 8) | ((luG0E + luG1E) / 2)) << 8) | ((luB0E + luB1E) / 2);
            lpuPalette[3] = 0;
        }
    }

    // 0xAARRGGBB to 5:6:5 by truncation.
    inline u32 ToColour565(u32 luArgb)
    {
        const u32 luStep = (luArgb & ~0x001F0000u) | (((luArgb >> 3) | (luArgb << 29)) & 0x001F0000u);
        const u32 luPacked = (luArgb & ~0x0007FF00u) | (((luStep >> 2) | (luStep << 30)) & 0x0007FF00u);
        return (luPacked >> 3) & 0xFFFF;
    }

    // Squared RGB distance to each palette entry; the nearest index goes to *lpiIndex and its
    // distance is returned (ties keep the lower index).
    u32 FindClosestColourRGB(u32 luColour, s32* lpiIndex, const u32* lpuPalette)
    {
        const s32 liR = static_cast<s32>((luColour >> 16) & 0xFF);
        const s32 liG = static_cast<s32>((luColour >> 8) & 0xFF);
        const s32 liB = static_cast<s32>(luColour & 0xFF);

        u32 luBest  = KU_WORST_ERROR;
        s32 liIndex = 0;
        for (s32 liEntry = 0; liEntry < 4; ++liEntry)
        {
            const u32 luEntry = lpuPalette[liEntry];
            const s32 liDR = liR - static_cast<s32>((luEntry >> 16) & 0xFF);
            const s32 liDG = liG - static_cast<s32>((luEntry >> 8) & 0xFF);
            const s32 liDB = liB - static_cast<s32>(luEntry & 0xFF);
            const u32 luDistance = static_cast<u32>(liDG * liDG) + static_cast<u32>(liDB * liDB) +
                                   static_cast<u32>(liDR * liDR);
            if (luDistance < luBest)
            {
                luBest  = luDistance;
                liIndex = liEntry;
            }
        }
        *lpiIndex = liIndex;
        return luBest;
    }

    // As FindClosestColourRGB, with the alpha channel in the distance.
    u32 FindClosestColourARGB(u32 luColour, s32* lpiIndex, const u32* lpuPalette)
    {
        const s32 liA = static_cast<s32>(luColour >> 24);
        const s32 liR = static_cast<s32>((luColour >> 16) & 0xFF);
        const s32 liG = static_cast<s32>((luColour >> 8) & 0xFF);
        const s32 liB = static_cast<s32>(luColour & 0xFF);

        u32 luBest  = KU_WORST_ERROR;
        s32 liIndex = 0;
        for (s32 liEntry = 0; liEntry < 4; ++liEntry)
        {
            const u32 luEntry = lpuPalette[liEntry];
            const s32 liDA = liA - static_cast<s32>(luEntry >> 24);
            const s32 liDR = liR - static_cast<s32>((luEntry >> 16) & 0xFF);
            const s32 liDG = liG - static_cast<s32>((luEntry >> 8) & 0xFF);
            const s32 liDB = liB - static_cast<s32>(luEntry & 0xFF);
            const u32 luDistance = static_cast<u32>(liDG * liDG) + static_cast<u32>(liDB * liDB) +
                                   static_cast<u32>(liDR * liDR) + static_cast<u32>(liDA * liDA);
            if (luDistance < luBest)
            {
                luBest  = luDistance;
                liIndex = liEntry;
            }
        }
        *lpiIndex = liIndex;
        return luBest;
    }

    // Squared RGB distance between a colour and a palette entry. ARTIST expands the four uses below and keeps no copy; the name is ours.
    inline u32 ColourDistanceRGB(s32 liR, s32 liG, s32 liB, u32 luEntry)
    {
        const s32 liDR = liR - static_cast<s32>((luEntry >> 16) & 0xFF);
        const s32 liDG = liG - static_cast<s32>((luEntry >> 8) & 0xFF);
        const s32 liDB = liB - static_cast<s32>(luEntry & 0xFF);
        return static_cast<u32>(liDG * liDG) + static_cast<u32>(liDB * liDB) + static_cast<u32>(liDR * liDR);
    }

    // The squared RGB distance to the nearest palette entry.
    u32 GetClosestColourErrorRGB(u32 luColour, const u32* lpuPalette)
    {
        const s32 liR = static_cast<s32>((luColour >> 16) & 0xFF);
        const s32 liG = static_cast<s32>((luColour >> 8) & 0xFF);
        const s32 liB = static_cast<s32>(luColour & 0xFF);

        u32 luBest = ColourDistanceRGB(liR, liG, liB, lpuPalette[0]);
        const u32 luDistance1 = ColourDistanceRGB(liR, liG, liB, lpuPalette[1]);
        if (luDistance1 < luBest)
        {
            luBest = luDistance1;
        }
        const u32 luDistance2 = ColourDistanceRGB(liR, liG, liB, lpuPalette[2]);
        if (luDistance2 < luBest)
        {
            luBest = luDistance2;
        }
        const u32 luDistance3 = ColourDistanceRGB(liR, liG, liB, lpuPalette[3]);
        return (luDistance3 < luBest) ? luDistance3 : luBest;
    }

    // The helpers of this file are unnamed in ARTIST and no build with symbols has the file: their names are ours.

    // Four pixels' alpha rounded to four bits, the first pixel in the low bits.
    inline u32 PackExplicitAlphaRow(const u8* lpRow)
    {
        const u32 luAlpha3 = (lpRow[12] * 15u + 0x80) / 255;
        const u32 luAlpha2 = (lpRow[8] * 15u + 0x80) / 255;
        const u32 luAlpha1 = (lpRow[4] * 15u + 0x80) / 255;
        const u32 luAlpha0 = (lpRow[0] * 15u + 0x80) / 255;
        return static_cast<u16>((((luAlpha3 << 4) | luAlpha2) << 4 | luAlpha1) << 4) | static_cast<u16>(luAlpha0);
    }

    // A half-word in little-endian order.
    inline void StoreU16(u8* lpDst, u32 luValue)
    {
        lpDst[0] = static_cast<u8>(luValue);
        lpDst[1] = static_cast<u8>(luValue >> 8);
    }

    // Explicit alpha, one half-word per row. ARTIST 0x82ACFE80 (called by fdxt).
    void CompressExplicitAlphaBlock(const u8* lpBlock, s32 liPitch, u8* lpDst)
    {
        StoreU16(lpDst, PackExplicitAlphaRow(lpBlock));
        lpBlock += liPitch;
        StoreU16(lpDst + 2, PackExplicitAlphaRow(lpBlock));
        lpBlock += liPitch;
        StoreU16(lpDst + 4, PackExplicitAlphaRow(lpBlock));
        lpBlock += liPitch;
        StoreU16(lpDst + 6, PackExplicitAlphaRow(lpBlock));
    }

    // The 3-bit code of one pixel between the block's extremes; 0 when the block is flat.
    // __forceinline: ARTIST expands the sixteen uses (0x82AD00D8..0x82AD0530) and has no copy of this or of the row below.
    __forceinline u32 InterpolatedAlphaCode(u32 luAlpha, u32 luMax, u32 luMin)
    {
        if (luMax == luMin)
        {
            return 0;
        }
        const u32 luRange = luMax - luMin;
        return KAU_ALPHA_STEP_CODES[((luAlpha - luMin) * 7 + ((luRange + 1) >> 1)) / luRange];
    }

    __forceinline u32 InterpolatedAlphaRow(const u8* lpRow, u32 luMax, u32 luMin)
    {
        const u32 luCode0 = InterpolatedAlphaCode(lpRow[0], luMax, luMin);
        const u32 luCode1 = InterpolatedAlphaCode(lpRow[4], luMax, luMin);
        const u32 luCode2 = InterpolatedAlphaCode(lpRow[8], luMax, luMin);
        const u32 luCode3 = InterpolatedAlphaCode(lpRow[12], luMax, luMin);
        return (((((luCode3 << 3) | luCode2) << 3) | luCode1) << 3) | luCode0;
    }

    // Interpolated alpha: the block's maximum and minimum, then twelve bits of codes per row. ARTIST 0x82AD0080 (called by fdxt).
    void CompressInterpolatedAlphaBlock(const u8* lpBlock, s32 liPitch, u8* lpDst)
    {
        const u8* lpRow = lpBlock;
        u32 luMin = 0xFF;
        u32 luMax = 0;
        for (s32 liRow = 0; 4 > liRow; ++liRow)
        {
            for (s32 liOffset = 0; liOffset < 16; liOffset += 4)
            {
                const u32 luAlpha = lpRow[liOffset];
                luMin = (luMin < luAlpha) ? luMin : luAlpha;
                luMax = (luMax > luAlpha) ? luMax : luAlpha;
            }
            lpRow += liPitch;
        }

        const u32 luRow0 = InterpolatedAlphaRow(lpBlock, luMax, luMin);
        lpBlock += liPitch;
        const u32 luRow1 = InterpolatedAlphaRow(lpBlock, luMax, luMin);
        lpBlock += liPitch;
        const u32 luRow2 = InterpolatedAlphaRow(lpBlock, luMax, luMin);
        lpBlock += liPitch;
        const u32 luRow3 = InterpolatedAlphaRow(lpBlock, luMax, luMin);

        lpDst[0] = static_cast<u8>(luMax);
        lpDst[1] = static_cast<u8>(luMin);
        // The code bytes have their own pointer (0x82AD0564).
        u8* lpCodes = lpDst + 2;
        StoreU16(lpCodes, static_cast<u16>(luRow1 << 12) | luRow0);
        StoreU16(lpCodes + 2, static_cast<u16>(luRow2 << 8) | (luRow1 >> 4));
        StoreU16(lpCodes + 4, (luRow3 << 4) | (luRow2 >> 8));
    }
}

// ConvertYUVPixel (ARTIST 0x82AD05A0), CreateARGBBlockFromYUY2 (0x82AD06B0), CreateARGBBlockFromUncompressedYUYV
// (0x82AD0788) and CreateARGBBlockFromA1R5G5B5 (0x82AD0818) are exported by name with no namespace, so they
// have external linkage; the file's other helpers are unnamed in ARTIST (sub_82AD0080, sub_82AD09A0 ... :
// internal linkage) and stay in the anonymous namespace. No DWARF dump covers this file.

// One YUV pixel (BT.601 studio swing) to opaque A,R,G,B bytes. ARTIST computes it in scalar
// single precision (0x82AD05F8 fmadds, 0x82AD05FC / 0x82AD060C fnmsubs, 0x82AD0600 fmadds; a
// shared scaled luma, all three channels before the first clamp), truncates each channel after
// adding 0.5f (0x82001DA0) and clamps it to 0..255. Constants: 16.0f 0x82004000, 128.0f
// 0x820080E4, 1.164383f 0x82142D9C, 1.596027f 0x82142DAC, 0.391762f 0x82142DA8, 0.812968f
// 0x82142DA4, 2.017232f 0x82142DA0.
void ConvertYUVPixel(u8* lpDst, f32 lfY, f32 lfU, f32 lfV)
{
    lfY -= 16.0f;    // 0x82004000
    lfU -= 128.0f;   // 0x820080E4
    lfV -= 128.0f;

    const f32 lfRed   = 1.16438305f * lfY + 1.59602702f * lfV;                        // 0x82142D9C, 0x82142DAC
    const f32 lfGreen = 1.16438305f * lfY - 0.391761988f * lfU - 0.812968016f * lfV;   // 0x82142DA8, 0x82142DA4
    const f32 lfBlue  = 1.16438305f * lfY + 2.01723194f * lfU;                        // 0x82142DA0

    lpDst[0] = 0xFF;

    s32 liRed = static_cast<s32>(lfRed + 0.5f);
    if (liRed < 0)
    {
        liRed = 0;
    }
    else if (liRed > 0xFF)
    {
        liRed = 0xFF;
    }
    lpDst[1] = static_cast<u8>(liRed);

    s32 liGreen = static_cast<s32>(lfGreen + 0.5f);
    if (liGreen < 0)
    {
        liGreen = 0;
    }
    else if (liGreen > 0xFF)
    {
        liGreen = 0xFF;
    }
    lpDst[2] = static_cast<u8>(liGreen);

    s32 liBlue = static_cast<s32>(lfBlue + 0.5f);
    if (liBlue < 0)
    {
        liBlue = 0;
    }
    else if (liBlue > 0xFF)
    {
        liBlue = 0xFF;
    }
    lpDst[3] = static_cast<u8>(liBlue);
}

// A packed 4:2:2 block (Y0 U Y1 V per pixel pair) to sixteen ARGB pixels.
void CreateARGBBlockFromYUY2(u8* lpDst, const u8* lpSrc, s32 liPitch)
{
    const u8* lpRow = lpSrc;
    for (s32 liRow = 0; liRow < 4; ++liRow)
    {
        const u8* lpPair = lpRow;
        for (s32 liPair = 0; liPair < 2; ++liPair)
        {
            ConvertYUVPixel(lpDst, static_cast<f32>(lpPair[0]), static_cast<f32>(lpPair[1]),
                            static_cast<f32>(lpPair[3]));
            lpDst += 4;
            ConvertYUVPixel(lpDst, static_cast<f32>(lpPair[2]), static_cast<f32>(lpPair[1]),
                            static_cast<f32>(lpPair[3]));
            lpDst  += 4;
            lpPair += 4;
        }
        lpRow += liPitch;
    }
}

// A block of 32-bit (-, Y, U, V) pixels to sixteen ARGB pixels.
void CreateARGBBlockFromUncompressedYUYV(u8* lpDst, const u8* lpSrc, s32 liPitch)
{
    const u8* lpRow = lpSrc;
    for (s32 liRow = 0; liRow < 4; ++liRow)
    {
        const u8* lpPixel = lpRow;
        for (s32 liPixel = 0; liPixel < 4; ++liPixel)
        {
            ConvertYUVPixel(lpDst, static_cast<f32>(lpPixel[1]), static_cast<f32>(lpPixel[2]),
                            static_cast<f32>(lpPixel[3]));
            lpDst   += 4;
            lpPixel += 4;
        }
        lpRow += liPitch;
    }
}

// A block of 16-bit 1:5:5:5 pixels to sixteen ARGB pixels (alpha always 0xFF, each 5-bit
// channel widened by repeating its top three bits). liPitch counts pixels. ARTIST 0x82AD0818
// reads each pixel with `lhz ; extsh` (0x82AD0834 / 0x82AD083C, a signed half-word) and writes
// the result with a native `stw`, so the pointers are typed (the console's own byte order); it
// advances the source row by liPitch * 2 bytes (`slwi r31,r5,1`) from base registers biased by
// two elements (`addi r8,r3,8 ; addi r9,r4,4`), the strength-reduced form of the indexed
// row * pitch + pixel and row * 4 + pixel accesses written here.
void CreateARGBBlockFromA1R5G5B5(u32* lpDst, const s16* lpSrc, s32 liPitch)
{
    for (s32 liRow = 0; liRow < 4; ++liRow)
    {
        for (s32 liPixel = 0; liPixel < 4; ++liPixel)
        {
            const u32 luPixel = static_cast<u32>(static_cast<s32>(lpSrc[liRow * liPitch + liPixel]));
            u32 luValue = (luPixel & 0x7C00) - 0x8000;
            luValue = (luValue << 3) + (luPixel & 0x3E0);
            luValue = (luValue << 2) + (luPixel & 0x7000);
            luValue = (luValue << 1) + (luPixel & 0x1F);
            luValue = (luValue << 2) + (luPixel & 0x380);
            luValue = (luValue << 1) + (static_cast<u32>(static_cast<s32>(luPixel) >> 2) & 7);
            lpDst[liRow * 4 + liPixel] = luValue;
        }
    }
}

namespace
{
    // Has this pair been scored already? ARTIST expands it (0x82AD09B8..0x82AD0A10) and tests the answer as a bool.
    inline bool IsPairCached(const u32* lpuCache, u32 luKey)
    {
        for (s32 liEntry = 0; liEntry < static_cast<s32>(lpuCache[0]); ++liEntry)
        {
            if (lpuCache[1 + liEntry] == luKey)
            {
                return true;
            }
        }
        return false;
    }

    // ARTIST 0x82AD09A0. Score an endpoint pair against the sixteen packed pixels: the summed squared RGB error of
    // every pixel's nearest palette entry, abandoned once it passes luLimit. A pair already in
    // the cache scores KU_WORST_ERROR; a new pair is added while the cache has room.
    u32 EvaluateEndpoints(u32* lpuCache, const u32* lpuPixels, u32 luColour0, u32 luColour1, u32 luLimit)
    {
        const u32 luKey = (luColour0 << 16) | luColour1;
        if (IsPairCached(lpuCache, luKey))
        {
            return KU_WORST_ERROR;
        }
        const s32 liCount = static_cast<s32>(lpuCache[0]);
        if (liCount < 256)
        {
            lpuCache[liCount + 1] = luKey;
            lpuCache[0] = lpuCache[0] + 1;
        }

        u32 lauPalette[4];
        BuildColourPalette(luColour0, luColour1, lauPalette);

        u32 luError = 0;
        const u32* lpuPixel = lpuPixels;
        for (s32 liRow = 0; liRow < 4; ++liRow)
        {
            for (s32 liColumn = 0; liColumn < 4; ++liColumn)
            {
                luError += GetClosestColourErrorRGB(*lpuPixel, lauPalette);
                if (luError > luLimit)
                {
                    return luError;
                }
                ++lpuPixel;
            }
        }
        return luError;
    }

    // The red-only score of a pair of 5-bit red levels: each level is passed in the blue field
    // of a 5:6:5 colour, so the palette's blue channel carries the expanded red, and it is
    // measured against the pixels' red byte.
    u32 EvaluateRedEndpoints(const u32* lpuPixels, u32 luColour0, u32 luColour1)
    {
        u32 lauPalette[4];
        BuildColourPalette(luColour0, luColour1, lauPalette);

        u32 luError = 0;
        for (s32 liPixel = 0; liPixel < 16; ++liPixel)
        {
            const s32 liRed = static_cast<s32>((lpuPixels[liPixel] >> 16) & 0xFF);
            u32 luBest = KU_WORST_ERROR;
            for (s32 liEntry = 0; liEntry < 4; ++liEntry)
            {
                const s32 liDelta = liRed - static_cast<s32>(lauPalette[liEntry] & 0xFF);
                const u32 luDistance = static_cast<u32>(liDelta * liDelta);
                if (luDistance < luBest)
                {
                    luBest = luDistance;
                }
            }
            luError += luBest;
        }
        return luError;
    }

    // The red+blue score of a pair of (red << 11 | blue) colours.
    u32 EvaluateRedBlueEndpoints(const u32* lpuPixels, u32 luColour0, u32 luColour1)
    {
        u32 lauPalette[4];
        BuildColourPalette(luColour0, luColour1, lauPalette);

        u32 luError = 0;
        for (s32 liPixel = 0; liPixel < 16; ++liPixel)
        {
            const u32 luPixel = lpuPixels[liPixel];
            const s32 liBlue = static_cast<s32>(luPixel & 0xFF);
            const s32 liRed  = static_cast<s32>((luPixel >> 16) & 0xFF);
            u32 luBest = KU_WORST_ERROR;
            for (s32 liEntry = 0; liEntry < 4; ++liEntry)
            {
                const s32 liDB = liBlue - static_cast<s32>(lauPalette[liEntry] & 0xFF);
                const s32 liDR = liRed - static_cast<s32>((lauPalette[liEntry] >> 16) & 0xFF);
                const u32 luDistance = static_cast<u32>(liDR * liDR) + static_cast<u32>(liDB * liDB);
                if (luDistance < luBest)
                {
                    luBest = luDistance;
                }
            }
            luError += luBest;
        }
        return luError;
    }

    // Write the colour block: both endpoints as little-endian half-words, then a byte of 2-bit
    // palette indices per row. Returns the summed error. With no alpha block (liAlphaMode 0)
    // the alpha channel takes part in the index choice, so transparent pixels pick the
    // transparent-black entry of a three-colour block.
    u32 EncodeColourBlock(const u8* lpBlock, s32 liPitch, u8* lpDst, u32 luColour0, u32 luColour1,
                          s32 liAlphaMode)
    {
        u32 lauPalette[4];
        BuildColourPalette(luColour0, luColour1, lauPalette);

        StoreU16(lpDst, luColour0);
        StoreU16(lpDst + 2, luColour1);

        u32 luError = 0;
        const u8* lpPixel = lpBlock;
        if (liAlphaMode == 0)
        {
            for (s32 liRow = 0; liRow < 4; ++liRow)
            {
                u32 luIndices = 0;
                for (s32 liShift = 0; liShift < 8; liShift += 2)
                {
                    s32 liIndex = 0;
                    luError += FindClosestColourARGB(*reinterpret_cast<const u32*>(lpPixel), &liIndex, lauPalette);
                    luIndices |= static_cast<u32>(liIndex) << liShift;
                    lpPixel += 4;
                }
                lpDst[4 + liRow] = static_cast<u8>(luIndices);
                lpPixel += liPitch - 16;
            }
        }
        else
        {
            for (s32 liRow = 0; liRow < 4; ++liRow)
            {
                u32 luIndices = 0;
                for (s32 liShift = 0; liShift < 8; liShift += 2)
                {
                    s32 liIndex = 0;
                    luError += FindClosestColourRGB(*reinterpret_cast<const u32*>(lpPixel), &liIndex, lauPalette);
                    luIndices |= static_cast<u32>(liIndex) << liShift;
                    lpPixel += 4;
                }
                lpDst[4 + liRow] = static_cast<u8>(luIndices);
                lpPixel += liPitch - 16;
            }
        }
        return luError;
    }

    // One pixel or colour bound, byte by byte: the search copies pixels as four bytes (0x82AD13B4..0x82AD13EC) and the
    // bounds as words (0x82AD14F0, 0x82AD17A4).
    struct PixelBytes
    {
        u8 a, r, g, b;
    };
    union PixelColour
    {
        u32 muArgb;
        struct
        {
            u8 a, r, g, b;
        };
    };

#define DXT_MIN(a, b) ((a) < (b) ? (a) : (b))
#define DXT_MAX(a, b) ((a) > (b) ? (a) : (b))

    // Search the endpoints of a packed block from its colour bounds; it leaves as soon as a pair is good enough
    // (0x82AD1590, 0x82AD1620, 0x82AD1A50, 0x82AD1B00 and 0x82AD1C6C all branch to the caller's last step, 0x82AD1D30).
    // PROVISIONAL NAME: ARTIST expands it at its only call and keeps no copy, no build names it.
    __forceinline u32 SearchColourEndpoints(u32* lauCache, const u32* lauPixels, const PixelBytes& lMin, const PixelBytes& lMax,
                                            u32& luColour0, u32& luColour1, s32 liQuality)
    {
        // A candidate within this error ends the search.
        u32 luGoodEnough = 4;
        if (liQuality >= 40)
            luGoodEnough = 3;
        if (liQuality >= 60)
            luGoodEnough = 1;
        if (liQuality >= 70)
            luGoodEnough = 0;

        const u32 luMaxColour = ToColour565(reinterpret_cast<const u32&>(lMax));
        const u32 luMinColour = ToColour565(reinterpret_cast<const u32&>(lMin));

        u32 luBest    = KU_WORST_ERROR;
        luColour0 = luMaxColour;
        luColour1 = luMinColour;

        // Stage 1: the bounding box, its reverse (quality 5), or every ordered pair of the block's own colours.
        if (liQuality >= 5)
        {
            luBest = EvaluateEndpoints(lauCache, lauPixels, luColour0, luColour1, luBest);
            if (luBest != 0)
            {
                if (liQuality == 5)
                {
                    const u32 luError = EvaluateEndpoints(lauCache, lauPixels, luMinColour, luMaxColour, luBest);
                    if (luError < luBest)
                    {
                        luBest    = luError;
                        luColour0 = luMinColour;
                        luColour1 = luMaxColour;
                        if (luError <= luGoodEnough)
                            return luBest;
                    }
                }
                else if (liQuality >= 10)
                {
                    for (s32 liFirst = 0; liFirst < 16; ++liFirst)
                    {
                        const u32 luFirst = ToColour565(lauPixels[liFirst]);
                        for (s32 liSecond = 0; liSecond < 16; ++liSecond)
                        {
                            const u32 luSecond = ToColour565(lauPixels[liSecond]);
                            if (luFirst > luSecond)
                            {
                                const u32 luError = EvaluateEndpoints(lauCache, lauPixels, luFirst, luSecond, luBest);
                                if (luError < luBest)
                                {
                                    luBest    = luError;
                                    luColour0 = luFirst;
                                    luColour1 = luSecond;
                                    if (luError <= luGoodEnough)
                                        return luBest;
                                }
                            }
                        }
                    }
                }
            }
        }

        // Stage 2 (quality above 10): search 5:6:5 boxes around the endpoints, in one pass.
        for (s32 liPass = 0; liPass < 1; ++liPass)
        {
            if (liQuality > 10)
            {
            // The bounding box stretched to double its extent about each corner, clamped to 0..255, then widened by one
            // level down and two up in 5:6:5.
            PixelColour lLow;
            PixelColour lHigh;
            lLow.r  = static_cast<u8>(DXT_MAX(0, 2 * lMin.r - lMax.r));
            lLow.g  = static_cast<u8>(DXT_MAX(0, 2 * lMin.g - lMax.g));
            lLow.b  = static_cast<u8>(DXT_MAX(0, 2 * lMin.b - lMax.b));
            lHigh.r = static_cast<u8>(DXT_MIN(0xFF, 2 * lMax.r - lMin.r));
            lHigh.g = static_cast<u8>(DXT_MIN(0xFF, 2 * lMax.g - lMin.g));
            lHigh.b = static_cast<u8>(DXT_MIN(0xFF, 2 * lMax.b - lMin.b));

            PixelColour lLevelLow;
            PixelColour lLevelHigh;
            lLevelLow.r  = static_cast<u8>(DXT_MAX(0, ((lLow.r >> 3) & 0x1F) - 1));
            lLevelLow.g  = static_cast<u8>(DXT_MAX(0, ((lLow.g >> 2) & 0x3F) - 1));
            lLevelLow.b  = static_cast<u8>(DXT_MAX(0, ((lLow.b >> 3) & 0x1F) - 1));
            lLevelHigh.r = static_cast<u8>(DXT_MIN(0x1F, ((lHigh.r >> 3) & 0x1F) + 2));
            lLevelHigh.g = static_cast<u8>(DXT_MIN(0x3F, ((lHigh.g >> 2) & 0x3F) + 2));
            lLevelHigh.b = static_cast<u8>(DXT_MIN(0x1F, ((lHigh.b >> 3) & 0x1F) + 2));

            // Per-endpoint search ranges. At quality 100 both endpoints range over the whole widened box; below it each
            // range is the box clipped to [endpoint - quality/50, endpoint + quality/40 + 1].
            PixelColour lC0Low;
            PixelColour lC0High;
            PixelColour lC1Low;
            PixelColour lC1High;
            if (liQuality >= 100)
            {
                lC1Low  = lC0Low  = lLevelLow;
                lC1High = lC0High = lLevelHigh;
            }
            else
            {
                const u32 luShrink = static_cast<u32>(liQuality / 50);
                const u32 luGrow   = static_cast<u32>(liQuality / 40 + 1);

                lC0Low.r = static_cast<u8>(DXT_MAX(static_cast<u32>(lLevelLow.r), ((luColour0 >> 11) & 0x1F) - luShrink));
                lC0Low.g = static_cast<u8>(DXT_MAX(static_cast<u32>(lLevelLow.g), ((luColour0 >> 5) & 0x3F) - luShrink));
                lC0Low.b = static_cast<u8>(DXT_MAX(static_cast<u32>(lLevelLow.b), (luColour0 & 0x1F) - luShrink));
                lC0High.r = static_cast<u8>(DXT_MIN(0x1Fu, DXT_MIN(static_cast<u32>(lLevelHigh.r), ((luColour0 >> 11) & 0x1F) + luGrow)));
                lC0High.g = static_cast<u8>(DXT_MIN(0x3Fu, DXT_MIN(static_cast<u32>(lLevelHigh.g), ((luColour0 >> 5) & 0x3F) + luGrow)));
                lC0High.b = static_cast<u8>(DXT_MIN(0x1Fu, DXT_MIN(static_cast<u32>(lLevelHigh.b), (luColour0 & 0x1F) + luGrow)));

                lC1Low.r = static_cast<u8>(DXT_MAX(static_cast<u32>(lLevelLow.r), ((luColour1 >> 11) & 0x1F) - luShrink));
                lC1Low.g = static_cast<u8>(DXT_MAX(static_cast<u32>(lLevelLow.g), ((luColour1 >> 5) & 0x3F) - luShrink));
                lC1Low.b = static_cast<u8>(DXT_MAX(static_cast<u32>(lLevelLow.b), (luColour1 & 0x1F) - luShrink));
                lC1High.r = static_cast<u8>(DXT_MIN(0x1Fu, DXT_MIN(static_cast<u32>(lLevelHigh.r), ((luColour1 >> 11) & 0x1F) + luGrow)));
                lC1High.g = static_cast<u8>(DXT_MIN(0x3Fu, DXT_MIN(static_cast<u32>(lLevelHigh.g), ((luColour1 >> 5) & 0x3F) + luGrow)));
                lC1High.b = static_cast<u8>(DXT_MIN(0x1Fu, DXT_MIN(static_cast<u32>(lLevelHigh.b), (luColour1 & 0x1F) + luGrow)));
            }

            // Colour 0 over its box against the current colour 1 (quality 20 and up).
            if (liQuality >= 20)
            {
                for (u32 luR = lC0Low.r; luR <= lC0High.r; ++luR)
                {
                    for (u32 luB = lC0Low.b; luB <= lC0High.b; ++luB)
                    {
                        for (u32 luG = lC0Low.g; luG <= lC0High.g; ++luG)
                        {
                            const u32 luCandidate = (((luR << 6) | luG) << 5) | luB;
                            if (luCandidate > luColour1)
                            {
                                const u32 luError = EvaluateEndpoints(lauCache, lauPixels, luCandidate, luColour1, luBest);
                                if (luError < luBest)
                                {
                                    luBest    = luError;
                                    luColour0 = luCandidate;
                                    if (luError <= luGoodEnough)
                                        return luBest;
                                }
                            }
                        }
                    }
                }
            }

            // Colour 1 over its box against the current colour 0 (quality 25 and up).
            if (liQuality >= 25)
            {
                for (u32 luR = lC1Low.r; luR <= lC1High.r; ++luR)
                {
                    for (u32 luB = lC1Low.b; luB <= lC1High.b; ++luB)
                    {
                        for (u32 luG = lC1Low.g; luG <= lC1High.g; ++luG)
                        {
                            const u32 luCandidate = (((luR << 6) | luG) << 5) | luB;
                            if (luColour0 > luCandidate)
                            {
                                const u32 luError = EvaluateEndpoints(lauCache, lauPixels, luColour0, luCandidate, luBest);
                                if (luError < luBest)
                                {
                                    luBest    = luError;
                                    luColour1 = luCandidate;
                                    if (luError <= luGoodEnough)
                                        return luBest;
                                }
                            }
                        }
                    }
                }
            }

            // Both endpoints together (quality 30 and up): red pairs first, then red and blue, then the full colours; a
            // stage is entered only while its partial score beats the best total. Candidates far worse than the best
            // skip one level ahead.
            if (liQuality >= 30)
            {
                for (u32 luR0 = lC0Low.r; luR0 <= lC0High.r; ++luR0)
                {
                    for (u32 luR1 = lC1Low.r; luR1 <= lC1High.r; ++luR1)
                    {
                        if (luR0 > luR1 || liQuality >= 50)
                        {
                            if (EvaluateRedEndpoints(lauPixels, luR0, luR1) < luBest)
                            {
                                for (u32 luB0 = lC0Low.b; luB0 <= lC0High.b; ++luB0)
                                {
                                    const u32 luRedBlue0 = (luR0 << 11) | luB0;
                                    for (u32 luB1 = lC1Low.b; luB1 <= lC1High.b; ++luB1)
                                    {
                                        const u32 luRedBlueError =
                                            EvaluateRedBlueEndpoints(lauPixels, luRedBlue0, (luR1 << 11) | luB1);
                                        if (luRedBlueError < luBest)
                                        {
                                            for (u32 luG0 = lC0Low.g; luG0 <= lC0High.g; ++luG0)
                                            {
                                                const u32 luCandidate0 = (((luR0 << 6) | luG0) << 5) | luB0;
                                                for (u32 luG1 = lC1Low.g; luG1 <= lC1High.g; ++luG1)
                                                {
                                                    const u32 luCandidate1 = (((luR1 << 6) | luG1) << 5) | luB1;
                                                    if (luCandidate0 > luCandidate1 || liQuality >= 60)
                                                    {
                                                        const u32 luError = EvaluateEndpoints(
                                                            lauCache, lauPixels, luCandidate0, luCandidate1, luBest);
                                                        if (luError < luBest)
                                                        {
                                                            luBest    = luError;
                                                            luColour0 = luCandidate0;
                                                            luColour1 = luCandidate1;
                                                            if (luError <= luGoodEnough)
                                                                return luBest;
                                                        }
                                                        else if (luError - luBest > 0x10)
                                                        {
                                                            ++luG1;
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                        else if (luRedBlueError - luBest > 0x1000)
                                        {
                                            ++luB1;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (liQuality == 100)
                break;
            }
        }

        return luBest;
    }

    // ARTIST 0x82AD1338. Choose the colour endpoints for one block (see the TU banner). Returns the winning pair's
    // score; *lpuColour0 / *lpuColour1 receive the 5:6:5 endpoints.
    u32 FindColourEndpoints(const u8* lpBlock, s32 liPitch, u32* lpuColour0, u32* lpuColour1,
                            s32 liAlphaMode, s32 liQuality)
    {
        PixelBytes lMin = { 0xFF, 0xFF, 0xFF, 0xFF };
        PixelBytes lMax = { 0, 0, 0, 0 };

        // The block repacked as sixteen consecutive pixels.
        u32 lauPixels[16];

        // Endpoint pairs already scored: [0] = count, then up to 256 keys.
        u32 lauCache[1 + 256];

        u32* lpPackedRow = lauPixels;
        for (s32 liRow = 0; 4 > liRow; ++liRow)
        {
            PixelBytes* lpPacked = reinterpret_cast<PixelBytes*>(lpPackedRow);
            const u8* lpPixel = lpBlock;
            lpPackedRow += 4;
            for (s32 liPixel = 0; 4 > liPixel; ++liPixel)
            {
                const u32 luPixel = *reinterpret_cast<const u32*>(lpPixel);
                const PixelBytes& lrPixel = reinterpret_cast<const PixelBytes&>(luPixel);
                *lpPacked++ = *reinterpret_cast<const PixelBytes*>(lpPixel);
                if (lMin.a >= lrPixel.a)
                    lMin.a = lrPixel.a;
                if (lMin.r >= lrPixel.r)
                    lMin.r = lrPixel.r;
                if (lMin.g >= lrPixel.g)
                    lMin.g = lrPixel.g;
                if (lMin.b >= lrPixel.b)
                    lMin.b = lrPixel.b;
                if (lMax.a <= lrPixel.a)
                    lMax.a = lrPixel.a;
                if (lMax.r <= lrPixel.r)
                    lMax.r = lrPixel.r;
                if (lMax.g <= lrPixel.g)
                    lMax.g = lrPixel.g;
                if (lMax.b <= lrPixel.b)
                    lMax.b = lrPixel.b;
                lpPixel += 4;
            }
            lpBlock += liPitch;
        }

        lauCache[0] = 0;

        u32 luColour0;
        u32 luColour1;
        const u32 luBest = SearchColourEndpoints(lauCache, lauPixels, lMin, lMax, luColour0, luColour1, liQuality);

        // Without an alpha block, a block holding any pixel under half alpha is written in three-colour order so its
        // transparent-black entry is available.
        if (liAlphaMode == 0 && lMin.a < 0x80 && luColour0 > luColour1)
        {
            const u32 luSwap = luColour0;
            luColour0 = luColour1;
            luColour1 = luSwap;
        }

        *lpuColour0 = luColour0;
        *lpuColour1 = luColour1;
        return luBest;
    }

#undef DXT_MIN
#undef DXT_MAX

    // Byte-swap both 16-bit halves of each of the block's two words.
    inline void SwapBlockHalfWords(u8* lpBlock)
    {
        for (s32 liWord = 0; liWord < 2; ++liWord)
        {
            u32& lruWord = reinterpret_cast<u32*>(lpBlock)[liWord];
            lruWord = ((lruWord >> 8) & 0xFFFF00FFu) | ((lruWord << 8) & 0xFF00FFFFu);
        }
    }
}

void fdxt(u8* lpDst, const u8* lpSrc, s32 liSrcPitch, s32 liNumBlocks, s32 liFlags,
          s32 liQuality, s32 leFormat, bool lbInputIsUncompressedYUYV)
{
    // The console initialises none of these: its unsupported-format arm goes on with what the stack slots hold
    // (0x82AD1E54, 0x82AD1E58), and so does the block pointer of a plain ARGB source until the loop sets it (0x82AD1E7C).
    u8 lauBlock[16 * 4];
    u32 luColour0;
    u32 luColour1;
    s32 liPixelPitch;                // the A1R5G5B5 source counts pixels
    s32 liSrcAdvance;                // source bytes per block
    const u8* lpBlock;
    s32 liBlockPitch = liSrcPitch;   // pitch of the block the compressors read

    switch (leFormat)
    {
    default:
        CGS_ASSERT_STREAM_AT(false, " Unsupported image format passed to DXT compression job", "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\DXTCompress\\DXTCompressAlgorithmFast.cpp", 1220);
        break;
    case KI_FORMAT_ARGB32:
        if (lbInputIsUncompressedYUYV)
        {
            liBlockPitch = 16;
            lpBlock      = lauBlock;
        }
        liSrcAdvance = 16;
        break;
    case KI_FORMAT_A1R5G5B5:
        liPixelPitch = liSrcPitch / 2;
        liBlockPitch = 16;
        lpBlock      = lauBlock;
        liSrcAdvance = 8;
        break;
    case KI_FORMAT_YUY2:
        liBlockPitch = 16;
        lpBlock      = lauBlock;
        liSrcAdvance = 8;
        break;
    }

    if (liNumBlocks <= 0)
    {
        return;
    }

    const s32 liExplicitAlpha = liFlags & KI_FLAG_EXPLICIT_ALPHA;
    const s32 liColourBlock = ~liFlags & KI_FLAG_NO_COLOUR_BLOCK;
    for (s32 liBlock = 0; liBlock < liNumBlocks; ++liBlock)
    {
        if (leFormat == KI_FORMAT_A1R5G5B5)
        {
            // The byte buffers are the helper's typed pixel rows: ARTIST 0x82AD0818 reads the source
            // with `lhz ; extsh` and writes the block with `stw` (see the helper's comment).
            CreateARGBBlockFromA1R5G5B5(reinterpret_cast<u32*>(lauBlock), reinterpret_cast<const s16*>(lpSrc),
                                        liPixelPitch);
        }
        else if (leFormat == KI_FORMAT_YUY2)
        {
            CreateARGBBlockFromYUY2(lauBlock, lpSrc, liSrcPitch);
        }
        else if (lbInputIsUncompressedYUYV)
        {
            CreateARGBBlockFromUncompressedYUYV(lauBlock, lpSrc, liSrcPitch);
        }
        else
        {
            lpBlock = lpSrc;
        }

        if (liExplicitAlpha)
        {
            CompressExplicitAlphaBlock(lpBlock, liBlockPitch, lpDst);
            SwapBlockHalfWords(lpDst);
            lpDst += 8;
        }
        else if (liFlags & KI_FLAG_INTERPOLATED_ALPHA)
        {
            CompressInterpolatedAlphaBlock(lpBlock, liBlockPitch, lpDst);
            SwapBlockHalfWords(lpDst);
            lpDst += 8;
        }

        if (liColourBlock)
        {
            FindColourEndpoints(lpBlock, liBlockPitch, &luColour0, &luColour1, liFlags, liQuality);
            EncodeColourBlock(lpBlock, liBlockPitch, lpDst, luColour0, luColour1, liFlags & KI_FLAG_ALPHA_MASK);
            SwapBlockHalfWords(lpDst);
            lpDst += 8;
        }

        lpSrc += liSrcAdvance;
    }
}
