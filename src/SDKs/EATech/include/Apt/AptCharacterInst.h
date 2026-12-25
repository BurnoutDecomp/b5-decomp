#pragma once

// ===========================================================================
// EATech Apt -- AptCharacterInst: the per-instance character data in the render
// spine. It sits between the scene-graph node (AptCIH) and the renderable
// (AptRenderItem): AptCIH -> AptCharacterInst -> AptRenderItem. It owns the
// instance's current render item (double-buffered by AptRenderTreeManager) and an
// optional per-instance property hash.
//
// SHAPE + BODIES from the PS3 EXTERNAL ELF; layout pinned against the x64 XB1
// export (sizeof 0x20; console was 16 bytes / 4 dwords):
//   +0x00 vptr           (x64: real per-class vtables, off_140C17D88..DE0)
//   +0x08 mpRenderItem   the current AptRenderItem (ref-counted)
//   +0x10 mTypeFlags     packed; LOW 6 bits (& 0x3F) = the AptCharacter type tag
//   +0x18 mpProperties   optional per-instance AptNativeHash* (0x28 bytes; lazy)
//
// The const accessors read straight through mpRenderItem; the ctor + the
// *Writable paths go through the render-tree manager (Update_CreateItem /
// Update_GetTickItemWritable) which double-buffers the render items per tick.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include <cstddef>   // offsetof (_AssertLayout)
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptRenderItem.h"   // mpRenderItem + delegated accessors
#include "SDKs/EATech/Apt/DogmaAllocator.h"          // DOGMA_PoolManager (the leaves' pool operator new / delete)

extern DOGMA_PoolManager* gpNonGCPoolManager;   // off_8324D808

struct AptCharacter;
struct AptNativeHash;
struct AptMatrix;
struct AptCXForm;
struct AptRenderTreeManager;
struct AptRenderItem;
struct AptCIH;


// ---------------------------------------------------------------------------
// HOMED in AptRenderTreeManager.cpp: the render items are owned + double-buffered
// by the current target's render-tree manager. Routed through helpers (rather than
// the console literal gpCurrentTargetSim+0x2C offset) so the x64 layout stays
// correct. Null until an Apt target is active.
//   AptCurrentRenderTreeManager() -> the current target's manager, or null.
// (AptRTM_CreateItem removed -- unused; the manager path calls Update_CreateItem directly.)
// ---------------------------------------------------------------------------
AptRenderTreeManager* AptCurrentRenderTreeManager();
extern int            gnCurrUpdateTick;

struct AptCharacterInst
{
    // +0x00 is the compiler's vptr: the family's one virtual slot is the destructor (ARTIST's
    // AptCharacterInst vtable 0x82145F80 holds only the vector deleting destructor 0x82AF7F28, and each
    // leaf's vtable only its own deleting destructor: 0x82145F84 Text, 0x82145FC4 Shape, 0x82145FC8
    // StaticText, 0x82145FCC Morph, 0x82145FD0 Level); the sprite family adds PreDestroy as slot 1
    // (vtables 0x82145FD8 / FE0 / FE8, slot 1 0x82AFE9E8 / 0x82AFE148). The reference declares the same
    // virtual ~AptCharacterInst (AptCharacterInst.h:255).
    AptRenderItem* mpRenderItem;      // +0x04
    // Console +0x08: bit-fields led by the character type tag. MSVC allocates them from the
    // MSB on the X360 (ARTIST AptCIH::SetDirtyState 0x82AD76C8 reads the tag with
    // `srawi 26` and compares it signed) and from the LSB on x64 (`and ecx,3Fh`). The
    // other 26 bits are not read by any recovered function.
    int32_t        mnType : 6;
    uint32_t              : 26;
    AptNativeHash* mpProperties;      // +0x18
    // (the base ends here -- console word[4]+ belong to the SPRITE subclass:
    // AptCharacterSpriteInstBase::mnGotoFrame [4] / mnClipActionFlags [5] /
    // mpClipEventHandlers [6] ... mnLastActionFrame [8]. The per-frame drains'
    // charInst+0x10/+0x20 reads are those sprite fields, gated on type tag 5/16.)

    // Layout pinned against the x64 XB1 export (never called; member body gives
    // complete-class offsetof context).
    static void _AssertLayout()
    {
    }

    explicit AptCharacterInst(AptCharacter* pCharacter);   // @0x82AF7E70
    virtual ~AptCharacterInst();                           // @0x82AF45C0 (vtable slot 0: 0x82AF7F28)

    // @0x817D40 -- factory: build the right AptCharacterInst for a character.
    static AptCharacterInst* CreateCharacterInst(AptCharacter* pCharacter);


    // ItemInserted @0x82AECD70 -- render-tree "item (re)inserted" notification.
    // Static helper: it takes the scene NODE (re-reads mpCharacterInst from it),
    // clears the item's deletion mark, and notifies the render-tree manager.
    // Body in AptCharacterInst.cpp. (struct AptCIH is forward-declared below.)
    APT_EXPORT static void ItemInserted(struct AptCIH* pNode);

    APT_EXPORT AptRenderItem*       GetRenderItem() const;          // @0x7DF008
    // The reference's AptCharacterInst::GetNativeHash: the instance's property hash, read with no null test (ARTIST
    // 0x82B06380 / 0x82B063C8: lwz r3,0xc(charInst) in instantiateCharacter).
    AptNativeHash*       GetNativeHash() const { return mpProperties; }
    AptRenderItem*       GetRenderItemWritable();        // @0x7EC910 (via the manager)

    // ---- static render-tree-manager notifications (operate on a scene NODE) -
    // Each re-derives a render-tree link from the changed AptCIH and notifies the
    // current target sim's render-tree manager. They take the scene node directly
    // (the X360 passes it in r3, no `this`) and route through AptCurrentRenderTreeManager().
    APT_EXPORT static void CloneItem(const AptCIH* pSrc, AptCIH* pDst);  // @0x82AE1C98 (x64 ?CloneItem@@SAXPEBVAptCIH@@PEAV2@@Z: void return, BOTH params CIH pointers; the old `int` came from the X360 r4 and truncates a pointer on x64)
    APT_EXPORT static void ItemFirstChildChanged(AptCIH* pNode);             // @0x82AE1C78
    APT_EXPORT static void ItemNextSiblingChanged(AptCIH* pNode);  // @0x82AE1C30
    APT_EXPORT static void ItemMoved(AptCIH* pNode);                         // @0x82AECD50
    APT_EXPORT static void SetMaskedItem(AptCIH* pNode, bool bIsMask);       // @0x82AE1C50
    APT_EXPORT static void SetRootItem(AptCIH* pNode);                       // @0x82AE66A0
    // GetRenderItemDynamicTextWritable @0x82AE1BF8 -- ICF-folded thunk: identical body
    // to GetRenderItemWritable (the X360 linker folded the duplicate).
    APT_EXPORT AptRenderItem*       GetRenderItemDynamicTextWritable() { return GetRenderItemWritable(); }
    void                 SetRenderItem(AptRenderItem* pItem);   // @0x82ADF518

    // The character type tag (x64: mTypeFlags LOW 6 bits -- every IsXxxInst does
    // `and ecx,3Fh` on [charInst+0x10]; the old >>26 was the X360 big-endian
    // reversal): 1 shape / 2 dynamic-text / 4 button / 5 sprite(movie-clip) /
    // 8 morph / 9 animation / 10 static-text / 15 level / 16 custom-control.
    // Drives the AptCIH::IsXxxInst predicates.
    int GetTypeTag() const { return mnType; }

    // The reference's AptCharacterInst type predicates (AptCharacterInst.h:74..): GetCharacterType() compared with the type.
    // AptCIH::GetBoundingRect (ARTIST 0x82AE2B30) calls them through the instance pointer it holds.
    bool IsSpriteInst() const
    {
        return GetTypeTag() == 5 || GetTypeTag() == 16;
    }
    bool IsSpriteInstBase() const
    {
        return GetTypeTag() == 5 || GetTypeTag() == 9;
    }
    bool IsDynamicTextInst() const
    {
        return GetTypeTag() == 2;
    }
    bool IsMorphInst() const
    {
        return GetTypeTag() == 8;
    }
    bool IsLevelInst() const
    {
        return GetTypeTag() == 15;
    }

    APT_EXPORT void                 SetCharacter(AptCharacter* pCharacter); // @0x82AE1D18

    // DestroyGCPointers @0x82AF5490 -- mark the owned render item deleted and
    // tear down the per-instance property hash (the GC drop path).
    APT_EXPORT void DestroyGCPointers();

    // (The retire sites call the virtual destructor, `delete pInst`: ARTIST dispatches vtable slot 0 at
    //  ClearCIH 0x82AF6640 and SetCharacterInst; the leaves' own deleting destructors free the block.)

    // The writable character / position matrix (through the tick-writable render item).
    APT_EXPORT AptCharacter* GetCharacterWritable();                // @0x82AE1CC0
    APT_EXPORT AptMatrix*    GetPositionMatrixWritable();           // @0x82AE6650
    APT_EXPORT AptCXForm*    GetColorMatrixWritable();              // @0x82AE6678

    // MoveRenderDataFrom @0x82AF4630 -- transfer pSource's render data (visual
    // state via the render item + the clip depth) and steal its property hash.
    void MoveRenderDataFrom(AptCharacterInst* pSource);

    // CopyRenderDataFrom -- the reference's AptCharacterInst::CopyRenderDataFrom (AptCharacterInst.h:62, .cpp:349): the render
    // item takes pModel's visual state. ARTIST keeps no copy of its own (ReplaceZombieChild 0x82AFE098 expands it).
    void CopyRenderDataFrom(const AptCharacterInst* pModel);

    // SetHasMask @0x82AE1D50 / SetIsMask @0x82AECDC0 -- delegate to the writable
    // render item's mask flags (a3 is the mask item / mask matrix respectively).
    APT_EXPORT void SetHasMask(bool bHasMask, AptRenderItem* pMask)
    {
        GetRenderItemWritable()->SetHasMask(bHasMask, pMask);
    }
    APT_EXPORT void SetIsMask(bool bIsMask, const AptMatrix* pMaskMatrix)
    {
        GetRenderItemWritable()->SetIsMask(bIsMask, pMaskMatrix);
    }

    // ---- const reads (straight through the render item) -------------------
    APT_EXPORT const AptCharacter* GetCharacterConst() const;       // @0x7E8784
    APT_EXPORT int32_t GetDepth() const { return mpRenderItem->GetDepth(); }
    APT_EXPORT int32_t GetClipDepth() const { return mpRenderItem->GetClipDepth(); }
    APT_EXPORT bool     GetIsVisible() const;                       // @0x7E83C4
    APT_EXPORT bool     GetIsMask() const;                          // @0x7E8790
    APT_EXPORT bool     GetHasMask() const;                         // @0x7EABA0
    APT_EXPORT const AptMatrix* GetPositionMatrixConst() const;     // @0x7E7360
    APT_EXPORT const AptCXForm* GetColorMatrixConst() const;        // @0x7E7368

    // ---- writes (through the writable render item) ------------------------
    APT_EXPORT void SetDepth(int nDepth);                           // @0x7F071C
    APT_EXPORT void SetClipDepth(int nClipDepth);                   // @0x7F074C
    APT_EXPORT void SetIsVisible(bool bVisible);                    // @0x7ED7F4
};
