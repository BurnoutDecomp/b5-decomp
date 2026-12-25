#pragma once

// ===========================================================================
// EATech Apt -- AptPseudoDisplayList (the interpreter's pseudo display list).
//
// AptPseudoDisplayList is the doubly-linked display list APT builds while
// interpreting a movie's temporary-frame place/remove commands (AptMovie::
// DoTemporaryFrameControls, AptCIH::jumpToFrame). Each entry is an
// AptPseudoCIH_t node (the 20-byte pseudo character-instance header already
// homed in AptPseudoCIH.h); the list keeps them ordered by its signed
// placement depth and pool-allocates/frees them through the shared Apt DOGMA pool.
//
// NO reference/DWARF exists. SHAPE is reconstructed STRICTLY from the X360
// ARTIST.XEX pseudocode/asm of the five owned methods plus the FindInst callee:
//     AptPseudoDisplayList::AptPseudoDisplayList @ 0x82AE5B10  (ctor)
//     AptPseudoDisplayList::ClearList            @ 0x82AEAFC8
//     AptPseudoDisplayList::Insert               @ 0x82AEE4D0
//     AptPseudoDisplayList::Remove               @ 0x82AEB018
//     AptPseudoDisplayList::~AptPseudoDisplayList @ 0x82AECBF0
//
// LAYOUT (8 bytes; ctor stores *this = head node, this[1] = owner):
//   +0x00  mpHead   AptPseudoCIH_t*  a zeroed 20-byte sentinel/head node, pool-
//                                     allocated by the ctor (all 5 dwords zeroed)
//   +0x04  mpOwner  AptCIH*          the owning node (ctor arg a2)
//
// The list links live INSIDE each AptPseudoCIH_t node (AptPseudoCIH.h):
//   node +0x0C  mpNext     forward link
//   node +0x10  mpPrev     back link
// ClearList/dtor walk mpHead->mpNext; Insert/Remove splice on mpNext/mpPrev.
//
// This is vendor/SDK code reconstructed in its canonical Apt home. Per
// CXX_NAMING_CONVENTIONS.md the EA SDK identifiers (AptPseudoDisplayList,
// ClearList/Insert/Remove/FindInst) are kept verbatim.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptPseudoCIH.h"   // AptPseudoCIH_t (the node), gpAptPseudoDataPool
#include "SDKs/EATech/Apt/DogmaAllocator.h"          // DOGMA_PoolManager

// ---------------------------------------------------------------------------
// The shared DOGMA pool the 20-byte display-list nodes are allocated from. The
// X360 loads it from off_8324D808 (the same slot AptPseudoCIH.h / AptValueVector
// / AptSingleListPolicy reference). gpAptPseudoDataPool (declared in
// AptPseudoCIH.h) IS that slot -- constructed + wired by AptInit's
// AptAllocatorInitialize @0x82ADD118 -- reused here by name so the same
// underlying pool object backs every Apt family.
// ---------------------------------------------------------------------------

struct AptCIH;

class AptPseudoDisplayList
{
public:

    // ctor @ 0x82AE5B10 -- pool-allocate a zeroed 20-byte head node and store the
    // owner. X360: mpHead = Allocate(pool, 20) (all 5 dwords zeroed on success,
    // or null), this[1] = a2. Returns *this in the fastcall convention.
    explicit AptPseudoDisplayList(AptCIH* lpOwner);

    // dtor @ 0x82AECBF0 -- ClearList() the chained nodes, then destroy + free the
    // head node itself (its three leading dwords are cleared by ~AptPseudoCIH_t
    // and the 20-byte block is returned to the pool).
    ~AptPseudoDisplayList();

    // ARTIST's jumpToFrame allocates the scratch list from the Apt data pool and returns the sized block to it
    // (0x82B0BDD8 Allocate(pool, 8) before the constructor, 0x82B0BEAC Deallocate(pool, p, 8) after the destructor): the
    // class's operator new / sized operator delete, as AptPseudoCIH_t has them.
    static void* operator new(size_t luSize)
    {
        return gpAptPseudoDataPool->Allocate(luSize);
    }
    static void operator delete(void* lpList, size_t luSize)
    {
        gpAptPseudoDataPool->Deallocate(lpList, luSize);
    }

    // ClearList @ 0x82AEAFC8 -- walk mpHead->mpNext, destroying (~AptPseudoCIH_t)
    // and freeing each node (20 bytes) until the chain ends. Does not touch the
    // head node (only its successors are real entries).
    void ClearList();

    // Insert @ 0x82AEE4D0 -- find the insertion slot for lpNode by its signed
    // depth (lpNode->mnDepth, read at node+0x08), evicting any existing entry
    // at the same depth (Remove), then splice lpNode after the predecessor that
    // FindInst returns.
    void Insert(AptPseudoCIH_t* pItem);

    // The reference's Insert(pPrev, pNewItem) (AptDisplayList.cpp:419): splice pNewItem in after pPrev. ARTIST holds no
    // copy of it; Insert(pItem) expands it in both arms (0x82AEE520..0x82AEE544), so it is header-inline.
    void Insert(AptPseudoCIH_t* pPrev, AptPseudoCIH_t* pNewItem)
    {
        pNewItem->SetDisplayListNext(pPrev->GetDisplayListNext());
        pNewItem->SetDisplayListPrevious(pPrev);

        if (pNewItem->GetDisplayListNext())
        {
            pNewItem->GetDisplayListNext()->SetDisplayListPrevious(pNewItem);
        }
        pNewItem->GetDisplayListPrevious()->SetDisplayListNext(pNewItem);
    }

    // Remove @ 0x82AEB018 -- unlink lpNode from the doubly-linked list (fix up its
    // neighbours' mpPrev/mpNext), destroy it (~AptPseudoCIH_t) and free the 20-byte
    // block back to the pool.
    void Remove(AptPseudoCIH_t* lpNode);

    // FindInst @ 0x82AD99A0 -- find the existing node and splice predecessor
    // for the signed placement depth.
    void FindInst(s32 liDepth, AptPseudoCIH_t** ppPred, AptPseudoCIH_t** ppExisting);

    // The reference's GetFirstItem / GetParentSprite: the head node's successor and the owning node. mergeState reads
    // them as lwz 0(r26) / lwz 0xc(head) (0x82B0B460..0x82B0B468) and 4(r26) (0x82B0B660).
    APT_EXPORT AptPseudoCIH_t* GetFirstItem() const { return mpHead->mpNext; }
    APT_EXPORT AptCIH*         GetParentSprite() const { return mpOwner; }

    AptPseudoCIH_t* mpHead;    // +0x00 zeroed sentinel/head node
    AptCIH*         mpOwner;   // +0x04 owning node (ctor arg)
};
