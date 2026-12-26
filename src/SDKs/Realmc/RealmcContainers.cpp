#include "SDKs/Realmc/RealmcContainers.h"

#include <cstring>   // std::memcpy / std::memmove (the EASTL bodies' element moves)
#include <new>       // placement new (MessageList::DoCreateNode)

// ===========================================================================
// RealmcCore container instantiations -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// No DWARF: SHAPE and BODIES both come from the X360 asm. See RealmcContainers.h for the
// per-container layout maps. Every allocation routes through the shared Realmc backend
// (RealmcCore::allocator::allocate stamps the "RealmcCore::allocator" tag; frees go through
// g_pRealmcAllocator->Free), exactly like the sibling RealmcCore.cpp / RealmcAllocator64.cpp
// reconstructions.
// ===========================================================================

namespace RealmcCore
{

// The shared empty char16 singleton (X360 unk_8324FFF4). AllocateSelf seats an
// empty String16's begin/end here and its capEnd one char16 past it -- the two
// X360 globals unk_8324FFF4 / unk_8324FFF6 are exactly 2 bytes (one char16)
// apart, i.e. a single-element zero buffer, the EASTL empty-string terminator.
char16_t gRealmcEmptyString16[1] = { 0 };

// The char string's two members, basic_string<char, RealmcCore::allocator>. ARTIST emits them in another object than
// allocator::allocate, which stays a call (0x82B56254).
void RealmcString::AllocateSelf(std::size_t n)
{
    if (n > 1)
    {
        mpBegin  = static_cast<char*>(mAllocator.allocate(n, 0));
        mpEnd    = mpBegin;
        mpCapEnd = mpBegin + n;
    }
    else
    {
        mpBegin  = reinterpret_cast<char*>(gRealmcEmptyString16);
        mpEnd    = mpBegin;
        mpCapEnd = mpBegin + 1;
    }
}

// ARTIST 0x82B562A0 (basic_string::RangeInitialize).
void RealmcString::Assign(const char* pBegin, const char* pEnd)
{
    AllocateSelf(static_cast<std::size_t>(pEnd - pBegin) + 1);
    char* const pDestination = mpBegin;   // CharStringUninitializedCopy(pBegin, pEnd, mpBegin), expanded
    std::memcpy(pDestination, pBegin, static_cast<std::size_t>(pEnd - pBegin));
    mpEnd  = pDestination + (pEnd - pBegin);
    *mpEnd = 0;
}

// ---------------------------------------------------------------------------
// String16 special members -- the eastl::basic_string ctor/dtor the X360 folds
// inline into its owners (RealmcCore::Trc), de-inlined here (see RealmcContainers.h).
//
// The default ctor reproduces the empty-string stores the Trc copy ctor emits per
// option string (begin = end = &empty, capEnd = &empty + 1); the range ctor is the
// member copy-construction the Trc ctor does for mMessage (RangeInitialize); the
// destructor is the per-string free the Trc destructor loops over. The allocator
// name word is a stateless-allocator slot never read on this platform (AllocateSelf
// leaves it too); it is zeroed here for defined behaviour.
// ---------------------------------------------------------------------------
// eastl::destruct: the value's address stays in a register of its own in the two list teardowns (r30 at 0x82C46B8C).
template <typename T>
inline void destruct(T* p)
{
    p->T::~T();
}

// ---------------------------------------------------------------------------
// MessageList::DoClear @ 0x82C46770
//
//   for (node = sentinel.next; node != &sentinel; ) {
//     cur = node ; node = node->next ;
//     cur->value.~MessagePtr() ; backend->Free(cur, 16) ;
//   }
//
// The next link is read BEFORE the node is freed (matching the asm), so the walk
// survives the free. The X360 node size is 16; on the host `sizeof` is used so the
// backend frees the host-correct node footprint.
// ---------------------------------------------------------------------------
void MessageList::DoClear()
{
    MessageListNodeBase* pNode = mSentinel.mpNext;
    while (pNode != &mSentinel)
    {
        MessageListNode* pCur = static_cast<MessageListNode*>(pNode);
        pNode = pNode->mpNext;                              // advance before free
        pCur->maValue.MessagePtr::~MessagePtr();   // ARTIST 0x82C4679C calls the destructor directly (no vtable load)
        g_pRealmcAllocator->Free(pCur, sizeof(MessageListNode));
    }
}

// ---------------------------------------------------------------------------
// MessageList::DoErase @ 0x82C46110
//
//   node->prev->next = node->next ;                        (*a2[1] = *a2)
//   node->next->prev = node->prev ;                        ((*a2)[1] = a2[1])
//   node->value.~MessagePtr() ;                            (a2 + 8)
//   backend->Free(node, 16) ;
//
// The list `this` (a1) is unused -- the node carries its own links -- exactly as
// the X360 leaves r3 untouched.
// ---------------------------------------------------------------------------
void MessageList::DoErase(MessageListNode* pNode)
{
    pNode->mpPrev->mpNext = pNode->mpNext;
    pNode->mpNext->mpPrev = pNode->mpPrev;
    pNode->maValue.MessagePtr::~MessagePtr();   // direct, as in DoClear (ARTIST 0x82C46140)
    g_pRealmcAllocator->Free(pNode, sizeof(MessageListNode));
}

// ---------------------------------------------------------------------------
// MessageList::DoCreateNode
//
//   node = backend->Alloc(16, "RealmcCore::allocator", 0)   (vtable slot +8)
//   if (node + 8 != 0)                                          (placement-new guard)
//     construct MessagePtr at node + 8: install its vtable, AddRef rValue's
//     message (the interrupt-masked increment), store the message pointer
//   return node
//
// The 16-byte console node is sized with sizeof on the host. The list `this`
// is not read; the links are set by the caller's insert.
// ---------------------------------------------------------------------------
MessageListNode* MessageList::DoCreateNode(const MessagePtr& rValue)
{
    MessageListNode* pNode =
        static_cast<MessageListNode*>(mAllocator.allocate(sizeof(MessageListNode), 0));
    new (&pNode->maValue) MessagePtr(rValue);   // AddRefs the message: placement new tests this address itself (ARTIST 0x82C461B4)
    return pNode;
}

// ---------------------------------------------------------------------------
// ResponseList::DoCreateNode
//
//   node = backend->Alloc(24, "RealmcCore::allocator", 0)   (vtable slot +8)
//   if (node + 8 != 0)                                          (placement-new guard)
//     copy rValue.first into node + 8 (MessagePtr vtable, AddRef, store) and
//     rValue.second into node + 0x10 (the same, then the ResponsePtr vtable)
//   return node
//
// The 24-byte console node is sized with sizeof on the host. The list `this`
// is not read; the links are set by the caller's insert.
// ---------------------------------------------------------------------------
ResponseListNode* ResponseList::DoCreateNode(const MessageResponsePair& rValue)
{
    ResponseListNode* pNode =
        static_cast<ResponseListNode*>(mAllocator.allocate(sizeof(ResponseListNode), 0));
    new (&pNode->maValue) MessageResponsePair(rValue);   // AddRefs both objects: placement new tests this address itself (ARTIST 0x82C461B4)
    return pNode;
}

// ---------------------------------------------------------------------------
// ResponseList::DoClear
//
//   for (node = sentinel.next; node != &sentinel; ) {
//     cur = node ; node = node->next ;
//     cur->value.second.~ResponsePtr() ; cur->value.first.~MessagePtr() ;
//     backend->Free(cur, 24) ;
//   }
//
// The pair destructor runs second-then-first, exactly the console order (the
// ResponsePtr destructor is its vtable store followed by the shared MessagePtr
// teardown). The 24-byte console node is sized with sizeof on the host.
// ---------------------------------------------------------------------------
void ResponseList::DoClear()
{
    MessageListNodeBase* pNode = mSentinel.mpNext;
    while (pNode != &mSentinel)
    {
        ResponseListNode* pCur = static_cast<ResponseListNode*>(pNode);
        pNode = pNode->mpNext;                              // advance before free
        destruct(&pCur->maValue);
        g_pRealmcAllocator->Free(pCur, sizeof(ResponseListNode));
    }
}

// ---------------------------------------------------------------------------
// ResponseList::DoErase
//
//   node->prev->next = node->next ; node->next->prev = node->prev ;
//   node->value.second.~ResponsePtr() ; node->value.first.~MessagePtr() ;
//   backend->Free(node, 24) ;
// ---------------------------------------------------------------------------
void ResponseList::DoErase(ResponseListNode* pNode)
{
    pNode->mpPrev->mpNext = pNode->mpNext;
    pNode->mpNext->mpPrev = pNode->mpPrev;
    destruct(&pNode->maValue);
    g_pRealmcAllocator->Free(pNode, sizeof(ResponseListNode));
}

// ---------------------------------------------------------------------------
// ResponseList::erase
//
//   position = position->next ; DoErase(position->prev) ; return position
//
// The console returns the iterator by value through the hidden result slot.
// ---------------------------------------------------------------------------
ResponseList::iterator ResponseList::erase(iterator position)
{
    ++position;
    DoErase(static_cast<ResponseListNode*>(position.mpNode->mpPrev));
    return position;
}

} // namespace RealmcCore

namespace eastl
{

// ARTIST 0x82C46DE8: the in-place arm first (the value may come from the range that moves), then the reallocating one.
void vector<int, RealmcCore::allocator>::DoInsertValue(int* position, const int& value)
{
    if (mpEnd != mpCapacity)
    {
        const int* pValue = &value;
        if ((pValue >= position) && (pValue < mpEnd))
            ++pValue;
        ::new(mpEnd) int(*(mpEnd - 1));
        eastl::copy_backward(position, mpEnd - 1, mpEnd);
        *position = *pValue;
        ++mpEnd;
    }
    else
    {
        const unsigned int nPrevSize = static_cast<unsigned int>(mpEnd - mpBegin);
        const unsigned int nNewSize = GetNewCapacity(nPrevSize);
        int* const pNewData = DoAllocate(nNewSize);
        int* pNewEnd = eastl::uninitialized_copy_ptr(mpBegin, position, pNewData);
        ::new(pNewEnd) int(value);
        ++pNewEnd;
        pNewEnd = eastl::uninitialized_copy_ptr(position, mpEnd, pNewEnd);

        DoFree(mpBegin, static_cast<unsigned int>(mpCapacity - mpBegin));

        mpBegin = pNewData;
        mpEnd = pNewEnd;
        mpCapacity = pNewData + nNewSize;
    }
}

// ARTIST 0x82C470C8.
void vector<int, RealmcCore::allocator>::reserve(unsigned int n)
{
    if (n > static_cast<unsigned int>(mpCapacity - mpBegin))
    {
        int* const pNewData = DoRealloc(n, mpBegin, mpEnd);
        DoFree(mpBegin, static_cast<unsigned int>(mpCapacity - mpBegin));
        const ptrdiff_t nPrevSize = mpEnd - mpBegin;
        mpBegin = pNewData;
        mpEnd = pNewData + nPrevSize;
        mpCapacity = mpBegin + n;
    }
}

} // namespace eastl
