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

// insert pNewItem after pPrev (head-insert when pPrev is null) @0x7FA508: the reference's insert(AptCIH*, AptCIH*)
// (AptDisplayList.cpp:744), ARTIST 0x82AEE6B8. ARTIST's older form notifies the render tree of a new first child on the
// head arm (0x82AEE728..0x82AEE740: Update_ItemFirstChildChanged with the parent, no manager null test) and expands
// SetIsInserted after the vtable AddRef (0x82AEE758..0x82AEE768).
AptCIH* AptDisplayListState::insert(AptCIH* pPrev, AptCIH* pNewItem)
{
    if (pPrev)
    {
        AptCIH* pNext = pPrev->GetDisplayListNext();

        pNewItem->SetDisplayListNext(pNext);
        pNewItem->SetDisplayListPrevious(pPrev);

        pPrev->SetDisplayListNext(pNewItem);
        if (pNext)
        {
            pNext->SetDisplayListPrevious(pNewItem);
        }
    }
    else
    {
        pNewItem->SetDisplayListPrevious(NULL);

        if (mpFirst)
        {
            pNewItem->SetDisplayListNext(mpFirst);
            mpFirst->SetDisplayListPrevious(pNewItem);
        }
        else
        {
            pNewItem->SetDisplayListNext(NULL);
        }
        mpFirst = pNewItem;
        if (pNewItem->GetDisplayListParent())
            AptCharacterInst::ItemFirstChildChanged(pNewItem->GetDisplayListParent());
    }

    pNewItem->AddRef();   // the list holds a counted reference to each node
    pNewItem->SetIsInserted();
    return pNewItem;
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

// removeItem -- unlink pItem @0x7FA8C4: the reference's removeItem (AptDisplayList.cpp:961) in ARTIST's older form
// (0x82AEB088): the render tree is told about the slot the node leaves (the previous sibling's next link, else the
// parent's first child, else a new root) and, after the links are cleared, about the node's own next link
// (0x82AEB150). Neither notification null-tests the manager.
AptCIH* AptDisplayListState::removeItem(AptCIH* pItem)
{
    AptCIH* pParent = pItem->GetDisplayListParent();
    AptCIH* pNext   = pItem->GetDisplayListNext();
    AptCIH* pPrev   = pItem->GetDisplayListPrevious();

    if (pPrev)
    {
        pPrev->SetDisplayListNext(pNext);
    }
    if (pItem->GetDisplayListNext())
    {
        pNext->SetDisplayListPrevious(pPrev);
    }

    // If we remove the first item, be sure to update the head.
    if (mpFirst == pItem)
    {
        mpFirst = pNext;
    }

    if (pPrev)
    {
        GetTargetSim()->GetRenderManager()->Update_ItemNextSiblingChanged(pPrev, gnCurrUpdateTick);
    }
    else if (pParent)
    {
        AptCharacterInst::ItemFirstChildChanged(pParent);
    }
    else
    {
        AptCharacterInst::SetRootItem(pNext);
    }

    pItem->SetDisplayListPrevious(NULL);
    pItem->SetDisplayListNext(NULL);
    GetTargetSim()->GetRenderManager()->Update_ItemNextSiblingChanged(pItem, gnCurrUpdateTick);

    // NB: NO Release here. The arbiter (XB1 sub_140856360; X360 0x82AEB088) only unlinks and notifies:
    // the insert AddRef is balanced by AptCIH::Remove's tail Release (the display list's own reference
    // drop). A previously fabricated "balance the insert AddRef" Release() at this spot double-dropped
    // every removed node one reference and made merge removals free the node INSIDE Remove instead of
    // at AddToDelayReleaseList's final Release (use-after-free on the ATDRL tail reads).
    return pItem;
}

// remove @0x7FA9CC: the reference's static remove(AptCIH*) (AptDisplayList.cpp:996), ARTIST 0x82AEB160. The owning state is the
// parent sprite's child list (0x82AEB170..0x82AEB1A0, a parent that is not a sprite base gives none), or the root list of
// the current target when the node has no parent (0x82AEB1AC..0x82AEB1B8: gpAptTarget (8324E574) +0x18 +0x20).
AptCIH* AptDisplayListState::remove(AptCIH* pItem)
{
    AptCIH* pParent = pItem->GetDisplayListParent();
    AptDisplayListState* pState = pParent ? pParent->GetDisplayListState() : GetTargetSim()->GetAnimationTarget()->GetDisplayList()->AsState();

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

// ---------------------------------------------------------------------------
// ChangeDepth @0x82AEE7E0 -- the reference's ChangeDepth (AptDisplayList.cpp:867) in ARTIST's older form: unlink pItem,
// re-insert it after the node that precedes nDepth (head if none), tell the render tree about the slot it left
// (0x82AEE8CC..0x82AEE904, no manager null test), stamp the new depth onto the writable render item and re-announce
// the insert (0x82AEE908..0x82AEE924). Returns pItem.
// ---------------------------------------------------------------------------
AptCIH* AptDisplayListState::ChangeDepth(int nDepth, AptCIH* pItem)
{
    AptCIH* pPrev;
    AptCIH* pOldItem;

    AptCIH* pPrev1  = pItem->GetDisplayListPrevious();
    AptCIH* pParent = pItem->GetDisplayListParent();
    AptCIH* pNext   = pItem->GetDisplayListNext();

    // It removes the lotion from the basket
    if (pPrev1)
    {
        pPrev1->SetDisplayListNext(pNext);
    }
    if (pItem->GetDisplayListNext())
    {
        pNext->SetDisplayListPrevious(pPrev1);
    }

    // If we remove the first item, be sure to update the head.
    if (mpFirst == pItem)
    {
        mpFirst = pNext;
    }

    pItem->SetDisplayListPrevious(NULL);
    pItem->SetDisplayListNext(NULL);

    // It places the lotion in the basket
    findInst(nDepth, NULL, &pPrev, &pOldItem);

    if (pPrev)
    {
        // Not the head item. Simple insertion path.
        AptCIH* pNext = pPrev->GetDisplayListNext();
        pItem->SetDisplayListPrevious(pPrev);
        pItem->SetDisplayListNext(pNext);
        pPrev->SetDisplayListNext(pItem);
        if (pNext)
        {
            pNext->SetDisplayListPrevious(pItem);
        }
    }
    else
    {
        // Is the new head.
        pItem->SetDisplayListPrevious(NULL);

        if (mpFirst)
        {
            pItem->SetDisplayListNext(mpFirst);
            mpFirst->SetDisplayListPrevious(pItem);
        }
        else
        {
            pItem->SetDisplayListNext(NULL);
        }
        mpFirst = pItem;
        if (pItem->GetDisplayListParent())
            AptCharacterInst::ItemFirstChildChanged(pItem->GetDisplayListParent());
    }

    // Update RI states
    if (pPrev1)
    {
        GetTargetSim()->GetRenderManager()->Update_ItemNextSiblingChanged(pPrev1, gnCurrUpdateTick);
    }
    else if (pParent)
    {
        AptCharacterInst::ItemFirstChildChanged(pParent);
    }
    else
    {
        AptCharacterInst::SetRootItem(pNext);
    }

    pItem->SetDepth(nDepth);

    pItem->SetIsInserted();
    return pItem;
}

// ---------------------------------------------------------------------------
// swapDepths @0x82AEE560 -- the reference's swapDepths (AptDisplayList.cpp:617) in ARTIST's older form: exchange two
// nodes' list neighbours (adjacent either way, or apart) and their render-item depths; when one of them was the head the
// other takes its place and the parent's first child changed (0x82AEE664..0x82AEE67C, no manager null test); then both
// are re-announced.
// ---------------------------------------------------------------------------
void AptDisplayListState::swapDepths(AptCIH* p0, AptCIH* p1)
{
    AptCIH* p0Next = p0->GetDisplayListNext();
    AptCIH* p0Prev = p0->GetDisplayListPrevious();
    AptCIH* p1Next = p1->GetDisplayListNext();
    AptCIH* p1Prev = p1->GetDisplayListPrevious();

    if (p0Next == p1)
    {
        // If p1 is next item to p0
        p0->SetDisplayListNext(p1Next);
        if (p1Next)
            p1Next->SetDisplayListPrevious(p0);

        p1->SetDisplayListNext(p0);
        p0->SetDisplayListPrevious(p1);

        p1->SetDisplayListPrevious(p0Prev);
        if (p0Prev)
            p0Prev->SetDisplayListNext(p1);
    }
    else if (p0Prev == p1)
    {
        // If p1 is previous item to p0
        p1->SetDisplayListNext(p0Next);
        if (p0Next)
            p0Next->SetDisplayListPrevious(p1);

        p0->SetDisplayListNext(p1);
        p1->SetDisplayListPrevious(p0);

        p0->SetDisplayListPrevious(p1Prev);
        if (p1Prev)
            p1Prev->SetDisplayListNext(p0);
    }
    else
    {
        // p0 and p1 are not next to eachother
        p0->SetDisplayListNext(p1Next);
        if (p1Next)
            p1Next->SetDisplayListPrevious(p0);
        p0->SetDisplayListPrevious(p1Prev);
        if (p1Prev)
            p1Prev->SetDisplayListNext(p0);

        p1->SetDisplayListNext(p0Next);
        if (p0Next)
            p0Next->SetDisplayListPrevious(p1);
        p1->SetDisplayListPrevious(p0Prev);
        if (p0Prev)
            p0Prev->SetDisplayListNext(p1);
    }

    int nTemp = p0->GetDepth();
    p0->GetCharacterInst()->SetDepth(p1->GetDepth());
    p1->GetCharacterInst()->SetDepth(nTemp);

    // If either p0 or p1 were the head item, update the parent's first child (ARTIST's older form has no outer test:
    // 0x82AEE64C..0x82AEE67C compare the head with p0, then with p1)
    if (mpFirst != p0)
    {
        if (mpFirst == p1)
        {
            mpFirst = p0;
            AptCharacterInst::ItemFirstChildChanged(p0->GetDisplayListParent());
        }
    }
    else
    {
        mpFirst = p1;
        AptCharacterInst::ItemFirstChildChanged(p0->GetDisplayListParent());
    }

    p0->SetIsInserted();
    p1->SetIsInserted();
}
