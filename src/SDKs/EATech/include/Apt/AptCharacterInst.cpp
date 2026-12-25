// ===========================================================================
// EATech Apt -- AptCharacterInst.   DECOMPILED from the PS3 EXTERNAL ELF.
//   ctor 0x81431C / dtor 0x7F8414 / CreateCharacterInst 0x817D40 /
//   GetRenderItem 0x7DF008 / GetRenderItemWritable 0x7EC910 / SetRenderItem
//   0x7E20E8 / SetCharacter 0x80F324 / the const reads 0x7E87xx/0x7E73xx /
//   the writes 0x7F071C/0x7F074C/0x7ED7F4.
//
// The const accessors read straight through mpRenderItem; the writes take the
// tick-writable render item from the render-tree manager first (which
// double-buffers per tick) and swap it in.
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE1D50 and 0x82AECDC0.

#include "SDKs/EATech/include/Apt/AptCharacterInst.h"
#include "SDKs/EATech/include/Apt/AptRenderItem.h"
#include "SDKs/EATech/include/Apt/AptCharacter.h"
#include "SDKs/EATech/include/Apt/AptNativeHash.h"
#include "SDKs/EATech/include/Apt/AptCIH.h"            // SetMaskedItem/ItemMoved take the scene node
#include "SDKs/EATech/include/Apt/AptRenderTreeManager.h"  // AptCurrentRenderTreeManager + Update_*
#include "SDKs/EATech/include/Apt/AptTarget.h"        // gpAptTarget (off_8324E574 -- the ctor's create-item guard)
#include "SDKs/EATech/include/Apt/AptDefine.h"        // gpNonGCPoolManager
#include "SDKs/EATech/Apt/DogmaAllocator.h"
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"   // the sprite/movie-clip subtype (type 5)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInst.h"         // the sprite leaf (type 5)
#include "SDKs/EATech/include/Apt/AptCharacterTextInst.h"          // the dynamic-text subtype (type 2)
#include "SDKs/EATech/include/Apt/AptCharacterStaticTextInst.h"     // the static-text leaf (type 10)
#include "SDKs/EATech/include/Apt/AptCharacterShapeInst.h"          // the shape leaf (type 1)
#include "SDKs/EATech/include/Apt/AptCharacterMorphInst.h"          // the morph subtype (type 8)
#include "SDKs/EATech/include/Apt/AptCharacterLevelInst.h"          // the level leaf (no character)
#include "SDKs/EATech/include/Apt/AptPseudoCIH.h"                 // gpAptPseudoDataPool (off_8324D808, the ctor's pool)

#include <new>   // placement new (factory)

// ctor @0x82AF7E70 (X360 ARTIST; PS3 @0x81431C)
//   *this = off_82145F80;                              // vtable (the compiler's vptr store)
//   mpProperties = 0;                                  // a1[3] (this+0xC)
//   Item = 0;
//   if ( off_8324E574 )                                // if (gpAptTarget)  -- the create-item guard
//       Item = AptRenderItem::Manager_CreateItem(pCharacter, dword_8324E520);
//   mpRenderItem = Item;                               // a1[1] (this+0x4)
//   mTypeFlags = (mTypeFlags & ~0x3F) | (pCharacter ? pCharacter->mnType : 15);   // x64: tag in the LOW 6 bits
//   if ( Item ) Item->AddReference();                  // atomic ++Item[9] (render item ref count)
//
// FAITHFUL create-item dispatch (was an invented AptRTM_CreateItem null-manager fallback): the
// X360 ctor guards on gpAptTarget (off_8324E574 -- the current AS animation target) and calls the
// AptRenderItem::Manager_CreateItem FACTORY DIRECTLY. That factory needs no render-tree manager (it
// just DOGMA-pool-allocates the typed render item off the character), so there is no manager routing
// here at all; the render item is created iff an Apt target is active. gpAptTarget is live once the
// GUI Apt host runs AptCreateTargetInstance/AptChangeTargetInstance (BrnGuiAptRuntime), so every
// AptCharacterInst gets a real, type-correct render item carrying mpCharacter.
AptCharacterInst::AptCharacterInst(AptCharacter* pCharacter)
{
    mpProperties = 0;

    AptRenderItem* pItem = 0;
    if (gpAptTarget)   // off_8324E574 -- create the render item only when an Apt target is active
        pItem = AptRenderItem::Manager_CreateItem(pCharacter, gnCurrUpdateTick);
    mpRenderItem = pItem;

    // LOW 6 bits of mTypeFlags = the character's type tag (15 when none).
    // x64 ctor 0x140825A00: `and dword ptr [rbx+10h],0FFFFFFC0h / or [rbx+10h],ecx`.
    mnType = pCharacter ? pCharacter->mnType : 15;

    if (pItem)
        pItem->AddReference();
}

// dtor @0x7F8414
AptCharacterInst::~AptCharacterInst()
{
    if (mpProperties)
    {
        delete mpProperties;
        mpProperties = 0;
    }
    // The reference's APT_RI_DEC(mpRenderItem, ...) inside `if (mpRenderItem != NULL)`, then the
    // unconditional `mpRenderItem = NULL;` (AptCharacterInst.cpp:230-232; ARTIST 0x82AF4614 stores it again
    // after the ReleaseReference call at 0x82AF4610).
    if (mpRenderItem)
    {
        AptRenderItem* pItem = mpRenderItem;
        mpRenderItem = 0;
        pItem->ReleaseReference();
    }
    mpRenderItem = 0;
}

// CreateCharacterInst @0x82AFFF70 (X360; PS3 @0x817D40) -- factory (the reference's AptCharacterInst.cpp:117,
// in ARTIST's older form): a null character builds the level instance; otherwise the character type picks
// the leaf class, each built by its own pool operator new (Allocate(size), a null result skips the
// constructor and returns 0 -- ARTIST 0x82AFFFA8 / 0x82AFFFEC / ... all branch to the shared `li r3,0`).
//   type 5  AptCharacterSpriteInst      Allocate(0x24)  vtable 0x82145FE0
//   type 4  button: built elsewhere, returns 0 (the reference's APT_USE_BUTTONS-off arm)
//   type 2  AptCharacterTextInst        Allocate(0x20)  vtable 0x82145F84
//   type 10 AptCharacterStaticTextInst  Allocate(0x10)  vtable 0x82145FC8
//   type 1  AptCharacterShapeInst       Allocate(0x10)  vtable 0x82145FC4
//   type 8  AptCharacterMorphInst       Allocate(0x14)  vtable 0x82145FCC
//   null    AptCharacterLevelInst       Allocate(0x10)  vtable 0x82145FD0
//   other   0 (no fallback instance)
// Each leaf's constructor runs the out-of-line AptCharacterInst constructor (0x82AF7E70) and stamps its own
// vtable, as the compiler emits them; the sprite leaf chains AptCharacterSpriteInstBase's (0x82AFF820).
AptCharacterInst* AptCharacterInst::CreateCharacterInst(AptCharacter* pCharacter)
{
    AptCharacterInst* pInst = NULL;

    if (pCharacter == NULL)
    {
        pInst = new AptCharacterLevelInst(NULL);
        return pInst;
    }
    // ARTIST tests the type as a chain in this order (5, 4, 2, 10, 1, 8: 0x82AFFFD0, 0x82B00008, 0x82B00010, 0x82B00048,
    // 0x82B00080, 0x82B000B8), not the numerically sorted compare a switch compiles to.
    const int32_t nType = pCharacter->mnType;
    if (nType == 5)
    {
        pInst = new AptCharacterSpriteInst(pCharacter);
    }
    else if (nType == 4)
    {
        // button: built elsewhere (buttons are not compiled in)
    }
    else if (nType == 2)
    {
        pInst = new AptCharacterTextInst(pCharacter);
    }
    else if (nType == 10)
    {
        pInst = new AptCharacterStaticTextInst(pCharacter);
    }
    else if (nType == 1)
    {
        pInst = new AptCharacterShapeInst(pCharacter);
    }
    else if (nType == 8)
    {
        pInst = new AptCharacterMorphInst(pCharacter);
    }
    return pInst;
}

// ---- render item ----------------------------------------------------------
AptRenderItem* AptCharacterInst::GetRenderItem() const { return mpRenderItem; }

AptRenderItem* AptCharacterInst::GetRenderItemWritable()
{
    AptRenderItem* pWritable = mpRenderItem;
    if (!pWritable->IsWritableForThisTick(gnCurrUpdateTick))
        pWritable = pWritable->Manager_CreateNewRevision(gnCurrUpdateTick);
    if (pWritable != mpRenderItem)
    {
        pWritable->AddReference();
        AptRenderItem* pOld = mpRenderItem;
        mpRenderItem = 0;
        pOld->ReleaseReference();
        mpRenderItem = pWritable;
    }
    return pWritable;
}

void AptCharacterInst::SetRenderItem(AptRenderItem* pItem)
{
    if (pItem != mpRenderItem)
    {
        pItem->AddReference();
        AptRenderItem* pOld = mpRenderItem;
        mpRenderItem = 0;
        pOld->ReleaseReference();
        mpRenderItem = pItem;
    }
}

void AptCharacterInst::SetCharacter(AptCharacter* pCharacter)
{
    GetRenderItemWritable()->SetCharacter(pCharacter);
}

// ---- const reads (through the render item) --------------------------------
// The console reads straight through mpRenderItem with no null test (GetCharacterConst
// 0x82AD57B0, GetIsVisible 0x82AD5800, GetHasMask 0x82AD57D0, GetPositionMatrixConst
// 0x82ADC2B0); the null-safe defaults were a PC-host adaptation.
const AptCharacter* AptCharacterInst::GetCharacterConst() const { return mpRenderItem->GetCharacterConst(); }
bool AptCharacterInst::GetIsVisible() const     { return mpRenderItem->GetIsVisible(); }
bool AptCharacterInst::GetIsMask() const        { return mpRenderItem->GetIsMask(); }
bool AptCharacterInst::GetHasMask() const       { return mpRenderItem->GetHasMask(); }
const AptMatrix* AptCharacterInst::GetPositionMatrixConst() const { return mpRenderItem->GetPositionMatrixConst(); }
const AptCXForm* AptCharacterInst::GetColorMatrixConst() const    { return mpRenderItem->GetColorMatrixConst(); }

// ---- writes (through the writable render item) ----------------------------
void AptCharacterInst::SetDepth(int nDepth)
{
    GetRenderItemWritable()->SetDepth(nDepth);
}
void AptCharacterInst::SetClipDepth(int nClipDepth)
{
    GetRenderItemWritable()->SetClipDepth(nClipDepth);
}
void AptCharacterInst::SetIsVisible(bool bVisible)
{
    GetRenderItemWritable()->SetIsVisible(bVisible);
}

// ===========================================================================
//  X360 ARTIST.XEX decompilations (faithful; named members + [c:0xNN] offsets).
// ===========================================================================


// The X360 render-tree helpers read the live manager through gpCurrentTargetSim's
// field [11] (console +0x2C) and the current update tick through dword_8324E520.
// Both are abstracted by AptCurrentRenderTreeManager()/gnCurrUpdateTick so the
// x64 layout stays correct (see AptCharacterInst.h).

// ---------------------------------------------------------------------------
// CloneItem @0x82AE1C98
//   return AptRenderTreeManager::Update_CloneItem(gpCurrentTargetSim[11], a1, a2,
//                                                 dword_8324E520);
// Tail-call into the manager's clone entry point; passes the scene node, the
// source argument (r4->r5), and the current update tick. AptCloneManagedItem routes
// to the real AptRenderTreeManager::Update_CloneItem @0x82AE0B38 (AptRenderTreeManager.cpp).
// ---------------------------------------------------------------------------
void AptCharacterInst::CloneItem(const AptCIH* pSrc, AptCIH* pDst)
{
    // The reference's body (AptCharacterInst.inl:409); ARTIST tail-calls the manager at 0x82AE1CB8.
    GetTargetSim()->GetRenderManager()->Update_CloneItem(pSrc, pDst, gnCurrUpdateTick);
}

// ---------------------------------------------------------------------------
// DestroyGCPointers @0x82AF5490
//   if ( mpRenderItem )                                              // [c:0x04]
//       GetRenderItemWritable()->Manager_SetDeletionMark(1);
//   if ( mpProperties )                                             // [c:0x0C]
//   {
//       mpProperties->DestroyGCPointers();
//       if ( mpProperties )
//           AptNativeHash::`scalar deleting destructor'(mpProperties, 1);
//       mpProperties = 0;
//   }
// The render item is marked for deletion (it is reference-counted; the manager
// frees it), then the per-instance property hash is torn down and freed back to
// the pool. The X360 scalar-deleting-destructor == ~AptNativeHash + sized
// Deallocate(this, sizeof(AptNativeHash)) from the non-GC pool.
// ---------------------------------------------------------------------------
void AptCharacterInst::DestroyGCPointers()
{
    if (mpRenderItem)
        GetRenderItemWritable()->Manager_SetDeletionMark(true);

    if (mpProperties)
    {
        mpProperties->DestroyGCPointers();
        if (mpProperties)
        {
            delete mpProperties;
        }
        mpProperties = 0;
    }
}

// ---------------------------------------------------------------------------
// GetCharacterWritable @0x82AE1CC0
//   return *(GetRenderItemWritable() + 4);     // render item [1] == mpCharacter
// ---------------------------------------------------------------------------
AptCharacter* AptCharacterInst::GetCharacterWritable()
{
    return GetRenderItemWritable()->mpCharacter;   // [c:0x04 of the render item]
}

// ---------------------------------------------------------------------------
// GetPositionMatrixWritable @0x82AE6650
//   return AptRenderItem::GetPositionMatrixWritable(GetRenderItemWritable());
// ---------------------------------------------------------------------------
AptMatrix* AptCharacterInst::GetPositionMatrixWritable()
{
    return GetRenderItemWritable()->GetPositionMatrixWritable();
}

// ---------------------------------------------------------------------------
// GetColorMatrixWritable @0x82AE6678 -- the same for the colour matrix (0x82AE5290).
// ---------------------------------------------------------------------------
AptCXForm* AptCharacterInst::GetColorMatrixWritable()
{
    return GetRenderItemWritable()->GetColorMatrixWritable();
}

// ---------------------------------------------------------------------------
// ItemFirstChildChanged @0x82AE1C78
//   return AptRenderTreeManager::Update_ItemFirstChildChanged(
//              gpCurrentTargetSim[11], a1, dword_8324E520);
// Tail-call notify the manager that the node's first child changed. (The X360
// passes the tick in r5; the manager facade's Update_ItemFirstChildChanged is
// the no-op single-buffer body.)
// ---------------------------------------------------------------------------
void AptCharacterInst::ItemFirstChildChanged(AptCIH* pNode)
{
    GetTargetSim()->GetRenderManager()->Update_ItemFirstChildChanged(pNode, gnCurrUpdateTick);
}

// ---------------------------------------------------------------------------
// ItemInserted @0x82AECD70
//   v2 = dword_8324E520;                                  // the update tick
//   v3 = gpCurrentTargetSim[11];                          // the manager
//   GetRenderItemWritable(a1->mpCharacterInst)->Manager_SetDeletionMark(0);
//   return AptRenderTreeManager::Update_ItemMoved(v3, a1, v2);
// Static: clears the node's char-inst render-item deletion mark (it is alive
// again), then notifies the manager the item moved/(re)inserted.
//   a1 + 32 (console +0x20) == AptCIH::mpCharacterInst [8].
// ---------------------------------------------------------------------------
void AptCharacterInst::ItemInserted(AptCIH* pNode)
{
    // The reference's body (AptCharacterInst.inl:384): the manager's Update_ItemInserted, which ARTIST expands here.
    GetTargetSim()->GetRenderManager()->Update_ItemInserted(pNode, gnCurrUpdateTick);
}

// ---------------------------------------------------------------------------
// ItemNextSiblingChanged @0x82AE1C30 -- as ItemMoved, for the manager's
// Update_ItemNextSiblingChanged (0x82AE0A70).
// ---------------------------------------------------------------------------
void AptCharacterInst::ItemNextSiblingChanged(AptCIH* pNode)
{
    GetTargetSim()->GetRenderManager()->Update_ItemNextSiblingChanged(pNode, gnCurrUpdateTick);
}

// ---------------------------------------------------------------------------
// ItemMoved @0x82AECD50
//   return AptRenderTreeManager::Update_ItemMoved(gpCurrentTargetSim[11], a1,
//                                                 dword_8324E520);
// ---------------------------------------------------------------------------
void AptCharacterInst::ItemMoved(AptCIH* pNode)
{
    GetTargetSim()->GetRenderManager()->Update_ItemMoved(pNode, gnCurrUpdateTick);
}

// ---------------------------------------------------------------------------
// CopyRenderDataFrom (reference AptCharacterInst.cpp:349): ARTIST has no out-of-line copy; its callers expand
// `GetRenderItemWritable(this)->CopyRenderDataFrom(pModel->mpRenderItem)` (ReplaceZombieChild 0x82AFE0FC..0x82AFE118).
void AptCharacterInst::CopyRenderDataFrom(const AptCharacterInst* pModel)
{
    GetRenderItemWritable()->CopyRenderDataFrom(pModel->GetRenderItem());
}

// ---------------------------------------------------------------------------
// MoveRenderDataFrom @0x82AF4630
//   GetRenderItemWritable(a1)->CopyRenderDataFrom(a2->mpRenderItem);  // vtbl[20]/0x14
//   v5 = a2->mpRenderItem->mDepth;                  // render item [c:0x14]
//   GetRenderItemWritable(a1)->mDepth = v5;
//   if ( a2->mpProperties )                         // [c:0x0C]
//   {
//       if ( a1->mpProperties )
//       {
//           a1->mpProperties->DestroyGCPointers();
//           if ( a1->mpProperties )
//               AptNativeHash::`scalar deleting destructor'(a1->mpProperties, 1);
//       }
//       a1->mpProperties = a2->mpProperties;
//       a2->mpProperties = 0;
//   }
// The X360 `(**(*item + 20))(item, src)` is the render item's vtbl slot at +0x14;
// for the base AptRenderItem that virtual is CopyRenderDataFrom. Then mDepth is
// copied straight across, and the property hash ownership is stolen from pSource
// (tearing down ours first if present).
// ---------------------------------------------------------------------------
void AptCharacterInst::MoveRenderDataFrom(AptCharacterInst* pSource)
{
    GetRenderItemWritable()->CopyRenderDataFrom(pSource->mpRenderItem);
    const uint16_t nDepth = pSource->mpRenderItem->mDepth;
    GetRenderItemWritable()->mDepth = nDepth;

    if (pSource->mpProperties)                                           // [c:0x0C]
    {
        if (mpProperties)
        {
            mpProperties->DestroyGCPointers();
            if (mpProperties)
            {
                delete mpProperties;
            }
        }
        mpProperties = pSource->mpProperties;
        pSource->mpProperties = 0;
    }
}

// ---------------------------------------------------------------------------
// SetMaskedItem @0x82AE1C50
//   return AptRenderTreeManager::Update_ItemSetMaskState(gpCurrentTargetSim[11],
//              a1, dword_8324E520, a2);
// Tail-call notify the manager of the node's mask state (the X360 marshals the
// node into r4, the tick into r5, the mask flag into r6).
// ---------------------------------------------------------------------------
void AptCharacterInst::SetMaskedItem(AptCIH* pNode, bool bIsMask)
{
    GetTargetSim()->GetRenderManager()->Update_ItemSetMaskState(pNode, gnCurrUpdateTick, bIsMask);
}

// ---------------------------------------------------------------------------
// SetRootItem @0x82AE66A0
//   return AptRenderTreeManager::Update_SetRootItem(gpCurrentTargetSim[11], a1,
//                                                   dword_8324E520);
// ---------------------------------------------------------------------------
void AptCharacterInst::SetRootItem(AptCIH* pNode)
{
    GetTargetSim()->GetRenderManager()->Update_SetRootItem(pNode, gnCurrUpdateTick);
}

// ---------------------------------------------------------------------------
// `vector deleting destructor' @0x82AF7F28 -- compiler-generated thunk
// (~AptCharacterInst, then operator delete when the low bit of the flags arg is
// set). Intentionally NOT hand-written: the C++ compiler emits the deleting
// destructor for AptCharacterInst from the dtor above + the (pool-backed)
// operator delete, exactly as for the sibling instance types.
// ---------------------------------------------------------------------------
