#ifndef CGS_FONT_H
#define CGS_FONT_H

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::Resource (mTextureStateResource)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"   // CgsResource::SafeResourceHandle (canonical)
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector2Template
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"   // ConvertUtf8CharToUtf16Char (the header-inline GetFontChar)

namespace renderengine { class Texture; class TextureState; }
namespace rw { struct IResourceAllocator; }   // Font::CreateTextureState allocator

namespace CgsResource
{
    typedef u16 CgsUtf16;
    typedef u8  CgsUtf8;   // UnicodeBuffer::CgsUtf8 (one byte of a UTF-8 sequence)

    // [RECONCILED 2026-06-22] The debug-font path uses the canonical CgsResource::SafeResourceHandle<T>
    // (CgsResourceHandle.h) -- the DWARF-accurate `: public ResourceHandle` double-deref handle. CgsFont.h
    // previously carried its own simplified {mpResource, muSafetyId} stand-in (an ODR conflict the merge
    // surfaced); now that the font loads into a REAL pool, the handle is built properly from the pool entry's
    // SmallResource (mpResourceMemory -> entry.mResource[0] -> the Font*), so the stand-in is gone and the one
    // canonical handle is used everywhere (per CgsResourcePtr_CgsResource_Font.cpp's DEP_FLAG).

    // The default glyph used when a character is missing ('-', CgsFont.h:28).
    enum { KUTF16_DEFAULT_CHARACTER = 45 };

    // CgsResource::FontChar -- one glyph's atlas placement + metrics (DecFIGS CgsFont.h, wiki
    // "Font" page). No pointers, so the layout is identical on X360 and the x64 target (32 bytes).
    struct FontChar
    {
        // DWARF CgsFont.h (the typedef is printed inside FontChar, vector2.h:148): the three pairs are the SDK's
        // rw::math::fpu::Vector2Template<float>, as Basic2dColouredVertex::Vector2 is; the tree had a {mX, mY} fork.
        typedef rw::math::fpu::Vector2Template<float> Vector2;

        Vector2 mTopLeftUV;             // +0x00  glyph top-left in atlas UV
        Vector2 mDimensionsUV;          // +0x08  glyph size in atlas UV
        Vector2 mStart;                 // +0x10  pen start offset
        float       mfAdvance;          // +0x18  horizontal advance
        u16         mu16TexturePageId;  // +0x1C  which atlas page (index into Font::mpapTextures)
        u8          mbIsLowerCaseScale; // +0x1E
        u8          mbIsRenderable;     // +0x1F  glyphs like space are non-renderable

        bool IsRenderable() const { return mbIsRenderable != 0; }
    };

    // CgsResource::Font -- a loaded bitmap font (DecFIGS CgsFont.h + wiki "Font" page; X360
    // offsets in comments, pointers widen on x64). The glyph table (mpaFontChars/mpaFontCharIds)
    // and page-pointer array (mpapTextures) live in the resource's main allocation and are
    // rebased by Rw...FontResourceType::FixUp; the atlas pages themselves are imported RwRasters
    // (renderengine::Texture); the texture state is created at runtime (mpTextureState/FixUp nulls
    // it). Glyph lookup goes through a 128-bucket hash (mauHashOffsets / mpaFontCharIds).
    struct Font
    {
        enum
        {
            KI_TYPEFACE_MAX_CHARS = 128,
            KU_FONT_VERSION_ID    = 10,   // FixUp asserts muVersionId == this
            KU_HASH_MASK          = 127,
            KU_HASH_TABLE_SIZE    = 129
        };

        u32          muVersionId;                         // X360 +0x00
        u32          mSizeOfFont;                         // +0x04  (size_t in source; 32-bit size)
        FontChar::Vector2 mScaleUV;                       // +0x08
        float        mfLowerCaseScale;                    // +0x10
        float        mfBaseLine;                          // +0x14
        float        mfXHeight;                           // +0x18
        u32          muNumChars;                          // +0x1C
        FontChar*    mpaFontChars;                        // +0x20  main-memory; FixUp-rebased
        CgsUtf16*    mpaFontCharIds;                      // +0x24  main-memory; FixUp-rebased
        u16          mauHashOffsets[KU_HASH_TABLE_SIZE];  // +0x28  129 hash-bucket boundaries
        u32          muNumTexturePages;                   // X360 +0x12C  import count
        renderengine::Texture**     mpapTextures;         // +0x130 imported atlas pages (FixUp-rebased)
        renderengine::TextureState* mpTextureState;       // +0x134 runtime; FixUp nulls it
        rw::Resource mTextureStateResource;               // +0x138 backing resource for the texture state
        u32          muFontHeightInPixels;                // X360 +0x14C; x64 +0x170
        char         macTypefaceFamilyName[128];          // X360 +0x150; x64 +0x174; FixUp lowercases this
        char         macTypefaceStyleName[128];           // X360 +0x1D0; x64 +0x1F4

        u32 GetHeightInPixels() const { return muFontHeightInPixels; }

        // Glyph lookup. FindFontChar binary-searches the hash bucket and may return
        // null; the GetFontChar overloads add the missing-glyph fallback ('-' then the first glyph).
        const FontChar* FindFontChar(CgsUtf16 lu16Char) const;
        const FontChar* GetFontChar(CgsUtf16 lu16Char) const;
        const FontChar* GetFontChar(const CgsUtf8* lpUtf8Char) const;

        // Width of one line of a UTF-8 string in this font (stops at the first newline). Skips
        // Burnout '^N' colour codes; scaled by mScaleUV.x. CgsFont.cpp / X360 0x82834F20.
        float GetStringWidth(const CgsUtf8* lpUtf8String) const;

        // [tut-ticker] X360 0x828350F8 -- GetStringWidth's whole-string sibling: identical
        // walk (same colour-code machine), but a '\n' contributes the SPACE glyph's advance
        // instead of ending the line. InGameMessageRenderer::AddNewMessage measures each
        // queued ticker line with it. Body in CgsFont.cpp.
        float GetStringWidthIgnoringNewlines(const CgsUtf8* lpUtf8String) const;

        // Build the font's runtime texture state from atlas page 0 (mpapTextures[0]) so the text
        // renderer can bind it. Called once after the font bundle loads (see GamePrepare handoff).
        // CgsFont.cpp / X360 0x82835658: the supplied allocator owns the state resource.
        void CreateTextureState(rw::IResourceAllocator* lpAllocator);

        // Find the [start,end) of the next line of lpString that fits lfMaxWidthInEm (word-wrapping
        // when lbWordWrap), returning the line's width (in em). Used by TextRenderer::RenderStringInternal
        // for per-line layout. CgsFont.cpp / X360. Body is a follow-on (a line-measure like GetStringWidth).
        float GetStringStartAndEnd(const CgsUtf8* lpString, float lfMaxWidthInEm,
                                   const CgsUtf8** lppLineStart, const CgsUtf8** lppLineEnd, bool lbWordWrap) const;
    };

    // The assert path ARTIST bakes for this header (0x820D4F18).
    #define CGS_ARTIST_FONT_HEADER_FILE "..\\..\\..\\GameShared\\GameClasses\\Fonts/CgsFont.h"

    // ARTIST 0x827E6D40, header-inline: its three asserts name this header (lines 280, 284, 285) and its copy stands in the graphics
    // unit. The glyph ids (mpaFontCharIds) are sorted within each of the 128 hash buckets; mauHashOffsets[hash]..
    // mauHashOffsets[hash+1] bound this char's bucket. Returns the matching FontChar, or null if the char is not in the font.
    inline const FontChar* Font::FindFontChar(CgsUtf16 lu16Char) const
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

    // DWARF CgsFont.h:116 / :120 declare both GetFontChar overloads and no CgsFont.cpp dump defines them: they are header-inline, as
    // ARTIST's own copy shows. Its out-of-line GetFontChar 0x827EC588 asserts with this header's path (line 206) and carries the
    // UTF-16 overload folded into it (FindFontChar for the character, again for the default '-', then the first glyph); the same
    // body is expanded inline inside TextRenderer::RenderStringInternal (0x82800214..0x82800284).
    inline const FontChar* Font::GetFontChar(CgsUtf16 lu16Char) const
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

    inline const FontChar* Font::GetFontChar(const CgsUtf8* lpUtf8Char) const
    {
        CgsUtf16 lUtf16UnicodeChar;                                                          // :204
        CGS_ASSERT_AT(lpUtf8Char != 0, "lpUtf8Char != NULL", CGS_ARTIST_FONT_HEADER_FILE, 206);
        lUtf16UnicodeChar = CgsUnicode::ConvertUtf8CharToUtf16Char(lpUtf8Char);
        const FontChar* lpFontChar = FindFontChar(lUtf16UnicodeChar);                        // :210
        if (lpFontChar != 0)
        {
            return lpFontChar;
        }
        lpFontChar = FindFontChar(static_cast<CgsUtf16>(KUTF16_DEFAULT_CHARACTER));
        if (lpFontChar != 0)
        {
            return lpFontChar;
        }
        return mpaFontChars;
    }
}

#endif
