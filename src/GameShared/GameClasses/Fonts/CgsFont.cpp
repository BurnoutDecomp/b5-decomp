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

#define CGS_ARTIST_FONT_HEADER_FILE "..\\..\\..\\GameShared\\GameClasses\\Fonts/CgsFont.h"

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

    // The UTF-16 overload (CgsFont.h:116). Its X360 body is inlined/folded; the fallback mirrors
    // the UTF-8 overload (0x827EC588): try the char, then '-', then the first glyph as a last
    // resort so the renderer always has something to draw.
    const FontChar* Font::GetFontChar(CgsUtf16 lu16Char) const
    {
        const FontChar* lpFontChar = FindFontChar(lu16Char);
        if (lpFontChar == 0)
        {
            lpFontChar = FindFontChar(static_cast<CgsUtf16>(KUTF16_DEFAULT_CHARACTER));  // '-'
            if (lpFontChar == 0)
                return mpaFontChars;  // X360: *(font + 0x20) -> &mpaFontChars[0]
        }
        return lpFontChar;
    }

    // Faithful port of X360 0x827EC588 (the UTF-8 overload the text renderer calls per character).
    const FontChar* Font::GetFontChar(const CgsUtf8* lpUtf8Char) const
    {
        CGS_ASSERT_AT(lpUtf8Char != 0, "lpUtf8Char != NULL", CGS_ARTIST_FONT_HEADER_FILE, 206);
        return GetFontChar(CgsUnicode::ConvertUtf8CharToUtf16Char(lpUtf8Char));
    }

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
    float Font::GetStringStartAndEnd(const CgsUtf8* lpString, float lfMaxWidthInEm,
                                     const CgsUtf8** lppLineStart, const CgsUtf8** lppLineEnd,
                                     bool lbWordWrap) const
    {
        const f32 lfMax = lfMaxWidthInEm / mScaleUV.x;   // f30: the width limit in pre-scale units
        f32  lfCommitted = 0.0f;                          // f29: width at the last valid wrap candidate
        bool lbSpaceSeen = false;                         // r26

        const CgsUtf8* lpCursor = lpString;               // r31

        // Skip leading whitespace; an all-whitespace remainder is a zero-width (empty) line.
        while (*lpCursor == ' ' || *lpCursor == '\n' || *lpCursor == '\r')
        {
            lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
            if (*lpCursor == 0)
            {
                *lppLineStart = lpCursor;
                *lppLineEnd   = lpCursor;
                return 0.0f;   // X360 flt_82001CC0
            }
        }

        *lppLineStart = lpCursor;
        if (*lpCursor == 0)
        {
            *lppLineEnd = lpCursor;
            return 0.0f;
        }

        const FontChar* lpGlyph = GetFontChar(lpCursor);   // r29
        const CgsUtf8*  lpLastSpace = 0;                    // r28: last space (the wrap point)
        f32 lfWidth = lpGlyph->mStart.x;                  // f31: running advance accumulator

        // End-of-line resolution (asm 0x828354D0): the loop falls here with lpCursor at the line's end
        // (a NUL, or a space that overran with no earlier space). Mirrors the asm exits exactly.
        struct Tail
        {
            const Font* lpFont; const FontChar* lpGlyph; const CgsUtf8* lpCursor;
            const CgsUtf8* lpLastSpace; f32 lfWidth; f32 lfCommitted; f32 lfMax; bool lbWordWrap;
            const CgsUtf8** lppLineStart; const CgsUtf8** lppLineEnd;

            f32 Resolve()
            {
                const f32 lfScaleX = lpFont->mScaleUV.x;
                // 0x828354D0/D8: the word-wrap-off exit is gated on there being NO wrap candidate --
                // the asm only reaches the lbWordWrap test when lpLastSpace == 0 (a non-null
                // lpLastSpace branches straight to the fits-check at 0x828354E4). The earlier port
                // hoisted this test above the lpLastSpace check to stop single-line apt fields
                // wrapping; that is now handled where the console handles it -- by never entering
                // the line measurer for a non-multiline / non-word-wrapped object
                // (TextRenderer::RenderStringInternal's single-line fast path).
                if (lpLastSpace == 0 && !lbWordWrap)
                {
                    *lppLineEnd = lpCursor;                                                   // 0x82835638
                    return (lpGlyph->mDimensionsUV.x + lpGlyph->mStart.x + lfWidth) * lfScaleX;
                }
                // 0x828354E4 (LABEL_29): does the line (incl. the current glyph's ink) still fit?
                const f32 lfWithGlyph = lpGlyph->mStart.x + lpGlyph->mDimensionsUV.x + lfWidth;
                if (lfWithGlyph < lfMax)
                {
                    *lppLineEnd = lpCursor;                                                   // 0x82835638
                    return (lpGlyph->mDimensionsUV.x + lpGlyph->mStart.x + lfWidth) * lfScaleX;
                }
                if (lpLastSpace != 0)
                {
                    *lppLineEnd = lpLastSpace;                                                // 0x82835504
                    return lfCommitted * lfScaleX;
                }
                // 0x828355A4: a single over-long word (word-wrap is true here). Back up to a char start.
                if (*lpCursor != 0)
                {
                    do { --lpCursor; } while ((*lpCursor & 0xC0) == 0x80);                    // 0x828355BC
                    if (*lppLineStart != lpCursor)
                    {
                        *lppLineEnd = CgsUnicode::IncrementUtf8Pointer(lpCursor);             // 0x828355DC
                        return lfCommitted * lfScaleX;
                    }
                    // backed up to the line start -> fall to the one-more-char-back exit.
                }
                do { --lpCursor; } while ((*lpCursor & 0xC0) == 0x80);                        // 0x82835604
                *lppLineEnd = lpCursor;
                return lfCommitted * lfScaleX;
            }
        };

        while (*lpCursor != 0)
        {
            // "^<digit>...^" colour code: skip it (to the closing '^' or the end of the string).
            if (*lpCursor == '^' && lpCursor[1] >= '0' && lpCursor[1] <= '9')
            {
                const CgsUtf8* lpScan = CgsUnicode::IncrementUtf8Pointer(lpCursor);
                while (*lpScan != 0 && *lpScan != '^')
                    lpScan = CgsUnicode::IncrementUtf8Pointer(lpScan);
                lpCursor = CgsUnicode::IncrementUtf8Pointer(lpScan);
                if (*lpCursor == 0)
                    break;   // -> end-of-line resolution
            }

            const u8 lu8Char = *lpCursor;

            if (lu8Char == '\n' || lu8Char == '\r')   // 0x82835584
            {
                // Newline ends the line -- unless it overran and we can wrap at the last space.
                if (lfWidth >= lfMax && lbSpaceSeen)
                {
                    *lppLineEnd = lpLastSpace;
                    return lfCommitted * mScaleUV.x;
                }
                *lppLineEnd = lpCursor;
                return lfWidth * mScaleUV.x;
            }

            if (lu8Char == ' ')   // 0x82835424
            {
                lbSpaceSeen = true;
                const f32 lfWithGlyph = lpGlyph->mStart.x + lpGlyph->mDimensionsUV.x + lfWidth;
                if (lfWithGlyph >= lfMax)   // 0x82835524: this space takes us over the limit
                {
                    if (lpLastSpace != 0)
                    {
                        *lppLineEnd = lpLastSpace;
                        return lfCommitted * mScaleUV.x;
                    }
                    Tail lTail = { this, lpGlyph, lpCursor, lpLastSpace, lfWidth, lfCommitted,
                                   lfMax, lbWordWrap, lppLineStart, lppLineEnd };
                    return lTail.Resolve();   // -> 0x828354D8
                }
                lpLastSpace = lpCursor;
                lfCommitted = lfWithGlyph;
            }
            else if (lbWordWrap && !lbSpaceSeen)   // 0x82835468: track the committed width pre-space
            {
                const f32 lfWithGlyph = lpGlyph->mStart.x + lpGlyph->mDimensionsUV.x + lfWidth;
                if (lfWithGlyph < lfMax)
                    lfCommitted = lfWithGlyph;
            }

            lfWidth += lpGlyph->mfAdvance;     // 0x82835490
            lpGlyph  = GetFontChar(lpCursor);  // 0x82835494

            // Word-wrap with no space and we've overrun: hard-break before the current glyph.
            if (lbWordWrap && !lbSpaceSeen && lfWidth >= lfMax)   // 0x8283554C
            {
                const f32 lfInk = (lfWidth - lpGlyph->mfAdvance) + lpGlyph->mStart.x + lpGlyph->mDimensionsUV.x;
                do { --lpCursor; } while ((*lpCursor & 0xC0) == 0x80);   // back to UTF-8 char start
                *lppLineEnd = lpCursor;
                return lfInk * mScaleUV.x;
            }

            lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);   // 0x828354B8
        }

        Tail lTail = { this, lpGlyph, lpCursor, lpLastSpace, lfWidth, lfCommitted,
                       lfMax, lbWordWrap, lppLineStart, lppLineEnd };
        return lTail.Resolve();   // -> 0x828354D0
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
