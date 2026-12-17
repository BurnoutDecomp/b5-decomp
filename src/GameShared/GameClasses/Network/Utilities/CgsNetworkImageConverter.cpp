// CgsNetwork::NetworkImageConverter - the network mugshot/texture image pipeline.
//
// This TU reconstructs the seven X360-attested methods that live in this source file:
//   SetupPerfmons                       @ 0x82871860  register the eight CPU perfmons
//   Convert                             @ 0x828943A8  same-size convert dispatch
//   Copy                                @ 0x82871B08  same-format blit
//   ConvertX8R8G8B8ToA1R5G5B5           @ 0x8288EC98  same-size 32bpp -> 16bpp pack
//   ConvertAndResize                    @ 0x828944C8  validate + dispatch the resize convert
//   ConvertAndResizeX8R8G8B8ToA1R5G5B5  @ 0x8288EDD8  the bilinear/point resize + pack
//   UnpackFromNetworkTexture            @ 0x8288F498  blit into a locked GPU surface
// (The first three landed with the intro wave: BrnProgression::Profile::SetPlayerLicencePicture
// @0x8235A020 calls Convert, so mounting the Profile TU needed them.)
// Behaviour is taken from the X360 ARTIST asm; the geometry
// getters the X360 inlined (GetWidth/GetHeight/GetFormat/GetTexture/GetBitsPerPixel/GetTextureSize)
// are restored as NetworkTexture method calls.

#include "GameShared/GameClasses/Network/Utilities/CgsNetworkImageConverter.h"

#include "GameShared/GameClasses/Network/Texture/CgsNetworkTexture.h"   // CgsNetwork::NetworkTexture
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                      // CGS_ASSERT + the assert front-end
#include "GameShared/GameClasses/Development/CgsStrStream.h"            // CgsDev::StrStream (streamed asserts)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu

#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemSet (ARTIST calls XMemSet; DWARF CgsCore::MemSet)
#include "rw/core/stdc/util.h"   // rw::core::stdc::Min
#include "rw/math/fpu/scalar_operation.h"
#include <xtl.h>
#include <cstring>   // std::memset / std::memcpy (the X360 XMemSet / XMemCpy)

#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Utilities\\CgsNetworkImageConverter.cpp"

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\Utilities\\CgsNetworkImageConverter.cpp".

namespace CgsNetwork
{
    // ---- static perfmon handle storage ----------------------------------------------------------
    s32 NetworkImageConverter::miConvertPM       = -1;
    s32 NetworkImageConverter::miCopyPM          = -1;
    s32 NetworkImageConverter::miResizePM        = -1;
    s32 NetworkImageConverter::miUnpackToBufferPM = -1;
    s32 NetworkImageConverter::miXToRPM          = -1;
    s32 NetworkImageConverter::miCompressPM      = -1;
    s32 NetworkImageConverter::miUnpackToImage   = -1;
    s32 NetworkImageConverter::miPackToTexture   = -1;

    // ---- SetupPerfmons @ 0x82871860 -------------------------------------------------------------
    // Register the eight CPU perfmons the image pipeline brackets its regions with, then assert each
    // handle came back valid (>= 0). Every monitor is page 8, minimum 0, budget 1.0 ms, unscaled.
    void NetworkImageConverter::SetupPerfmons()
    {
        miConvertPM        = CgsDev::PerfMonCpu::AddMonitor("NIC - Convert",  CgsDev::E_PMP_8, false, 1.0f, false);
        miCopyPM           = CgsDev::PerfMonCpu::AddMonitor("NIC - Copy",     CgsDev::E_PMP_8, false, 1.0f, false);
        miResizePM         = CgsDev::PerfMonCpu::AddMonitor("NIC - Resize",   CgsDev::E_PMP_8, false, 1.0f, false);
        miUnpackToBufferPM = CgsDev::PerfMonCpu::AddMonitor("NIC - Unpack",   CgsDev::E_PMP_8, false, 1.0f, false);
        miXToRPM           = CgsDev::PerfMonCpu::AddMonitor("NIC - X8 to R5", CgsDev::E_PMP_8, false, 1.0f, false);
        miCompressPM       = CgsDev::PerfMonCpu::AddMonitor("DXT1 Compress",  CgsDev::E_PMP_8, false, 1.0f, false);
        miUnpackToImage    = CgsDev::PerfMonCpu::AddMonitor("DXT1 Unpack",    CgsDev::E_PMP_8, false, 1.0f, false);
        miPackToTexture    = CgsDev::PerfMonCpu::AddMonitor("DXT1 Pack",      CgsDev::E_PMP_8, false, 1.0f, false);

        CGS_ASSERT_AT(miConvertPM        >= 0,
            "miConvertPM >= 0", CGS_ARTIST_FILE, 78 /* ARTIST 0x828719D0 */);
        CGS_ASSERT_AT(miCopyPM           >= 0,
            "miCopyPM >= 0", CGS_ARTIST_FILE, 79 /* ARTIST 0x828719F8 */);
        CGS_ASSERT_AT(miResizePM         >= 0,
            "miResizePM >= 0", CGS_ARTIST_FILE, 80 /* ARTIST 0x82871A20 */);
        CGS_ASSERT_AT(miUnpackToBufferPM >= 0,
            "miUnpackToBufferPM >= 0", CGS_ARTIST_FILE, 81 /* ARTIST 0x82871A48 */);

        CGS_ASSERT_AT(miXToRPM           >= 0,
            "miXToRPM >= 0", CGS_ARTIST_FILE, 82 /* ARTIST 0x82871A70 */);
        CGS_ASSERT_AT(miCompressPM       >= 0,
            "miCompressPM >= 0", CGS_ARTIST_FILE, 83 /* ARTIST 0x82871A98 */);
        CGS_ASSERT_AT(miUnpackToImage    >= 0,
            "miUnpackToImage >= 0", CGS_ARTIST_FILE, 84 /* ARTIST 0x82871AC0 */);
        CGS_ASSERT_AT(miPackToTexture    >= 0,
            "miPackToTexture >= 0", CGS_ARTIST_FILE, 85 /* ARTIST 0x82871AE8 */);
    }

    // ---- Convert @ 0x828943A8 -------------------------------------------------------------------
    // Same-size convert: identical formats are a straight Copy; X8/A8 R8G8B8 -> A1R5G5B5 is the one
    // real conversion; anything else is the streamed "Cannot convert these formats!" assert
    // (CgsNetworkImageConverter.cpp:123). The whole body is bracketed by the Convert perfmon.
    // (X360 raw format words: 405274758 == 0x18280086 A8R8G8B8, 673710214 == 0x28280086 X8R8G8B8,
    //  405274691 == 0x18280043 A1R5G5B5.)
    void NetworkImageConverter::Convert(const NetworkTexture* lpSrcTexture, NetworkTexture* lpDstTexture)
    {
        CgsDev::PerfMonCpu::StartMonitor(miConvertPM);

        if (lpSrcTexture->GetFormat() == lpDstTexture->GetFormat())
        {
            Copy(lpSrcTexture, lpDstTexture);
        }
        else if ((lpSrcTexture->GetFormat() == renderengine::PIXELFORMAT_A8R8G8B8 &&
                  lpDstTexture->GetFormat() == renderengine::PIXELFORMAT_A1R5G5B5) ||
                 (lpSrcTexture->GetFormat() == renderengine::PIXELFORMAT_X8R8G8B8 &&
                  lpDstTexture->GetFormat() == renderengine::PIXELFORMAT_A1R5G5B5))
        {
            ConvertX8R8G8B8ToA1R5G5B5(lpSrcTexture, lpDstTexture);
        }
        else
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer,
                                         CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Cannot convert these formats!";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 123));
            CgsDev::Assert::EndAssert();
        }

        CgsDev::PerfMonCpu::StopMonitor(miConvertPM);
    }

    // ---- Copy @ 0x82871B08 ----------------------------------------------------------------------
    // Same-format blit: three geometry/format asserts (cpp:588/589/590), then one XMemCpy of
    // GetTextureSize() SOURCE bytes -- (srcBitsPerPixel * srcHeight * srcWidth + 7) / 8 -- from the
    // source pixel buffer to the destination's. Bracketed by the Copy perfmon.
    void NetworkImageConverter::Copy(const NetworkTexture* lpSrcTexture, NetworkTexture* lpDstTexture)
    {
        CgsDev::PerfMonCpu::StartMonitor(miCopyPM);

        CGS_ASSERT_AT(lpDstTexture->GetWidth()  >= lpSrcTexture->GetWidth(),
            "lpDstTexture->GetWidth() >= lpSrcTexture->GetWidth()",
            CGS_ARTIST_FILE, 588 /* ARTIST 0x82871B54 */);
        CGS_ASSERT_AT(lpDstTexture->GetHeight() >= lpSrcTexture->GetHeight(),
            "lpDstTexture->GetHeight() >= lpSrcTexture->GetHeight()",
            CGS_ARTIST_FILE, 589 /* ARTIST 0x82871B80 */);
        CGS_ASSERT_AT(lpDstTexture->GetFormat() == lpSrcTexture->GetFormat(),
            "lpDstTexture->GetFormat() == lpSrcTexture->GetFormat()",
            CGS_ARTIST_FILE, 590 /* ARTIST 0x82871BAC */);

        XMemCpy(lpDstTexture->GetTexture(), lpSrcTexture->GetTexture(),
                    static_cast<usize>(lpSrcTexture->GetTextureSize()));

        CgsDev::PerfMonCpu::StopMonitor(miCopyPM);
    }

    // ---- ConvertX8R8G8B8ToA1R5G5B5 @ 0x8288EC98 -------------------------------------------------
    // Straight (no resize) 32bpp -> 16bpp pack, row by row through each texture's own stride.
    // Same-size only (the two dimension asserts, cpp:195/196). The pack is the same one the resize
    // path uses: dst16 = 0x8000 | (R5 << 10) | (G5 << 5) | B5, taking the top five bits of each
    // source channel (the X360 forms it as 32*(32*((r&0x1F)-32) + (g&0x1F)) + (b&0x1F), whose
    // -32 term IS the forced alpha bit once truncated to 16 bits). Bracketed by the X8->R5 perfmon.
    void NetworkImageConverter::ConvertX8R8G8B8ToA1R5G5B5(const NetworkTexture* lpSrcTexture,
                                                          NetworkTexture* lpDstTexture)
    {
        CgsDev::PerfMonCpu::StartMonitor(miXToRPM);

        char* lpcSrcBuffer = lpSrcTexture->GetTexture();
        char* lpcDstBuffer = lpDstTexture->GetTexture();
        const s32   liSrcStride = lpSrcTexture->GetStride();
        const s32   liDstStride = lpDstTexture->GetStride();

        char* lpcSrcRow = lpcSrcBuffer;
        char* lpcDstRow = lpcDstBuffer;

        CGS_ASSERT_AT(lpSrcTexture->GetWidth()  == lpDstTexture->GetWidth(),
            "lpSrcTexture->GetWidth() == lpDstTexture->GetWidth()",
            CGS_ARTIST_FILE, 195 /* ARTIST 0x8288ED04 */);
        CGS_ASSERT_AT(lpSrcTexture->GetHeight() == lpDstTexture->GetHeight(),
            "lpSrcTexture->GetHeight() == lpDstTexture->GetHeight()",
            CGS_ARTIST_FILE, 196 /* ARTIST 0x8288ED30 */);

        for (s32 liRowIndex = 0; liRowIndex < lpDstTexture->GetHeight(); ++liRowIndex)
        {
            const s32* lpiSrcPixel = reinterpret_cast<const s32*>(lpcSrcRow);
            s16* lpi16DstPixel = reinterpret_cast<s16*>(lpcDstRow);

            for (s32 liPixelIndex = 0; liPixelIndex < lpDstTexture->GetWidth(); ++liPixelIndex)
            {
                const s32 liSourcePixel = *lpiSrcPixel++;
                const s32 liRed = (liSourcePixel >> 19) & 31;
                const s32 liGreen = (liSourcePixel >> 11) & 31;
                const s32 liBlue = (liSourcePixel >> 3) & 31;
                // Subtract 32 from the red term to set bit 15 in the packed A1R5G5B5 pixel.
                *lpi16DstPixel++ = static_cast<s16>(((liRed - 32) * 32 + liGreen) * 32 + liBlue);
            }

            lpcSrcRow += liSrcStride;
            lpcDstRow += liDstStride;
        }

        CgsDev::PerfMonCpu::StopMonitor(miXToRPM);
    }

    // ---- ConvertAndResize @ 0x828944C8 ----------------------------------------------------------
    // Validate the destination column range, then dispatch the only supported resize-convert
    // (X8R8G8B8 source -> A1R5G5B5 destination). Any other format pair fires a streamed assert.
    void NetworkImageConverter::ConvertAndResize(const NetworkTexture* lpSrcTexture,
                                                 NetworkTexture* lpDstTexture,
                                                 s32 liStartColumn, s32 liEndColumn)
    {
        CGS_ASSERT_AT(liStartColumn >= 0, "(liStartColumn >= 0)", CGS_ARTIST_FILE, 144);
        CGS_ASSERT_AT(liStartColumn < liEndColumn, "(liStartColumn < liEndColumn)", CGS_ARTIST_FILE, 145);
        CGS_ASSERT_AT(liStartColumn < lpDstTexture->GetWidth(), "(liStartColumn < lpDstTexture->GetWidth() )", CGS_ARTIST_FILE, 146);
        CGS_ASSERT_AT(liEndColumn > 0, "(liEndColumn > 0)", CGS_ARTIST_FILE, 148);
        CGS_ASSERT_AT(liEndColumn <= lpDstTexture->GetWidth(), "(liEndColumn <= lpDstTexture->GetWidth() )", CGS_ARTIST_FILE, 149);

        if (lpSrcTexture->GetFormat() == renderengine::PIXELFORMAT_X8R8G8B8 &&
            lpDstTexture->GetFormat() == renderengine::PIXELFORMAT_A1R5G5B5)
        {
            ConvertAndResizeX8R8G8B8ToA1R5G5B5(lpSrcTexture, lpDstTexture, liStartColumn, liEndColumn);
        }
        else
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer,
                                         CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Cannot convert and resize these formats!";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 161));
            CgsDev::Assert::EndAssert();
        }
    }

    // ---- ConvertAndResizeX8R8G8B8ToA1R5G5B5 @ 0x8288EDD8 ----------------------------------------
    // Resize an X8R8G8B8 source into an A1R5G5B5 destination over the column range
    // [liStartColumn, liEndColumn). Locals and block order follow DWARF CgsNetworkImageConverter.cpp
    // :236-277 (bilinear block) and :373-399 (point-sample block). A gentle magnify (source <= dest <=
    // 2x source in both axes) is bilinear filtered with 8.8 fixed-point weights; any other size relation
    // point-samples the source with float ratios. The destination is cleared first.
    void NetworkImageConverter::ConvertAndResizeX8R8G8B8ToA1R5G5B5(const NetworkTexture* lpSrcTexture,
                                                                   NetworkTexture* lpDstTexture,
                                                                   s32 liStartColumn, s32 liEndColumn)
    {
        s32 liDestWidth;       // DWARF :236
        s32 liDestHeight;      // :237
        s32 liSourceWidth;     // :238
        s32 liSourceHeight;    // :239

        CgsDev::PerfMonCpu::StartMonitor(miXToRPM);

        liDestWidth = liEndColumn - liStartColumn;
        liDestHeight = lpDstTexture->GetHeight();
        liSourceWidth = lpSrcTexture->GetWidth();
        liSourceHeight = lpSrcTexture->GetHeight();
        CgsCore::MemSet(lpDstTexture->GetTexture(), 0, lpDstTexture->GetStride() * liDestHeight);

        if (liSourceWidth <= liDestWidth && liSourceHeight <= liDestHeight &&
            liSourceWidth * 2 >= liDestWidth && liSourceHeight * 2 >= liDestHeight)
        {
            s32 liDestX;                  // :250
            s32 liDestY;                  // :251
            u32 luSourceRowIncrement;     // :252
            u32 luDestRowIncrement;       // :253
            u32 lauSourceX[2];            // :254
            u32 lauSourceY[2];            // :255
            u32 lauRatioX[2];             // :256
            u32 lauRatioY[2];             // :257
            u32 lauSourcePixel[4];        // :258
            u32 lauSourceR[4];            // :259
            u32 lauSourceG[4];            // :260
            u32 lauSourceB[4];            // :261
            u32 luDestR;                  // :262
            u32 luDestG;                  // :263
            u32 luDestB;                  // :264
            u16* lpu16Dest;               // :265
            u32* lpuSource;               // :266
            u32 luIncrementX;             // :267
            u32 luIncrementY;             // :268
            u32 luRatio00;                // :269
            u32 luRatio01;                // :270
            u32 luRatio10;                // :271
            u32 luRatio11;                // :272
            u32 luSourceYFraction;        // :273
            u32 luSourceXFraction;        // :274
            u32 luTest;                   // :275
            s32 liPixelOffsetY;           // :276
            s32 liPixelOffsetX;           // :277

            luSourceRowIncrement = lpSrcTexture->GetStride() / 4 - liSourceWidth;      // ARTIST 0x8288EE6C
            luDestRowIncrement = lpDstTexture->GetStride() / 2 - liDestWidth;          // ARTIST 0x8288EE88
            CGS_ASSERT_AT((lpSrcTexture->GetStride() % 4) == 0, "(lpSrcTexture->GetStride() % 4) == 0", CGS_ARTIST_FILE, 279);
            CGS_ASSERT_AT((lpDstTexture->GetStride() % 4) == 0, "(lpDstTexture->GetStride() % 4) == 0", CGS_ARTIST_FILE, 280);
            CGS_ASSERT_AT(lpSrcTexture->GetBitsPerPixel() == 32, "lpSrcTexture->GetBitsPerPixel() == 32", CGS_ARTIST_FILE, 281);
            CGS_ASSERT_AT(lpDstTexture->GetBitsPerPixel() == 16, "lpDstTexture->GetBitsPerPixel() == 16", CGS_ARTIST_FILE, 282);

            // DWARF :265/:266 type lpu16Dest / lpuSource over the char* texture buffers (ARTIST 0x8288EF68-0x8288EF70).
            lpu16Dest = reinterpret_cast<u16*>(lpDstTexture->GetTexture()) + liStartColumn;
            lpuSource = reinterpret_cast<u32*>(lpSrcTexture->GetTexture());
            // DWARF :267/:268. ARTIST divides these 8.8 coordinates with signed divw (+ twi checks) and shifts the
            // quotient with srwi: the numerators below are the int products (liSourceWidth << 8) * n, the strength-reduced
            // step being luIncrementX/Y (ARTIST 0x8288EF88 / 0x8288F038: slwi r5,r28,8 / slwi r18,r23,8).
            luIncrementX = liSourceWidth << 8;
            luIncrementY = liSourceHeight << 8;

            for (liDestY = 0; liDestY < liDestHeight; ++liDestY)
            {
                lauSourceY[0] = (liSourceHeight << 8) * liDestY / liDestHeight;
                lauSourceY[1] = (liSourceHeight << 8) * (liDestY + 1) / liDestHeight;
                luSourceYFraction = lauSourceY[1] & 0xFF;
                luTest = luSourceYFraction * ((lauSourceY[1] >> 8) - (lauSourceY[0] >> 8));
                luTest = rw::core::stdc::Min(1u, luTest);
                lauRatioY[0] = (luSourceYFraction - 0x100) * luTest + 0x100;
                lauRatioY[1] = 0x100 - lauRatioY[0];

                lauSourceX[1] = 0;
                for (liDestX = 0; liDestX < liDestWidth; ++liDestX)
                {
                    lauSourceX[0] = lauSourceX[1];
                    lauSourceX[1] = (liSourceWidth << 8) * (liDestX + 1) / liDestWidth;
                    luSourceXFraction = lauSourceX[1] & 0xFF;
                    luTest = luSourceXFraction * ((lauSourceX[1] >> 8) - (lauSourceX[0] >> 8));
                    luTest = rw::core::stdc::Min(1u, luTest);
                    lauRatioX[0] = (luSourceXFraction - 0x100) * luTest + 0x100;
                    lauRatioX[1] = 0x100 - lauRatioX[0];

                    luRatio00 = lauRatioX[0] * lauRatioY[0];
                    luRatio01 = lauRatioX[0] * lauRatioY[1];
                    luRatio10 = lauRatioX[1] * lauRatioY[0];
                    luRatio11 = lauRatioX[1] * lauRatioY[1];

                    liPixelOffsetX = rw::core::stdc::Min(1, liDestWidth - 1 - liDestX);
                    liPixelOffsetY = rw::core::stdc::Min(1, liDestHeight - 1 - liDestY) * liSourceWidth;
                    // The bound is the (uint32_t*) end of the source buffer: ARTIST 0x8288F0C8-0x8288F0FC, assert text at 0x820EF458.
                    CGS_ASSERT_AT((lpuSource + liPixelOffsetY + liPixelOffsetX) < reinterpret_cast<u32*>(lpSrcTexture->GetTexture() + lpSrcTexture->GetTextureSize()), "(lpuSource + liPixelOffsetY + liPixelOffsetX) < (uint32_t *) (lpSrcTexture->GetTexture() + lpSrcTexture->GetTextureSize())", CGS_ARTIST_FILE, 322);

                    lauSourcePixel[0] = lpuSource[0];
                    lauSourcePixel[1] = lpuSource[liPixelOffsetX];
                    lauSourcePixel[2] = lpuSource[liPixelOffsetY];
                    lauSourcePixel[3] = lpuSource[liPixelOffsetY + liPixelOffsetX];

                    lauSourceR[0] = (lauSourcePixel[0] >> 16) & 0xFF;
                    lauSourceR[1] = (lauSourcePixel[1] >> 16) & 0xFF;
                    lauSourceR[2] = (lauSourcePixel[2] >> 16) & 0xFF;
                    lauSourceR[3] = (lauSourcePixel[3] >> 16) & 0xFF;
                    lauSourceG[0] = (lauSourcePixel[0] >> 8) & 0xFF;
                    lauSourceG[1] = (lauSourcePixel[1] >> 8) & 0xFF;
                    lauSourceG[2] = (lauSourcePixel[2] >> 8) & 0xFF;
                    lauSourceG[3] = (lauSourcePixel[3] >> 8) & 0xFF;
                    lauSourceB[0] = lauSourcePixel[0] & 0xFF;
                    lauSourceB[1] = lauSourcePixel[1] & 0xFF;
                    lauSourceB[2] = lauSourcePixel[2] & 0xFF;
                    lauSourceB[3] = lauSourcePixel[3] & 0xFF;

                    luDestR = (lauSourceR[0] * luRatio00 + lauSourceR[1] * luRatio10 +
                               lauSourceR[2] * luRatio01 + lauSourceR[3] * luRatio11) >> 19 & 0x1F;
                    luDestG = (lauSourceG[0] * luRatio00 + lauSourceG[1] * luRatio10 +
                               lauSourceG[2] * luRatio01 + lauSourceG[3] * luRatio11) >> 19 & 0x1F;
                    luDestB = (lauSourceB[0] * luRatio00 + lauSourceB[1] * luRatio10 +
                               lauSourceB[2] * luRatio01 + lauSourceB[3] * luRatio11) >> 19 & 0x1F;

                    *lpu16Dest = static_cast<u16>(((luDestR + 32) * 32 + luDestG) * 32 + luDestB);
                    ++lpu16Dest;
                    lpuSource += (lauSourceX[1] >> 8) - (lauSourceX[0] >> 8);
                }

                lpu16Dest += luDestRowIncrement;
                lpuSource += ((lauSourceY[1] >> 8) - (lauSourceY[0] >> 8)) * luSourceRowIncrement +
                             (((lauSourceY[1] >> 8) - (lauSourceY[0] >> 8)) - 1) * liSourceWidth;
            }
        }
        else
        {
            s32 liColumnsFromEnd;         // :373
            f32 lfWidthRatio;             // :375
            f32 lfHeightRatio;            // :376
            char* lpcSrcBuffer;           // :378
            char* lpcDstBuffer;           // :379
            s32 liSrcBytesPerPixel;       // :384
            s32 liDstBytesPerPixel;       // :385
            s32 liDstRow;                 // :387
            s32 liDstPixel;               // :388

            liColumnsFromEnd = lpDstTexture->GetWidth() - liEndColumn;
            lfWidthRatio = static_cast<f32>(liSourceWidth) /
                           static_cast<f32>(lpDstTexture->GetWidth() - liColumnsFromEnd - liStartColumn);
            lfHeightRatio = static_cast<f32>(liSourceHeight) / static_cast<f32>(liDestHeight);
            lpcSrcBuffer = lpSrcTexture->GetTexture();
            lpcDstBuffer = lpDstTexture->GetTexture();
            CGS_ASSERT_AT(0 == (lpSrcTexture->GetBitsPerPixel() % 8), "0 == (lpSrcTexture->GetBitsPerPixel() % 8)", CGS_ARTIST_FILE, 382);
            CGS_ASSERT_AT(0 == (lpDstTexture->GetBitsPerPixel() % 8), "0 == (lpDstTexture->GetBitsPerPixel() % 8)", CGS_ARTIST_FILE, 383);
            liSrcBytesPerPixel = lpSrcTexture->GetBitsPerPixel() / 8;
            liDstBytesPerPixel = lpDstTexture->GetBitsPerPixel() / 8;

            for (liDstRow = 0; liDstRow < lpDstTexture->GetHeight(); ++liDstRow)
            {
                s32 liSrcRow = static_cast<s32>(static_cast<f32>(liDstRow) * lfHeightRatio);               // :391
                char* lpcSrcRowPointer = lpcSrcBuffer + lpSrcTexture->GetStride() * liSrcRow;               // :393
                char* lpcDstRowPointer = lpcDstBuffer + lpDstTexture->GetStride() * liDstRow;               // :394

                for (liDstPixel = liStartColumn; liDstPixel < lpDstTexture->GetWidth() - liColumnsFromEnd; ++liDstPixel)
                {
                    s32 liSrcPixel = static_cast<s32>(static_cast<f32>(liDstPixel - liStartColumn) * lfWidthRatio);   // :398
                    // ARTIST 0x8288F424 (lwzx, signed shifts srawi 0x13/0xb/3) and 0x8288F454 (sth): the 32-bit source pixel is read
                    // and the A1R5G5B5 half-word written through the char* row pointers.
                    s32 liSourcePixel = *reinterpret_cast<s32*>(lpcSrcRowPointer + liSrcPixel * liSrcBytesPerPixel);     // :399
                    *reinterpret_cast<s16*>(lpcDstRowPointer + liDstPixel * liDstBytesPerPixel) =
                        static_cast<s16>(((((liSourcePixel >> 19) & 31) - 32) * 32 + ((liSourcePixel >> 11) & 31)) * 32 +
                                         ((liSourcePixel >> 3) & 31));
                }
            }
        }

        CgsDev::PerfMonCpu::StopMonitor(miXToRPM);
    }

    // ---- UnpackFromNetworkTexture @ 0x8288F498 --------------------------------------------------
    // Blit lpcSrcTexture's pixels into a locked GPU texture surface. The number of rows is the
    // smaller of the source height (in rows, or DXT blocks for a compressed format) and the locked
    // surface's height; the per-row byte count is the smaller of the source and destination strides.
    // If the strides are equal the whole image copies in one block.
    void NetworkImageConverter::UnpackFromNetworkTexture(const NetworkTexture* lpcSrcTexture,
                                                          renderengine::Texture::Locked* lpDstLocked)
    {
        const s32 liDestStride = static_cast<s32>(lpDstLocked->muStride);
        const s32 liSrcStride = lpcSrcTexture->GetStride();
        s32 liRowsToCopy;
        const s32 liBytesToCopy = rw::math::fpu::Min(liDestStride, liSrcStride);
        const char* lpcSrcPointer = lpcSrcTexture->GetTexture();
        char* lpcDstPointer = static_cast<char*>(lpDstLocked->mpPixelData);
        const renderengine::PixelFormat leFormat = lpcSrcTexture->GetFormat();

        if (leFormat == renderengine::PIXELFORMAT_A1R5G5B5 ||
            leFormat == renderengine::PIXELFORMAT_G8B8 ||
            leFormat == renderengine::PIXELFORMAT_A8R8G8B8)
        {
            const s32 liDestHeight = lpDstLocked->muHeight;
            liRowsToCopy = lpcSrcTexture->GetHeight();
            if (liRowsToCopy >= liDestHeight)
                liRowsToCopy = liDestHeight;
        }
        else if (leFormat == renderengine::PIXELFORMAT_DXT1)
        {
            liRowsToCopy = rw::math::fpu::Min(lpcSrcTexture->GetHeightInBlocks(), static_cast<s32>(lpDstLocked->muHeight));
        }
        else
        {
            liRowsToCopy = 0;
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer,
                                         CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Unexpected texture format: " << static_cast<s32>(lpcSrcTexture->GetFormat()) << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 674));
            CgsDev::Assert::EndAssert();
        }

        if (liSrcStride != static_cast<s32>(lpDstLocked->muStride))
        {
            for (s32 liRowIndex = 0; liRowIndex < liRowsToCopy; ++liRowIndex)
            {
                XMemCpy(lpcDstPointer, lpcSrcPointer, static_cast<size_t>(liBytesToCopy));
                lpcSrcPointer += liSrcStride;
                lpcDstPointer += lpDstLocked->muStride;
            }
        }
        else
        {
            XMemCpy(lpDstLocked->mpPixelData, lpcSrcTexture->GetTexture(),
                    static_cast<size_t>(static_cast<s32>(lpDstLocked->muStride) * liRowsToCopy));
        }
    }
}

#undef CGS_ARTIST_FILE
