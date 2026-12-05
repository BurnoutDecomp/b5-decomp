#ifndef SDKS_PACKAGES_ICE_ICEMEMORY_HPP
#define SDKS_PACKAGES_ICE_ICEMEMORY_HPP

#include "types.hpp"
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"   // CgsMemory::HeapMalloc (base + embedded edit heap)
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT (bTList<T>::iterator::operator++)

// ICETimer::Update's parameter (DWARF ICETimer.hpp:41, `const TimerStatusInterface *`) is the game's
// CgsSystem timer-status interface; pointer-only here, its home is included by the TU that bodies Update.
namespace CgsSystem { class TimerStatusInterface; }

// ============================================================================
// SDKs/Packages/ICE/ICEMemory.hpp
//
// The real ICE memory manager (was a keystone minimal stub -- a fake
// ICEMemoryManager with a lone mEditHeap -- seeded during the ICEData keystone;
// this replaces it with the attested layout).
//
// ICE::ICEMemory IS-A CgsMemory::HeapMalloc (DWARF: struct ICEMemory : public
// HeapMalloc) AND embeds a SECOND HeapMalloc at +0x520, proven by the X360 asm:
//   * Construct(buffer, size): HeapMalloc::Construct(this, buffer, size) builds
//     the BASE heap (offset 0) over the caller block, then allocates a 1.75 MB
//     "ICE Debug Memory" block and HeapMalloc::Construct(this+0x520, block, 1.75M)
//     builds the embedded edit heap (mEditHeap).
//   * GetMemory(size): HeapMalloc::Malloc(this+0x520, size, 4) -- allocates from
//     mEditHeap, the +0x520 heap (NOT the base heap at offset 0).
//   * ICETake::FreeEditBuffer frees the edit buffer with
//     HeapMalloc::Free(this+0x520, block) -- the SAME mEditHeap.
// So the global dword_82FB62C0 is an ICE::ICEMemory* (named ICE::spICEMemory in
// the DWARF), and +0x520 is mEditHeap -- the embedded edit heap that GetMemory
// allocates from and FreeEditBuffer frees to. sizeof(HeapMalloc) == 0x520 places
// mEditHeap exactly at +0x520.
// ============================================================================

namespace ICE
{

// ---------------------------------------------------------------------------
// Forward declarations for the ICEPointers bundle members that are referenced
// by POINTER only (so an incomplete type is sufficient -- this avoids pulling
// the ICEFile / ICEActionQueue / ICECameraAnchor / ICETimer / ICEData headers
// into the ICEMemory vocabulary). Their real homes:
//   ICEFileHandler  -> SDKs/Packages/ICE/ICEFile.hpp
//   ActionQueue     -> SDKs/Packages/ICE/ICEActionQueue.hpp (ICE::ActionQueue)
//   ICECameraAnchor -> SDKs/Packages/ICE/ICECamera* (not yet reconstructed)
//   IResourceManager-> SDKs/Packages/ICE/ICEData.hpp (defined there; fwd here)
// ICETimer is fully modelled below (it is small and DWARF-complete).
// ---------------------------------------------------------------------------
class ICEFileHandler;
class ActionQueue;
struct ICECameraAnchor;   // DWARF `struct ICE::ICECameraAnchor` (ICECameraMover.hpp:62); defined in ICECameraMover.h
struct IResourceManager;

// ---------------------------------------------------------------------------
// ICE::ICETimer (DWARF SDKs/Packages/ICE/ICETimer.hpp:33). The ICE camera-system
// frame clock: holds the current per-frame timestep that the take-playback math
// scales by. Its sole data member mfTimestep sits at offset 0 -- the X360
// ICEManager::Update reads `*mpTimer` (i.e. mpTimer->mfTimestep / GetTimestep())
// as the playback time delta. Modelled fully from the DWARF (3 methods + 1 field);
// only GetTimestep carries an inline body, the rest are declaration-only.
//
// The Update parameter is CgsSystem::TimerStatusInterface (forward-declared at the top of this file).
// ---------------------------------------------------------------------------

struct ICETimer
{
private:
    f32 mfTimestep;   // @0x00  current per-frame timestep (seconds)

public:
    // ⭐ BODIED 2026-09-27 (OWNERLIST lane L5). Neither has an ARTIST symbol: the console inlines both into
    // their one caller each. Construct is ICEWrapper::Construct's `stfsx f0(0.0), this, 0x9B20` @0x82533B3C;
    // Update is ICEWrapper::Update's `lfs f0, 8(status) ; lfs f13, 4(status) ; fmuls ; stfsx this+0x9B20`
    // @0x825401B0..0x825401C4 -- its body is in SDKs/Packages/ICE/ICEWrapper_wG_11.cpp beside that caller
    // (it needs the timer-status home).
    void Construct() { mfTimestep = 0.0f; }
    void Update(const CgsSystem::TimerStatusInterface* lpStatus);

    f32  GetTimestep() const { return mfTimestep; }
};

struct ICEMemory;   // defined below (the manager itself can appear in the bundle)

struct ICEPointers
{
    ICEMemory*                   mpICEMemory;        // @0x00  (a2[0])
    ICEFileHandler*              mpICEFileHandler;   // @0x04  (a2[1])
    ActionQueue*                 mpActionQueue;      // @0x08  (a2[2])
    ICECameraAnchor*             mpICECameraAnchor;  // @0x0C  (a2[3])
    ICETimer*                    mpICETimer;         // @0x10  (a2[4])
    const IResourceManager*      mpResourceManager;  // @0x14  (a2[5])

    // DWARF ICEMemory.hpp:87. ⭐ BODIED 2026-09-27 (OWNERLIST lane L5) as the six stores its one console
    // caller inlines: ICEWrapper::Prepare @0x8253DD90 fills the stack bundle at 0x8253DE7C..0x8253DEA8.
    void Construct(ICEFileHandler* lpFileHandler,
                   ActionQueue* lpActionQueue,
                   ICEMemory* lpICEMemory,
                   ICECameraAnchor* lpCameraAnchor,
                   ICETimer* lpTimer,
                   const IResourceManager* lpResourceManager)
    {
        mpICEMemory       = lpICEMemory;
        mpICEFileHandler  = lpFileHandler;
        mpActionQueue     = lpActionQueue;
        mpICECameraAnchor = lpCameraAnchor;
        mpICETimer        = lpTimer;
        mpResourceManager = lpResourceManager;
    }
};

// ============================================================================
// The ICE intrusive doubly-linked list family (DWARF: SDKs/Packages/ICE/
// ICEMemory.hpp:105-402). This is the canonical mirrored home for bNode / bList /
// bTNode<T> / bTList<T> and the bTList<T>::iterator that walks the take list.
//
// Reconstructed minimally to support the bTList<ICETakeData>::iterator TU (the
// post-increment operator++ at X360 0x82531338, the iterator over the ICE take
// list). Only the layout pieces and the one comparison target (EndOfList) that the
// iterator needs are fleshed out; the rest of the list API is declaration-only
// (the per-TU `cl /c` gate does not link, and these bodies live in the ICEMemory
// body phase / are inlined at their use sites).
// ============================================================================

// ARTIST's assert site string (0x8207B190) for the iterator's checks below.
#define CGS_ARTIST_ICEMEMORY_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\ice\\ICEMemory.hpp"

// bNode (DWARF ICEMemory.hpp:105). The intrusive node base: Next @+0, Prev @+4.
// ICETakeData chains through this 8-byte base (its Next is at offset 0, which the
// iterator advance reads as `node->Next`).
struct bNode
{
    bNode* Next;   // @+0
    bNode* Prev;   // @+4

    void   Construct()
    {
        Next = 0;
        Prev = 0;
    }

    // Remaining node operations.
    void   Destruct();
    bNode* GetNext() const { return Next; }
    bNode* GetPrev() const { return Prev; }
    // The reference header's bodies (ARTIST inlines all of them: no symbol for any).
    bNode* Remove()
    {
        bNode* lpNextNode = Next;
        bNode* lpPrevNode = Prev;
        lpPrevNode->Next = lpNextNode;
        lpNextNode->Prev = lpPrevNode;
        return this;
    }
    bNode* AddAfter(bNode* lpInsertPoint)
    {
        bNode* lpNewPrev = lpInsertPoint;
        bNode* lpNewNext = lpInsertPoint->Next;
        lpNewPrev->Next = this;
        lpNewNext->Prev = this;
        Prev = lpNewPrev;
        Next = lpNewNext;
        return this;
    }

    // DWARF ICEMemory.hpp:105 family: ICEMemory.hpp:141 / :142 list the locals new_prev / new_next, and ARTIST inlines it
    // (CreateNewTake 0x8253E020..0x8253E03C: the old tail's Next, the sentinel's Prev, then the node's own links).
    inline bNode* AddBefore(bNode* lpInsertPoint);
};

inline bNode* bNode::AddBefore(bNode* lpInsertPoint)
{
    bNode* lpNewPrev = lpInsertPoint->Prev;
    bNode* lpNewNext = lpInsertPoint;
    lpNewPrev->Next = this;
    lpNewNext->Prev = this;
    Next = lpNewNext;
    Prev = lpNewPrev;
    return this;
}

// bList (DWARF ICEMemory.hpp:191). The intrusive list head. HeadNode is the first
// member (offset 0), so EndOfList() -- the past-the-end sentinel -- is &HeadNode,
// i.e. the list pointer reinterpreted as a node. The iterator only COMPARES its
// _Ptr against EndOfList().
struct bList
{
private:
    bNode HeadNode;                          // @+0  sentinel node (head/tail ring)
    s32   TraversebList(bNode* lpNode);

public:
    // --- DECLARE-ONLY (bodies in the ICEMemory body phase) ---
    // The reference header's bodies: the head node links to itself (empty ring).
    void   Construct() { HeadNode.Next = &HeadNode; HeadNode.Prev = &HeadNode; }
    void   InitList()  { HeadNode.Next = &HeadNode; HeadNode.Prev = &HeadNode; }
    bool   IsEmpty() const { return (HeadNode.GetNext() == &HeadNode); }

    // BODIED as the HEADER INLINE the console emits (2026-08-01). EndOfList has NO
    // standalone symbol anywhere in the X360 ARTIST export set: every call site expands
    // to the sentinel's ADDRESS with no `bl`. ICEAuthor::FindEditedTakeFromGuid
    // @0x82531878 is the attestation -- it walks the edited-take list and compares the
    // cursor against `r28 = author + 0xF48`, the list head itself, i.e. &HeadNode taken
    // in place; the same expansion appears inside the iterator's own assert (the
    // "_Ptr && _Lst && _Ptr!=_Lst->EndOfList()" tripwire at ICEMemory.hpp:368, which
    // fires a plain register compare, not a call). HeadNode is the first member, so the
    // sentinel IS the list pointer reinterpreted as a node -- which is exactly what the
    // console computes.
    bNode* EndOfList() { return &HeadNode; }
    bNode* GetHead() const { return HeadNode.GetNext(); }
    bNode* GetTail() const { return HeadNode.GetPrev(); }
    bNode* GetByPos(s32 liPos);
    bNode* GetNextCircular(bNode* lpNode);
    bNode* GetPrevCircular(bNode* lpNode);
    bNode* AddHead(bNode* lpNode) { return lpNode->AddAfter(&HeadNode); }
    bNode* AddTail(bNode* lpNode) { return lpNode->AddBefore(&HeadNode); }
    bNode* AddBefore(bNode* lpAt, bNode* lpNode) { return lpNode->AddBefore(lpAt); }
    bNode* AddAfter(bNode* lpAt, bNode* lpNode) { return lpNode->AddAfter(lpAt); }
    bNode* Remove(bNode* lpNode) { return lpNode->Remove(); }
    bNode* RemoveHead() { return GetHead()->Remove(); }
    bNode* RemoveTail() { return GetTail()->Remove(); }
    void   AddTail(bList* lpList);
    void   AddHead(bList* lpList);
    bNode* GetNode(s32 liIndex);
    s32    GetNodeNumber(bNode* lpNode);
    s32    IsInList(bNode* lpNode);
    s32    CountElements();
    bNode* AddSorted(s32 (*lpfnCompare)(bNode*, bNode*), bNode* lpNode);
    void   Sort(s32 (*lpfnCompare)(bNode*, bNode*));

private:
    void   MergeSort(s32 (*lpfnCompare)(bNode*, bNode*));
};

// bTNode<T> (DWARF ICEMemory.hpp:166). Typed intrusive node: IS-A bNode, exposes the
// node API with T* return types. Adds no data (same 8-byte Next/Prev layout). A type
// T that lives in a bTList<T> derives from bTNode<T>.
template< class Type >
struct bTNode : public bNode
{
    void  Construct() { bNode::Construct(); }
    void  Destruct();
    Type* GetNext() { return static_cast<Type*>(bNode::GetNext()); }
    Type* GetPrev() { return static_cast<Type*>(bNode::GetPrev()); }
    Type* Remove() { return static_cast<Type*>(bNode::Remove()); }
    Type* AddAfter(Type* lpInsertPoint) { return static_cast<Type*>(bNode::AddAfter(lpInsertPoint)); }
    Type* AddBefore(Type* lpInsertPoint) { return static_cast<Type*>(bNode::AddBefore(lpInsertPoint)); }
};

// bTList<T> (DWARF ICEMemory.hpp:298). Typed intrusive list: IS-A bList, exposes the
// list API with T* and the begin/end iterators. The nested iterator is the cursor the
// take-list walk uses.
template< class Type >
struct bTList : public bList
{
    typedef Type*         value_type;
    typedef value_type&   reference;

    // ------------------------------------------------------------------------
    // bTList<T>::iterator. A forward cursor over the intrusive list: { _Ptr, _Lst }.
    //   _Ptr @+0  current node
    //   _Lst @+4  owning list (used to find EndOfList() / the past-the-end sentinel)
    // Shaped after the reference header's iterator: ARTIST FindEditedTakeFromGuid
    // 0x82531878 inlines operator!= (the `_Lst==rhs._Lst` check, line 362) and operator*
    // (validate(), line 368) and calls the post-increment out of line (0x82531338, which
    // opens with the same validate() check).
    // ------------------------------------------------------------------------
    class iterator
    {
    public:
        iterator(value_type lpPtr, bList* lpList) : _Ptr(lpPtr), _Lst(lpList) {}
        iterator() : _Ptr(0), _Lst(0) {}

        iterator operator++(int)
        {
            validate();
            iterator lTmp(*this);
            _Ptr = _Ptr->GetNext();
            return lTmp;
        }

        reference operator*()
        {
            validate();
            return _Ptr;
        }

        bool operator==(const iterator& lrRhs) const
        {
            CGS_ASSERT_AT(_Lst == lrRhs._Lst, "_Lst==rhs._Lst", CGS_ARTIST_ICEMEMORY_FILE, 361);
            return _Ptr == lrRhs._Ptr;
        }

        bool operator!=(const iterator& lrRhs) const
        {
            CGS_ASSERT_AT(_Lst == lrRhs._Lst, "_Lst==rhs._Lst", CGS_ARTIST_ICEMEMORY_FILE, 362);
            return _Ptr != lrRhs._Ptr;
        }

    private:
        void validate()
        {
            CGS_ASSERT_AT(_Ptr && _Lst && _Ptr != _Lst->EndOfList(),
                "_Ptr && _Lst && _Ptr!=_Lst->EndOfList()", CGS_ARTIST_ICEMEMORY_FILE, 368);
        }

    public:
        value_type _Ptr;     // @+0  current node
        bList*     _Lst;     // @+4  owning list
    };

    struct reverse_iterator;

    // EndOfList() / GetHead() -- the typed accessors the iterator's begin()/end() use.
    Type* EndOfList() { return static_cast<Type*>(bList::EndOfList()); }
    Type* GetHead() const { return static_cast<Type*>(bList::GetHead()); }
    Type* GetTail() const { return static_cast<Type*>(bList::GetTail()); }
    Type* AddHead(bNode* lpNode)   { return static_cast<Type*>(bList::AddHead(lpNode)); }
    Type* AddTail(bNode* lpNode)   { return static_cast<Type*>(bList::AddTail(lpNode)); }
    Type* Remove(bNode* lpNode)    { return static_cast<Type*>(bList::Remove(lpNode)); }
    Type* RemoveHead()             { return static_cast<Type*>(bList::RemoveHead()); }
    Type* RemoveTail()             { return static_cast<Type*>(bList::RemoveTail()); }

    iterator begin() { return iterator(GetHead(), this); }
    iterator end()   { return iterator(EndOfList(), this); }

    // --- DECLARE-ONLY (the rest of the typed list API; bodies in the body phase) ---
    void  Destruct();
    void  DeleteAllElements();
};

// The ICE memory manager. The base CgsMemory::HeapMalloc (offset 0) is the ICE
// general heap; mEditHeap (offset +0x520) is the dedicated edit-buffer heap that
// ICETake's edit path allocates from / frees to.
struct ICEMemory : public CgsMemory::HeapMalloc
{
    // X360 +0x520: the edit-buffer heap (ICETakeData home). GetMemory allocates
    // from it; ICETake::FreeEditBuffer frees to it.
    CgsMemory::HeapMalloc mEditHeap;

    // Build the base heap over [lpBuffer, lpBuffer+lnBufferSize), then build the
    // embedded edit heap over a freshly allocated debug-memory block. X360 0x82533468.
    void  Construct(void* lpBuffer, s32 lnBufferSize);
    // Allocate luSize bytes from the embedded edit heap (mEditHeap). X360 0x8252CC80.
    void* GetMemory(u32 luSize);
    // Free a block previously returned by GetMemory back to the edit heap.
    void  FreeMemory(void* lpMemory);
};

// The ICE memory-manager singleton (X360 dword_82FB62C0). DWARF: ICE::spICEMemory.
// Defined out-of-line by the ICE memory TU; the per-TU cl /c gate does not link.
extern ICEMemory* spICEMemory;

} // namespace ICE

#endif // SDKS_PACKAGES_ICE_ICEMEMORY_HPP
