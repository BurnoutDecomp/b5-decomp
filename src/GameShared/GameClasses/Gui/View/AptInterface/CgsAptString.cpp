#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptString.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"            // AptAuxPointer::mpAptAuxInst, AptAux::GetRenderHandler
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // AptRenderHandler (RGBAFromAptColour, mpLanguageManager)
#include "GameShared/GameClasses/Gui/View/CgsGuiFontCollection.h"          // CgsGui::FontCollection::FindFont
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"            // CgsLanguage::LanguageManager::FindString
#include "GameShared/GameClasses/Fonts/CgsFont.h"                          // CgsResource::Font (GetStringWidth / typeface name)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                    // CgsCore::StrnCpy, CGSSTRNLOWER
#include "GameShared/GameClasses/Development/CgsStrStream.h"               // the streamed asserts
#include "SDKs/EATech/include/Apt/Apt.h"                                   // AptAllocateStringParameters layout
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptString.cpp"

#include <cstring>   // strstr (the DWARF call list names it ten times)

// CgsGui::CgsAptString -- the apt text-object wrapper. Reconstructed from
// BURNOUT_X360_ARTIST.XEX (GetText @0x8246D9A0, Construct @0x82851EF8, Prepare @0x82854A40)
// cross-checked against the PS3 External ELF (Reset / Prepare @0x5C6B20), which names every
// field as `mTextObject.<field>` -- so the embedded CgsGraphics::TextObject layout is canonical.

namespace CgsGui
{
    // DWARF CgsAptString.cpp:33..:69: the file-scope tables Prepare reads, in DWARF's order and with DWARF's types
    // (the dump prints none of them extern: internal linkage). The style tags Prepare searches for in the lowercased
    // font name are the pointer table at 0x82F33174..0x82F33198 (non-const pointers: ARTIST reloads each from .data), the
    // gradient pairs are the RGBA words 0x82F33298..0x82F332C4 and the two single colours 0x82F33290 / 0x82F33294.
    static const uint32_t KU_MAX_LOWER_STRING_LENGTH = 128;                    // DWARF :33

    static const char* KC_GRADIENT_FONT_STRING = "grad";                       // DWARF :35, 0x82F33174 -> 0x820E0550
    static const char* KC_DROPSHADOW_FONT_STRING = "drop";                     // DWARF :36, 0x82F33178 -> 0x820E0548
    static const char* KC_EMBOSSED_FONT_STRING = "emb";                        // DWARF :37, 0x82F3317C -> 0x820E0544

    static const char* KC_FONT_SPACING_STRING_CONDENSED = "cond";              // DWARF :39, 0x82F33180 -> 0x820E053C

    static const char* KC_GRADIENT_RANGE_STRING_ORANGE = "orange";             // DWARF :41, 0x82F33184 -> 0x820E0534
    static const char* KC_GRADIENT_RANGE_STRING_GREENBLUE = "greenblue";       // DWARF :42, 0x82F33188 -> 0x820E0528
    static const char* KC_GRADIENT_RANGE_STRING_RED = "red";                   // DWARF :43, 0x82F3318C -> 0x8205CF34
    static const char* KC_GRADIENT_RANGE_STRING_GOLD = "gold";                 // DWARF :44, 0x82F33190 -> 0x82048978
    static const char* KC_GRADIENT_RANGE_STRING_SILVER = "silver";             // DWARF :45, 0x82F33194 -> 0x82048998
    static const char* KC_GRADIENT_RANGE_STRING_BLUEWHITE = "bw";              // DWARF :46, 0x82F33198 -> 0x820E0524

    static const f32 KF_FONT_SPACING_CONDENSED = 0.85f;                        // DWARF :48, the literal 0x820E0944

    static const CgsGraphics::RGBA K_COLOUR_BLACK(0, 0, 0, 255);                            // DWARF :51, 0x82F33290
    static const CgsGraphics::RGBA K_COLOUR_WHITE(255, 255, 255, 255);                      // DWARF :52, 0x82F33294

    static CgsGraphics::RGBA K_COLOUR_GRADIENT_GREEN_BLUE[2] = { CgsGraphics::RGBA(105, 165, 105, 255), CgsGraphics::RGBA(141, 143, 229, 255) };   // DWARF :54, 0x82F33298
    static CgsGraphics::RGBA K_COLOUR_GRADIENT_ORANGE[2]     = { CgsGraphics::RGBA(255, 64, 64, 255), CgsGraphics::RGBA(255, 128, 128, 255) };     // DWARF :57, 0x82F332A0
    static CgsGraphics::RGBA K_COLOUR_GRADIENT_RED[2]        = { CgsGraphics::RGBA(220, 77, 7, 255), CgsGraphics::RGBA(102, 11, 10, 255) };        // DWARF :60, 0x82F332A8
    static CgsGraphics::RGBA K_COLOUR_GRADIENT_GOLD[2]       = { CgsGraphics::RGBA(247, 236, 184, 255), CgsGraphics::RGBA(183, 170, 69, 255) };    // DWARF :63, 0x82F332B0
    static CgsGraphics::RGBA K_COLOUR_GRADIENT_SILVER[2]     = { CgsGraphics::RGBA(198, 222, 226, 255), CgsGraphics::RGBA(237, 246, 245, 255) };   // DWARF :66, 0x82F332B8
    static CgsGraphics::RGBA K_COLOUR_GRADIENT_BLUEWHITE[2] = { CgsGraphics::RGBA(227, 251, 255, 255), CgsGraphics::RGBA(141, 165, 188, 255) };   // DWARF :69, 0x82F332C0

    // The alt-colour table the callers pass is the opaque global RGBA*; TextObject::Construct
    // wants the packed RGBA8-word type (CgsGraphics::RGBA == u32). They are the same 4-byte
    // colour storage, so the forward is a reinterpret_cast (the console passes the pointer
    // straight through too).
    namespace
    {
        inline const CgsGraphics::RGBA* AsTextObjectColours(const ::RGBA* lpColours)
        {
            return reinterpret_cast<const CgsGraphics::RGBA*>(lpColours);
        }
    }

    // @ 0x82851EF8 / PS3 Reset -- construct the embedded text object from the cached
    // alternate-colour table. (Both Construct and Reset do the same single call.)
    void CgsAptString::Construct(const ::RGBA* lpColours, s32 liNumColours)
    {
        mpAlternateTextColours = lpColours;
        miNumAlternateColours  = liNumColours;
        mTextObject.Construct(AsTextObjectColours(mpAlternateTextColours), miNumAlternateColours);
    }

    // PS3 Reset() -- re-construct the embedded text object from the cached alt-colour table.
    void CgsAptString::Reset()
    {
        mTextObject.Construct(AsTextObjectColours(mpAlternateTextColours), miNumAlternateColours);
    }

    // GetText (0x8246D9A0) is header-inline (CgsAptString.h).

    // -------------------------------------------------------------------------------------
    // Prepare @ 0x82854A40 (DWARF CgsAptString.cpp:92) -- lay the parametrised string out into the caller's buffer and
    // stamp the result back onto lpParameters. DWARF locals: lpRenderHandler :101, lacFontNameLower :117,
    // lBackgroundColours :182, lfOffsetX / lfOffsetY / lfScaleOffset :246..:248, leAlignment :251, lpString :303,
    // lpStartLineString :355, luNumLines :356, lfTextWidth :378; the streamed asserts are at :95 / :100 / :102 / :297 /
    // :304 / :312 / :324 / :378 and CgsCore::StrnCpy's inline one (CgsStringUtils.h:55); plain at :94 / :286 / :370.
    // The texts of :100 / :102 are AllocateString's (copied in the original).
    // -------------------------------------------------------------------------------------
    void CgsAptString::Prepare(const FontCollection* lpFonts,
                               AptAllocateStringParameters* lpParameters,
                               CgsUnicode::CgsUtf8* lpcStringBuffer,
                               ETextEffects leEffect,
                               f32 leCharSpacingMultiplier)
    {
        CGS_ASSERT_AT(lpFonts != 0, "lpFonts", CGS_ARTIST_FILE, 94);
        CGS_ASSERT_STREAM_AT(lpParameters != 0, "Invalid AptAllocateStringParameters in CgsAptString::Prepare()", CGS_ARTIST_FILE, 95);

        mTextObject.Construct(AsTextObjectColours(mpAlternateTextColours), miNumAlternateColours);

        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst != 0, "Invalid Apt Aux instance in AptCallbackRender::AllocateString", CGS_ARTIST_FILE, 100);
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler instance in AptCallbackRender::AllocateString", CGS_ARTIST_FILE, 102);

        // The boolean param flags become 0/1 (the console `cntlzw` idiom is "x != 0"; `>>4 & 1` extracts the italic bit
        // of nFontStyle).
        mTextObject.mbBackground = (lpParameters->bBackground != 0) ? 1 : 0;
        mTextObject.mbBorder     = (lpParameters->bBorder     != 0) ? 1 : 0;
        mTextObject.mbItalic     = (lpParameters->nFontStyle >> 4) & 1;
        mTextObject.mbMultiLine  = (lpParameters->bMultiline  != 0) ? 1 : 0;
        mTextObject.mbWordWrap   = (lpParameters->bWordWrap   != 0) ? 1 : 0;

        // ---- font-name style tags ----------------------------------------------------------
        // Lowercase a bounded copy of the font name and scan it for the gradient / drop-shadow / emboss / condensed-
        // spacing tags (the same StrnCpy + CGSSTRNLOWER pair FontCollection::FindFont uses).
        if (lpParameters->szFontName)
        {
            char lacFontNameLower[KU_MAX_LOWER_STRING_LENGTH];
            CgsCore::StrnCpy(lacFontNameLower, lpParameters->szFontName, KU_MAX_LOWER_STRING_LENGTH);
            CGSSTRNLOWER(lacFontNameLower, KU_MAX_LOWER_STRING_LENGTH);

            if (std::strstr(lacFontNameLower, KC_GRADIENT_FONT_STRING))
            {
                mTextObject.mbGradient = true;
                if (std::strstr(lacFontNameLower, KC_GRADIENT_RANGE_STRING_ORANGE))
                {
                    mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_ORANGE[0];
                    mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_ORANGE[1];
                }
                if (std::strstr(lacFontNameLower, KC_GRADIENT_RANGE_STRING_GREENBLUE))
                {
                    mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_GREEN_BLUE[0];
                    mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_GREEN_BLUE[1];
                }
                if (std::strstr(lacFontNameLower, KC_GRADIENT_RANGE_STRING_RED))
                {
                    mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_RED[0];
                    mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_RED[1];
                }
                if (std::strstr(lacFontNameLower, KC_GRADIENT_RANGE_STRING_GOLD))
                {
                    mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_GOLD[0];
                    mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_GOLD[1];
                }
                if (std::strstr(lacFontNameLower, KC_GRADIENT_RANGE_STRING_SILVER))
                {
                    mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_SILVER[0];
                    mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_SILVER[1];
                }
                if (std::strstr(lacFontNameLower, KC_GRADIENT_RANGE_STRING_BLUEWHITE))
                {
                    mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_BLUEWHITE[0];
                    mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_BLUEWHITE[1];
                }
            }

            if (std::strstr(lacFontNameLower, KC_DROPSHADOW_FONT_STRING))
                mTextObject.mbDropShadow = true;
            if (std::strstr(lacFontNameLower, KC_EMBOSSED_FONT_STRING))
                mTextObject.mbEmbossed = true;
            if (std::strstr(lacFontNameLower, KC_FONT_SPACING_STRING_CONDENSED))
                mTextObject.mfCharSpacingMultiplier = KF_FONT_SPACING_CONDENSED;
        }

        // ---- base colours ------------------------------------------------------------------
        // DWARF's three RGBAFromAptColour calls: border and text colour, and the background block (:182).
        mTextObject.mDropShadowColour = K_COLOUR_BLACK;
        mTextObject.mBorderColour = lpRenderHandler->RGBAFromAptColour(lpParameters->nBorderColor);
        mTextObject.mTextColour = lpRenderHandler->RGBAFromAptColour(lpParameters->nColour);
        if (mTextObject.mbBackground)
        {
            CgsGraphics::TextBackground lBackgroundColours;
            lBackgroundColours.mBottomLeft = lpRenderHandler->RGBAFromAptColour(lpParameters->nBackColor);
            lBackgroundColours.mBottomRight = lpRenderHandler->RGBAFromAptColour(lpParameters->nBackColor);
            lBackgroundColours.mTopLeft = lpRenderHandler->RGBAFromAptColour(lpParameters->nBackColor);
            lBackgroundColours.mTopRight = lpRenderHandler->RGBAFromAptColour(lpParameters->nBackColor);
            mTextObject.mBackgroundColours = lBackgroundColours;
        }

        // ---- explicit effect override (ARTIST's jump table, in its code order) ---------------
        switch (leEffect)
        {
        case E_EFFECT_ALL:
            mTextObject.mbDropShadow = true;
            mTextObject.mbGradient = true;
            mTextObject.mbEmbossed = true;
            mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_GOLD[0];
            mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_GOLD[1];
            break;
        case E_EFFECT_DROPSHADOW:
            mTextObject.mbDropShadow = true;
            break;
        case E_EFFECT_GRADIENT:
            mTextObject.mbGradient = true;
            mTextObject.mGradientColour1 = K_COLOUR_GRADIENT_RED[0];
            mTextObject.mGradientColour2 = K_COLOUR_GRADIENT_RED[1];
            break;
        case E_EFFECT_EMBOSSED:
            mTextObject.mbEmbossed = true;
            // ARTIST 0x82855060..0x82855094: a text colour that IS white becomes the default embossed colour. The compare
            // is the XDK's inline memcmp loop over the four colour bytes (0x8285506C..0x82855088); DWARF's rw::RGBA
            // (hosttype.h:129) declares no operator==.
            if (memcmp(&mTextObject.mTextColour, &K_COLOUR_WHITE, sizeof(CgsGraphics::RGBA)) == 0)
                mTextObject.mTextColour = CgsGraphics::RGBA(56, 58, 146, 255);
            break;
        }

        if (leCharSpacingMultiplier != 1.0f)
            mTextObject.mfCharSpacingMultiplier = leCharSpacingMultiplier;

        // ---- alignment + box -------------------------------------------------------------
        // The box alignment applies when the eFlags multi-box bit (8) is set, else the text alignment; the chosen value
        // maps to ETextAlignment and a horizontal offset.
        float lfOffsetX = 0.0f;
        // lfOffsetY is the literal 3.0f at 0x82004270 (ARTIST 0x82855170) and lfScaleOffset the literal 1.11f at
        // 0x820E3B14 (ARTIST 0x8285519C); the alignment offsets below are 2.0f 0x82001D9C, -2.0f 0x82006D70 and
        // -0.5f 0x82004C78.
        float lfOffsetY = 3.0f;
        float lfScaleOffset = 1.11f;
        AptStringAlignment leAlignment = ((lpParameters->eFlags & 8u) != 0) ? lpParameters->eBoxAlignment
                                                                            : lpParameters->eAlignment;
        switch (leAlignment)
        {
        case AptStringAlignment_Left:
        case AptStringAlignment_None:
            mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_LEFT;
            lfOffsetX = 2.0f;
            break;
        case AptStringAlignment_Right:
            mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_RIGHT;
            lfOffsetX = -2.0f;
            break;
        case AptStringAlignment_Center:
            mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;
            lfOffsetX = -0.5f;
            break;
        default:
            CGS_FAIL_AT("Unsupported alignment in CgsAptString::Prepare", CGS_ARTIST_FILE, 286);
            break;
        }

        mTextObject.mv2TopLeft = rw::math::fpu::Vector2Template<float>(lpParameters->x0 + lfOffsetX, lpParameters->y0 + lfOffsetY);
        mTextObject.mv2BottomRight = rw::math::fpu::Vector2Template<float>(lpParameters->x1 + lfOffsetX, lpParameters->y1 + lfOffsetY);
        mTextObject.mfFontHeight      = lpParameters->fFontHeight * lfScaleOffset;

        // ---- resolve the string ($LANGID / ~ keys go through the language manager) ---------
        CGS_ASSERT_STREAM_AT(lpParameters->szString != 0, "Invalid string sent to CgsAptString::Prepare", CGS_ARTIST_FILE, 297);
        if (lpParameters->szString[0] == '$' || lpParameters->szString[0] == '~')
        {
            const char* lpString = lpParameters->szString + 1;
            CGS_ASSERT_STREAM_AT(lpRenderHandler->mpLanguageManager != 0, "Invalid language manager in CgsAptString::Prepare", CGS_ARTIST_FILE, 304);
            mTextObject.SetText(lpRenderHandler->mpLanguageManager->FindString(lpString));

            // No localised string found: fall back to the raw key string (lead character included). The cast converts
            // Apt.h:274's `const char* szString` to SetText's `const CgsUtf8*` (DWARF CgsFontRenderer.h:146, CgsUtf8 is
            // uint8_t): the same pointer (ARTIST 0x8285532C passes the field's value unchanged).
            if (mTextObject.GetText() == 0)
                mTextObject.SetText(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lpParameters->szString));

            // The text is streamed as `const char*` (StrStreamBase has no CgsUtf8 overload; the cast is the same pointer,
            // ARTIST 0x828553F4 passes the loaded text to operator<<).
            CGS_ASSERT_STREAM_AT(CgsUnicode::IsValidUtf8String(mTextObject.GetText()),
                                 "Invalid string fetched from : " << lpString << " : "
                                     << reinterpret_cast<const char*>(mTextObject.GetText()),
                                 CGS_ARTIST_FILE, 312);
        }
        else
        {
            // Same char / CgsUtf8 pointer conversions as above (ARTIST 0x82855228 stores the field's value into +0x74).
            mTextObject.SetText(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lpParameters->szString));
            CGS_ASSERT_STREAM_AT(CgsUnicode::IsValidUtf8String(mTextObject.GetText()),
                                 "Invalid string : " << reinterpret_cast<const char*>(mTextObject.GetText()),
                                 CGS_ARTIST_FILE, 324);
        }

        // Stamp this string object back onto the parameters as the "current string".
        lpParameters->pCurrString = this;

        // ---- pick the font ----------------------------------------------------------------
        mTextObject.mpFont = lpFonts->FindFont(lpParameters->szFontName);

        // The B5DotMat dot-matrix font's "dfheic" variant gets a special colour AND a 1.2x font-height bump (ARTIST
        // 0x82855474..0x82855490; the bump precedes the string-width computation below).
        if (std::strstr(lpParameters->szFontName, "B5DotMat") &&
            std::strstr(mTextObject.mpFont->macTypefaceFamilyName, "dfheic"))
        {
            mTextObject.mTextColour = CgsGraphics::RGBA(255, 180, 0, 255);
            mTextObject.mfFontHeight *= 1.2f;
        }

        // Unless the source was a '~' key (left already pointing at the language string), copy the resolved text into
        // the caller's buffer and point the text object at that stable copy.
        if (lpParameters->szString[0] != '~')
        {
            CgsUnicode::CopyN(lpcStringBuffer, mTextObject.GetText(), 256);
            mTextObject.SetText(lpcStringBuffer);
        }

        // ---- line layout ------------------------------------------------------------------
        const CgsUnicode::CgsUtf8* lpStartLineString = mTextObject.GetText();
        u32 luNumLines = mTextObject.GetNumLinesAndStartLine(lpParameters->nLineOffset - 1, &lpStartLineString);
        if (lpParameters->nLineOffset > luNumLines)
        {
            lpStartLineString = mTextObject.GetText();
            CGS_ASSERT_AT(luNumLines > 0, "luNumLines > 0", CGS_ARTIST_FILE, 370);
            mTextObject.GetNumLinesAndStartLine(luNumLines - 1, &lpStartLineString);
        }
        mTextObject.SetText(lpStartLineString);
        lpParameters->nMaxScroll = luNumLines;

        // ---- measure + publish ------------------------------------------------------------
        CGS_ASSERT_STREAM_AT(mTextObject.mpFont != CgsResource::NULLResourceHandle, "Did not find font", CGS_ARTIST_FILE, 378);
        f32 lfTextWidth = mTextObject.mpFont->GetStringWidth(mTextObject.GetText());
        mTextObject.SetStringWidth(lfTextWidth);

        lpParameters->fTextWidth = lfTextWidth;
        lpParameters->fTextWidth *= mTextObject.mfFontHeight;
        lpParameters->fTextHeight = lpParameters->y1 - lpParameters->y0;
    }

    // -------------------------------------------------------------------------------------
    // SetText @ 0x82855648 (DWARF CgsAptString.cpp:429) -- re-point the already-prepared string at new text and
    // re-measure. DWARF locals: lpRenderHandler :437, lpString :445 (the key after the lead character); the streamed
    // asserts are at :454 (the "$" / "~" key fetch), :469 and :480; the plain ones at :434 / :435 / :437 / :439 / :440
    // (ARTIST fires them on lines 434, 435, 437, 439, 440, 455, 470 and 481).
    // -------------------------------------------------------------------------------------
    void CgsAptString::SetText(const CgsUnicode::CgsUtf8* lpNewText,
                               CgsUnicode::CgsUtf8* lpcStringBuffer,
                               bool lbLocalised)
    {
        CGS_ASSERT_AT(lpNewText != 0, "lpNewText", CGS_ARTIST_FILE, 434);
        CGS_ASSERT_AT(lpcStringBuffer != 0, "lpcStringBuffer", CGS_ARTIST_FILE, 435);

        CGS_ASSERT_AT(AptAuxPointer::mpAptAuxInst != 0, "AptAuxPointer::mpAptAuxInst", CGS_ARTIST_FILE, 437);
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();
        CGS_ASSERT_AT(lpRenderHandler != 0, "lpRenderHandler", CGS_ARTIST_FILE, 439);
        CGS_ASSERT_AT(lpRenderHandler->mpLanguageManager != 0, "lpRenderHandler->mpLanguageManager", CGS_ARTIST_FILE, 440);

        if (!lbLocalised && (lpNewText[0] == '$' || lpNewText[0] == '~'))
        {
            const CgsUnicode::CgsUtf8* lpString = lpNewText + 1;
            // FindString takes the key as `const char*` (DWARF CgsLanguageManager.h), and the stream has no CgsUtf8
            // overload: the same pointer, ARTIST 0x82855780 / 0x82855808 passes the field unchanged.
            mTextObject.SetText(lpRenderHandler->mpLanguageManager->FindString(reinterpret_cast<const char*>(lpString)));

            // No localised string found: fall back to the raw key string (lead character included).
            if (mTextObject.GetText() == 0)
                mTextObject.SetText(lpNewText);

            // Both operands are streamed as `const char*`: the same pointers ARTIST passes to operator<< at
            // 0x82855808 (the key) and 0x82855818 (the text); StrStreamBase has no CgsUtf8 overload.
            CGS_ASSERT_STREAM_AT(CgsUnicode::IsValidUtf8String(mTextObject.GetText()),
                                 "Invalid string fetched from : " << reinterpret_cast<const char*>(lpString) << " : " << reinterpret_cast<const char*>(mTextObject.GetText()),
                                 CGS_ARTIST_FILE, 455);
        }
        else
        {
            mTextObject.SetText(lpNewText);
            // The cast streams the same text pointer as `const char*` (ARTIST 0x8285588C).
            CGS_ASSERT_STREAM_AT(CgsUnicode::IsValidUtf8String(mTextObject.GetText()),
                                 "Invalid string : " << reinterpret_cast<const char*>(mTextObject.GetText()),
                                 CGS_ARTIST_FILE, 470);
        }

        // Unless the source was a '~' key (left pointing at the language string), copy the resolved text into the
        // caller's persistent buffer and point the text object at that copy.
        if (lpNewText[0] != '~')
        {
            CgsUnicode::CopyN(lpcStringBuffer, mTextObject.GetText(), 256);
            mTextObject.SetText(lpcStringBuffer);
        }

        // The font handle must still be a real font (not the null handle pair the console compares against).
        CGS_ASSERT_STREAM_AT(mTextObject.mpFont != CgsResource::NULLResourceHandle, "Did not find font", CGS_ARTIST_FILE, 481);

        // Re-measure the new text.
        mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
    }
}

#undef CGS_ARTIST_FILE
