#include "SDKs/Realmc/RealmcContainers.h"

#include <cstring>   // std::memcpy / std::memmove (the EASTL bodies' element moves)
#include <new>       // placement new (MessageList::DoCreateNode)

// ===========================================================================
// RealmcCore container instantiations -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// No reference source / DWARF: SHAPE and BODIES both come from the X360 asm. See
// RealmcContainers.h for the per-container layout maps. Every allocation routes
// through the shared Realmc backend (RealmcCore::allocator::allocate stamps the
// "RealmcCore::allocator" tag; frees go through g_pRealmcAllocator->Free), exactly
// like the sibling RealmcCore.cpp / RealmcAllocator64.cpp reconstructions.
// ===========================================================================

namespace RealmcCore
{

// The shared empty char16 singleton (X360 unk_8324FFF4). AllocateSelf seats an
// empty String16's begin/end here and its capEnd one char16 past it -- the two
// X360 globals unk_8324FFF4 / unk_8324FFF6 are exactly 2 bytes (one char16)
// apart, i.e. a single-element zero buffer, the EASTL empty-string terminator.
static char16_t gRealmcEmptyString16[1] = { 0 };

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
String16::String16()
{
    mpBegin         = gRealmcEmptyString16;
    mpEnd           = gRealmcEmptyString16;
    mpCapEnd        = gRealmcEmptyString16 + 1;
}

String16::String16(const char16_t* pFirst, const char16_t* pLast)
{
    RangeInitialize(pFirst, pLast);   // seats begin/end/capEnd (allocates when non-empty)
}

// ---------------------------------------------------------------------------
// String16::String16(const char16_t*, const allocator&)
//
//   begin = end = capEnd = 0
//   copy the allocator                         (an empty body)
//   n = char16 count up to the terminating 0   (halfword scan)
//   RangeInitialize(pString, pString + n)
// ---------------------------------------------------------------------------
String16::String16(const char16_t* pString, const allocator& /*rAllocator*/)
{
    mpBegin         = 0;
    mpEnd           = 0;
    mpCapEnd        = 0;

    const char16_t* pEnd = pString;
    while (*pEnd != 0)
    {
        ++pEnd;
    }
    RangeInitialize(pString, pEnd);
}


// ---------------------------------------------------------------------------
// String16::AllocateSelf @ 0x82B55508
//
//   if (nCapacity <= 1) { begin = end = &empty ; capEnd = &empty + 1 }   (no alloc)
//   else { buf = allocate(2*nCapacity) ; begin = end = buf ; capEnd = buf + nCapacity }
//
// The X360 allocate call passes `this + 0xC` as the (stateless) allocator's
// implicit `this`; it is ignored, so the static adaptor is called directly. The
// small path never reassigns r3, so the X360 returns the container pointer there.
// ---------------------------------------------------------------------------
void* String16::AllocateSelf(unsigned int nCapacity)
{
    if (nCapacity <= 1u)
    {
        mpBegin  = gRealmcEmptyString16;
        mpEnd    = gRealmcEmptyString16;
        mpCapEnd = gRealmcEmptyString16 + 1;
        return this;                                        // X360 leaves r3 == this
    }

    char16_t* pBuffer =
        static_cast<char16_t*>(mAllocator.allocate(2u * nCapacity, 0));  // 2 bytes / char16
    mpBegin  = pBuffer;
    mpEnd    = pBuffer;
    mpCapEnd = pBuffer + nCapacity;                         // buf + 2*nCapacity bytes
    return pBuffer;
}

// ---------------------------------------------------------------------------
// String16::RangeInitialize @ 0x82B55580
//
//   count = (pLast - pFirst)           (X360: (a3 - a2) >> 1 over char16)
//   AllocateSelf(count + 1)
//   memcpy(mpBegin, pFirst, count * 2)
//   mpEnd = mpBegin + count ; mpBegin[count] = 0    (X360 sthx: 16-bit NUL store)
// ---------------------------------------------------------------------------
void String16::RangeInitialize(const char16_t* pFirst, const char16_t* pLast)
{
    const std::size_t nCount = static_cast<std::size_t>(pLast - pFirst);

    AllocateSelf(static_cast<unsigned int>(nCount) + 1u);

    std::memcpy(mpBegin, pFirst, nCount * sizeof(char16_t));
    mpEnd = mpBegin + nCount;
    *mpEnd = 0;                                             // NUL-terminate
}

// ---------------------------------------------------------------------------
// String16::erase @ 0x82B57758
//
//   if (pFirst != pLast) {
//     memmove(pFirst, pLast, ((mpEnd - pLast) + 1) * 2)    (tail incl. the NUL)
//     mpEnd -= (pLast - pFirst)
//   }
//   return pFirst;
// ---------------------------------------------------------------------------
char16_t* String16::erase(char16_t* pFirst, char16_t* pLast)
{
    if (pFirst != pLast)
    {
        const std::size_t nTail = static_cast<std::size_t>(mpEnd - pLast) + 1u;
        std::memmove(pFirst, pLast, nTail * sizeof(char16_t));
        mpEnd -= (pLast - pFirst);
    }
    return pFirst;
}

// ---------------------------------------------------------------------------
// String16::assign
//
//   n = pLast - pFirst ; size = mpEnd - mpBegin
//   if (n <= size) { memcpy(mpBegin, pFirst, 2n) ; erase(mpBegin + n, mpEnd) }
//   else           { memcpy(mpBegin, pFirst, 2*size) ; append(pFirst + size, pLast) }
//   return *this
// ---------------------------------------------------------------------------
String16& String16::assign(const char16_t* pFirst, const char16_t* pLast)
{
    const std::size_t nCount = static_cast<std::size_t>(pLast - pFirst);
    const std::size_t nSize  = static_cast<std::size_t>(mpEnd - mpBegin);

    if (nCount <= nSize)
    {
        std::memcpy(mpBegin, pFirst, nCount * sizeof(char16_t));
        erase(mpBegin + nCount, mpEnd);
    }
    else
    {
        std::memcpy(mpBegin, pFirst, nSize * sizeof(char16_t));
        append(pFirst + nSize, pLast);
    }
    return *this;
}

// ---------------------------------------------------------------------------
// String16::append
//
//   if (pFirst == pLast) return *this
//   n = pLast - pFirst ; size = mpEnd - mpBegin ; cap = (mpCapEnd - mpBegin) - 1
//   newSize = size + n
//   if (newSize > cap) {
//     grow   = cap > 8 ? 2 * cap : 8
//     length = max(grow, newSize) + 1
//     buf = allocate(2 * length)
//     memcpy(buf, mpBegin, 2 * size) ; memcpy(buf + size, pFirst, 2n)
//     buf[newSize] = 0
//     if ((mpCapEnd - mpBegin) > 1 && mpBegin) deallocate(mpBegin, 2 * (mpCapEnd - mpBegin))
//     mpBegin = buf ; mpEnd = buf + newSize ; mpCapEnd = buf + length
//   } else {
//     memcpy(mpEnd + 1, pFirst + 1, 2 * (n - 1))   ; everything but the first char
//     mpEnd[n] = 0 ; *mpEnd = *pFirst              ; the old terminator slot last
//     mpEnd += n
//   }
// ---------------------------------------------------------------------------
String16& String16::append(const char16_t* pFirst, const char16_t* pLast)
{
    if (pFirst == pLast)
    {
        return *this;
    }

    const std::size_t nCount    = static_cast<std::size_t>(pLast - pFirst);
    const std::size_t nSize     = static_cast<std::size_t>(mpEnd - mpBegin);
    const std::size_t nCapacity = static_cast<std::size_t>(mpCapEnd - mpBegin) - 1u;
    const std::size_t nNewSize  = nSize + nCount;

    if (nNewSize > nCapacity)
    {
        std::size_t nGrow = 8u;
        if (nCapacity > 8u)
        {
            nGrow = 2u * nCapacity;
        }
        const std::size_t nLength = ((nGrow < nNewSize) ? nNewSize : nGrow) + 1u;

        char16_t* pNew = static_cast<char16_t*>(
            mAllocator.allocate(nLength * sizeof(char16_t), 0));
        std::memcpy(pNew, mpBegin, nSize * sizeof(char16_t));
        char16_t* pNewEnd = pNew + nSize;
        std::memcpy(pNewEnd, pFirst, nCount * sizeof(char16_t));
        pNewEnd += nCount;
        *pNewEnd = 0;

        const std::ptrdiff_t nOldCapacity = mpCapEnd - mpBegin;
        if (nOldCapacity > 1 && mpBegin)
        {
            mAllocator.deallocate(mpBegin,
                                  static_cast<std::size_t>(nOldCapacity) * sizeof(char16_t));
        }

        mpBegin  = pNew;
        mpEnd    = pNewEnd;
        mpCapEnd = pNew + nLength;
    }
    else
    {
        std::memcpy(mpEnd + 1, pFirst + 1,
                    static_cast<std::size_t>(pLast - (pFirst + 1)) * sizeof(char16_t));
        mpEnd[nCount] = 0;
        *mpEnd = *pFirst;
        mpEnd += nCount;
    }
    return *this;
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
    if (pNode)
    {
        new (&pNode->maValue) MessagePtr(rValue);   // AddRefs the message
    }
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
    if (pNode)
    {
        new (&pNode->maValue) MessageResponsePair(rValue);   // AddRefs both objects
    }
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
        pCur->maValue.~MessageResponsePair();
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
    pNode->maValue.~MessageResponsePair();
    g_pRealmcAllocator->Free(pNode, sizeof(ResponseListNode));
}

// ---------------------------------------------------------------------------
// ResponseList::erase
//
//   position = position->next ; DoErase(position->prev) ; return position
//
// The console returns the iterator by value through the hidden result slot.
// ---------------------------------------------------------------------------
MessageListNodeBase* ResponseList::erase(MessageListNodeBase* pPosition)
{
    pPosition = pPosition->mpNext;
    DoErase(static_cast<ResponseListNode*>(pPosition->mpPrev));
    return pPosition;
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
