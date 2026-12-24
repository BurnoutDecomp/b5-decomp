// ===========================================================================
// EATech Apt -- AptCharacterHelper bodies.   DECOMPILED from the X360 ARTIST.XEX
// (no LegacySrc / DecFIGS source exists for this helper):
//     AptCharacterHelper::CreateTextCharacterInst @ 0x82B010C0
//     AptCharacterHelper::Shutdown                @ 0x82AE2FA0
//
// The lazy factory for the shared DEFAULT dynamic-text character template
// (spDefaultTextCharacter == off_8324E498) that backs AS-created text fields
// (MovieClip.createTextField). Shutdown frees it together with the sibling
// default movie-clip template (spDefaultMovieCharacter == off_8324E49C, built by
// AptCharacterHelper::CreateMovieCharacterInst).
//
// Both templates are 68-byte (0x44) AptCharacter subtype blocks allocated from the
// non-GC Apt pool (gpNonGCPoolManager == off_8324D808). The X360 stamps the text
// template's authored layout defaults field-by-field; reconstructed here BY NAME
// on AptCharacterDynamicText (no offset pokes). The one piece with no
// reconstructable home -- the serialised .apt font glyph-list walk that picks the
// default font + glyph index -- is routed through the declared (deferred)
// AptResolveDefaultTextFont helper rather than offset-poked.
//
// The _savegprlr_29 / _restgprlr_29 in Shutdown's asm are the compiler's
// register-save/restore prologue thunks (not real calls) -- folded away here.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE2FA0.
#if defined(_XBOX) && defined(_MSC_VER)
#endif

#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"
#include "SDKs/EATech/include/Apt/AptCharacterDynamicText.h"  // the text template layout (by name)
#include "SDKs/EATech/include/Apt/AptCharacter.h"             // mnType / mnRefAndFlags / mpFixupLink
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"         // AptCharacterInst::mpRenderItem
#include "SDKs/EATech/include/Apt/AptRenderItem.h"            // AptRenderItem::mpCharacter
#include "SDKs/EATech/include/Apt/AptCIH.h"                   // AptCIH::mpCharacterInst / operator new / ctor
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"    // the serialized-64 movie def-base (default-font walk)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h" // AptGetMovieCharacterAnimation (char -> embedded def-base)
#include "SDKs/EATech/include/Apt/AptDefine.h"                // gpNonGCPoolManager (off_8324D808)
#include "SDKs/EATech/include/Apt/AptTarget.h"                // gpAptTarget, mpAnimationTarget
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"       // GetRootDisplayList
#include "SDKs/EATech/include/Apt/AptDisplayList.h"           // AptDisplayList::AsState
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"      // AptDisplayListState::insert(depth, item)
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"        // AptValue::setGCRoot
#include "SDKs/EATech/Apt/DogmaAllocator.h"                   // DOGMA_PoolManager::Allocate/Deallocate

#include <new>   // placement new for the level-0 root CIH

#include <cstring>   // memset

// The authored default-text constants the X360 stamps (the .rdata float literals
// flt_82006D70 / flt_82001D9C / flt_82013FB0 the builder loads).
// The text-character per-type flag the builder OR-s into mnRefAndFlags' low half.
// The .apt dynamic-text character type tag.

// ---- the cached default-character template singletons (X360 .data) ------------
AptCharacterDynamicText* AptCharacterHelper::spDefaultTextCharacter  = 0;  // off_8324E498
AptCharacter*            AptCharacterHelper::spDefaultMovieCharacter = 0;  // off_8324E49C

// ---------------------------------------------------------------------------
// CreateTextCharacterInst @0x82B010C0
// ---------------------------------------------------------------------------
void AptCharacterHelper::CreateTextCharacterInst()
{
    spDefaultTextCharacter = static_cast<AptCharacterDynamicText*>(gpNonGCPoolManager->Allocate(sizeof(AptCharacterDynamicText)));
    std::memset(spDefaultTextCharacter, 0, sizeof(AptCharacterDynamicText));

    spDefaultTextCharacter->mnType = 2;
    spDefaultTextCharacter->mfMarginLeft = -2.0f;
    spDefaultTextCharacter->mfMarginTop = -2.0f;
    spDefaultTextCharacter->mfMarginRight = 2.0f;
    spDefaultTextCharacter->mfMarginBottom = 2.0f;
    spDefaultTextCharacter->mnAuthoredReserved0 = 0;
    spDefaultTextCharacter->mnAuthoredReserved1 = 0;
    spDefaultTextCharacter->mfFontSize = 12.0f;
    spDefaultTextCharacter->mnAuthoredReserved2 = 0;
    spDefaultTextCharacter->mnAuthoredReserved3 = 0;
    spDefaultTextCharacter->mnAuthoredReserved4 = 0;
    spDefaultTextCharacter->mpDefaultText = 0;
    spDefaultTextCharacter->mpVariableName = 0;
    spDefaultTextCharacter->mnDefaultGlyphIndex = -1;

    // The first font character of the level 0 movie is the default font (0x82B011B4..0x82B011EC).
    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(
        _AptGetAnimationAtLevel(0)->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink);
    spDefaultTextCharacter->mpFixupLink = pAnim->mpCharacterTable[0];
    spDefaultTextCharacter->mnFlags |= 0x8000;

    for (int32_t i = 0; i < pAnim->mnCharacterCount; ++i)
    {
        if (pAnim->mpCharacterTable[i]->mnType == 3)
        {
            spDefaultTextCharacter->mnDefaultGlyphIndex = i;
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// CreateMovieCharacterInst @0x82B0BC.. (PS3 @0xF56FC4)
// ---------------------------------------------------------------------------
// The sibling of CreateTextCharacterInst: lazily build the shared default empty
// MOVIE-CLIP character template (spDefaultMovieCharacter, type tag 5) that backs AS
// createEmptyMovieClip. Much smaller than the text builder -- the movie template has
// no authored margins/font: just the type tag, the resolved default character, and
// the per-type flag.
//
// The PS3 body:
//   pDynamicMovie = Allocate(gpNonGCPoolManager, 0x44); memset(.,0,68);
//   *pDynamicMovie = 5;                                  // mnType (movie-clip)
//   result = _AptGetAnimationAtLevel(0);
//   *(pDynamicMovie+4) = **(*(*(*(*(result+32)+4)+4)+4) + 0x20);   // mpFixupLink
//   *(pDynamicMovie+8) |= 0x8000;                        // the per-type flag
//   return result;
//
// The walk `*(*(*(*(result+32)+4)+4)+4)` is the SAME spine the text builder walks --
// the level-0 node's char-inst -> render-item -> character (all named members) -- and
// the `**(.+0x20)` double-deref reads that character's default-character slot into the
// template's mpFixupLink (the movie template's analogue of the text builder's default-
// font resolve). The return is the level-0 node the walk started from.
// ---------------------------------------------------------------------------
void AptCharacterHelper::CreateMovieCharacterInst()
{
    spDefaultMovieCharacter = static_cast<AptCharacter*>(gpNonGCPoolManager->Allocate(sizeof(AptCharacterDynamicText)));
    std::memset(spDefaultMovieCharacter, 0, sizeof(AptCharacterDynamicText));

    spDefaultMovieCharacter->mnType = 5;
    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(
        _AptGetAnimationAtLevel(0)->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink);
    spDefaultMovieCharacter->mpFixupLink = pAnim->mpCharacterTable[0];
    spDefaultMovieCharacter->mnFlags |= 0x8000;
}

// ---------------------------------------------------------------------------
// Shutdown @0x82AE2FA0 -- free both cached default templates + null the statics.
// ---------------------------------------------------------------------------
void AptCharacterHelper::Shutdown()
{
    if (spDefaultTextCharacter)
    {
        gpNonGCPoolManager->Deallocate(spDefaultTextCharacter, sizeof(AptCharacterDynamicText));
    }
    if (spDefaultMovieCharacter)
    {
        // The movie template is the same 68-byte block size as the text template.
        gpNonGCPoolManager->Deallocate(spDefaultMovieCharacter, sizeof(AptCharacterDynamicText));
    }

    spDefaultTextCharacter  = 0;
    spDefaultMovieCharacter = 0;
}

// ---------------------------------------------------------------------------
// _AptGetAnimationAtLevel -- the root AptCIH-at-display-level resolver (X360
// _AptGetAnimationAtLevel @0x82B00788 / PS3 _Z23_AptGetAnimationAtLeveli @0xF4E540: the leading
// underscore is part of the symbol name).
//
// Walk the root display list of the active target's animation director for the node whose
// placed depth equals nLevel; if none exists, create an empty AptCIH, stamp its render item's
// depth to nLevel, pin it as a GC root and insert it into the root display list at that depth.
// Returns the (found or created) node, or null when no movie is mounted.
// ---------------------------------------------------------------------------
AptCIH* _AptGetAnimationAtLevel(int nLevel)
{
    // 0x82B0079C..0x82B007BC: the target, its animation director (GetAnimationTarget(), tested through its
    // returned value: signed cmpwi) and the root display list's head state, each null -> no node.
    if (gpAptTarget == 0 || GetTargetSim()->GetAnimationTarget() == 0
        || GetTargetSim()->GetAnimationTarget()->GetDisplayList()->AsState() == 0)
    {
        return 0;
    }

    // 0x82B007C0..0x82B007E4: search the placed children (the list head's first item, then the sibling links).
    AptCIH* lpNode = GetTargetSim()->GetAnimationTarget()->GetDisplayList()->AsState()->GetFirstItem();
    while (lpNode != 0)
    {
        if (lpNode->GetDepth() == nLevel)
            return lpNode;
        lpNode = lpNode->GetDisplayListNext();
    }

    // 0x82B007E8..0x82B00848: not present -> `new AptCIH(0, 0)` (operator new 0x82AE5B90, ctor 0x82B00638), the render
    // item's depth, the GC root flag, then AptDisplayListState::insert(0x82AEE788).
    AptCIH* lpNew = new AptCIH(0, 0);
    lpNew->GetCharacterInst()->GetRenderItemWritable()->SetDepth(nLevel);
    lpNew->setGCRoot(1);
    GetTargetSim()->GetAnimationTarget()->GetDisplayList()->AsState()->insert(nLevel, lpNew);
    return lpNew;
}
