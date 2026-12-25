#pragma once

// ===========================================================================
// EATech Apt -- AptRenderItemAnimation: the renderable for an imported/animation
// movie character. AptRenderItemAnimation : AptRenderItemSprite -- a sprite with
// a distinct render-type flag. SHAPE + BODY from the PS3 EXTERNAL ELF
// (22AptRenderItemAnimation): ctor 0x814004, Render 0x7E49B0 (empty).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptRenderItemSprite.h"

struct AptRenderItemAnimation : public AptRenderItemSprite
{
    static void* operator new(size_t size)            { return gpNonGCPoolManager->Allocate(size); }
    static void  operator delete(void* p, size_t size) { gpNonGCPoolManager->Deallocate(p, size); }

    AptRenderItemAnimation(AptCharacter* pCharacter, int nCreatedOnTick);   // @0x814004
    // Clone copy-ctor: the shared sprite copy + the animation render-type flag.
    AptRenderItemAnimation(const AptRenderItemAnimation* pSource, int nCreatedOnTick, bool bCopyExtended);

    virtual AptRenderItem* Clone(int nCreatedOnTick, bool bCopyExtended) ;                 // @0x82AEFD70
    virtual void Render(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick) const;  // @0x7E49B0 (empty)
};
