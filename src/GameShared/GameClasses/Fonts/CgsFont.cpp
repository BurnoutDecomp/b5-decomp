#include "GameShared/GameClasses/Fonts/CgsFont.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"   // ConvertUtf8CharToUtf16Char
#include "rw/rwcore_structs.h"                          // rw::IResourceAllocator
#define CGS_ARTIST_CGSFONT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\fonts\\CgsFont.cpp"
// CgsResource::Font glyph lookup. Faithful ports of the X360 ARTIST bodies:
//   FindFontChar          0x827E6D40  (hash + binary search over the bucket)
//   GetFontChar(CgsUtf8*) 0x827EC588  (UTF-8 -> UTF-16, then FindFontChar + fallback)
// The debug-text renderer (CgsGraphics::TextRenderer) drives these per character.


namespace CgsResource
{
    // Faithful port of X360 0x827E6D40. The glyph ids (mpaFontCharIds) are sorted within each of
    // the 128 hash buckets; mauHashOffsets[hash]..mauHashOffsets[hash+1] bound this char's bucket.
    // Returns the matching FontChar, or null if the char is not in the font.
    const FontChar* Font::FindFontChar(CgsUtf16 lu16Char) const
    {
        const u32 luHash = lu16Char & KU_HASH_MASK;
        CGS_ASSERT_AT(luHash + 1 < KU_HASH_TABLE_SIZE, "luHash + 1 < KU_HASH_TABLE_SIZE",
                      CGS_ARTIST_FONT_HEADER_FILE, 280);
        u32 luBeginIndex = mauHashOffsets[luHash];
        u32 luEndIndex = mauHashOffsets[luHash + 1];
        CGS_ASSERT_AT(luEndIndex >= luBeginIndex, "luEndIndex >= luBeginIndex",
                      CGS_ARTIST_FONT_HEADER_FILE, 284);
        CGS_ASSERT_AT(luEndIndex <= muNumChars, "luEndIndex <= muNumChars",
                      CGS_ARTIST_FONT_HEADER_FILE, 285);

        while (luBeginIndex < luEndIndex)
        {
            const u32      luMid     = luBeginIndex + ((luEndIndex - luBeginIndex) >> 1);
            const CgsUtf16 lu16MidId = mpaFontCharIds[luMid];
            if (lu16MidId == lu16Char)
                return &mpaFontChars[luMid];
            if (lu16MidId < lu16Char)
                luBeginIndex = luMid + 1;
            else if (lu16MidId > lu16Char)
                luEndIndex = luMid;
        }
        return 0;
    }

    // GetFontChar (both overloads) is header-inline in CgsFont.h (DWARF CgsFont.h:116 / :120).

    // Faithful port of X360 0x82834F20. Walks one line of the string (stops at '\n'), accumulating
    // each glyph's mfAdvance into the running width, then adds the last glyph's actual extent
    // (mStart.x + mDimensionsUV.x) and scales by mScaleUV.x. '\r' is skipped; Burnout '^' colour
    // codes are parsed and excluded: "^<digit>" begins a code that runs to the next '^' (or end),
    // and "^^" while a code is active is the literal-caret escape. (Empty string -> 0.)
    float Font::GetStringWidth(const CgsUtf8* lpUtf8String) const
    {
        // DWARF CgsFont.cpp:53: locals lbAlternateTextColour :55, lfLength :56, lpFontChar :57 and the :59 streamed
        // assert. ARTIST 0x82834F3C / 0x82834F44 sets the flag and the 0.0 length (f31) before the assert, and the
        // empty string returns that unscaled length (0x828350E4 `fmr f1, f31`): the walk is the body of one
        // `if (*lpUtf8String != 0)` and the function ends in a single `return lfLength`.
        bool lbAlternateTextColour = false;
        float lfLength = 0.0f;
        CGS_ASSERT_STREAM_AT(lpUtf8String != 0, "Invalid string pointer", CGS_ARTIST_CGSFONT_FILE, 59);   // CgsFont.cpp:59
        if (*lpUtf8String != 0)
        {
            const FontChar* lpFontChar = GetFontChar(lpUtf8String);
            const CgsUtf8*  lpCursor   = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
            lfLength = lpFontChar->mStart.x;

            while (*lpCursor != 0 && *lpCursor != '\n')
            {
                if (*lpCursor == '^' && lpCursor[1] == '^' && lbAlternateTextColour)
                {
                    // "^^" while a colour code is active: the literal-caret escape -- consume both.
                    lbAlternateTextColour = false;
                    lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                    lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                    continue;
                }
                if (*lpCursor == '^' && lpCursor[1] >= '0' && lpCursor[1] <= '9')
                {
                    // "^<digit>": a colour code -- skip to the next '^' (or the end of the string).
                    const CgsUtf8* lpScan = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                    while (*lpScan != 0 && *lpScan != '^')
                        lpScan = CgsUnicode::IncrementUtf8Pointer(lpScan);
                    lpCursor = CgsUnicode::IncrementUtf8Pointer(lpScan);
                    lbAlternateTextColour = true;
                    continue;
                }
                if (*lpCursor != '\r')
                {
                    lfLength += lpFontChar->mfAdvance;
                    lpFontChar = GetFontChar(lpCursor);
                }
                lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
            }

            lfLength = (lpFontChar->mStart.x + lpFontChar->mDimensionsUV.x + lfLength) * mScaleUV.x;
        }
        return lfLength;
    }

    // [tut-ticker] Faithful port of X360 0x828350F8 -- GetStringWidth's whole-string sibling:
    // the same walk and '^' colour-code machine, but '\n' does not end the line -- it
    // contributes the SPACE glyph's advance (the console's `GetFontChar(" ")->mfAdvance` arm)
    // and the glyph cursor is left unchanged. Used by the in-game ticker to measure each
    // queued line (newlines render as gaps in the scrolling ribbon).
    float Font::GetStringWidthIgnoringNewlines(const CgsUtf8* lpUtf8String) const
    {
        // DWARF CgsFont.cpp:122: locals lbAlternateTextColour :124, lfLength :125, lpFontChar :126 and the :128 streamed
        // assert (ARTIST li r5, 0x80). Same walk as GetStringWidth with a single return (0x828352DC `fmr f1, f31`).
        bool lbAlternateTextColour = false;
        float lfLength = 0.0f;
        CGS_ASSERT_STREAM_AT(lpUtf8String != 0, "Invalid string pointer", CGS_ARTIST_CGSFONT_FILE, 128);   // CgsFont.cpp:128
        if (*lpUtf8String != 0)
        {
            const FontChar* lpFontChar = GetFontChar(lpUtf8String);
            const CgsUtf8*  lpCursor   = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
            lfLength = lpFontChar->mStart.x;

            while (*lpCursor != 0)
            {
                if (*lpCursor == '^' && lpCursor[1] == '^' && lbAlternateTextColour)
                {
                    lbAlternateTextColour = false;
                    lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                    lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                    continue;
                }
                if (*lpCursor == '^' && lpCursor[1] >= '0' && lpCursor[1] <= '9')
                {
                    const CgsUtf8* lpScan = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                    while (*lpScan != 0 && *lpScan != '^')
                        lpScan = CgsUnicode::IncrementUtf8Pointer(lpScan);
                    lpCursor = CgsUnicode::IncrementUtf8Pointer(lpScan);
                    lbAlternateTextColour = true;
                    continue;
                }
                if (*lpCursor == '\n')
                {
                    // Newline: a space's advance (ARTIST 0x82835268..0x82835278, the " " literal at 0x82004094); the glyph
                    // cursor is refreshed like any other character's.
                    lfLength += GetFontChar(reinterpret_cast<const CgsUtf8*>(" "))->mfAdvance;
                    lpFontChar = GetFontChar(lpCursor);
                }
                else if (*lpCursor != '\r')
                {
                    lfLength += lpFontChar->mfAdvance;
                    lpFontChar = GetFontChar(lpCursor);
                }
                lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
            }

            lfLength = (lpFontChar->mStart.x + lpFontChar->mDimensionsUV.x + lfLength) * mScaleUV.x;
        }
        return lfLength;
    }

    // Faithful port of X360 0x828352F0. Finds the [start,end) of the next line of lpString that fits
    // lfMaxWidthInEm and returns that line's rendered width (in em). Skips leading whitespace, ends a
    // line on '\n'/'\r', and -- when lbWordWrap -- wraps at the last space (or hard-breaks an over-long
    // word). Burnout '^<digits>...^' colour codes are skipped. Width is accumulated in pre-scale units
    // (a running sum of glyph advances) and multiplied by mScaleUV.x on return, like GetStringWidth.
    // [The IDA prototype mistypes the return as float* (the r3 pointer); the value callers use is the
    // width returned in f1 -- see RenderStringInternal. Reconstructed from the clean Hex-Rays output +
    // the asm for the per-exit width formula.]
    float Font::GetStringStartAndEnd(const CgsUtf8* lpUtf8String, float lfWidth,
                                     const CgsUtf8** lppOutStart, const CgsUtf8** lppOutEnd,
                                     bool lbForceWrap) const
    {
        // DecFIGS CgsFont.cpp:203-209 and ARTIST 0x82835308-0x828353B4.
        f32 lfLength;
        f32 lfLastLength = 0.0f; // ARTIST 0x82001CC0.
        const f32 lfMaxLength = lfWidth / mScaleUV.x;
        f32 lfActualLength;
        bool lbFoundSpace = false;
        const FontChar* lpFontChar;
        const CgsUtf8* lpUtf8StringEnd;

        while (*lpUtf8String == ' ' || *lpUtf8String == '\n' || *lpUtf8String == '\r')
        {
            lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
            if (*lpUtf8String == 0)
            {
                *lppOutStart = lpUtf8String;
                *lppOutEnd = lpUtf8String;
                return lfLastLength;
            }
        }

        *lppOutStart = lpUtf8String;
        if (*lpUtf8String == 0)
        {
            *lppOutEnd = lpUtf8String;
            return lfLastLength;
        }

        lpFontChar = GetFontChar(lpUtf8String);
        lpUtf8StringEnd = 0;
        lfLength = lpFontChar->mStart.x;

        while (*lpUtf8String)
        {
            if (*lpUtf8String == '^' && lpUtf8String[1] >= '0' && lpUtf8String[1] <= '9')
            {
                lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                while (*lpUtf8String && *lpUtf8String != '^')
                    lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                if (*lpUtf8String == 0)
                    break;
            }

            if (*lpUtf8String == '\n' || *lpUtf8String == '\r')
            {
                if (lfLength >= lfMaxLength && lbFoundSpace)
                {
                    *lppOutEnd = lpUtf8StringEnd;
                    return lfLastLength * mScaleUV.x;
                }
                *lppOutEnd = lpUtf8String;
                return lfLength * mScaleUV.x;
            }

            if (*lpUtf8String == ' ')
            {
                lbFoundSpace = true;
                lfActualLength = lpFontChar->mStart.x + lpFontChar->mDimensionsUV.x + lfLength;
                if (lfActualLength >= lfMaxLength)
                {
                    if (lpUtf8StringEnd)
                    {
                        *lppOutEnd = lpUtf8StringEnd;
                        return lfLastLength * mScaleUV.x;
                    }
                    break;
                }
                lpUtf8StringEnd = lpUtf8String;
                lfLastLength = lfActualLength;
            }

            if (lbForceWrap && !lbFoundSpace)
            {
                lfActualLength = lpFontChar->mStart.x + lpFontChar->mDimensionsUV.x + lfLength;
                if (lfActualLength < lfMaxLength)
                    lfLastLength = lfActualLength;
            }

            lfLength += lpFontChar->mfAdvance;
            lpFontChar = GetFontChar(lpUtf8String);
            if (lbForceWrap && !lbFoundSpace && lfLength >= lfMaxLength)
            {
                lfActualLength = (lfLength - lpFontChar->mfAdvance)
                    + lpFontChar->mStart.x + lpFontChar->mDimensionsUV.x;
                CgsUnicode::DecrementUtf8Pointer(&lpUtf8String);
                *lppOutEnd = lpUtf8String;
                return lfActualLength * mScaleUV.x;
            }

            lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
        }

        // ARTIST 0x828354D0-0x828354F8 gates the fit check on a saved space
        // or forced wrapping. The full-width exit is at 0x82835638.
        if (lpUtf8StringEnd || lbForceWrap)
        {
            lfActualLength = lpFontChar->mStart.x + lpFontChar->mDimensionsUV.x + lfLength;
            if (lfActualLength >= lfMaxLength)
            {
                if (lpUtf8StringEnd)
                {
                    *lppOutEnd = lpUtf8StringEnd;
                    return lfLastLength * mScaleUV.x;
                }

                if (lbForceWrap)
                {
                    if (*lpUtf8String)
                    {
                        CgsUnicode::DecrementUtf8Pointer(&lpUtf8String);
                        if (*lppOutStart != lpUtf8String)
                        {
                            *lppOutEnd = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                            return lfLastLength * mScaleUV.x;
                        }
                    }
                    CgsUnicode::DecrementUtf8Pointer(&lpUtf8String);
                    *lppOutEnd = lpUtf8String;
                }
                return lfLastLength * mScaleUV.x;
            }
        }

        *lppOutEnd = lpUtf8String;
        return (lpFontChar->mDimensionsUV.x + lpFontChar->mStart.x + lfLength) * mScaleUV.x;
    }

    // Faithful port of X360 0x82835658. Build the sampler parameters for atlas page 0 and create the
    // font's runtime texture state, storing it in mpTextureState (backed by mTextureStateResource).
    // Size and allocate the resource, then initialize the state using the original sampler parameters.
    void Font::CreateTextureState(rw::IResourceAllocator* lpAllocator)
    {
        renderengine::TextureState::Parameters lParams;
        // Filters before addressing: ARTIST stores +0x5C..+0x64 before +0x50/+0x54 (0x828356DC..0x828356EC).
        lParams.muMagFilter = 1;
        lParams.muMinFilter = 1;
        lParams.muMipFilter = 1;
        lParams.mfMipLodBias = -0.5f;
        lParams.muAddressU = 2;
        lParams.muAddressV = 2;
        CGS_ASSERT_AT(mpapTextures[0] != NULL, "mpapTextures[0] != NULL",
            CGS_ARTIST_CGSFONT_FILE, 383);
        lParams.mpTexture = mpapTextures[0];
        // DWARF CgsFont.cpp:375 names only the parameters local; the descriptor is a temporary
        // passed to rw::IResourceAllocator::Allocate.
        mTextureStateResource = lpAllocator->Allocate(renderengine::TextureState::GetResourceDescriptor(lParams), 0);
        mpTextureState = renderengine::TextureState::Initialize(mTextureStateResource, lParams);
    }
}

#undef CGS_ARTIST_FONT_HEADER_FILE
