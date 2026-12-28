#pragma once

// ===========================================================================
// SDKs/Realmc/RealmcContainers.h
//
// The EASTL container instantiations that the X360 build parameterises on the
// custom `RealmcCore::allocator` (RealmcCore.h). IDA lumps every member of these
// instances under one mangled prefix (`RealmcCore::allocator<...>`), so this TU
// is a grab-bag of FOUR distinct containers, homed together here because they
// share the one allocator backend and no other file owns them:
//
//   * String16 == eastl::basic_string<char16_t, RealmcCore::allocator>
//         RealmcCore::allocator<>::AllocateSelf     @ 0x82B55508
//         RealmcCore::allocator<>::RangeInitialize  @ 0x82B55580
//         RealmcCore::allocator<>::erase            @ 0x82B57758
//   * MessageList == eastl::list<RealmcCore::MessagePtr, RealmcCore::allocator>
//         RealmcCore::allocator<>::DoClear          @ 0x82C46770
//         RealmcCore::allocator<>::DoErase          @ 0x82C46110
//   * eastl::vector<int, RealmcCore::allocator>
//         RealmcCore::allocator<>::DoInsertValue    @ 0x82C46DE8
//         RealmcCore::allocator<>::reserve          @ 0x82C470C8
//
// plus the members whose export names are cut short: the String16 C-string
// constructor, assign and append; MessageList::DoCreateNode; and the
// ResponseList (list of pair<MessagePtr, ResponsePtr>) DoClear / DoErase /
// erase.
//
// These are the container bodies the Wave-2 RealmcCore::MessageQueue TU blocked
// on (its list nodes route through MessageList::DoClear / DoErase). There is no DWARF for this TU,
// so SHAPE and BODIES both come from the X360 pseudocode + asm (BURNOUT_X360_ARTIST.XEX). `Realmc`
// is a vendor boundary, so its identifiers are preserved per the naming convention; every
// allocation routes through RealmcCore::allocator / g_pRealmcAllocator, exactly like the sibling
// RealmcCore.cpp / RealmcAllocator64.cpp reconstructions.
//
// POINTER-WIDTH NOTE (same rule as every recon). The X360 element/pointer math
// (`>>1` for 2-byte char16, `>>2` for 4-byte int/pointer, node free size 16) is
// over 4-byte pointers; on the 64-bit host the same logical counts are recovered
// by named-member pointer arithmetic and `sizeof`, so the byte spans differ but
// the element counts / links are identical. Members are reached BY NAME; the
// X360-absolute offsets in the comments are documentation, not host asserts.
// ===========================================================================

#include <cstddef>
#include <cstring>
#include "types.hpp"

#include <new>
#include "SDKs/EATech/include/EASTL/algorithm.h"   // eastl::copy_backward
#include "SDKs/EATech/include/EASTL/memory.h"      // eastl::uninitialized_copy_ptr
#include "SDKs/Realmc/RealmcCore.h"   // RealmcCore::allocator / g_pRealmcAllocator / MessagePtr

namespace RealmcCore
{

// ---------------------------------------------------------------------------
// String16 -- eastl::basic_string<char16_t, RealmcCore::allocator>.
//
// LAYOUT (from the AllocateSelf / RangeInitialize store offsets; dword index n
// == X360 byte +0x4*n):
//   +0x00  mpBegin   (a1[0]) -- start of the char16 buffer (or the shared empty
//                              singleton gRealmcEmptyString16 when empty)
//   +0x04  mpEnd     (a1[1]) -- one past the last char16 (the NUL terminator)
//   +0x08  mpCapEnd  (a1[2]) -- one past the allocated char16 buffer
//   +0x0C  allocator name word -- AllocateSelf passes `this+0xC` as the (stateless)
//                              allocator's implicit `this`; kept for layout.
// ---------------------------------------------------------------------------
class String16
{
public:
    // @ 0x82B55508 -- when nCapacity <= 1, point begin/end at the shared empty
    //                 char16 singleton and capEnd one char16 past it (no alloc);
    //                 otherwise allocate nCapacity char16 through the backend and
    //                 seat begin = end = buffer, capEnd = buffer + nCapacity.
    void AllocateSelf(unsigned int nCapacity);
    void AllocateSelf();

    // @ 0x82B55580 -- initialise from the [pFirst, pLast) char16 range: reserve
    //                 (count + 1) via AllocateSelf, copy the range, set mpEnd and
    //                 NUL-terminate at mpEnd.
    void RangeInitialize(const char16_t* pFirst, const char16_t* pLast);

    // @ 0x82B57758 -- erase [pFirst, pLast): move the tail (incl. the NUL) down
    //                 onto pFirst and shrink mpEnd. Returns pFirst.
    char16_t* erase(char16_t* pFirst, char16_t* pLast);

    // ---- special members ----------------------------------------------------
    // The eastl::basic_string ctor/dtor the X360 folds inline into its owners
    // (e.g. RealmcCore::Trc's copy ctor / destructor), de-inlined here so those
    // owners construct/destroy their String16 members BY NAME instead of poking
    // the {begin,end,capEnd} words directly.

    // Default -- the empty string: begin = end = the shared empty char16 singleton
    // and capEnd one char16 past it (exactly the small path of AllocateSelf(1); no
    // allocation). This is the state the Trc copy ctor seats each option string in.
    // ARTIST 0x82B57820, called with a named allocator in XenonRunnableTask::GetCardName (0x82B57D0C..0x82B57D18).
    explicit String16(const allocator& rAllocator = allocator("EASTL basic_string"));

    // Range copy -- construct directly from the [pFirst, pLast) char16 range via
    // RangeInitialize (allocates when the range is non-empty). Backs a String16
    // member that is copy-constructed from another (the Trc mMessage member).
    String16(const char16_t* pFirst, const char16_t* pLast);

    // C-string constructor (eastl::basic_string(const value_type*, const
    // allocator_type&)): zero the three pointers, copy the allocator (an empty
    // body), then RangeInitialize over [pString, pString + length), where the
    // length is a char16 scan to the terminating zero. Used by the card-label
    // read (XenonRunnableTask), the Trc value constructor and the task bodies.
    // The default is EASTL_BASIC_STRING_DEFAULT_ALLOCATOR: ARTIST names a fresh allocator at each call (0x82B55C04, 0x82B57334).
    String16(const char16_t* pString, const allocator& rAllocator = allocator("EASTL basic_string"));

    // Copy constructor (eastl::basic_string(const basic_string&)): a fresh buffer
    // through RangeInitialize over rOther's range, never a shared one.
    String16(const String16& rOther)
        : mpBegin(0), mpEnd(0), mpCapEnd(0), mAllocator(rOther.mAllocator)
    {
        RangeInitialize(rOther.mpBegin, rOther.mpEnd);
    }

    // Copy assignment (the inlined basic_string operator=): assign(other's
    // range) unless rOther is this string.
    String16& operator=(const String16& rOther)
    {
        if (&rOther != this)
            assign(rOther.mpBegin, rOther.mpEnd);
        return *this;
    }

    // Free the owned heap buffer when the string holds one -- capacity > 1 char16
    // AND begin is a real allocation (not the empty singleton / null). Matches the
    // X360 inlined ~String16: v5 = (capEnd - begin) >> 1; if (v5 > 1 && begin) free.
    // Header code: ARTIST expands it at its call sites (0x82B556D4..0x82B556FC), with deallocate on the allocator.
    ~String16()
    {
        DeallocateSelf();
    }

    // eastl::basic_string::DeallocateSelf.
    void DeallocateSelf()
    {
        if ((mpCapEnd - mpBegin) > 1)
            DoFree(mpBegin, static_cast<std::size_t>(mpCapEnd - mpBegin));
    }

    // eastl::basic_string::DoFree, the null test of its own: ARTIST tests the pointer in cr0 (0x82B55614), the form an
    // inlined parameter takes.
    void DoFree(char16_t* pBlock, std::size_t nCount)
    {
        if (pBlock)
            mAllocator.deallocate(pBlock, nCount * sizeof(char16_t));
    }

    // Assign the [pFirst, pLast) char16 range over the current contents: when it
    // fits in the current length, copy it down and erase the tail; otherwise copy
    // the first length() chars and append the rest. Returns *this. Called by the
    // Trc copy constructor, RealmcCore::Trc::_SetMsgOptions and operator=.
    String16& assign(const char16_t* pFirst, const char16_t* pLast);

    // The C-string form, expanded in Trc::_SetMsgOptions (0x82C4672C..0x82C46758).
    String16& assign(const char16_t* pString)
    {
        const char16_t* pEnd = pString;
        while (*pEnd != 0)
        {
            ++pEnd;
        }
        const std::size_t nLength = static_cast<std::size_t>(pEnd - pString);
        return assign(pString, pString + nLength);
    }

    // Append the [pFirst, pLast) char16 range. When the result outgrows the
    // capacity, reallocate to max(capacity > 8 ? 2 * capacity : 8, newLength) + 1
    // chars, move the old contents and the range across and free the old buffer;
    // otherwise copy in place behind the current end. Returns *this.
    String16& append(const char16_t* pFirst, const char16_t* pLast);

    // Range accessors so owners can hand [Begin(), End()) to RangeInitialize / assign
    // without touching the private pointer words.
    char16_t* Begin() const { return mpBegin; }
    char16_t* End()   const { return mpEnd; }
    std::size_t size() const { return static_cast<std::size_t>(mpEnd - mpBegin); }

private:
    char16_t*   mpBegin;         // +0x00
    char16_t*   mpEnd;           // +0x04
    char16_t*   mpCapEnd;        // +0x08
    allocator mAllocator; // +0x0C (empty allocator subobject)
};

// The bodies are here because the string is an instance of eastl::basic_string: ARTIST's copies lie in the object of its
// first user (0x82B55508, 0x82B55580, 0x82B558F0 beside BootupCheckTask's functions), where allocate and deallocate are
// calls; in RealmcCore's own object both are expanded.
extern char16_t gRealmcEmptyString16[];

inline String16::String16(const allocator& rAllocator)
    : mpBegin(0), mpEnd(0), mpCapEnd(0), mAllocator(rAllocator)
{
    AllocateSelf();
}

// eastl::basic_string::AllocateSelf(): the shared empty string.
inline void String16::AllocateSelf()
{
    mpBegin  = gRealmcEmptyString16;
    mpEnd    = gRealmcEmptyString16;
    mpCapEnd = gRealmcEmptyString16 + 1;
}

inline String16::String16(const char16_t* pFirst, const char16_t* pLast)
{
    RangeInitialize(pFirst, pLast);   // seats begin/end/capEnd (allocates when non-empty)
}

inline String16::String16(const char16_t* pString, const allocator& rAllocator)
    : mpBegin(0), mpEnd(0), mpCapEnd(0), mAllocator(rAllocator)
{
    const char16_t* pEnd = pString;
    while (*pEnd != 0)
    {
        ++pEnd;
    }
    const std::size_t nLength = static_cast<std::size_t>(pEnd - pString);
    RangeInitialize(pString, pString + nLength);
}

inline void String16::AllocateSelf(unsigned int nCapacity)
{
    if (nCapacity > 1u)
    {
        mpBegin  = static_cast<char16_t*>(mAllocator.allocate(nCapacity * sizeof(char16_t), 0));
        mpEnd    = mpBegin;
        mpCapEnd = mpBegin + nCapacity;
    }
    else
    {
        mpBegin  = gRealmcEmptyString16;
        mpEnd    = gRealmcEmptyString16;
        mpCapEnd = gRealmcEmptyString16 + 1;
    }
}

inline char16_t* CharStringUninitializedCopy(const char16_t* pSource, const char16_t* pSourceEnd, char16_t* pDestination)
{
    std::memcpy(pDestination, pSource, static_cast<std::size_t>(pSourceEnd - pSource) * sizeof(char16_t));
    return pDestination + (pSourceEnd - pSource);
}

inline void String16::RangeInitialize(const char16_t* pFirst, const char16_t* pLast)
{
    AllocateSelf(static_cast<unsigned int>(pLast - pFirst) + 1u);
    mpEnd  = CharStringUninitializedCopy(pFirst, pLast, mpBegin);
    *mpEnd = 0;                                             // NUL-terminate
}

inline char16_t* String16::erase(char16_t* pFirst, char16_t* pLast)
{
    if (pFirst != pLast)
    {
        const std::size_t nTail = static_cast<std::size_t>(mpEnd - pLast) + 1u;
        std::memmove(pFirst, pLast, nTail * sizeof(char16_t));
        mpEnd -= (pLast - pFirst);
    }
    return pFirst;
}

inline String16& String16::assign(const char16_t* pFirst, const char16_t* pLast)
{
    const std::size_t nCount = static_cast<std::size_t>(pLast - pFirst);
    if (nCount <= size())
    {
        std::memcpy(mpBegin, pFirst, nCount * sizeof(char16_t));
        erase(mpBegin + nCount, mpEnd);
    }
    else
    {
        std::memcpy(mpBegin, pFirst, size() * sizeof(char16_t));
        append(pFirst + size(), pLast);
    }
    return *this;
}

inline String16& String16::append(const char16_t* pFirst, const char16_t* pLast)
{
    if (pFirst != pLast)
    {
        const std::size_t nOldSize  = static_cast<std::size_t>(mpEnd - mpBegin);
        const std::size_t nCount    = static_cast<std::size_t>(pLast - pFirst);
        const std::size_t nCapacity = static_cast<std::size_t>(mpCapEnd - mpBegin) - 1u;

        // The new size is written out twice: ARTIST builds the word whose address goes to max_alt inside this arm only (0x82B578D4).
        if (nOldSize + nCount > nCapacity)
        {
            const std::size_t nLength = eastl::max_alt((nCapacity > 8u) ? (2u * nCapacity) : 8u, nOldSize + nCount) + 1u;
            char16_t* const pNewBegin = static_cast<char16_t*>(mAllocator.allocate(nLength * sizeof(char16_t), 0));
            char16_t* pNewEnd = CharStringUninitializedCopy(mpBegin, mpEnd, pNewBegin);
            pNewEnd  = CharStringUninitializedCopy(pFirst, pLast, pNewEnd);
            *pNewEnd = 0;
            DeallocateSelf();
            mpBegin  = pNewBegin;
            mpEnd    = pNewEnd;
            mpCapEnd = pNewBegin + nLength;
        }
        else
        {
            const char16_t* pTemp = pFirst;
            ++pTemp;
            CharStringUninitializedCopy(pTemp, pLast, mpEnd + 1);
            mpEnd[nCount] = 0;
            *mpEnd = *pFirst;
            mpEnd += nCount;
        }
    }
    return *this;
}


// ---------------------------------------------------------------------------
// MessageList -- eastl::list<RealmcCore::MessagePtr, RealmcCore::allocator>.
//
// A circular intrusive list. The head sentinel {next, prev} points at itself
// when empty; each real node is a 16-byte (X360) {next, prev, MessagePtr value}.
// ---------------------------------------------------------------------------
struct MessageListNodeBase
{
    MessageListNodeBase* mpNext;  // +0x00
    MessageListNodeBase* mpPrev;  // +0x04
};

struct MessageListNode : MessageListNodeBase
{
    MessagePtr maValue;           // +0x08 (the held MessagePtr; dtor'd on erase/clear)
};

class MessageList
{
public:
    // The empty list: sentinel next/prev pointing at itself (the eastl::list
    // default constructor, inlined into the MessageQueue ctor).
    MessageList() : mSentinel()
    {
        mSentinel.mpNext = &mSentinel;
        mSentinel.mpPrev = &mSentinel;
    }

    // eastl::list's destructor clears the list (inlined into ~MessageQueue, ARTIST 0x82C46FFC, which then calls DoClear).
    ~MessageList() { DoClear(); }

    bool empty() const { return mSentinel.mpNext == &mSentinel; }

    // The first node (only meaningful when the list is not empty).
    MessagePtr& front() { return static_cast<MessageListNode*>(mSentinel.mpNext)->maValue; }
    void pop_front() { DoErase(static_cast<MessageListNode*>(mSentinel.mpNext)); }

    // eastl::list::push_back, inlined at its MessageQueue::SendMessage call site:
    // DoCreateNode(rValue), then link the node in front of the sentinel
    // (node.next = sentinel, node.prev = sentinel.prev, old back.next = node,
    // sentinel.prev = node). The console links the node without a null check.
    void push_back(const MessagePtr& rValue)
    {
        MessageListNode* const lpNode = DoCreateNode(rValue);
        lpNode->mpNext = &mSentinel;
        lpNode->mpPrev = mSentinel.mpPrev;
        mSentinel.mpPrev->mpNext = lpNode;
        mSentinel.mpPrev = lpNode;
    }

    // @ 0x82C46770 -- walk from the first node to the sentinel, destroy each
    //                 node's MessagePtr and free the node (16 bytes on X360) via
    //                 the backend. Backs MessageQueue::~MessageQueue's list teardown.
    void DoClear();

    // @ 0x82C46110 -- unlink pNode from the list, destroy its MessagePtr, and free
    //                 the node (16 bytes on X360) via the backend. The list `this`
    //                 is unused (the node self-links), matching the X360 asm.
    void DoErase(MessageListNode* pNode);

    // Allocate a node through the backend (the "RealmcCore::allocator" tag,
    // flags 0) and, when the allocation succeeded, copy-construct rValue into
    // it: the new MessagePtr AddRefs the held message. Returns the node (null
    // when the backend failed). Called by MessageQueue::SendMessage.
    MessageListNode* DoCreateNode(const MessagePtr& rValue);

private:
    MessageListNodeBase mSentinel;        // +0x00 {next, prev} (self-referential when empty)
    allocator           mAllocator;  // +0x08 (empty allocator subobject)
};

// ---------------------------------------------------------------------------
// ResponseList -- eastl::list<eastl::pair<RealmcCore::MessagePtr,
// RealmcCore::ResponsePtr>, RealmcCore::allocator>: MessageQueue's response
// list. Same circular sentinel shape as MessageList; each node is a 24-byte
// (console) {next, prev, pair} with the MessagePtr at +0x08 and the ResponsePtr
// at +0x10.
// ---------------------------------------------------------------------------
struct MessageResponsePair
{
    MessageResponsePair(const MessagePtr& rFirst, const ResponsePtr& rSecond) : first(rFirst), second(rSecond) {}
    MessageResponsePair(const MessageResponsePair& rOther) : first(rOther.first), second(rOther.second) {}
    ~MessageResponsePair() {}

    MessagePtr  first;   // +0x00 (node +0x08)
    ResponsePtr second;  // +0x08 (node +0x10)
};

struct ResponseListNode : MessageListNodeBase
{
    MessageResponsePair maValue;  // +0x08
};

class ResponseList
{
public:
    // The empty list (see MessageList's constructor).
    ResponseList() : mSentinel()
    {
        mSentinel.mpNext = &mSentinel;
        mSentinel.mpPrev = &mSentinel;
    }

    // eastl::list's destructor clears the list (inlined into ~MessageQueue, ARTIST 0x82C46FF4..0x82C46FF8).
    ~ResponseList() { DoClear(); }

    bool empty() const { return mSentinel.mpNext == &mSentinel; }

    // Iterator ends for the MessageQueue's find over the entries.
    // eastl::list's iterator: passed and returned through memory in ARTIST (find_if 0x82C459A0, erase 0x82C46D90), so
    // it has a copy constructor of its own.
    struct iterator
    {
        MessageListNodeBase* mpNode;

        explicit iterator(const MessageListNodeBase* pNode) : mpNode(const_cast<MessageListNodeBase*>(pNode)) {}
        iterator(const iterator& rOther) : mpNode(rOther.mpNode) {}
        MessageResponsePair& operator*() const { return static_cast<ResponseListNode*>(mpNode)->maValue; }
        MessageResponsePair* operator->() const { return &static_cast<ResponseListNode*>(mpNode)->maValue; }
        iterator& operator++() { mpNode = mpNode->mpNext; return *this; }
        bool operator==(const iterator& rOther) const { return mpNode == rOther.mpNode; }
        bool operator!=(const iterator& rOther) const { return mpNode != rOther.mpNode; }
    };

    iterator begin() { return iterator(mSentinel.mpNext); }
    iterator end()   { return iterator(&mSentinel); }

    // Allocate a node through the backend (the "RealmcCore::allocator" tag,
    // flags 0) and, when the allocation succeeded, copy-construct rValue into
    // it (both smart pointers AddRef their objects). Returns the node (null when
    // the backend failed). Called by MessageQueue::PostResponse.
    ResponseListNode* DoCreateNode(const MessageResponsePair& rValue);

    // eastl::list::push_back, inlined at its MessageQueue::PostResponse call
    // site: DoCreateNode(rValue), then link the node in front of the sentinel.
    void push_back(const MessageResponsePair& rValue)
    {
        ResponseListNode* const lpNode = DoCreateNode(rValue);
        lpNode->mpNext = &mSentinel;
        lpNode->mpPrev = mSentinel.mpPrev;
        mSentinel.mpPrev->mpNext = lpNode;
        mSentinel.mpPrev = lpNode;
    }

    // Walk from the first node to the sentinel; for each node read the next
    // link, destroy the pair (ResponsePtr, then MessagePtr) and free the node
    // through the backend. Backs MessageQueue::~MessageQueue's list teardown.
    void DoClear();

    // Unlink pNode, destroy its pair (ResponsePtr, then MessagePtr) and free it
    // through the backend. The list `this` is not read.
    void DoErase(ResponseListNode* pNode);

    // eastl::list::erase(iterator): step the position to the next node, erase
    // the node behind it, and return the advanced position. Called by
    // MessageQueue::_ExtractResponse.
    iterator erase(iterator position);

private:
    MessageListNodeBase mSentinel;        // +0x00 {next, prev} (self-referential when empty)
    allocator           mAllocator;  // +0x08 (empty allocator subobject)
};

} // namespace RealmcCore

// ---------------------------------------------------------------------------
// eastl::vector<int, RealmcCore::allocator>: MemcardState's running task stack. ARTIST names DoRealloc 0x82C46F60 in full; DoInsertValue
// 0x82C46DE8 and reserve 0x82C470C8 are its other two copies. The Realmc library was built with EASTL's own vector: the members and
// bodies are those of SDKs/EATech/include/EASTL/vector.h without Burnout's asserts and AttribSys frees, which none of the three
// functions has, so the type is a specialisation here and not an instance of that header.
//   +0x00 mpBegin, +0x04 mpEnd, +0x08 mpCapacity, +0x0C mAllocator (empty)
// ---------------------------------------------------------------------------
namespace eastl
{
    template <typename T, typename Allocator> class vector;

    template <>
    class vector<int, RealmcCore::allocator>
    {
    public:
        // The MemcardState constructor expands it (0x82C47358..0x82C47360).
        vector()
            : mpBegin(0), mpEnd(0), mpCapacity(0)
        {
        }

        // Expanded in the MemcardState destructor (0x82C464E0..0x82C46510): the capacity goes back to the backend.
        ~vector() { DoFree(mpBegin, static_cast<unsigned int>(mpCapacity - mpBegin)); }

        bool empty() const { return mpBegin == mpEnd; }
        int& front() { return *mpBegin; }
        int& back() { return *(mpEnd - 1); }
        void pop_back() { --mpEnd; }

        void push_back(const int& value)
        {
            if (mpEnd < mpCapacity)
                ::new(mpEnd++) int(value);
            else
                DoInsertValue(mpEnd, value);
        }

        void reserve(unsigned int n);

    protected:
        int* DoAllocate(unsigned int n)
        {
            return n ? static_cast<int*>(mAllocator.allocate(n * sizeof(int), 0)) : 0;
        }

        void DoFree(int* p, unsigned int n)
        {
            if (p)
                mAllocator.deallocate(p, n * sizeof(int));
        }

        unsigned int GetNewCapacity(unsigned int currentCapacity)
        {
            return (currentCapacity > 0) ? (2 * currentCapacity) : 1;
        }

        template <typename ForwardIterator>
        int* DoRealloc(unsigned int n, ForwardIterator first, ForwardIterator last)
        {
            int* const p = DoAllocate(n);
            eastl::uninitialized_copy_ptr(first, last, p);
            return p;
        }

        void DoInsertValue(int* position, const int& value);

        int*                  mpBegin;
        int*                  mpEnd;
        int*                  mpCapacity;
        RealmcCore::allocator mAllocator;
    };
}
