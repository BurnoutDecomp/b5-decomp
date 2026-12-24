// ===========================================================================
// EATech Apt -- AptCIH::EnsureStringAllocated: the deep dynamic-text build/layout
// path. DECOMPILED from the X360 ARTIST.XEX (@0x82B06F08).
//
// This is the per-frame refresh that ProcessTextInst (AptCIHBehaviour.cpp) calls
// on a dirty / unresolved dynamic-text node. It:
//   1. re-resolves the bound-variable text (AptCharacterTextInst::UpdateText, fed
//      the display-list parent so an inherited TextFormat scope resolves);
//   2. when the field carries text (a non-empty text-object slot on the movie's
//      constant-table), builds an AptAllocateStringParameters descriptor from the
//      render item's authored + resolved state (bounds, colours, alignment, font,
//      the resolved text string), calls the host string-layout callback
//      (gAptFuncs.pfnAllocateString) to lay the glyphs out + measure the field, and
//      stores the returned host render-data handle back on the render item via
//      AptRenderItemDynamicText::SetZID;
//   3. folds the measured text width/height/length/max-scroll back onto the render
//      item + the AptCharacterTextInst cache, re-aligns the field's box (the box
//      alignment procedural-property nudge), and marks the field's render data valid
//      (mStateFlags bit0);
//   4. when the field has NO renderable text (empty text-object slot), clears the
//      handle to the empty sentinel + resets the cached layout scalars.
//
// RECONSTRUCTION NOTES (source-of-truth ladder: X360 asm/pseudocode is the spine):
//   * The RUNTIME objects -- AptCIH / AptCharacterTextInst / AptRenderItemDynamicText
//     -- are accessed through their NAMED members (no offset hacks); the console
//     offsets the pseudocode reads map to those members (see AptRenderItemDynamicText.h).
//   * Font character names use the ARTIST-attested native pointer field on
//     AptCharacterFont, following the 16-byte AptCharacter header.
//   * The TextFormat overrides (colour/style/indent/margins/font name) read the
//     +0x68 slot as the embedded TextFormat RECORD by named member (AptTextFormat.h;
//     the member's AptValue* typing is the opaque pass-through FLAG). The console's
//     fixed offsets map onto those members; the font name is mFontName.GetBuffer().
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptCIH.h"
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"
#include "SDKs/EATech/include/Apt/AptCharacterTextInst.h"
#include "SDKs/EATech/include/Apt/AptRenderItemDynamicText.h"
#include "SDKs/EATech/include/Apt/AptCharacter.h"
#include "SDKs/EATech/include/Apt/AptCharacterFont.h"
#include "SDKs/EATech/include/Apt/AptCharacterDynamicText.h"   // mnDefaultGlyphIndex (font index)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h" // AptGetMovieCharacterAnimation
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"     // the movie def (font-char table walk)
#include "SDKs/EATech/include/Apt/AptStd/AptRect.h"
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"       // mpPositionMatrix->tx (the box-align anchor)
#include "SDKs/EATech/include/Apt/AptTextFormat.h"          // the TextFormat record (mpTextFormat overrides)
#include "SDKs/EATech/include/Apt/Apt.h"                    // AptAllocateStringParameters + gAptFuncs

// ---------------------------------------------------------------------------
// The "unresolved / empty text render-data handle" sentinel (console &unk_82F72DB0),
// homed in AptGlobals.cpp. mZID equal to it (or 0) means the field has no resolved
// render data. Declared here (redundant extern is legal) so the SetZID sentinel
// stores + the "has text" test read the same value the render-item TU does.

// ---------------------------------------------------------------------------
// AptCIH::EnsureStringAllocated @0x82B06F08.
//
// a1 (r3) = this (the dynamic-text CIH node); a2 (r4) = pParent (the display-list
// parent CIH, the inherited-TextFormat scope). The X360 body walks:
//   v4  = this->mpCharacterInst            (the AptCharacterTextInst)
//   v5  = v4->mpRenderItem->mpCharacter    (the AptCharacterDynamicText -- v5+0x20 == font idx)
//   v7/v10 = v4->mpRenderItem              (the AptRenderItemDynamicText)
// ---------------------------------------------------------------------------
void AptCIH::EnsureStringAllocated(AptCIH* pParent)
{
    AptCharacterTextInst* const pTextInst = static_cast<AptCharacterTextInst*>(mpCharacterInst);
    const AptCharacterDynamicText* const pCharacter = static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst());

    pTextInst->UpdateText(pParent);

    // Bit 0 of the state says the host's string is up to date.
    if (static_cast<const AptRenderItemDynamicText*>(pTextInst->GetRenderItem())->mStateFlags & 1u)
        return;

    if (pTextInst->GetZID() && pTextInst->GetZID() != &AptCIH::sEmptyAssetString)
        pTextInst->SetZID(0);

    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(pParent->GetCharacterInst()->GetCharacterConst()->mpFixupLink);

    if (!pTextInst->GetTextValueConst()->IsEmpty() && pTextInst->GetTextValueConst()->GetBuffer()[0] != 0)
    {
        AptAllocateStringParameters params;
        params.bMultiline = pTextInst->GetMultiline();
        params.bWordWrap = pTextInst->GetWordWrap();
        params.eAlignment = static_cast<AptStringAlignment>(pTextInst->GetAlignment());
        params.eBoxAlignment = static_cast<AptStringAlignment>(static_cast<const AptRenderItemDynamicText*>(pTextInst->GetRenderItem())->GetBoxAlignment());
        params.fFontHeight = pTextInst->GetFontSize();
        params.nColour = (reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst()) && reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnColor != -1)
            ? (reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnColor | 0xFF000000u) : pTextInst->GetTextColor();
        params.nLineOffset = pTextInst->GetScroll();

        if (reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst()) && !reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mFontName.IsEmpty())
            params.szFontName = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mFontName.GetBuffer();
        else if (pCharacter->mnDefaultGlyphIndex >= 0)
            params.szFontName = static_cast<const AptCharacterFont*>(pAnim->mpCharacterTable[pTextInst->GetFontID()])->mpName;
        else
            params.szFontName = 0;

        params.szString = pTextInst->GetTextValueConst()->GetBuffer();
        params.x0 = pTextInst->GetBoundsConst()->fLeft;
        params.x1 = pTextInst->GetBoundsConst()->fRight;
        params.y0 = pTextInst->GetBoundsConst()->fTop;
        params.y1 = pTextInst->GetBoundsConst()->fBottom;
        params.nBackColor = pTextInst->GetBackgroundColor();
        params.nBorderColor = pTextInst->GetBorderColor();
        params.bBackground = pTextInst->GetDrawsBackground();
        params.bBorder = pTextInst->GetDrawsBorder();
        params.eFlags = static_cast<const AptRenderItemDynamicText*>(pTextInst->GetRenderItem())->mStateFlags;
        params.pCurrString = pTextInst->GetZID();
        if (params.pCurrString == &AptCIH::sEmptyAssetString)
            params.pCurrString = 0;

        if (!reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst()))
        {
            params.nIndent = -1;
            params.nLeftMargin = -1;
            params.nRightMargin = -1;
            params.nFontStyle = 0;
        }
        else
        {
            if (static_cast<unsigned int>(reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnStyleFlags) == 2u)
                params.nFontStyle = 0;
            else
                params.nFontStyle = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnStyleFlags;
            params.nIndent = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnIndent;
            params.nLeftMargin = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnLeftMargin;
            params.nRightMargin = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnRightMargin;
        }

        pTextInst->SetZID(gAptFuncs.pfnAllocateString(&params));

        // The host may have changed the box; keep the anchor of a centred or right aligned field (0x82B07174..0x82B07214).
        const int nBoxAlignment = static_cast<const AptRenderItemDynamicText*>(pTextInst->GetRenderItem())->GetBoxAlignment();
        if (nBoxAlignment != 3)
        {
            const float fOldWidth = pTextInst->GetBoundsConst()->fRight - pTextInst->GetBoundsConst()->fLeft;
            const float fNewWidth = params.x1 - params.x0;
            if (nBoxAlignment == 2)
                SetProceduralProperty(AptProceduralProperty_X, GetPositionMatrixConst()->tx - (fNewWidth - fOldWidth) * 0.5f, true);
            else if (nBoxAlignment == 1)
                SetProceduralProperty(AptProceduralProperty_X, GetPositionMatrixConst()->tx + fOldWidth - fNewWidth, true);
        }

        if (pTextInst->GetBoundsConst()->fLeft != params.x0)
            pTextInst->GetBoundsWritable()->fLeft = params.x0;
        if (pTextInst->GetBoundsConst()->fRight != params.x1)
            pTextInst->GetBoundsWritable()->fRight = params.x1;
        if (pTextInst->GetBoundsConst()->fTop != params.y0)
            pTextInst->GetBoundsWritable()->fTop = params.y0;
        if (pTextInst->GetBoundsConst()->fBottom != params.y1)
            pTextInst->GetBoundsWritable()->fBottom = params.y1;

        if (static_cast<uint32_t>(pTextInst->mMaxScroll) != params.nMaxScroll)
            pTextInst->mMaxScroll = params.nMaxScroll;
        if (static_cast<uint32_t>(pTextInst->GetScroll()) > static_cast<uint32_t>(pTextInst->mMaxScroll))
            pTextInst->SetScroll(pTextInst->mMaxScroll);
        if (pTextInst->GetTextWidth() != params.fTextWidth)
            pTextInst->SetTextWidth(params.fTextWidth);
        if (pTextInst->GetTextHeight() != params.fTextHeight)
            pTextInst->SetTextHeight(params.fTextHeight);
        if (pTextInst->GetLength() != params.fStrLen)
            pTextInst->SetLength(params.fStrLen);
    }
    else
    {
        pTextInst->SetZID(&AptCIH::sEmptyAssetString);

        // An empty field with a box alignment shrinks to four pixels (0x82B07334..0x82B07378).
        if (static_cast<const AptRenderItemDynamicText*>(pTextInst->GetRenderItem())->GetBoxAlignment() != 3)
        {
            if (!pTextInst->GetWordWrap())
                pTextInst->GetBoundsWritable()->fRight = pTextInst->GetBoundsConst()->fLeft + 4.0f;
            pTextInst->GetBoundsWritable()->fBottom = pTextInst->GetBoundsConst()->fTop + 4.0f;
        }
        pTextInst->SetTextWidth(0.0f);
        pTextInst->SetMaxScroll(1);
        pTextInst->SetTextHeight(0.0f);
    }

    pTextInst->SetStateFlags(1u);
}
