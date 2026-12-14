// ===========================================================================
// EATech Apt -- AptDisplayListState.   DECOMPILED from the PS3 EXTERNAL ELF.
//   getLength 0x7E6890 / getValue 0x7E68B8 / insert 0x7FA508+0x7FA650 /
//   removeItem 0x7FA8C4 / remove 0x7FA9CC / findInst 0x7EE8A0 /
//   RegisterReferences 0x7E68FC.
//
// A depth-sorted doubly-linked list whose links live in the AptCIHs (the render
// spine's mpDisplayListPrevious/Next/Parent). The list holds one counted
// reference per node (AptValue AddRef on insert, Release on remove) and notifies
// the render-tree manager as it mutates (guarded; the notify facades are the
// homed single-buffer bring-up stubs -- see AptRenderTreeManager.h).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptDisplayListState.h"
#include "SDKs/EATech/include/Apt/AptCIH.h"
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"      // AptCurrentRenderTreeManager
#include "SDKs/EATech/include/Apt/AptRenderTreeManager.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"     // AddRef/Release
#include "SDKs/EATech/include/Apt/AptTarget.h"             // gpAptTarget (remove)
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"    // GetDisplayList (remove)
#include "SDKs/EATech/include/Apt/AptDisplayList.h"        // AsState (remove)

int AptDisplayListState::getLength() const
{
    int n = 0;
    for (AptCIH* p = mpFirst; p; p = p->GetDisplayListNext())
        ++n;
    return n;
}

AptCIH* AptDisplayListState::getValue(int nIndex) const
{
    AptCIH* p = mpFirst;
    for (int i = 0; p && i < nIndex; ++i)
        p = p->GetDisplayListNext();
    return p;
}

// insert pItem after pAfter @0x7FA508
AptCIH* AptDisplayListState::insert(AptCIH* pAfter, AptCIH* pItem)
{
    if (pAfter)
    {
        AptCIH* pNext = pAfter->GetDisplayListNext();
        pItem->SetDisplayListPrevious(pAfter);
        pItem->SetDisplayListNext(pNext);
        pAfter->SetDisplayListNext(pItem);
        if (pNext)
            pNext->SetDisplayListPrevious(pItem);
    }
    else
    {
        pItem->SetDisplayListPrevious(0);
        if (mpFirst)
        {
            pItem->SetDisplayListNext(mpFirst);
            mpFirst->SetDisplayListPrevious(pItem);
        }
        else
        {
            pItem->SetDisplayListNext(0);
        }
        mpFirst = pItem;
        if (pItem->GetDisplayListParent())
            if (AptRenderTreeManager* pMgr = AptCurrentRenderTreeManager())
                pMgr->Update_ItemFirstChildChanged(pItem->GetDisplayListParent());
    }

    pItem->AddRef();   // the list holds a counted reference to each node

    if (pItem->GetCharacterInst())
        if (AptRenderTreeManager* pMgr = AptCurrentRenderTreeManager())
            pMgr->Update_ItemInserted(pItem, 0);
    return pItem;
}

// insert pItem at depth nDepth @0x7FA650: the reference's insert(int, AptCIH*) (AptDisplayList.cpp:839), ARTIST 0x82AEE788
// (findInst with a null name, insert after the located previous node, then the render item's depth store).
AptCIH* AptDisplayListState::insert(int nDepth, AptCIH* pItem)
{
    AptCIH* pPrev;
    AptCIH* pOldItem;

    findInst(nDepth, 0, &pPrev, &pOldItem);

    AptCIH* pNewItem = insert(pPrev, pItem);
    pNewItem->SetDepth(nDepth);
    return pNewItem;
}

// The reference's insert(int, AptCharacter*, AptCIH*) (AptDisplayList.cpp:824), ARTIST 0x82B008B0: the node is created first
// (AptCIH::operator new then the constructor, 0x82B008D0..0x82B008E4, skipped when the allocation fails), then findInst, the
// depth store and the insert after the located previous node.
AptCIH* AptDisplayListState::insert(int nDepth, AptCharacter* pCharacter, AptCIH* pParent)
{
    AptCIH* pPrev;
    AptCIH* pItem;
    AptCIH* pNewItem = NULL;

    pNewItem = new AptCIH(pCharacter, pParent);

    findInst(nDepth, NULL, &pPrev, &pItem);

    pNewItem->SetDepth(nDepth);

    return insert(pPrev, pNewItem);
}

// removeItem -- unlink pItem @0x7FA8C4
AptCIH* AptDisplayListState::removeItem(AptCIH* pItem)
{
    AptCIH* pPrev   = pItem->GetDisplayListPrevious();
    AptCIH* pNext   = pItem->GetDisplayListNext();
    AptCIH* pParent = pItem->GetDisplayListParent();

    if (pPrev)
        pPrev->SetDisplayListNext(pNext);
    if (pNext)
        pNext->SetDisplayListPrevious(pPrev);
    if (mpFirst == pItem)
        mpFirst = pNext;

    if (AptRenderTreeManager* pMgr = AptCurrentRenderTreeManager())
    {
        if (pPrev)        pMgr->Update_ItemNextSiblingChanged(pPrev);
        else if (pParent) pMgr->Update_ItemFirstChildChanged(pParent);
        else              pMgr->Update_SetRootItem(pNext, 0);
    }

    pItem->SetDisplayListNext(0);
    pItem->SetDisplayListPrevious(0);
    // NB: NO Release here. The arbiter (XB1 sub_140856360; X360 0x82AEE7--)
    // only unlinks + notifies -- the insert AddRef is balanced by AptCIH::
    // Remove's tail Release (the "display list's own reference" drop). A
    // previously fabricated "balance the insert AddRef" Release() at this spot
    // double-dropped every removed node one reference and made merge removals
    // free the node INSIDE Remove instead of at AddToDelayReleaseList's final
    // Release (use-after-free on the ATDRL tail reads).
    return pItem;
}

// remove @0x7FA9CC: the reference's static remove(AptCIH*) (AptDisplayList.cpp:996), ARTIST 0x82AEB160. The owning state is the
// parent sprite's child list (0x82AEB170..0x82AEB1A0, a parent that is not a sprite base gives none), or the root list of
// the current target when the node has no parent (0x82AEB1AC..0x82AEB1B8: gpAptTarget (8324E574) +0x18 +0x20).
AptCIH* AptDisplayListState::remove(AptCIH* pItem)
{
    AptCIH* pParent = pItem->GetDisplayListParent();
    AptDisplayListState* pState = pParent ? pParent->GetDisplayListState() : gpAptTarget->GetAnimationTarget()->GetDisplayList()->AsState();

    return pState->removeItem(pItem);
}

// ARTIST 0x82AD99F0 checks the AptValue defined bit for the name search,
// then falls back to the signed depth search when no name matches.
void AptDisplayListState::findInst(int nDepth, const EAStringC* pName,
                                   AptCIH** ppOutPrev, AptCIH** ppOutMatch)
{
    AptCIH* pCur = GetFirstItem();
    AptCIH* pPrev = 0;

    if (!pCur)
    {
        *ppOutMatch = pCur;
        *ppOutPrev = pPrev;
        return;
    }

    if (pName)
    {
        while (pCur)
        {
            if (!pCur->getIsDefined() && *pName == pCur->GetInstanceName())
            {
                *ppOutMatch = pCur;
                *ppOutPrev = pPrev;
                return;
            }
            pPrev = pCur;
            pCur = pCur->GetDisplayListNext();
        }
    }

    pCur = GetFirstItem();
    pPrev = 0;
    while (pCur && pCur->GetDepth() < nDepth)
    {
        pPrev = pCur;
        pCur = pCur->GetDisplayListNext();
    }
    if (pCur && pCur->GetDepth() == nDepth)
        *ppOutMatch = pCur;
    else
        *ppOutMatch = 0;
    *ppOutPrev = pPrev;
}

// ARTIST 0x82AD9AD0 saves the next node before registering the current slot.
void AptDisplayListState::RegisterReferences(const AptValue* pOwner)
{
    AptCIH* pNode = mpFirst;
    while (pNode)
    {
        AptCIH* pNext = pNode->GetDisplayListNext();
        AptValue::sReferenceRegistrationCb(pOwner, reinterpret_cast<AptValue*&>(pNode),
                                           "AptDisplayListState::DisplayListItem", 2);
        pNode = pNext;
    }
}

// The global current-update tick (X360 dword_8324E520), defined in AptGlobals.cpp
// and advanced by the Apt update drive; the render-tree notifications stamp the
// revision being built.
extern int gnCurrUpdateTick;

// ---------------------------------------------------------------------------
// ChangeDepth @0x82AEE7E0 -- move pItem to a new depth in the depth-sorted list:
// unlink it, re-insert after the node that precedes nDepth (head if none), stamp
// the new depth onto the writable render item, and fire the render-tree notification
// for the slot it vacated. Returns pItem.
// (Render-tree facades are the homed no-op stubs on the single-buffer bring-up path.)
// ---------------------------------------------------------------------------
AptCIH* AptDisplayListState::ChangeDepth(int16_t nDepth, AptCIH* pItem)
{
    AptCIH* pOldPrevious = pItem->mpDisplayListPrevious;
    AptCIH* pOldParent   = pItem->mpDisplayListParent;
    AptCIH* pOldNext     = pItem->mpDisplayListNext;

    // Unlink pItem from its current spot.
    if (pOldPrevious)
        pOldPrevious->mpDisplayListNext = pOldNext;
    if (pOldNext)
        pOldNext->mpDisplayListPrevious = pOldPrevious;
    if (mpFirst == pItem)
        mpFirst = pOldNext;
    pItem->mpDisplayListPrevious = 0;
    pItem->mpDisplayListNext     = 0;

    // Find the node to insert after for nDepth (null => head).
    AptCIH* pInsertAfter = 0;
    AptCIH* pMatch       = 0;
    findInst(nDepth, 0, &pInsertAfter, &pMatch);

    AptRenderTreeManager* pManager = AptCurrentRenderTreeManager();

    if (pInsertAfter)
    {
        AptCIH* pNext = pInsertAfter->mpDisplayListNext;
        pItem->mpDisplayListPrevious    = pInsertAfter;
        pItem->mpDisplayListNext        = pNext;
        pInsertAfter->mpDisplayListNext = pItem;
        if (pNext)
            pNext->mpDisplayListPrevious = pItem;
    }
    else
    {
        // Head insert.
        pItem->mpDisplayListPrevious = 0;
        if (mpFirst)
        {
            pItem->mpDisplayListNext       = mpFirst;
            mpFirst->mpDisplayListPrevious = pItem;
        }
        else
        {
            pItem->mpDisplayListNext = 0;
        }
        mpFirst = pItem;
        if (pItem->mpDisplayListParent && pManager)
            pManager->Update_ItemFirstChildChanged(pItem->mpDisplayListParent);
    }

    // Notify the render tree about the slot the node left behind.
    if (pManager)
    {
        if (pOldPrevious)
            pManager->Update_ItemNextSiblingChanged(pOldPrevious);
        else if (pOldParent)
            pManager->Update_ItemFirstChildChanged(pOldParent);
        else
            pManager->Update_SetRootItem(pOldNext, gnCurrUpdateTick);
    }

    // Stamp the new depth onto the writable render item, re-announce the insert.
    pItem->mpCharacterInst->GetRenderItemWritable()->mDepth = nDepth;
    if (pItem->mpCharacterInst)
        AptCharacterInst::ItemInserted(pItem);

    return pItem;
}

// ---------------------------------------------------------------------------
// swapDepths @0x82AEE560 -- exchange two nodes' positions in the depth-sorted list
// AND their render-item depths, handling the adjacent and non-adjacent cases, then
// fire the first-child notification + re-announce both inserts. Returns void.
// ---------------------------------------------------------------------------
void AptDisplayListState::swapDepths(AptCIH* pA, AptCIH* pB)
{
    AptCIH* pANext = pA->mpDisplayListNext;
    AptCIH* pAPrev = pA->mpDisplayListPrevious;
    AptCIH* pBNext = pB->mpDisplayListNext;
    AptCIH* pBPrev = pB->mpDisplayListPrevious;

    if (pANext == pB)
    {
        // pA immediately before pB.
        pA->mpDisplayListNext = pBNext;
        if (pBNext)
            pBNext->mpDisplayListPrevious = pA;
        pB->mpDisplayListNext     = pA;
        pA->mpDisplayListPrevious = pB;
        pB->mpDisplayListPrevious = pAPrev;
        if (pAPrev)
            pAPrev->mpDisplayListNext = pB;
    }
    else if (pAPrev == pB)
    {
        // pB immediately before pA (the reference's second arm, AptDisplayList.cpp:660).
        pB->mpDisplayListNext = pANext;
        if (pANext)
            pANext->mpDisplayListPrevious = pB;
        pA->mpDisplayListNext     = pB;
        pB->mpDisplayListPrevious = pA;
        pA->mpDisplayListPrevious = pBPrev;
        if (pBPrev)
            pBPrev->mpDisplayListNext = pA;
    }
    else
    {
        // Non-adjacent: detach each and re-attach to the other's neighbours.
        pA->mpDisplayListNext = pBNext;
        if (pBNext)
            pBNext->mpDisplayListPrevious = pA;
        pA->mpDisplayListPrevious = pBPrev;
        if (pBPrev)
            pBPrev->mpDisplayListNext = pA;
        pB->mpDisplayListNext = pANext;
        if (pANext)
            pANext->mpDisplayListPrevious = pB;
        pB->mpDisplayListPrevious = pAPrev;
        if (pAPrev)
            pAPrev->mpDisplayListNext = pB;
    }

    // Exchange the two render-item depths (read both, then write).
    AptCharacterInst* pInstA = pA->mpCharacterInst;
    const int16_t nDepthA = pInstA->mpRenderItem->mDepth;
    const int16_t nDepthB = pB->mpCharacterInst->mpRenderItem->mDepth;
    pInstA->GetRenderItemWritable()->mDepth = nDepthB;
    pB->mpCharacterInst->GetRenderItemWritable()->mDepth = nDepthA;

    // If the head was one of them it becomes the other; either way the parent's
    // first child changed.
    AptRenderTreeManager* pManager = AptCurrentRenderTreeManager();
    if (mpFirst == pA)
    {
        mpFirst = pB;
        if (pManager)
            pManager->Update_ItemFirstChildChanged(pA->mpDisplayListParent);
    }
    else if (mpFirst == pB)
    {
        mpFirst = pA;
        if (pManager)
            pManager->Update_ItemFirstChildChanged(pA->mpDisplayListParent);
    }

    if (pA->mpCharacterInst)
        AptCharacterInst::ItemInserted(pA);
    if (pB->mpCharacterInst)
        AptCharacterInst::ItemInserted(pB);
}
