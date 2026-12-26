#pragma once

// ===========================================================================
// EATech Apt -- AptRenderItem: the base of the render tree (the renderable node).
//
// Every on-screen Apt character instance owns an AptRenderItem subtype
// (Shape/Sprite/Button/StaticText/DynamicText/Morph/Animation/Level/...). The
// base holds the visual state -- the position + colour transforms, depth/clip
// depth, mask, visibility -- plus the AptRenderTreeManager double-buffering links
// (next-revision / next-sibling / first-child) and a reference count. The
// concrete draw is the virtual Render()/Push/PopRenderData implemented by each
// subtype.
//
// SHAPE + BODIES from the PS3 EXTERNAL ELF (cross-checked vs X360 ARTIST). LAYOUT
// pinned against the x64 XB1 export (sizeof 0x58; ctor sub_1408267A0):
//   +0x00 vptr                  (the compiler vptr -- this class IS polymorphic)
//   +0x08 mpCharacter           the AptCharacter this renders (ref-counted)
//   +0x10 mpPositionMatrix      AptMatrix* (lazily allocated; null -> identity)
//   +0x18 mpColorMatrix         AptCXForm* (lazily allocated; null -> identity)
//   +0x20 mpMaskPositionMatrix  AptMatrix*
//   +0x28 mDepth:i16 +0x2A mClipDepth:i16   (both -1 at ctor)
//   ARTIST mFlags: bits 31..24 hold visibility, mask, deletion and revision
//   state; bits 18..23 hold the render type.
//   +0x30 mpMask                AptRenderItem* (the mask item; ref-counted)
//   +0x38 mCreatedOnTick        int
//   +0x3C mRefCount             int (Add/ReleaseReference mutate it atomically)
//   +0x40 mpManagerNextRevision AptRenderItem*  (the render-tree-manager links --
//   +0x48 mpManagerNextSibling  AptRenderItem*   the double-buffered revision tree;
//   +0x50 mpManagerFirstChild   AptRenderItem*   populated by AptRenderTreeManager)
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "eathread/eathread_atomic.h"   // the render tree's spin lock
#include "SDKs/EATech/include/Apt/AptExport.h"
#include <cstddef>   // offsetof (_AssertLayout)
#include <xtl.h>
#include "types.hpp"
#include "SDKs/EATech/Apt/DogmaAllocator.h"
#include "SDKs/EATech/include/Apt/AptDefine.h"

struct AptCharacter;
struct AptMatrix;
struct AptCXForm;
class AptRenderingContext;
enum AptMaskRenderOperation ;   // values in CgsAptCallbackRender.h (Subtract=-1 / Normal=0 / Add=1)

// The shared identity transforms returned when an item has no own matrix (DEFINED
// in AptGlobals.cpp) and the global render-item teardown latch (DEFINED in
// AptRenderItem.cpp, X360 byte_8324E56C).
extern bool      gbRenderItemShuttingDown;

struct AptRenderItem
{
    // NB: NO explicit vtable member -- this class declares real virtuals, so the
    // compiler vptr occupies +0x00. (The old `mpVTable_unused` member alongside the
    // virtuals produced a DOUBLE vptr, shifting every member +8 vs the binary.)
    AptCharacter*  mpCharacter;       // +0x08
    AptMatrix*     mpPositionMatrix;  // +0x10
    AptCXForm*     mpColorMatrix;     // +0x18
    AptMatrix*     mpMaskPositionMatrix; // +0x20
    int16_t        mDepth;            // +0x28
    int16_t        mClipDepth;        // +0x2A
    // ARTIST initialization at 0x82ADA820 changes the high 14 bits.
    union
    {
        uint32_t mFlags;
        struct
        {
            uint32_t mbIsVisible : 1;
            uint32_t mbIsMask : 1;
            uint32_t mbHasMask : 1;
            uint32_t mbIsDeletionMark : 1;
            uint32_t mbCreatedDynamic : 1;
            uint32_t mbPendingHiddenByTree : 1;
            uint32_t mbIsHiddenByTree : 1;
            uint32_t mbRootNonVisibleItem : 1;
            uint32_t meCharacterType : 6;
        };
    };
    AptRenderItem* mpMask;            // +0x30
    int32_t        mCreatedOnTick;    // +0x38
    volatile int32_t mRefCount;       // +0x3C
    AptRenderItem* mpManagerNextRevision; // +0x40
    AptRenderItem* mpManagerNextSibling;  // +0x48
    AptRenderItem* mpManagerFirstChild;   // +0x50

    // Layout pinned against the x64 XB1 accessors (never called; member body gives
    // complete-class offsetof context).
    static void _AssertLayout()
    {
    }

    static int sItemsAllocated;

    // The pool operators belong to the concrete items: the base's own deleting destructor frees through the
    // global operator delete (0x82AEF2DC), each item's through the pool (0x82AEC930 and its siblings).

    AptRenderItem(AptCharacter* pCharacter, int nCreatedOnTick);   // @0x7E47A0

    // Clone copy-ctor (the shared base copy helper @0x82AEB9A0): deep-copy pSource
    // into this fresh pool block for a new render-tree-manager revision. Always
    // copies the base visual state + transforms; with bCopyExtended it also brings
    // over the mask, depth and manager links (each chased to its latest revision and
    // reference-counted). Each subtype Clone allocates the sized block, runs this,
    // then stamps its own render-type flag + vtable.
    AptRenderItem(const AptRenderItem* pSource, int nCreatedOnTick, bool bCopyExtended);

    // Clone (vtable slot 0) -- pool-allocate a fresh copy of this item for a new
    // revision (null when the pool is exhausted). PURE: the base is abstract; every
    // concrete subtype supplies its sized allocation + render-type flag + vtable.
    virtual AptRenderItem* Clone(int nCreatedOnTick, bool bCopyExtended) = 0;

    // The base render hooks are empty (@0x7E49A8/0x7E499C/0x7E49A4/0x7E49A0); each
    // character subtype (Shape/Sprite/Button/Text/...) overrides Render to draw.
    // Slot order from ARTIST's derived vtables:
    // 0x821458B4 overrides only slot 4 (Render, 0x82AEFAD0), the sprite item 0x82145898
    // overrides slots 1-3 (PushRenderData 0x82AEF300, PushRenderDataAbsolute 0x82AEF378,
    // PopRenderData 0x82AEBFD0); AptRenderLeaf 0x82AD98B4/0x82AD98D4/0x82AD98FC dispatches
    // +0x04 / +0x10 / +0x0C.
    virtual void PushRenderData(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick) const;
    virtual void PushRenderDataAbsolute(AptRenderingContext* pCtx) const;
    virtual void PopRenderData(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick) const;
    virtual void Render(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick) const;

    // ---- visual state -----------------------------------------------------
    const AptMatrix* GetPositionMatrixConst() const;      // @0x7DFB60
    const AptCXForm* GetColorMatrixConst() const;         // @0x7DFB80
    APT_EXPORT const AptMatrix* GetMaskPositionMatrixConst() const;  // @0x7DEE0C
    AptMatrix* GetPositionMatrixWritable();               // @0x7F1578
    AptCXForm* GetColorMatrixWritable();                  // @0x7FDF68

    // SetMaskMatrix @0x82AE52F8 -- lazily (de)allocate + copy the mask position
    // matrix (null clears it). Used by the clone copy-ctor's extended path.
    void SetMaskMatrix(const AptMatrix* pMatrix);

    // CopyRenderDataFrom @0x82AE5400 -- transfer a source item's visual state onto
    // this one: the position + colour transforms (lazily (re)allocated, or reset to
    // identity when the source has none), the clip depth, and the isVisible flag.
    // (Used by AptCIH::ReplaceZombieChild to carry a swapped node's look over.)
    // Virtual: ARTIST's AptRenderItem vtable 0x821455D8 is Clone, PushRenderData,
    // PushRenderDataAbsolute, PopRenderData, Render, CopyRenderDataFrom (+0x14, the slot its
    // callers dispatch through), then the deleting destructor (+0x18, 0x82AEF2B0).
    virtual void CopyRenderDataFrom(const AptRenderItem* pSource);

    virtual ~AptRenderItem();                                       // @0x80F860

    APT_EXPORT int32_t GetDepth() const { return mDepth; }       APT_EXPORT void SetDepth(int nDepth) { mDepth = static_cast<int16_t>(nDepth); }          // @0x7DEE14/0x7DEEA0 (x64 ?SetDepth@...@@QEAAXH@Z: void)
    APT_EXPORT int32_t GetClipDepth() const { return mClipDepth; }   APT_EXPORT void SetClipDepth(int nClipDepth) { mClipDepth = static_cast<int16_t>(nClipDepth); }  // @0x7DEDF8/0x7DEEA8 (x64 ?SetClipDepth@...@@QEAAXH@Z: void)

    // SetIsVisible @0x82AE0708 -- set the is-visible flag (x64 bit 0) + recompute the
    // subtree's mask-driven visibility (PropagateTreeIsVisible) when the bit changes.
    void SetIsVisible(bool bVisible);   // void: ARTIST leaves r3 as PropagateTreeIsVisible returned it
    bool GetIsHiddenByTree() const;

    APT_EXPORT bool GetIsVisible() const;      // @0x7DEE68
    APT_EXPORT bool GetIsMask() const;         // @0x7DEE20
    APT_EXPORT bool GetHasMask() const;        // @0x7DEE34
    void SetCreatedDynamic(bool bDynamic) { mbCreatedDynamic = bDynamic ? 1u : 0u; }
    bool GetCreatedDynamic() const { return mbCreatedDynamic != 0; }   // bit 27 of the flag word (ARTIST 0x82AD5958)
    APT_EXPORT AptRenderItem* GetMask() const; // @0x7DEE2C

    // SetHasMask @0x82ADB388 -- set the has-mask flag (x64 bit 2) + (un)bind the mask
    // render item (ref-counted; propagates visibility). Returns the previous mask
    // (X360 r3 = this on the no-op path / the released old mask otherwise).
    void SetHasMask(bool bHasMask, AptRenderItem* pMask);
    // SetIsMask @0x82AEBF28 -- set the is-mask flag (x64 bit 1) + the mask matrix.
    // Returns this (X360 r3).
    void SetIsMask(bool bIsMask, const AptMatrix* pMaskMatrix);

    APT_EXPORT const AptCharacter* GetCharacterConst() const;        // @0x7DEE04
    APT_EXPORT AptCharacter*       GetCharacterWritable() const;     // @0x7DEE90
    void                SetCharacter(AptCharacter* pCharacter);  // @0x82AE07D0

    APT_EXPORT int GetCreatedOnTick() const;   // @0x7DEE84
    APT_EXPORT int GetRefCount() const;        // @0x7DEE78

    // ---- reference count (atomic) ----------------------------------------
    void AddReference() const
    {
        _InterlockedIncrement(reinterpret_cast<volatile long*>(&const_cast<AptRenderItem*>(this)->mRefCount));
    }
    void ReleaseReference() const;  // @0x7DFA98 (deletes at zero)

    // ---- render-tree-manager links (getters) -----------------------------
    APT_EXPORT AptRenderItem* Manager_GetFirstChild() const;   // @0x7DEED0
    APT_EXPORT AptRenderItem* Manager_GetNextSibling() const;  // @0x7DEEC8
    APT_EXPORT AptRenderItem* Manager_GetNextRevision() const; // @0x7DEED8

    // ---- render-tree-manager double-buffering (the facade uses these) -----
    // Factory: allocate the right render-item subtype for a character. @0x814094
    // (defined in AptRenderTreeManager.cpp, where the subtype headers are visible).
    static AptRenderItem* Manager_CreateItem(AptCharacter* pCharacter, int nTick);

    // The per-item revision/link mutators the render-tree manager drives -- the
    // writable-revision chase + the first-child / next-sibling / mask link writes
    // for the double-buffered tree. ALL BODIES HOMED in AptRenderItem.cpp
    // (@0x82ADAAE8 / @0x82ADABA0 / @0x82ADAC58 / @0x82ADACA8 / @0x82ADB1B8 /
    // @0x82ADAF58 / @0x82ADAD90, plus the symmetry-reconstructed
    // Manager_UpdateFirstChild).
    //   Manager_GetRenderRevision  @ (called from Render_GetChildInvisible/...) --
    //     resolve THIS item's render revision for nTick (chases the revision chain).
    AptRenderItem* Manager_GetRenderRevision(int nTick);
    //   Manager_UpdateFirstChild/NextSibling/Mask -- commit pRevision into the
    //     corresponding manager link of THIS item for the current render walk.
    void Manager_UpdateFirstChild(AptRenderItem* pRevision);
    void Manager_UpdateNextSibling(AptRenderItem* pRevision);
    void Manager_UpdateMask(AptRenderItem* pRevision);
    //   Manager_CloneNewItem -- pool-allocate a fresh revision of THIS item for nTick.
    AptRenderItem* Manager_CloneNewItem(int nTick);
    //   Manager_CreateNewRevision @0x82ADABA0 -- like CloneNewItem but copies the
    //     extended (mask/depth/manager-link) state into the new revision.
    AptRenderItem* Manager_CreateNewRevision(int nTick);
    //   Manager_SetFirstChild/NextSibling -- set THIS item's manager first-child /
    //     next-sibling link (writable-revision side).
    void Manager_SetFirstChild(AptRenderItem* pChild);
    void Manager_SetNextSibling(AptRenderItem* pSibling);

    // PropagateTreeIsVisible @0x82ADA8B8 -- recompute the mask-driven "tree visible"
    // state (x64 mFlags bits 5/7) down this item's first-child + next-sibling subtree.
    // nVisibleMode: 0 = becoming hidden, 1 = becoming shown (x64 sub_140841B00: SetIsVisible(true)
    // propagates 1 clearing the 0x60 bits; SetIsVisible(false) propagates 0 setting 0x20). Recursive.
    void PropagateTreeIsVisible(bool bVisible);   // ARTIST masks r4 to a bool (clrlwi 24, 0x82ADA958)
    void SetIsHiddenByTree(bool bNewValue);

    // True when this item is already the writable revision for nTick (its
    // creation tick matches, or it is flagged the current/highest revision). @0x7DEF54
    APT_EXPORT bool IsWritableForThisTick(int nTick) const { return nTick == mCreatedOnTick || (mFlags & 0x02000000u) == 0x02000000u; }
    APT_EXPORT bool Manager_IsDeletionMark() const;            // @0x7DEEBC (x64 mFlags bit 3)
    APT_EXPORT void Manager_SetNextRevision(AptRenderItem* pNext);   // @0x7DEF00
    void Manager_SetDeletionMark(bool bMark);             // @0x82ADB138 (full link-release form)

    // Manager_GetMask @0x82AD4F48 -- the mask render item (manager-side accessor).
    APT_EXPORT AptRenderItem* Manager_GetMask() const { return mpMask; }
    // IsHighestRevisionItem @0x82AD4FF0 -- this item is the latest revision in the
    // manager's double-buffered chain (no newer revision linked).
    APT_EXPORT bool IsHighestRevisionItem() const { return mpManagerNextRevision == 0; }
    // IsRenderableForThisTick @0x82AD4FC8 -- drawable on nTick: aged in (created on or
    // before nTick) AND the committed (non-writable) revision (x64 mFlags bit 6 clear).
    APT_EXPORT bool IsRenderableForThisTick(int nTick) const;
};

// The render-traversal helpers the character subtypes call from Render -- push
// the item's matrices onto the context's transform/colour stacks, draw, then pop.
//   PushMatrices @0x7F21E4 / PopMatrices @0x7ECA68  (homed in AptRenderItem.cpp,
//   against the real AptRenderingContext).
// The shape/morph subtypes draw their geometry with pCharacter->render() directly
// (AptCharacter::render @0x810E74 -> AptHook_DrawShape) -- the former
// AptCharacter_render free-function shim is retired.
void PushMatrices(AptRenderingContext* pCtx, const AptRenderItem* pItem);
void PopMatrices(AptRenderingContext* pCtx, const AptRenderItem* pItem);
// PushMatricesAbsolute @0x7F28B8 (PS3 External) -- the absolute (world-space) push
// variant used by PushRenderDataAbsolute (resets the vertex matrix to identity, then
// appends the item's mask position matrix). Homed in AptRenderItem.cpp.
void PushMatricesAbsolute(AptRenderingContext* pCtx, const AptRenderItem* pItem);

// The AptLinker zombie-swap depth/visual accessors are the named render-item members
// (GetDepth()/SetDepth()/CopyRenderDataFrom()) called directly -- the X360 inlines
// them as raw field reads/writes + a vtbl-slot copy dispatch; the free-function shims
// (AptRenderItem_GetDepth/SetDepth/CopyVisualFrom) are retired.

// The option word of the render walk and its clip-transform stack forms (AptRenderItem.cpp).
extern int gAptOptFlags;   // dword_82F73008
void _drawCharacterInstOpti(const AptRenderItem* pItem);
void _drawCharacterInstOpti(const AptMatrix* pMatrix, const AptCXForm* pCXForm);
void _drawCharacterInstAbsoluteOpti(const AptRenderItem* pItem);

// The spin lock around the revision links of the render tree (unk_8324E7CC).
extern EA::Thread::AtomicInt32 gRenderItemGuardSpinLock;

__forceinline void LockAptRenderTreeRevision()
{
    while (!gRenderItemGuardSpinLock.SetValueConditional(1, 0))
    {
    }
}

inline void UnlockAptRenderTreeRevision()
{
    gRenderItemGuardSpinLock.SetValue(0);
}
