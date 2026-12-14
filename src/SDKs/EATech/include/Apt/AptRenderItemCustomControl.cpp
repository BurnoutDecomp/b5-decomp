// ===========================================================================
// EATech Apt -- AptRenderItemCustomControl.   DECOMPILED from the X360 ARTIST.XEX.
//   copy-ctor      0x82AEF460   (from another custom control)
//   from-sprite-ctor 0x82AEF550 (promote a plain sprite)
//   dtor           0x82AEF5B8   / Clone 0x82AEFDE8 / CopyFromSprite 0x82AEF9F8
//   PopRenderData  0x82ADB538   / PushRenderDataAbsolute 0x82ADB4F8
//   Render         0x82AEF8F8   (deferred -- see the FLAG below)
//   (the str + Z-id accessors are inline in the .h).
//
// A custom control is a game-supplied widget the Apt player does not draw itself:
// it forwards the control's descriptor (type / target / properties strings, or the
// host-resolved Z-id handle) to the host custom-control render hooks. The non-GC
// pool is gpNonGCPoolManager (X360 off_8324D808); the render-tree revision swap is
// bracketed by the Apt render-tree lock (X360 unk_8324E7CC), modelled here as an
// interlocked test-and-set.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptRenderItemCustomControl.h"
#include "SDKs/EATech/include/Apt/AptRenderHooks.h"        // custom-control host hooks
#include "SDKs/EATech/Apt/AptInit.h"                       // gAptInitParms (bCustomControlUseZid, byte 0x82F733F6)
#include "SDKs/EATech/include/Apt/AptDefine.h"             // gpNonGCPoolManager
#include "SDKs/EATech/include/Apt/Apt.h"                   // [licence-icon] gAptFuncs custom-control draw slots
#include "SDKs/EATech/Apt/DogmaAllocator.h"                // DOGMA_PoolManager

extern int gnCurrRenderTickConsumed;   // dword_8324E524 (AptGlobals.cpp; the Render-side tick)

#include <xtl.h>   // _InterlockedExchange (the render-tree spin lock)
#include <new>        // placement new

   // X360 unk_8324E7CC

// ---------------------------------------------------------------------------
// Copy-ctor @0x82AEF460 -- copy another custom control: delegate the base/sprite
// copy up the chain, copy the three descriptor strings from the source, stamp the
// custom-control render-type flag, and start with no resolved render-data handle.
// ---------------------------------------------------------------------------
AptRenderItemCustomControl::AptRenderItemCustomControl(const AptRenderItemCustomControl* pSource,
                                                       int nCreatedOnTick, bool bCopyExtended)
    : AptRenderItemSprite(pSource, nCreatedOnTick, bCopyExtended)
{
    // Copy the descriptor strings (the EAStringC assignment takes a reference on
    // the source's shared buffer -- the console did the raw pointer copy + atomic
    // +0x10000 refcount bump inline, skipping the bump for the empty sentinel).
    mTypeStr             = pSource->mTypeStr;
    mTargetStr           = pSource->mTargetStr;
    mCustomPropertiesStr = pSource->mCustomPropertiesStr;

    // Custom-control render-type flag: bit 22 (console __ROR4__(1,10) & 0xFC0000).
    mFlags = (mFlags & ~0xFC0000u) | 0x400000u;   // custom-control=16; ARTIST type field bits 18-23
    mZId = 0;
}

// ---------------------------------------------------------------------------
// "From sprite" ctor @0x82AEF550 -- promote a plain sprite render item to a custom
// control: same base/sprite copy chain (so it inherits the sprite's character /
// matrices / instance name), but the descriptor strings start EMPTY and there is
// no render-data handle.
// ---------------------------------------------------------------------------
AptRenderItemCustomControl::AptRenderItemCustomControl(const AptRenderItemSprite* pSourceSprite,
                                                       int nCreatedOnTick, bool bCopyExtended)
    : AptRenderItemSprite(pSourceSprite, nCreatedOnTick, bCopyExtended)
    // mTypeStr / mTargetStr / mCustomPropertiesStr default-construct to the shared
    // empty string -- left empty (a plain sprite has no descriptor).
{
    mFlags = (mFlags & ~0xFC0000u) | 0x400000u;   // custom-control=16; ARTIST type field bits 18-23
    mZId = 0;
}

// ---------------------------------------------------------------------------
// dtor @0x82AEF5B8 -- when custom-control rendering is enabled, ask the host to
// tear down the render data the Z-id handle owns, then clear it. The three
// descriptor strings, the inherited instance name, and the base render item
// destruct automatically (the console inlined each EAStringC refcount drop + the
// base dtor).
// ---------------------------------------------------------------------------
AptRenderItemCustomControl::~AptRenderItemCustomControl()
{
    if (gAptInitParms.bCustomControlUseZid)
    {
        // gAptFuncs.pfnDestroyCustomControlZid is the slot at 0x8324E898 (gAptFuncs + 0x80), read at 0x82AEF5FC.
        if (gAptFuncs.pfnDestroyCustomControlZid && mZId)
            gAptFuncs.pfnDestroyCustomControlZid(mZId);
        mZId = 0;
    }
}

// ---------------------------------------------------------------------------
// Clone @0x82AEFDE8 -- pool-allocate a new custom control (72 bytes) and copy-
// construct it from *this; null on allocation failure.
// ---------------------------------------------------------------------------
AptRenderItem* AptRenderItemCustomControl::Clone(int nCreatedOnTick, bool bCopyExtended)
{
    void* pMem = gpNonGCPoolManager->Allocate(sizeof(AptRenderItemCustomControl));
    if (!pMem)
        return 0;
    return new (pMem) AptRenderItemCustomControl(this, nCreatedOnTick, bCopyExtended);
}

// ---------------------------------------------------------------------------
// CopyFromSprite @0x82AEF9F8 -- the render-tree revision swap that converts a
// sprite render item into a custom control. Under the Apt render-tree lock: pool-
// allocate + from-sprite-construct a new custom control, install it as the source
// sprite's next render revision, take a reference, and return it.
// ---------------------------------------------------------------------------
AptRenderItem* AptRenderItemCustomControl::CopyFromSprite(AptRenderItem* pSourceSprite,
                                                          int nCreatedOnTick, bool bCopyExtended)
{

    void* pMem = gpNonGCPoolManager->Allocate(sizeof(AptRenderItemCustomControl));
    AptRenderItemCustomControl* pNew = pMem
        ? new (pMem) AptRenderItemCustomControl(
              static_cast<const AptRenderItemSprite*>(pSourceSprite), nCreatedOnTick, bCopyExtended)
        : 0;

    // Install the new control as the source sprite's next render revision.
    pSourceSprite->Manager_SetNextRevision(pNew);

    // Take the revision's reference (the console bumps mRefCount atomically).
    if (pNew)
        pNew->AddReference();

    return pNew;
}

// ---------------------------------------------------------------------------
// Render @0x82AEF8F8 -- draw the control through the host hooks (by descriptor
// strings, or by the resolved Z-id when custom rendering is enabled and the control
// has no type string), bracketed by this item's + its content node's transforms.
// ---------------------------------------------------------------------------
// ⭐ [licence-icon] LANDED 2026-08-24 -- the old park here claimed the payload slot
// "needs the custom-control character record's serialized 1:7:8 layout". It does not:
// the console reads the CHILD (rect shape) character's word at +0x20, which is the
// SAME host render-unit slot AptHook_DrawShape already reads on this build's repacked
// data (KU_SHAPE_GEOMETRY_OFFSET == 0x20). Transcribed from the 64-instruction asm:
//     rev   = mpManagerFirstChild->Manager_GetRenderRevision(gnCurrRenderTickConsumed);
//     Manager_UpdateFirstChild(rev);
//     child = mpManagerFirstChild;  childChar = child->mpCharacter;
//     PushMatrices(ctx, this); PushMatrices(ctx, child);
//     if (gbAptCustomControlRenderEnabled && mTypeStr is the empty sentinel)
//         pfnCustomControlRenderWithZid(mZId, childChar+0x20, eOp, nTick);   // dword_8324E89C == gAptFuncs+0x84
//     else
//         pfnCustomControlRender(mTypeStr buf, mTargetStr buf, childChar+0x20,
//                                mCustomPropertiesStr buf, eOp, nTick);      // dword_8324E88C == gAptFuncs+0x74
//     PopMatrices(ctx, child); PopMatrices(ctx, this);
// (The two dword_8324E88C/89C dispatch slots ARE gAptFuncs +0x74/+0x84 -- the asm forms
// both addresses off the gAptFuncs base 0x8324E818 -- so this calls the installed
// gAptFuncs slots directly; the never-defined gpfnAptDrawCustomControl externs in
// AptRenderHooks.h were parallel aliases nothing installs.)
// The console dereferences the first child unconditionally; the null guard below only
// skips a draw the console would have crashed on.
void AptRenderItemCustomControl::Render(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick) const
{
    AptRenderItemCustomControl* pThis = const_cast<AptRenderItemCustomControl*>(this);

    if (pThis->mpManagerFirstChild != 0)
    {
        AptRenderItem* pRevision =
            pThis->mpManagerFirstChild->Manager_GetRenderRevision(gnCurrRenderTickConsumed);
        pThis->Manager_UpdateFirstChild(pRevision);
    }

    AptRenderItem* pChild = pThis->mpManagerFirstChild;
    if (pChild == 0 || pChild->mpCharacter == 0)
        return;

    // The child rect shape's host render unit -- the same +0x20 slot AptHook_DrawShape reads.
    void* pRenderingUnit = *reinterpret_cast<void**>(
        reinterpret_cast<char*>(pChild->mpCharacter) + 0x20);

    PushMatrices(pCtx, this);
    PushMatrices(pCtx, pChild);

    if (gAptInitParms.bCustomControlUseZid && mTypeStr.IsEmpty())
    {
        if (gAptFuncs.pfnCustomControlRenderWithZid != 0)
        {
            gAptFuncs.pfnCustomControlRenderWithZid(
                mZId, pRenderingUnit, eOp, nTick);
        }
    }
    else if (gAptFuncs.pfnCustomControlRender != 0)
    {
        gAptFuncs.pfnCustomControlRender(
            const_cast<char*>(mTypeStr.GetBuffer()),
            const_cast<char*>(mTargetStr.GetBuffer()),
            pRenderingUnit,
            mCustomPropertiesStr.GetBuffer(),
            eOp, nTick);
    }

    PopMatrices(pCtx, pChild);
    PopMatrices(pCtx, this);
}

// ---------------------------------------------------------------------------
// PopRenderData @0x82ADB538 -- notify the host render-data pop hook for the
// (inherited) instance name. No matrix pop here (the host positions the control).
// ---------------------------------------------------------------------------
void AptRenderItemCustomControl::PopRenderData(AptRenderingContext*, AptMaskRenderOperation, int) const
{
    if (!mInstanceName.IsEmpty() && gAptFuncs.pfnPopRenderFlags)
        gAptFuncs.pfnPopRenderFlags(mInstanceName.GetBuffer());
}

// ---------------------------------------------------------------------------
// PushRenderDataAbsolute @0x82ADB4F8 -- notify the host render-data push hook for
// the (inherited) instance name. No matrix push here (the host positions the
// control).
// ---------------------------------------------------------------------------
void AptRenderItemCustomControl::PushRenderDataAbsolute(AptRenderingContext*) const
{
    if (!mInstanceName.IsEmpty() && gAptFuncs.pfnPushRenderFlags)
        gAptFuncs.pfnPushRenderFlags(mInstanceName.GetBuffer());
}

// ---------------------------------------------------------------------------
// ⭐⭐ [licence-icon] PushRenderData -- THE MISSING OVERRIDE (2026-08-24), and it was a
// measured 16-frame time bomb. The console vtable @0x82145944 (read from the image) has
// BOTH push slots (+0x04 PushRenderData AND +0x08 PushRenderDataAbsolute) pointing at the
// SAME non-pushing body 0x82ADB4F8 -- a custom control never pushes the matrix bracket
// (its Render owns the push/pop pair) and PopRenderData @0x82ADB538 never pops. Without
// this override the class inherited AptRenderItemSprite::PushRenderData (hook + PushMatrices)
// while keeping the non-popping PopRenderData: +1 colour/vertex stack level per frame, and
// the 16-deep AptRenderingContext stacks walked off their arrays ~16 frames after the
// licence card appeared (AV in popColourTransform, measured 2026-08-24 run 4).
// ---------------------------------------------------------------------------
void AptRenderItemCustomControl::PushRenderData(AptRenderingContext*, AptMaskRenderOperation, int) const
{
    if (!mInstanceName.IsEmpty() && gAptFuncs.pfnPushRenderFlags)
        gAptFuncs.pfnPushRenderFlags(mInstanceName.GetBuffer());
}
