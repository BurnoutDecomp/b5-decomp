// ===========================================================================
// EATech Apt -- AptRenderItemMorph.   DECOMPILED from the X360 ARTIST.XEX
// (cross-checked vs PS3 EXTERNAL ELF DWARF).
//   GetRatio 0x82AD5058 / Render 0x82AFEEC0 / Clone 0x82AECA30 / dtor 0x82AECAA8.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptRenderItemMorph.h"
#include "SDKs/EATech/include/Apt/AptCharacterMorph.h"     // start/end shape characters
#include "SDKs/EATech/include/Apt/AptRenderingContext.h"   // colour-transform stack + gAptFuncs
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"
#include "SDKs/EATech/include/Apt/AptDefine.h"             // gpNonGCPoolManager
#include "SDKs/EATech/Apt/DogmaAllocator.h"             // DOGMA_PoolManager

// ctor -- base render item + the morph render-type flag.
AptRenderItemMorph::AptRenderItemMorph(AptCharacter* pCharacter, int nCreatedOnTick)
    : AptRenderItem(pCharacter, nCreatedOnTick)
    , mfRatio(0.0f)
{
    meCharacterType = 8;
}

// Clone copy-ctor -- base clone copy + re-stamp the morph render-type flag.
AptRenderItemMorph::AptRenderItemMorph(const AptRenderItemMorph* pSource, int nCreatedOnTick, bool bCopyExtended)
    : AptRenderItem(pSource, nCreatedOnTick, bCopyExtended)
{
    meCharacterType = 8;
}

AptRenderItemMorph::~AptRenderItemMorph() {}

// Clone @0x82AECA30 -- pool-allocate a fresh morph render item copy-initialised
// from this one (null on pool exhaustion).
AptRenderItem* AptRenderItemMorph::Clone(int nCreatedOnTick, bool bCopyExtended)
{
    return new AptRenderItemMorph(this, nCreatedOnTick, bCopyExtended);
}

// GetRatio @0x82AD5058
f32 AptRenderItemMorph::GetRatio() const { return mfRatio; }

// Render @0x82AFEEC0 -- crossfade the morph character's start/end shapes by
// mfRatio. The alpha (scale) channel of the context's current colour transform is
// set to (1-ratio)*255 for the start shape and ratio*255 for the end shape (each
// clamped to [-255,255]), pushed via the SetColourTransform render hook, bracketed
// by a colour-transform push/pop so the fade does not leak into siblings.
void AptRenderItemMorph::Render(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick) const
{
    AptCharacterMorph* pMorph = static_cast<AptCharacterMorph*>(mpCharacter);

    pCtx->pushColourTransform();

    pCtx->GetCurrentColourTransform().scale.SetValuef(AptColorHelper::Alpha, 255.0f - mfRatio * 255.0f);
    gAptFuncs.pfnSetColourTransform(&pCtx->GetCurrentColourTransform());
    pMorph->mpStartCharacter->render(pCtx, eOp, nTick);

    pCtx->GetCurrentColourTransform().scale.SetValuef(AptColorHelper::Alpha, mfRatio * 255.0f);
    gAptFuncs.pfnSetColourTransform(&pCtx->GetCurrentColourTransform());
    pMorph->mpEndCharacter->render(pCtx, eOp, nTick);

    pCtx->popColourTransform();
}
