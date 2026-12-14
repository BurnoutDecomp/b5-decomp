// XDK size optimization matches ARTIST at 0x82AFD2B8 and 0x82AFE9F0.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif

#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h" // native embedded movie accessor
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
// ===========================================================================
// EATech Apt -- AptDisplayList: the teardown / removal core of a movie clip's
// child display list.   Reconstructed from the X360 ARTIST.XEX pseudocode/asm
// (the authoritative spine; no LegacySrc / DecFIGS body exists for this class):
//     AptDisplayList::AptDisplayList     @ 0x82AE4850  (pool-allocate the head node)
//     AptDisplayList::~AptDisplayList    @ 0x82AFE9F0  (clear + free the head node)
//     AptDisplayList::PreDestroy         @ 0x82AFD2B8  (clear + free + null the head)
//     AptDisplayList::clear              @ 0x82AFD1F8  (release every listed node)
//     AptDisplayList::removeObject       @ 0x82AFD0B0  (drop one node)
//     AptDisplayList::removeClonedObject @ 0x82AFD198  (drop a clone by depth)
//
// AptDisplayList owns a pool-allocated AptDisplayListState. Its mpFirst field
// points to the first live AptCIH, and each AptCIH owns the list links.
// ARTIST constructs the state in the shared DOGMA pool and passes it directly
// to the list mutation methods. The owning list checks for allocation failure
// before clearing or deleting its state.
//
// The heavy behavioural surface (tick/GeneralisedProcess/GetBoundingRect/
// placeObject/instantiateCharacter/mergeState/AddToDisplayList/
// ReplaceDisplyListItem/placeObjectNCXForm/_addToSetCaches) is BLOCKED on
// un-homed AptCharacter frame/clip-event layout, module-static dispatch arrays,
// and several unnamed local subs -- see the note at the foot of AptDisplayList.h.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptDisplayList.h"
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"   // delegated list ops
#include "SDKs/EATech/include/Apt/AptCIH.h"                // the listed nodes + AddRef/Release/ClearCIH
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"      // GetCharacterInst()->GetDepth() (removeClonedObject)
#include "SDKs/EATech/include/Apt/AptRenderItem.h"           // GetClipDepth (the per-node bounds gate)
#include "SDKs/EATech/include/Apt/AptStd/AptRect.h"          // AptRect accumulator
#include "SDKs/EATech/include/Apt/AptNativeHash.h"         // the parent's property hash (Lookup/Unset)
#include "SDKs/EATech/include/Apt/AptString/EAString.h"    // the instance-name key
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"     // setGCRoot
#include "SDKs/EATech/Apt/DogmaAllocator.h"                 // DOGMA_PoolManager::Allocate/Deallocate
#include "SDKs/EATech/include/Apt/AptPseudoCIH.h"           // gpAptPseudoDataPool (off_8324D808)
#include "SDKs/EATech/include/Apt/AptPseudoDisplayList.h"   // mergeState's source list (GetFirstItem / GetParentSprite)
#include "SDKs/EATech/include/Apt/AptCharacter.h"            // mpFixupLink / mnType / mpAnimationFile (placed char binding)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h" // mnClipActionFlags / mpClipEventHandlers (_addToSetCaches)
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"   // ExecuteInitActions
#include "SDKs/EATech/include/Apt/AptFile.h"                 // loaded movie records
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"      // GetNewInsts / GetNewInstSize / DecNewInstSize / mInputSet
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"     // callFunction / the GC-root stacks (class binding)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"    // Push/PopStaticData (the register window)
#include "SDKs/EATech/include/Apt/AptPrototype.h"             // AptPrototype (the node prototype)
#include "SDKs/EATech/include/Apt/AptObject.h"                // AptValueWithHash (the live _global type)
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"            // AptFilePtr (the placed char's animation-file bind)
#include "SDKs/EATech/include/Apt/AptTarget.h"               // gpAptTarget->GetAnimationTarget()
#include "SDKs/EATech/include/Apt/AptListenerSlotList.h"     // the clip-event set-cache add (_addToSetCaches)
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"        // AptCXForm / AptUint32CXForm (ReplaceDisplyListItem merge)
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"        // AptMatrix (ReplaceDisplyListItem position merge)
#include "SDKs/EATech/include/Apt/AptCharacterDynamicText.h" // authored text defaults (instantiateCharacter)
#include "SDKs/EATech/include/Apt/AptRenderItemDynamicText.h"// dyn-text render-item seed (instantiateCharacter)
#include "SDKs/EATech/include/Apt/AptCharacterTextInst.h"    // SetText (instantiateCharacter)
#include "SDKs/EATech/include/Apt/AptCharacterMorphInst.h"   // morph blend slot (placeObject)

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"    // gAptActionInterpreter.setVariable (AptCloneClassMembers / AssociateInstToClass)
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h" // gpValuesToRelease / AptValueVector (clear's deferred-release test)

// The process-wide AS VM (console dword_8324E760, AptGlobals.cpp): clear tests its operand stack size.
extern AptActionInterpreter gAptActionInterpreter;

#include <new>      // placement new (AptCIH::operator new + ctor for AptCreateInstAtDepth)


// ---------------------------------------------------------------------------
// The per-node tick / generalised-process hooks the display-list walks
// (AptCIH::tick @0x82B0BED8 / AptCIH::GeneralisedProcess @0x82AE0228) are
// called directly as members (AptCIH.h is included below); the old free-
// function shims are retired. Each returns the OR-accumulated "did work" flag
// the X360 bodies return in r3.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// ctor @0x82AE4850
//   v2 = Allocate(off_8324D808, 4);  if (v2) { *v2 = 0; v3 = v2; } else v3 = 0;
//   *a1 = v3;
// Pool-allocate a single zeroed head node (its lone AptCIH* head nulled) and store
// it; mpHead stays null on allocation failure -- the X360 guards the store.
// ---------------------------------------------------------------------------
AptDisplayList::AptDisplayList()
{
    mpHead = new AptDisplayListState();
}

// ---------------------------------------------------------------------------
// ~AptDisplayList @0x82AFE9F0
//   clear(0);  if (mpHead) Deallocate(off_8324D808, mpHead, 4);
// Release every listed node (NOT dropping their GC roots), then return the head
// node to the pool.
// ---------------------------------------------------------------------------
AptDisplayList::~AptDisplayList()
{
    clear(false);
    if (mpHead)
        delete mpHead;
}

// ---------------------------------------------------------------------------
// PreDestroy @0x82AFD2B8
//   if (mpHead) { clear(0); if (mpHead) Deallocate(off_8324D808, mpHead, 4);
//                 mpHead = 0; }
// The GC pre-destroy hook: tear down the list + free the head node and null it
// (so the later ~AptDisplayList is a no-op). Only acts when a head node exists.
// ---------------------------------------------------------------------------
void AptDisplayList::PreDestroy()
{
    if (!mpHead)
        return;

    clear(false);
    if (mpHead)
        delete mpHead;
    mpHead = 0;
}

// ---------------------------------------------------------------------------
// clear @0x82AFD1F8
//   if (mpHead && mpHead->mpFirst) {
//     for (node = mpHead->mpFirst; node; node = next) {
//       next = node->mpDisplayListNext;
//       node->AddRef();                 // (**node)(node)   vtbl[0]
//       removeObject(node);
//       if (bClearGCRoots) { node->setGCRoot(0); node->ClearCIH(true); }
//       if (values to release && operand stack empty) ReleaseValues(); // off_8324E51C drain
//       node->Release();                // (*(*node+4))(node) vtbl[1]
//     }
//   }
// Walk the listed AptCIH entries, releasing each. Each node is pinned (AddRef)
// across its removeObject so its destruction is deferred to the matching Release,
// after the GC deferred-release vector is drained. When bClearGCRoots, the node's
// GC-root count is zeroed and its character state is torn down (ClearCIH) first.
// ---------------------------------------------------------------------------
void AptDisplayList::clear(bool bClean)
{
    // The reference's text (AptDisplayList.cpp:2495): one head test, then the walk from GetFirstItem() (ARTIST
    // 0x82AFD208..0x82AFD21C tests the head and the first item once each).
    if (!mpHead)
        return;

    AptCIH* pCur = mpHead->GetFirstItem();
    AptCIH* pNext;

    while (pCur)
    {
        pNext = pCur->GetDisplayListNext();   // node->mpDisplayListNext (node[6])

        pCur->AddRef();          // keep pCur alive until it is cleaned up
        removeObject(pCur);

        if (bClean)
        {
            pCur->setGCRoot(0);
            pCur->ClearCIH(true);
        }

        // The reference's inline test (AptDisplayList.cpp:2517), ARTIST 0x82AFD26C..0x82AFD288: the deferred-release
        // vector's live count (off_8324E51C +4) and the interpreter's operand stack size (dword_8324E760) tested
        // before the call.
        if ((gpValuesToRelease->GetNumValues() != 0) && (gAptActionInterpreter.mOperandStack.mnTop == 0))
        {
            gpValuesToRelease->ReleaseValues();
        }

        pCur->Release();         // drop the pin (destroys the node at refcount 0)
        pCur = pNext;
    }
}

// ---------------------------------------------------------------------------
// removeObject @0x82AFD0B0
//   if (pItem && pItem->getIsDefined()) {   // a real placed node (x64: value bitfield bit 4)
//     parent = pItem->mpDisplayListParent;                // pItem[7]
//     if (parent) {
//       hash = parent->GetNativeHashVirtual();            // (*(*parent+8))(parent) vtbl[2]
//       if (!pItem->mInstanceName.IsEmpty() && hash &&
//           hash->Lookup(pItem->mInstanceName) == pItem)  // it is the named entry
//         hash->Unset(pItem->mInstanceName);
//     }
//     AsState()->AddToDelayReleaseList(pItem, true);
//   }
// Drop a placed node: if it is registered under its (non-empty) instance name in
// its parent's property hash, remove that mapping, then hand the node to the list
// state's delayed-release list. The "is placed" test is bit 27 of the node's
// AptValue bitfield word (pItem[1]); the parent property hash is reached through
// the parent CIH's GetNativeHashVirtual virtual (vtbl slot 2).
// ---------------------------------------------------------------------------
void AptDisplayList::removeObject(AptCIH* pItem)
{
    if (!pItem)
        return;

    // console @0x82AFD0B0: `if (a2 && ((*(a2 + 4) >> 27) & 1) != 0)`. X360 LSB bit 27
    // of the AptValue packed word IS mbIsDefined (the same bit setIsDefined writes and
    // getIsDefined @0x1400C1520 reads with `shr 4` on x64) -- NOT a meValueType bit.
    // CORRECTED 2026-08-29 (X360 bit-position survivor, the systemic Apt reversal
    // family): on x64 mbIsDefined is bit 4, and bit 27 lands inside meValueType
    // (bits 25..31), so `>>27` read `(type >> 2) & 1` -- which is 1 for EVERY
    // CIH (12) and CIHNone (37) regardless of defined-ness, so undefined placeholder
    // nodes were treated as real placed nodes here.
    if (!pItem->getIsDefined())
        return;

    // The reference's body (AptDisplayList.cpp removeObject): the name is read through the item's accessor at each use
    // (0x82AFD0F8: the name's data word loaded from the item, its address formed after the hash call).
    AptValue* pParent = pItem->GetDisplayListParent();   // pItem->mpDisplayListParent (pItem[7])
    if (pParent)
    {
        AptNativeHash* pHash = pParent->GetNativeHashVirtual();   // parent vtbl[2]
        if (pItem->GetInstanceName().IsEmpty() == false)
        {
            // added extra comparison to check if pHash is valid or not in 0.15.05
            if (pHash && pHash->Lookup(pItem->GetInstanceName()) == pItem)
            {
                pHash->Unset(pItem->GetInstanceName());
            }
        }
    }

    AsState()->AddToDelayReleaseList(pItem, true);
}

// ---------------------------------------------------------------------------
// removeObject(int) @0x82AFD150
//   findInst(nRemovalDepth, 0, &pPrev, &pMatch) on this list's state; removeObject(pMatch).
// The reference's AptDisplayList::removeObject(int nRemovalDepth) (AptDisplayList.cpp:1895):
// ARTIST's 72 B body (0x82AFD150) is its findInst + removeObject. pPrev stays uninitialised,
// only the match slot is read (0x82AFD17C).
// ---------------------------------------------------------------------------
void AptDisplayList::removeObject(int nRemovalDepth)
{
    AptCIH* pPrev;
    AptCIH* pMatch;
    AsState()->findInst(nRemovalDepth, 0, &pPrev, &pMatch);
    removeObject(pMatch);
}

// ---------------------------------------------------------------------------
// removeClonedObject @0x82AFD198
//   depth = pSource->mpCharacterInst->mpRenderItem->mDepth;   // *(*(pSource+32)+4) +0x14
//   findInst(depth, 0, &scratch, &pMatch);                    // on this list's state
//   removeObject(pMatch);
// Locate the node currently at the depth of pSource (the clone's source) in this
// list and remove it. The depth is read through the source's character instance's
// render item (the named GetDepth() chain); the search reuses the state's findInst.
// ---------------------------------------------------------------------------
void AptDisplayList::removeClonedObject(AptCIH* pSource)
{
    const int nDepth = pSource->GetCharacterInst()->GetDepth();   // pSource[8]->mpRenderItem->mDepth

    AptCIH* pPrev;        // not initialised: ARTIST stores only pMatch's 0 (0x82AFD1C8)
    AptCIH* pMatch = 0;
    AsState()->findInst(nDepth, 0, &pPrev, &pMatch);
    removeObject(pMatch);
}

// ---------------------------------------------------------------------------
// GetBoundingRect @0x82AD9B38 -- accumulate the world-space bounds of the placed
// nodes in this list. Walk the listed AptCIHs (mpHead->mpFirst, then each one's
// next-sibling link); for every node that is defined, owns a non-"level" character
// instance, and is not acting as a clip mask (its render item's clip depth still
// has its high bit set == the default unclipped sentinel), recurse into the node's
// AptCIH::GetBoundingRect to expand pAccumulator.
// ---------------------------------------------------------------------------
void AptDisplayList::GetBoundingRect(AptRenderingContext* pContext, const AptMatrix* pTransform, AptRect* pAccumulator) const
{
    for (AptCIH* pNode = mpHead ? mpHead->mpFirst : 0; pNode; pNode = pNode->GetDisplayListNext())
    {
        // SETTLED 2026-08-29 -- which field does the console test here?
        //   Claim A (an earlier banner): "the asm reads bit 27, NOT mbIsDefined (bit 4)"
        //     -- i.e. bit 27 is a meValueType bit and getIsDefined() selects a different
        //     node set.
        //   Claim B (the verified fix wave): the console tests mbIsDefined; on x64 that
        //     field is bit 4, so a raw `>>27` reads meValueType bit 2 (set for CIH(12)
        //     and CIHNone(37) alike, regardless of defined-ness).
        //   DECIDING EVIDENCE -- Claim B. GetBoundingRect @0x82AD9B38+0x28 is
        //     `lwz r11,4(r31); extrwi. r11,r11,1,4`. extrwi's start index is MSB-numbered.
        //     Big-endian MSVC packs AptValue::mValueBitfield MSB-first in declaration
        //     order: MSB 0 mbIsAllocated, 1 mbHasRegisterReferenceMark,
        //     2 mbIsInDeferredVector, 3 mbDestroyedGC, 4 mbIsDefined. So MSB bit 4 --
        //     LSB bit 27 -- IS mbIsDefined, and there is no meValueType bit there at all
        //     (meValueType is the LAST field, MSB 25..31). Independently pinned by
        //     setRefCount @0x82AD7E90's `insrwi r10,r4,12,6`: the 12-bit refcount starts
        //     at MSB 6, i.e. exactly after the six leading flag bits -- the same packing.
        //     Claim A conflated the X360 MSB index with the x64 LSB index of one field.
        //   Therefore: the named field is mbIsDefined, and on x64 it must be read through
        //   getIsDefined() (@0x1400C1520 `shr 4`). A raw `>>27` on the x64 word is wrong
        //   for EVERY field -- nothing the console tests at X360 bit 27 lives at x64 bit 27.
        if (!pNode->getIsDefined())
            continue;
        AptCharacterInst* pCharInst = pNode->GetCharacterInst();
        if (pCharInst != 0 && pCharInst->GetTypeTag() != 15 &&
            static_cast<uint16_t>(pCharInst->GetRenderItem()->GetClipDepth()) >= 0x8000u)
        {
            pNode->GetBoundingRect(pContext, pTransform, pAccumulator);
        }
    }
}

// ---------------------------------------------------------------------------
// tick @0x82AD9BB8 -- advance every eligible placed node in this list one frame
// (the per-frame movie-clip update walk). For each listed AptCIH:
//   * gate: when bUseDepthLayerMask, only nodes whose render-item depth layer is
//     set in nDepthLayerMask ((1 << GetDepth()) & nDepthLayerMask); otherwise
//     skip nodes whose CIHState == 3 (mFlagsA ARTIST bits 1-2 both set: a fully
//     removed / dead node);
//   * type gate: only sprite (5) / animation (9) / button (4) character instances
//     actually tick (those are the only AS-driven container/interactive types);
//   * accumulate each node's AptCIH::tick result into the OR'd return ("did any
//     node do work this frame").
// Walks the next-sibling display-list links (mpDisplayListNext). Returns the OR
// of every ticked node's result.
// ---------------------------------------------------------------------------
int AptDisplayList::tick(int nDepthLayerMask, uint8_t bUseDepthLayerMask)
{
    int nResult = 0;

    for (AptCIH* pNode = mpHead ? mpHead->mpFirst : 0; pNode; pNode = pNode->GetDisplayListNext())
    {
        if (bUseDepthLayerMask)
        {
            // (1 << charInst->renderItem->GetDepth()) & nDepthLayerMask -- the node's
            // depth used as a render-layer bit index; off this frame's mask -> skip.
            if (((1 << pNode->GetCharacterInst()->GetRenderItem()->GetDepth()) & nDepthLayerMask) == 0)
                continue;
        }
        // (ARTIST mFlagsA bits 1-2) == CIHState 3 == a dead/removed node -> skip.
        else if ((pNode->mFlagsA & 0x60000000u) == 0x60000000u)
        {
            continue;
        }

        AptCharacterInst* pCharInst = pNode->GetCharacterInst();
        const uint32_t nTypeTag = pCharInst->GetTypeTag();
        bool bTick = (nTypeTag == 5 || nTypeTag == 9);
        // GetTypeTag() == 4 (button); x64 low-6-bit tag (X360 form 0xFC000000/0x10000000).
        if (bTick || (pCharInst->mnType) == 4)
            nResult |= pNode->tick();   // AptCIH::tick
    }

    return nResult;
}

// ---------------------------------------------------------------------------
// GeneralisedProcess @0x82AE01B0 -- run the "generalised process" pass (the
// deferred AS-action / dirty-state flush) over every eligible placed node. For
// each listed AptCIH: when bUseDepthLayerMask, only process nodes whose render-
// item depth layer is set in nDepthLayerMask ((1 << GetDepth()) & mask); else
// process unconditionally. Accumulates each node's AptCIH::GeneralisedProcess
// result into the OR'd return. Walks the next-sibling links (mpDisplayListNext).
// ---------------------------------------------------------------------------
int AptDisplayList::GeneralisedProcess(int nFlags, int nDepthLayerMask, uint8_t bUseDepthLayerMask)
{
    int nResult = 0;

    for (AptCIH* pNode = mpHead ? mpHead->mpFirst : 0; pNode; pNode = pNode->GetDisplayListNext())
    {
        if (!bUseDepthLayerMask ||
            ((1 << pNode->GetCharacterInst()->GetRenderItem()->GetDepth()) & nDepthLayerMask) != 0)
        {
            nResult |= static_cast<int>(pNode->GeneralisedProcess(
                           reinterpret_cast<AptCIH*>(static_cast<intptr_t>(nFlags)), 0));   // AptCIH::GeneralisedProcess
        }
    }

    return nResult;
}


// ---------------------------------------------------------------------------
// AddToDisplayList @0x82B0B150 -- the reference's AptDisplayList::AddToDisplayList(AptNativeHash *pHash,
// AptPseudoCIHT *pNewControl, AptCIH *pParentCIH) (AptDisplayList.cpp:2615), in ARTIST's older form: the
// control is always the PlaceObject2 record, and the character id is read from it again after
// ExecuteInitActions (0x82B0B190, 0x82B0B194).
// ---------------------------------------------------------------------------
AptCIH* AptDisplayList::AddToDisplayList(AptNativeHash* pHash, AptPseudoCIH_t* pNewControl, AptCIH* pParentCIH)
{
    AptCharacterAnimation* pTmpAnim = AptGetMovieCharacterAnimation(
        pParentCIH->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink);

    pTmpAnim->ExecuteInitActions(pParentCIH, pNewControl->mpSource->GetBody()->mi32CharacterId);

    if (pNewControl->mpSource->GetBody()->mi32CharacterId != -1)
    {
        AptCIH* pSprInst = pParentCIH;
        AptCharacterAnimation* pTmpAnim = AptGetMovieCharacterAnimation(
            pSprInst->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink);
        AptCharacter* pCharacter = static_cast<AptCharacter*>(pNewControl->mpPseudoData->mpData);

        if (pCharacter->mnType != 9 && pCharacter->mpAnimationFile == NULL)
        {
            const int nImpID = pTmpAnim->IsImport(pNewControl->mpSource->GetBody()->mi32CharacterId);
            if (nImpID != -1)
            {
                // mpAnimationFile is an AptSharedPtr<AptFile> in the reference (m_pAnimFile); ARTIST assigns it
                // through AptSharedPtr<AptFile>::operator= (bl 0x82AFD548 at 0x82B0B228, this = &pCharacter+0xC).
                *reinterpret_cast<AptFilePtr*>(&pCharacter->mpAnimationFile) = *reinterpret_cast<AptFilePtr*>(&pTmpAnim->mpImportTable[nImpID].mpFile);
            }
            else
            {
                // The same AptSharedPtr<AptFile> assignment (0x82B0B228), from the parent's own character slot (+0xC, 0x82B0B224).
                *reinterpret_cast<AptFilePtr*>(&pCharacter->mpAnimationFile) = *reinterpret_cast<AptFilePtr*>(&pSprInst->GetCharacterInst()->GetRenderItem()->mpCharacter->mpAnimationFile);
            }
        }
    }

    AptCIH* pTmp = placeObject(pNewControl, pParentCIH);

    if (pTmp->GetInstanceName().IsEmpty() == false)
    {
        pHash->Set(pTmp->GetInstanceName(), static_cast<AptValue*>(pTmp));
    }

    // GetNewInsts() / GetNewInstSize() are the two globals ARTIST reads at 0x82B0B268..0x82B0B274 (8324E548 / 8324E544);
    // the element is stored, referenced through its vtable slot 0 (0x82B0B28C..0x82B0B298), then the count is stepped.
    static_cast<AptCIH**>(AptAnimationTarget::GetNewInsts())[AptAnimationTarget::GetNewInstSize()] = pTmp;
    static_cast<AptCIH**>(AptAnimationTarget::GetNewInsts())[AptAnimationTarget::GetNewInstSize()]->AddRef();
    AptAnimationTarget::DecNewInstSize();
    return pTmp;
}

// ---------------------------------------------------------------------------
// ReplaceDisplyListItem @0x82B0B2B8 -- the reference's AptDisplayList::ReplaceDisplyListItem(AptNativeHash *pHash,
// AptCIH *pOriginalItem, AptPseudoCIHT *pNewItem, AptCIH *pParent) (AptDisplayList.cpp:2697), in ARTIST's older
// form: the original is removed directly (no RemoveFromDisplayList), the matrix is copied under its flag bit only.
// ---------------------------------------------------------------------------
void AptDisplayList::ReplaceDisplyListItem(AptNativeHash* pHash, AptCIH* pOriginalItem, AptPseudoCIH_t* pNewItem, AptCIH* pParent)
{
    if (pNewItem->mpPseudoData->mpData != NULL)
    {
        removeObject(pOriginalItem);

        if (pNewItem->mpSource->GetBody()->mi32CharacterId != -1)
        {
            AptCIH* pSprInst = pParent;
            AptCharacterAnimation* pTmpAnim = AptGetMovieCharacterAnimation(
                pSprInst->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink);
            AptCharacter* pCharacter = static_cast<AptCharacter*>(pNewItem->mpPseudoData->mpData);

            if (pCharacter->mnType != 9 && pCharacter->mpAnimationFile == NULL)
            {
                const int nImpID = pTmpAnim->IsImport(pNewItem->mpSource->GetBody()->mi32CharacterId);
                if (nImpID != -1)
                {
                    // AptSharedPtr<AptFile>::operator= on the slot at +0xC (bl 0x82AFD548 at 0x82B0B388), as in AddToDisplayList.
                    *reinterpret_cast<AptFilePtr*>(&pCharacter->mpAnimationFile) = *reinterpret_cast<AptFilePtr*>(&pTmpAnim->mpImportTable[nImpID].mpFile);
                }
                else
                {
                    // The same assignment from the parent's own character slot (0x82B0B384).
                    *reinterpret_cast<AptFilePtr*>(&pCharacter->mpAnimationFile) = *reinterpret_cast<AptFilePtr*>(&pSprInst->GetCharacterInst()->GetRenderItem()->mpCharacter->mpAnimationFile);
                }
            }
        }

        AddToDisplayList(pHash, pNewItem, pParent);
    }
    else
    {
        // No character: the placement only updates the original node (the reference's else arm, :2743).
        if (!pOriginalItem->GetASChanged())
        {
            if (pNewItem->mpPseudoData->muxFlags & 8u)
            {
                pOriginalItem->GetColorMatrixWritable()->AptUint32CXFormCopy(static_cast<const AptUint32CXForm*>(pNewItem->mpPseudoData->mpColorTransform));
            }
            if (pNewItem->mpPseudoData->muxFlags & 4u)
            {
                pOriginalItem->GetPositionMatrixWritable()->AptMatrixCopy(static_cast<const AptMatrix*>(pNewItem->mpPseudoData->mpMatrix));
            }
        }
    }
}

// ---------------------------------------------------------------------------
// The per-frame clip-event queue + the action-frame id:
//   AptCIH::queueClipEvents -- called directly as a member (AptCIH.h above).
//   gnAptActionFrameId (dword_8324E514) -- the current AS action frame, defined in AptGlobals.cpp.
// ---------------------------------------------------------------------------
// Canonical sig: the X360/PS3 AptCIH::queueClipEvents(int, unsigned int, int) -- the
// frame-id (a3) is UNSIGNED. Reconciled across the three call-site TUs (was int here).
// AptCIH::queueClipEvents is now called directly as a member (AptCIH.h is included above).
extern int gnAptActionFrameId;

// ---------------------------------------------------------------------------
// _addToSetCaches @0x82AF46B8  (STATIC -- r3 = the scene NODE, r4 = bRunLoad)
//
// For a sprite/movie-clip character (type 5) with registered clip-event handlers,
// fold each handler's event mask into the node's clip-action flags. If any handler
// is a load/unload handler, register the node in the director's clip-event set cache
// (idempotently). When bRunLoad, raise the load-in-progress flags, queue the load +
// init clip events for this frame, then drop the transient flags.
// ---------------------------------------------------------------------------
void AptDisplayList::_addToSetCaches(AptCIH* pNode, uint8_t bRunLoad)
{
    AptCharacterInst* const pInst = pNode->GetCharacterInst();

    // Only the Flash sprite / movie-clip character (type 5) carries clip handlers;
    // the button character (type 4) and everything else return early.
    if (pInst->GetRenderItem()->mpCharacter->mnType != 5)
        return;

    AptCharacterSpriteInstBase* const pSprite = static_cast<AptCharacterSpriteInstBase*>(pInst);
    AptClipEventHandlerList* const pHandlers = pSprite->mpClipEventHandlers;
    if (!pHandlers)
        return;

    // Fold each registered handler's event mask into mnClipActionFlags' LOW 24 bits
    // (x64 position; X360 kept the clip copy <<8), and note whether any handler
    // registers a load/unload event.
    bool bHasLoadUnload = false;
    for (int32_t i = 0; i < pHandlers->mnCount; ++i)
    {
        const uint32_t nEventFlags = pHandlers->mpHandlers[i].mnEventFlags;
        if (nEventFlags & 0x201C7u)
        {
            pSprite->mnClipActions |= nEventFlags;
            if (nEventFlags & 0x200C0u)
                bHasLoadUnload = true;
        }
    }

    // A node with load/unload handlers joins the director's clip-event set cache so
    // the per-frame load/unload pass can find it -- added once (idempotent).
    if (bHasLoadUnload)
    {
        AptAnimationInputSet* const pSetCache = GetTargetSim()->GetAnimationTarget()->GetInputSet();
        if (pSetCache->mppSlots != 0 && !pSetCache->has(pNode))
            pSetCache->add(pNode);
    }

    // On the placing frame, queue this node's load + init clip events.
    if (bRunLoad)
    {
        pSprite->mnClipActions |= 0x40200;   // events 0x200|0x40000; x64 low-24 mask (X360 <<8 form 0x4020000)
        pNode->queueClipEvents(512,     gnAptActionFrameId, 1);
        pNode->queueClipEvents(0x40000, gnAptActionFrameId, 1);
        pSprite->mnClipActions &= ~0x40200;
    }
}

// AptCIH::AssociateInstToClass is now a member of AptCIH (declared in AptCIH.h).
// The create / re-insert callees of instantiateCharacter are AptDisplayListState::insert(int, AptCharacter*, AptCIH*)
// (ARTIST 0x82B008B0) and insert(int, AptCIH*) (0x82AEE788), homed in AptDisplayListState.cpp.

// The class-binding tail's collaborators (see AptCIH_AssociateInstToClass below).
extern AptNativeHash* gpAptClassRegistry;             // dword_8324E2D4 (AptObject.cpp)
extern AptValueWithHash* gpAptGlobalFallback;         // off_8324E380 (the live _global)
extern const EAStringC& gAptSpriteClassKey;            // dword_8324E640 "MovieClip"
extern AptActionInterpreter gAptActionInterpreter;    // &dword_8324E760

// ---------------------------------------------------------------------------
// instantiateCharacter @0x82B061D0 -- the reference's AptDisplayList::instantiateCharacter(int nTargetDepth, AptCharacter *pCharacter,
// const AptNativeString *pName, AptCIH *pParent, int bForceNewInstance, int nClipDepth, AptCIH **ppCIH, int *pbNeedNewInst)
// (AptDisplayList.cpp:1081), in ARTIST's older form: void (r3 is not set before the return, 0x82B06658), the 4-argument
// findInst (the previous node into 0x54(r1), the node at the depth into 0x50(r1), 0x82B061EC / 0x82B061F0), no asserts, no
// highwater metrics (the new-instance table is stored to with no capacity test, 0x82B0657C..0x82B06594), no leading / tracking
// on the text, no button goto-state. The eight register arguments and the stack slot 0x104(r1) are ARTIST's prologue.
// ---------------------------------------------------------------------------
void AptDisplayList::instantiateCharacter(int nTargetDepth, AptCharacter* pCharacter,
                                          const EAStringC* pName, AptCIH* pParent,
                                          int bForceNewInstance, int nClipDepth,
                                          AptCIH** ppCIH, int* pbNeedNewInst)
{
    bool bNeedNewInst = false;
    AptCIH* pItemAtDepth;
    AptCIH* pPrev;
    AptCIH* pCurCIH = 0;

    AsState()->findInst(nTargetDepth, pName, &pPrev, &pItemAtDepth);

    if (pItemAtDepth)
    {
        if (bForceNewInstance)
        {
            removeObject(pItemAtDepth);   // ARTIST 0x82B06230 (0x82AFD0B0)
            pItemAtDepth = 0;
            bNeedNewInst = true;
        }
        else if (!pItemAtDepth->getIsDefined())   // the reference's isUndefined(): ARTIST 0x82B06264..0x82B0626C
        {
            if (pName && (*pName == pItemAtDepth->GetInstanceName()))
            {
                pItemAtDepth->setIsDefined(1);
                pCurCIH = pItemAtDepth;
            }
            bNeedNewInst = true;
        }
        else
        {
            pCurCIH = pItemAtDepth;
            bNeedNewInst = false;
        }
    }
    else
    {
        bNeedNewInst = true;
    }

    if (bNeedNewInst)
    {
        if (pCurCIH == 0)
        {
            pCurCIH = AsState()->insert(nTargetDepth, pCharacter, pParent);   // sub_82B008B0
        }
        else
        {
            if (nTargetDepth != pCurCIH->GetDepth())
            {
                AptDisplayListState::remove(pCurCIH);
                AsState()->insert(nTargetDepth, pCurCIH);   // sub_82AEE788
                pCurCIH->Release();   // the reference's APT_DEC: vtable slot 1, ARTIST 0x82B062D8..0x82B062E8
            }

            AptCharacterInst* pNewInst = AptCharacterInst::CreateCharacterInst(pCharacter);
            pCurCIH->SetCharacterInst(pNewInst, true);
        }

        if (pParent->IsSpriteInstBase())
        {
            pCurCIH->SetCreatedOnFrame(pParent->GetSpriteInstBase()->mnGotoFrame);
        }
        else
        {
            pCurCIH->SetCreatedOnFrame(-1);   // in a button
        }

        if (pName != 0)
        {
            pCurCIH->SetInstanceName(*pName);
            if (pName->IsEmpty() == false)
            {
                AptValue* pTmper = pParent->GetCharacterInst()->GetNativeHash()->Lookup(*pName);
                if (pTmper == 0 || !pTmper->isCIH(true))
                {
                    pParent->GetCharacterInst()->GetNativeHash()->Set(*pName, static_cast<AptValue*>(pCurCIH));
                }
            }
        }

        if (pCurCIH->IsSpriteInstBase() || pCurCIH->IsButtonInst())
        {
            // The new-instance table, with no capacity test: count read and stepped, then the table loaded and stored
            // (ARTIST 0x82B0657C..0x82B06594), then the reference's APT_INC (vtable slot 0, 0x82B06598..0x82B065A4).
            static_cast<AptCIH**>(AptAnimationTarget::GetNewInsts())[AptAnimationTarget::DecNewInstSize()] = pCurCIH;
            pCurCIH->AddRef();
        }
        else if (pCurCIH->IsDynamicTextInst())
        {
            // The reference reads the authored text character through pTextInst->GetCharacterConst() at every use (ARTIST
            // reloads 4(inst) / 4(item) before each field read: 0x82B06414, 0x82B06458, 0x82B06494, 0x82B064D4, 0x82B06504).
            AptCharacterTextInst* pTextInst = static_cast<AptCharacterTextInst*>(pCurCIH->GetCharacterInst());

            if (static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mpDefaultText)
                pTextInst->SetTextValue(EAStringC(static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mpDefaultText));
            else
                pTextInst->SetTextValue(EAStringC(""));

            if (static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mpVariableName)
                pTextInst->SetVarValue(EAStringC(static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mpVariableName));
            else
                pTextInst->SetVarValue(EAStringC(""));

            pTextInst->SetAlignment(static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mnAuthoredReserved0);
            pTextInst->SetBoxAlignment(3);

            pTextInst->SetMultiline(static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mnAuthoredReserved3 > 0);
            pTextInst->SetWordWrap(static_cast<const AptCharacterDynamicText*>(pTextInst->GetCharacterConst())->mnAuthoredReserved4 > 0);

            pTextInst->SetText(pParent);
            pTextInst->ClearStateFlags(1u);
            pTextInst->SetStateFlags(6u);
        }
    }

    if (bNeedNewInst == false)
    {
        // Reusing an item: the parent pointer and the character are updated.
        if (pParent != pCurCIH->GetDisplayListParent())
        {
            pParent->AddRef();   // APT_INC
            if (pCurCIH->GetDisplayListParent())
                pCurCIH->GetDisplayListParent()->Release();   // APT_DECSAFE
            pCurCIH->SetDisplayListParent(pParent);
        }

        if (pCurCIH->GetCharacterInst()->GetCharacterConst() != pCharacter)
        {
            AptCharacterInst* pNewInst = AptCharacterInst::CreateCharacterInst(pCharacter);
            pCurCIH->SetCharacterInst(pNewInst, true);
        }
    }
    else
    {
        if (pCurCIH->GetCharacterInst()->GetCharacterConst() != pCharacter)
            pCurCIH->GetCharacterInst()->SetCharacter(pCharacter);
    }

    pCurCIH->GetCharacterInst()->SetClipDepth(nClipDepth);

    *ppCIH = pCurCIH;
    *pbNeedNewInst = bNeedNewInst;
}

// ---------------------------------------------------------------------------
// placeObject @0x82B097D8 -- place a character at a depth: the reference's
// AptDisplayList::placeObject(AptCIH *pItem, int nTargetDepth, AptCharacter *pCharacter,
// const AptNativeString *pName, AptCIH *pParent, int bForceNewInstance, int nClipDepth,
// AptCXForm *pCXForm, AptMatrix *pMatrix, AptEventActionSet *pActions, float fRatio,
// AptValue *pInitObject) (AptDisplayList.cpp:1402), in ARTIST's older form (no blend mode,
// no filters). The parameter order is ARTIST's: eight register arguments, then the stack
// slots 0x54 colour, 0x5C matrix, 0x64 clip actions (0x6C is fRatio's shadow slot, it
// travels in f1) and 0x74 the init object (0x82B0ADA4..0x82B0ADBC at the sibling call).
// ---------------------------------------------------------------------------
AptCIH* AptDisplayList::placeObject(AptCIH* pItem, int nTargetDepth, AptCharacter* pCharacter,
                                    const EAStringC* pName, AptCIH* pParent, int bForceNewInstance,
                                    int nClipDepth, const AptCXForm* pCXForm,
                                    const float* pMatrix, AptClipEventHandlerList* pActions,
                                    float fRatio, AptValue* pInitObject)
{
    int bNeedNewInst = 0;

    if (!pItem)
    {
        instantiateCharacter(nTargetDepth, pCharacter, pName, pParent, bForceNewInstance, nClipDepth,
                             &pItem, &bNeedNewInst);
    }

    // The callee takes only (this, bDirty): ARTIST marks the parent before the item test (0x82B0983C).
    pParent->SetGeneralizedProcessDirtyState(true);

    if (pItem)
    {
        if (pCXForm)
            pItem->GetColorMatrixWritable()->AptCXFormCopy(pCXForm);

        if (pMatrix)
            pItem->GetPositionMatrixWritable()->AptMatrixCopy(reinterpret_cast<const AptMatrix*>(pMatrix));   // 6 floats, ARTIST 0x82B09884..0x82B098B0 (AptMatrix is six f32)

        if (pActions)
            pItem->GetSpriteInstBase()->mpClipEventHandlers = pActions;   // stw 0x18(charInst), 0x82B098C4

        if (pItem->IsMorphInst())
            static_cast<AptCharacterMorphInst*>(pItem->GetCharacterInst())->mfRatio = fRatio;   // stfs 0x10(charInst), 0x82B098E0

        if (bNeedNewInst)
        {
            _addToSetCaches(pItem, 1);
        }

        if (bNeedNewInst && pItem->IsSpriteInstBase())
        {
            if ((pInitObject) && pInitObject->getIsDefined())
            {
                // add the init object's members to the newly created item
                AptNativeHash* pObjHash = pInitObject->GetNativeHashVirtual();

                for (AptHashItem* pInitItem = pObjHash->GetFirstItem(); pInitItem; pInitItem = pObjHash->GetNextItem(pInitItem))
                {
                    // the two reserved keys are not copied (__proto__, prototype)
                    if ((pInitItem->mKey == *StringPool::GetString(StringPool::KU_NAME_PROTO)) ||
                        (pInitItem->mKey == *StringPool::GetString(StringPool::KU_NAME_PROTOTYPE)))
                    {
                        continue;
                    }
                    gAptActionInterpreter.setVariable(pItem, 0, &pInitItem->mKey, pInitItem->mpValue, 1, 1, 0);
                }
            }

            // sets up the relationship between the newly created character and its class
            pItem->AssociateInstToClass();
        }
    }
    return pItem;
}

// ---------------------------------------------------------------------------
// placeObjectNCXForm @0x82B0AD28 -- the reference's placeObjectNCXForm (AptDisplayList.cpp:1276):
// placeObject with the colour supplied as a packed AptUint32CXForm, expanded into a local
// AptCXForm, and no init object.
// ---------------------------------------------------------------------------
AptCIH* AptDisplayList::placeObjectNCXForm(AptCIH* pItem, int nTargetDepth, AptCharacter* pCharacter,
                                           const EAStringC* pName, AptCIH* pParent, int bForceNewInstance,
                                           int nClipDepth, const AptUint32CXForm* pnCXForm,
                                           const float* pMatrix, AptClipEventHandlerList* pActions,
                                           float fRatio)
{
    AptCXForm cxform;

    // ARTIST holds two calls to placeObject here (0x82B0ADC8 with the expanded colour, 0x82B0ADFC
    // without): the colour arm returns on its own.
    if (pnCXForm)
    {
        cxform.AptUint32CXFormCopy(pnCXForm);
        return placeObject(pItem, nTargetDepth, pCharacter, pName, pParent, bForceNewInstance,
                           nClipDepth, &cxform, pMatrix, pActions, fRatio, NULL);
    }

    return placeObject(pItem, nTargetDepth, pCharacter, pName, pParent, bForceNewInstance,
                       nClipDepth, NULL, pMatrix, pActions, fRatio, NULL);
}

// ---------------------------------------------------------------------------
// placeObject(PlaceObject2) @0x82B0AE08 -- the reference's
// AptDisplayList::placeObject(AptControlPlaceObject2 *pPlaceObject2, AptCIH *pParent)
// (AptDisplayList.cpp:1536), in ARTIST's older form: no character-index test, and the
// character arm is written out in both the Character and the Move-without-instance
// branches (0x82B0AE2C and 0x82B0AF30). Flags: 1 Move, 2 Character, 4 Matrix, 8 CXForm,
// 0x20 Name, 0x80 Actions.
// ---------------------------------------------------------------------------
AptCIH* AptDisplayList::placeObject(const AptPlaceObjectBody_t* pPlaceObject2, AptCIH* pParent)
{
    if (pPlaceObject2->muxFlags & 2u)
    {
        AptCharacter* pCharacter = AptGetMovieCharacterAnimation(
            pParent->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink)->mpCharacterTable[pPlaceObject2->mi32CharacterId];

        EAStringC strName;
        EAStringC* pName = NULL;

        if (pPlaceObject2->muxFlags & 0x20u)
        {
            strName = EAStringC(pPlaceObject2->mpName);
            pName = &strName;
        }

        // The record's matrix / colour / handler words sit in the body at +0x0C / +0x24 / +0x38
        // (AptPseudoData.h); ARTIST passes their addresses (0x82B0AEA4 / 0x82B0AEB4) or the stored word.
        // mpClipActions is the record's handler-list word (the reference's pActions, 0x82B0AE94).
        return placeObjectNCXForm(
            NULL,
            pPlaceObject2->mi32Depth,
            pCharacter,
            pName,
            pParent,
            0,
            pPlaceObject2->miClipDepth,
            pPlaceObject2->muxFlags & 8u ? &pPlaceObject2->maColorTransform : NULL,
            pPlaceObject2->muxFlags & 4u ? pPlaceObject2->maMatrix : NULL,
            pPlaceObject2->muxFlags & 0x80u ? static_cast<AptClipEventHandlerList*>(pPlaceObject2->mpClipActions) : NULL,
            pPlaceObject2->mfRatio
            );
    }
    else if (pPlaceObject2->muxFlags & 1u)
    {
        AptCIH* pPrev;
        AptCIH* pCur;
        AsState()->findInst(pPlaceObject2->mi32Depth, 0, &pPrev, &pCur);
        if (pCur == NULL)
        {
            AptCharacter* pCharacter = AptGetMovieCharacterAnimation(
                pParent->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink)->mpCharacterTable[pPlaceObject2->mi32CharacterId];

            EAStringC strName;
            EAStringC* pName = NULL;

            if (pPlaceObject2->muxFlags & 0x20u)
            {
                strName = EAStringC(pPlaceObject2->mpName);
                pName = &strName;
            }

            return placeObjectNCXForm(
                NULL,
                pPlaceObject2->mi32Depth,
                pCharacter,
                pName,
                pParent,
                0,
                pPlaceObject2->miClipDepth,
                pPlaceObject2->muxFlags & 8u ? &pPlaceObject2->maColorTransform : NULL,
                pPlaceObject2->muxFlags & 4u ? pPlaceObject2->maMatrix : NULL,
                pPlaceObject2->muxFlags & 0x80u ? static_cast<AptClipEventHandlerList*>(pPlaceObject2->mpClipActions) : NULL,
                pPlaceObject2->mfRatio
                );
        }
        else if (!pCur->GetASChanged())
        {
            return placeObjectNCXForm(
                pCur,
                0,
                NULL,
                NULL,
                pParent,
                0,
                -1,
                pPlaceObject2->muxFlags & 8u ? &pPlaceObject2->maColorTransform : NULL,
                pPlaceObject2->muxFlags & 4u ? pPlaceObject2->maMatrix : NULL,
                pPlaceObject2->muxFlags & 0x80u ? static_cast<AptClipEventHandlerList*>(pPlaceObject2->mpClipActions) : NULL,
                pPlaceObject2->mfRatio
                );
        }
    }
    return NULL;
}

// ---------------------------------------------------------------------------
// mergeState @0x82B0B438 -- the reference's AptDisplayList::mergeState(AptPseudoDisplayList *pNewState, AptNativeHash *pOrigObject,
// bool bJumpAhead) (AptDisplayList.cpp:2803), in ARTIST's older form: void, the PlaceObject2 control only (a control whose type is
// not 3 is the RemoveObject2 arm), the removals through removeObject directly, no asserts. 0x82B0B4AC..0x82B0B684 read the
// placement record through the pseudo node each time (no cached locals: 0x82B0B5FC reloads 4(r31) before the flag test).
// ---------------------------------------------------------------------------
void AptDisplayList::mergeState(AptPseudoDisplayList* pNewState, AptNativeHash* pOrigObject, bool bJumpAhead)
{
    AptPseudoCIH_t* pNewControl = pNewState->GetFirstItem();
    AptCIH* pCurrentCIH = AsState()->GetFirstItem();

    // 255.0f (0x82010C20) and 0.0f (0x82001CC0): ARTIST loads both before the loop (0x82B0B474..0x82B0B480).
    while (pCurrentCIH != NULL)
    {
        if (pCurrentCIH->GetDepth() >= 0x4000)   // AptDisplayList::BASE_MOVIE_DEPTH, ARTIST 0x82B0B490
        {
            // Items placed by ActionScript stay: only the controls below them are added.
            while (pNewControl && pNewControl->mnDepth < pCurrentCIH->GetDepth())
            {
                if (pNewControl->mpSource->GetTypeTag() == AptCharacterInfo_t::KU_TypePlaceableDisplayObject)
                {
                    AddToDisplayList(pOrigObject, pNewControl, pNewState->GetParentSprite());
                }
                pNewControl = pNewControl->GetDisplayListNext();
            }
            break;
        }

        if (pNewControl && (pNewControl->mnDepth == pCurrentCIH->GetDepth()))
        {
            // A clash of items at the same depth: pick the new or the old one.
            if (pCurrentCIH->IsSpriteInstBase() && pCurrentCIH->GetSpriteInstBase()->GetCreatedDynamic())
            {
                pCurrentCIH = pCurrentCIH->GetDisplayListNext();
                pNewControl = pNewControl->GetDisplayListNext();
                continue;
            }

            AptCIH* pTmpNext = pCurrentCIH->GetDisplayListNext();

            if (pNewControl->mpSource->GetTypeTag() == AptCharacterInfo_t::KU_TypePlaceableDisplayObject)
            {
                if (pNewControl->mpPseudoData
                    && ((pNewControl->mpPseudoData->mnFrameCreated == pCurrentCIH->GetCreatedOnFrame())
                        || pCurrentCIH->IsAnimationInst()))
                {
                    if (pNewControl->mpPseudoData->mpData == NULL)
                    {
                        if (!pCurrentCIH->GetASChanged())
                        {
                            if (pNewControl->mpPseudoData->muxFlags & 8u)
                            {
                                pCurrentCIH->GetColorMatrixWritable()->AptUint32CXFormCopy(static_cast<const AptUint32CXForm*>(pNewControl->mpPseudoData->mpColorTransform));
                            }

                            if (pNewControl->mpPseudoData->muxFlags & 4u)
                            {
                                pCurrentCIH->GetPositionMatrixWritable()->AptMatrixCopy(static_cast<const AptMatrix*>(pNewControl->mpPseudoData->mpMatrix));
                            }
                        }
                    }
                    else
                    {
                        if ((pCurrentCIH->GetCharacterInst()->GetTypeTag() == static_cast<const AptCharacter*>(pNewControl->mpPseudoData->mpData)->mnType
                             && pNewControl->mpPseudoData->mpData == pCurrentCIH->GetCharacterInst()->GetCharacterConst()
                             && pNewControl->mpPseudoData->mnFrameCreated == pCurrentCIH->GetCreatedOnFrame())
                            || pCurrentCIH->IsAnimationInst())
                        {
                            // Keep the original item and copy the placement over it.
                            if (!pCurrentCIH->GetASChanged())
                            {
                                if (pNewControl->mpPseudoData->muxFlags & 8u)
                                {
                                    pCurrentCIH->GetColorMatrixWritable()->AptUint32CXFormCopy(static_cast<const AptUint32CXForm*>(pNewControl->mpPseudoData->mpColorTransform));
                                }
                                else
                                {
                                    // Colour reset to identity: scale channels 255.0f (0x82B0B5DC..0x82B0B5E8), translate channels
                                    // 0.0f (0x82B0B5EC..0x82B0B5F8); ARTIST takes the two blocks through two GetColorMatrixWritable calls.
                                    AptColorHelperScale& vColorMul4 = pCurrentCIH->GetColorMatrixWritable()->scale;
                                    AptColorHelperTranslate& vColorAdd4 = pCurrentCIH->GetColorMatrixWritable()->translate;

                                    // 255.f = 0x82010C20 (lfs f31, 0x82B0B480); 0.f = 0x82001CC0 (lfs f30, 0x82B0B47C).
                                    vColorMul4.SetValuef(AptColorHelper::Red, 255.f);   // 0x82010C20
                                    vColorMul4.SetValuef(AptColorHelper::Green, 255.f);
                                    vColorMul4.SetValuef(AptColorHelper::Blue, 255.f);
                                    vColorMul4.SetValuef(AptColorHelper::Alpha, 255.f);   // 0x82010C20
                                    vColorAdd4.SetValuef(AptColorHelper::Red, 0.f);
                                    vColorAdd4.SetValuef(AptColorHelper::Green, 0.f);
                                    vColorAdd4.SetValuef(AptColorHelper::Blue, 0.f);
                                    vColorAdd4.SetValuef(AptColorHelper::Alpha, 0.f);
                                }

                                if (pNewControl->mpPseudoData->muxFlags & 4u)
                                {
                                    pCurrentCIH->GetPositionMatrixWritable()->AptMatrixCopy(static_cast<const AptMatrix*>(pNewControl->mpPseudoData->mpMatrix));
                                }
                            }
                        }
                        else
                        {
                            ReplaceDisplyListItem(pOrigObject, pCurrentCIH, pNewControl, pNewState->GetParentSprite());
                        }
                    }
                }
                else
                {
                    ReplaceDisplyListItem(pOrigObject, pCurrentCIH, pNewControl, pNewState->GetParentSprite());
                }
            }
            else
            {
                // A RemoveObject2 control: remove the item from the original display list.
                removeObject(pCurrentCIH);
            }
            pNewControl = pNewControl->GetDisplayListNext();
            pCurrentCIH = pTmpNext;
        }
        else if (pNewControl == NULL || (pNewControl->mnDepth > pCurrentCIH->GetDepth()))
        {
            AptCIH* pCurrentCIHNext = pCurrentCIH->GetDisplayListNext();
            if (bJumpAhead)
            {
                // Starting from the original display list state: the item stays.
            }
            else
            {
                removeObject(pCurrentCIH);
            }
            pCurrentCIH = pCurrentCIHNext;
        }
        else
        {
            // A control below the current item: add it to the main display list.
            while (pNewControl)
            {
                if (pNewControl->mnDepth >= pCurrentCIH->GetDepth())
                {
                    break;
                }
                if (pNewControl->mpSource->GetTypeTag() == AptCharacterInfo_t::KU_TypePlaceableDisplayObject)
                {
                    AddToDisplayList(pOrigObject, pNewControl, pNewState->GetParentSprite());
                }
                pNewControl = pNewControl->GetDisplayListNext();
            }
        }
    }

    if (pNewControl)
    {
        // Add all extra controls to the main display list.
        while (pNewControl)
        {
            if (pNewControl->mpSource->GetTypeTag() == AptCharacterInfo_t::KU_TypePlaceableDisplayObject)
            {
                AddToDisplayList(pOrigObject, pNewControl, pNewState->GetParentSprite());
            }
            pNewControl = pNewControl->GetDisplayListNext();
        }
    }
}

// ===========================================================================
// Leaf-first placement callees -- the un-homed-at-link helpers the placement
// spine above (instantiateCharacter / placeObject / AddToDisplayList) names.
// Decompiled faithfully from the X360 ARTIST.XEX (cross-checked vs the PS3
// DecFIGS DWARF where the X360 body is folded), homed here next to their callers.
// ===========================================================================

// The process-wide AS VM (console dword_8324E760 == &gAptActionInterpreter.mOperandStack.mnTop),
// defined in AptGlobals.cpp: the class-member clone stores variables through it
// (the console hard-codes &dword_8324E760 as the setVariable receiver).
// Committed extern in the sibling AptCIHNativeFunctionHelper.cpp.
extern AptActionInterpreter gAptActionInterpreter;

// ---------------------------------------------------------------------------
// placeObject(pseudo node) @0x82B0B080 -- the reference's AptDisplayList::placeObject(AptPseudoCIHT *pNewItem,
// AptCIH *pParentSprite) (AptDisplayList.cpp:1771), in ARTIST's older form (the PlaceObject2 arm only, no type
// test): the name from the record's name word when its flag is set, placeObjectNCXForm with the node's
// snapshot (character, matrix, colour, handlers, ratio, clip depth) and force-new-instance, then the placed
// node's created-on-frame from the snapshot's frame word (0x82B0B120..0x82B0B134).
// ---------------------------------------------------------------------------
AptCIH* AptDisplayList::placeObject(AptPseudoCIH_t* pNewItem, AptCIH* pParentSprite)
{
    EAStringC strName;
    EAStringC* pName = NULL;
    AptCIH* pCIH = NULL;

    if (pNewItem->mpSource->GetBody()->muxFlags & 0x20u)
    {
        strName = EAStringC(pNewItem->mpSource->GetBody()->mpName);
        pName = &strName;
    }

    pCIH = placeObjectNCXForm(
        NULL,
        pNewItem->mnDepth,
        static_cast<AptCharacter*>(pNewItem->mpPseudoData->mpData),
        pName,
        pParentSprite,
        1,
        pNewItem->mpPseudoData->mnClipDepth,
        static_cast<const AptUint32CXForm*>(pNewItem->mpPseudoData->mpColorTransform),
        static_cast<const float*>(pNewItem->mpPseudoData->mpMatrix),
        static_cast<AptClipEventHandlerList*>(pNewItem->mpPseudoData->mpClipActions),
        pNewItem->mpPseudoData->mfRatio
        );
    pCIH->SetCreatedOnFrame(pNewItem->mpPseudoData->mnFrameCreated);
    return pCIH;
}

// (AptCharInst_Get/SetPlacementField18 RETIRED 2026-07-07: the console inlines a single
//  deref of the sprite-base subclass slot at +0x18 == AptCharacterSpriteInstBase::
//  mpClipEventHandlers; the placeObject write + the InsertChild read now access that named
//  member directly at their call sites, so no free-function accessor remains.)

// ---------------------------------------------------------------------------
// AptCIH_AssociateInstToClass -- AptCIH::AssociateInstToClass @0x82B073B8.
//
// Bind a freshly placed sprite/animation instance to its registered ActionScript
// class. FAITHFUL HEAD (from the X360 ARTIST.XEX): gate on the instance being a
// sprite(5)/animation(0x10 tag) -- or a class-tagged (mTypeFlags 0xFC000000 ==
// 0x24000000) instance -- whose render item is not already class-bound (item->mFlags
// bit27 clear). The class binding itself (build the AptPrototype, wire __proto__,
// resolve the named class value off the registered class-name hash, run the AS
// constructor) is the deep AS-execution tail, routed through the cluster callee below.
//
// The AS-execution tail (UN-DEFERRED 2026-07-05; implemented in full in the body
// below): once gated, the X360 builds a fresh AptPrototype for the instance's
// property hash + wires its __proto__ to the registered base Object prototype
// (off_8324E380+8 hash, key dword_8324E640), locates the character in the owning
// movie's character table, resolves the class value the entry names (off the
// registered class-name hash dword_8324E2D4), chains __proto__ to that class's
// prototype, runs the class constructor (AptActionInterpreter::callFunction over
// the register window off_8324E3D0 / the dword_8324E760 VM) under the interpreter
// instance/this stack pushes (off_8324E774/E798), and wires the clip-event member
// mask (FindAndSetEvents). All of those AS-VM globals are homed (AptGlobals.cpp /
// AptInit.cpp -- Object.registerClass populates gpAptClassRegistry); the X360's
// own early-outs (`*(v4+12) <= 0` / `dword_8324E2D4 == 0` / class value not
// found) are reproduced in the body.
int AptCIH::AssociateInstToClass()
{
    AptCIH* const pNode = this;   // console r3 (`result`) is the node `this`
    AptCharacterInst* const pInst = pNode->GetCharacterInst();   // *(node+32)
    if (!pInst)
        return 0;

    // Gate: sprite(5) / animation(tag 0x10) instance, or a class-tagged instance
    // (mTypeFlags 0xFC000000 == 0x24000000), that is NOT created-dynamic
    // (item->mFlags bit27 == AptRenderItem::mbCreatedDynamic -- a runtime
    // createEmptyMovieClip/createTextField child has no library export name to bind).
    const uint32_t nTag = pInst->mnType;          // x64 low-6-bit tag (X360 v2[2] >> 26)
    const bool bSpriteLike = (nTag == 5u || nTag == 16u);
    if (!bSpriteLike && (pInst->mnType) != 9)   // x64 low-6-bit tag
        return 0;
    if ((pInst->GetRenderItem()->mFlags & 0x08000000u) != 0u)   // already class-bound (x64 bit 4; X360 bit27)
        return 0;

    // ---- the class-binding tail (UN-DEFERRED 2026-07-05: the AS framework is live,
    // Object.registerClass populates gpAptClassRegistry) -- faithful to the X360
    // @0x82B073B8 body:
    //   1. fresh prototype on the node + __proto__ = the MovieClip builtin's prototype
    //      (console Lookup(_global+8, &dword_8324E640 "MovieClip") -> *(hash+12));
    //   2. resolve the placed char's EXPORT NAME (the owning ROOT movie's export table:
    //      match charTable[entry.id] == the char);
    //   3. look the name up in the class registry (dword_8324E2D4); on a defined hit:
    //      node.__proto__ = class.prototype; tick the node once (byte_82F733F7 gate,
    //      boot default 0) + SetHasClass(1) (vtbl slot 5, `(*(*v1+20))(v1, 1)`); RUN
    //      THE CLASS CONSTRUCTOR on the node under GC-root protection (interp stacks
    //      B(+0x0C)/E(+0x30) pushes + the register-window save,
    //      callFunction(node, class, 0), pops + restore);
    //   4. FindAndSetEvents (the clip-event member mask the dispatcher consumes).
    //      FLAG: the console then adds the node to the director's event-target set
    //      (off_8324E574 listener list) when events were found -- that container is
    //      un-homed; the member-mask wiring below is what queueClipEvents reads.
    AptCharacter* const pChar = pInst->GetRenderItem()->mpCharacter;
    if (pChar == 0 || pChar->mpFixupLink == 0)
        return 0;
    const AptCharacterAnimation* const pMovie =
        AptGetMovieCharacterAnimation(pChar->mpFixupLink);   // the ROOT char header

    // console: the prototype/__proto__ land on the CHAR INST's property hash
    // (v2[3] == pInst->mpProperties -- the same hash timeline variables use),
    // NOT the CIH's value hash (which is null for placed clips).
    AptNativeHash* const pNodeHash = pInst->mpProperties;
    if (pNodeHash == 0)
        return 0;

    // 1. fresh prototype + the MovieClip builtin's prototype as __proto__.
    AptPrototype* const pFreshProto = new AptPrototype();
    pNodeHash->SetPrototype(pFreshProto);
    if (gpAptGlobalFallback != 0)
    {
        AptNativeHash* const pGlobals = gpAptGlobalFallback->GetNativeHashVirtual();
        AptValue* const pMcClass = pGlobals ? pGlobals->Lookup(gAptSpriteClassKey) : 0;
        AptNativeHash* const pMcHash = pMcClass ? pMcClass->GetNativeHashVirtual() : 0;
        if (pMcHash != 0 && pMcHash->GetPrototype() != 0)
            pNodeHash->Set__Proto__(pMcHash->GetPrototype());
    }

    // 2. the char's export name.
    const char* pExportName = 0;
    if (pMovie->mnInitListCount > 0 && pMovie->mpInitList != 0
        && pMovie->mpCharacterTable != 0)
    {
        for (int32_t li = 0; li < pMovie->mnInitListCount; ++li)
        {
            const AptInitEntry& lrEntry = pMovie->mpInitList[li];
            if (lrEntry.mnIndicator >= 0 && lrEntry.mnIndicator < pMovie->mnCharacterCount
                && pMovie->mpCharacterTable[lrEntry.mnIndicator] == pChar)
            {
                pExportName = static_cast<const char*>(lrEntry.mpInitObject);
                break;
            }
        }
    }
    if (pExportName == 0 || gpAptClassRegistry == 0)
        return 0;

    // 3. the registered class.
    EAStringC lName(pExportName);
    AptValue* const pClass = gpAptClassRegistry->Lookup(lName);
    if (pClass == 0 || !pClass->getIsDefined())
        return 0;

    AptNativeHash* const pClassHash = pClass->GetNativeHashVirtual();
    AptValue* const pClassProto = pClassHash ? pClassHash->GetPrototype() : 0;
    if (pClassProto != 0 && pClassProto->getIsDefined())
        pNodeHash->Set__Proto__(pClassProto);

    // The instance is class-bearing before its constructor/onLoad method calls run
    // (X360 vtbl slot 5 call `(*(*v1+20))(v1, 1)` == SetHasClass(1)). Method dispatch
    // tests AptValue::GetHasClass on the receiver to bind `this`; leaving the CIH flag
    // clear made nested RegisterComponent calls execute on _global instead of this clip.
    pNode->SetHasClass(1);
    // (2026-07-10: render-item mFlags bit27 is the
    // CREATED-DYNAMIC flag -- AptRenderItem::mbCreatedDynamic, set only by
    // createEmptyMovieClip/createTextField. The entry gate above SKIPS dynamic
    // items, it is not a "bound once" latch; the once-only property is the caller's
    // bWasInstantiated gate in placeObject. The earlier stand-in that stored bit27
    // here clamped every class-bound clip's playhead to frame 0 in tick() -- the
    // invisible-menu freeze -- and is retired.)

    // 4. run the class constructor on the node (GC-root protected).
    AptValue** const lppSavedRegs = AptScriptFunctionBase::PushStaticData();
    gAptActionInterpreter.withStack.mppItems[gAptActionInterpreter.withStack.mnTop++] = pNode;
    pNode->AddRef();
    gAptActionInterpreter.createdObjectsStack.mppItems[gAptActionInterpreter.createdObjectsStack.mnTop++] = pNode;
    pNode->AddRef();
    pNode->mFlagsA |= 0x08000000u;    // ARTIST sets IsInCtor before the class call.
    gAptActionInterpreter.callFunction(static_cast<AptValue*>(pNode), pClass, 0, 0, 0);
    pNode->mFlagsA &= ~0x08000000u;

    if (gAptActionInterpreter.createdObjectsStack.mnTop > 0)
    {
        AptValue* const pTopE = gAptActionInterpreter.createdObjectsStack.mppItems[gAptActionInterpreter.createdObjectsStack.mnTop - 1];
        if (pTopE) pTopE->Release();
        --gAptActionInterpreter.createdObjectsStack.mnTop;
    }
    if (gAptActionInterpreter.withStack.mnTop > 0)
    {
        AptValue* const pTopB = gAptActionInterpreter.withStack.mppItems[gAptActionInterpreter.withStack.mnTop - 1];
        if (pTopB) pTopB->Release();
        --gAptActionInterpreter.withStack.mnTop;
    }
    if (gAptActionInterpreter.mOperandStack.mnTop > 0)
        gAptActionInterpreter.stackPop();   // the constructor's result
    AptScriptFunctionBase::PopStaticData(lppSavedRegs);

    // 5. wire the clip-event member mask.
    pNode->FindAndSetEvents();

    // The console's "tick once" (byte_82F733F7 gate, boot default 0) runs BEFORE the
    // ctor on the X360. FLAG (x64 onLoad-ORDER fix, boot-verified): ticked there, the
    // fresh(0x80) clip clears its fresh bit while HasEvent(onLoad) is still FALSE --
    // FindAndSetEvents (step 5) has not set the event-handler mask yet -- so onLoad was
    // never queued (0 SendAptEvent -> no AddNewAptComponent -> clips hidden -> black).
    // The tick is moved AFTER FindAndSetEvents so the fresh clip dispatches onLoad with
    // the mask set; verified: all 9 title-clip onLoad handlers then RUN. The ctor still
    // runs before onLoad (Flash order) and against a valid display list (the subtree is
    // composed by doFrameControls at placement, not by this tick). Verify vs XB1
    // AssociateInstToClass whether the retail builds fire onLoad from this binding tick
    // or leave 0x80 set for a later per-frame tick -- either way onLoad must fire AFTER
    // the event mask is set.
    pNode->tick();
    return 1;
}
