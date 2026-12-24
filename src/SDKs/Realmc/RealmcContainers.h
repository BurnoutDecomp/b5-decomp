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
//   * IntVector == eastl::vector<int, RealmcCore::allocator>
//         RealmcCore::allocator<>::DoInsertValue    @ 0x82C46DE8
//         RealmcCore::allocator<>::reserve          @ 0x82C470C8
//
// plus the members whose export names are cut short: the String16 C-string
// constructor, assign and append; MessageList::DoCreateNode; and the
// ResponseList (list of pair<MessagePtr, ResponsePtr>) DoClear / DoErase /
// erase.
//
// These are the container bodies the Wave-2 RealmcCore::MessageQueue TU blocked
// on (its list nodes route through MessageList::DoClear / DoErase). There is no
// LegacySrc reference source and no DWARF for this TU, so SHAPE and BODIES both come
// from the X360 pseudocode + asm (BURNOUT_X360_ARTIST.XEX). `Realmc` is a vendor
// boundary, so its identifiers are preserved per the naming convention; every
// allocation routes through RealmcCore::allocator / g_pRealmcAllocator, exactly
// like the sibling RealmcCore.cpp / RealmcAllocator64.cpp reconstructions.
//
// POINTER-WIDTH NOTE (same rule as every recon). The X360 element/pointer math
// (`>>1` for 2-byte char16, `>>2` for 4-byte int/pointer, node free size 16) is
// over 4-byte pointers; on the 64-bit host the same logical counts are recovered
// by named-member pointer arithmetic and `sizeof`, so the byte spans differ but
// the element counts / links are identical. Members are reached BY NAME; the
// X360-absolute offsets in the comments are documentation, not host asserts.
// ===========================================================================

#include <cstddef>
#include "types.hpp"

#include "SDKs/Realmc/RealmcCore.h"   // RealmcCore::allocator / g_pRealmcAllocator / MessagePtr

// EABase uses wchar_t for char16_t on legacy MSVC targets with 2-byte wchar_t.
typedef wchar_t char16_t;
CGS_STATIC_ASSERT((sizeof(char16_t) == 2), "ARTIST UTF-16 code unit");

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
    //                 Returns the buffer (large path) or `this` (small path, the
    //                 X360 leaves r3 == the container pointer).
    void* AllocateSelf(unsigned int nCapacity);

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
    String16();

    // Range copy -- construct directly from the [pFirst, pLast) char16 range via
    // RangeInitialize (allocates when the range is non-empty). Backs a String16
    // member that is copy-constructed from another (the Trc mMessage member).
    String16(const char16_t* pFirst, const char16_t* pLast);

    // C-string constructor (eastl::basic_string(const value_type*, const
    // allocator_type&)): zero the three pointers, copy the allocator (an empty
    // body), then RangeInitialize over [pString, pString + length), where the
    // length is a char16 scan to the terminating zero. Used by the card-label
    // read (XenonRunnableTask), the Trc value constructor and the task bodies.
    String16(const char16_t* pString, const allocator& rAllocator);

    // Copy constructor (eastl::basic_string(const basic_string&)): a fresh buffer
    // through RangeInitialize over rOther's range, never a shared one.
    String16(const String16& rOther)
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
        const std::ptrdiff_t nCapacity = mpCapEnd - mpBegin;
        if (nCapacity > 1)
            DoFree(mpBegin, static_cast<std::size_t>(nCapacity));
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

    // Append the [pFirst, pLast) char16 range. When the result outgrows the
    // capacity, reallocate to max(capacity > 8 ? 2 * capacity : 8, newLength) + 1
    // chars, move the old contents and the range across and free the old buffer;
    // otherwise copy in place behind the current end. Returns *this.
    String16& append(const char16_t* pFirst, const char16_t* pLast);

    // Range accessors so owners can hand [Begin(), End()) to RangeInitialize / assign
    // without touching the private pointer words.
    char16_t* Begin() const { return mpBegin; }
    char16_t* End()   const { return mpEnd; }

private:
    char16_t*   mpBegin;         // +0x00
    char16_t*   mpEnd;           // +0x04
    char16_t*   mpCapEnd;        // +0x08
    allocator mAllocator; // +0x0C (empty allocator subobject)
};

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
    MessageListNode* front() const { return static_cast<MessageListNode*>(mSentinel.mpNext); }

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
    MessageListNodeBase* begin() { return mSentinel.mpNext; }
    MessageListNodeBase* end()   { return &mSentinel; }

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
    MessageListNodeBase* erase(MessageListNodeBase* pPosition);

private:
    MessageListNodeBase mSentinel;        // +0x00 {next, prev} (self-referential when empty)
    allocator           mAllocator;  // +0x08 (empty allocator subobject)
};

// ---------------------------------------------------------------------------
// IntVector -- eastl::vector<int, RealmcCore::allocator>.
//
// LAYOUT (from the DoInsertValue / reserve store offsets):
//   +0x00  mpBegin   (a1[0])
//   +0x04  mpEnd     (a1[1])
//   +0x08  mpCapEnd  (a1[2])
//   +0x0C  allocator name word
// ---------------------------------------------------------------------------
class IntVector
{
public:
    // @ 0x82C46DE8 -- insert *pValue at pPos. When full (mpEnd == mpCapEnd),
    //                 reallocate to max(2*size, 1), copy prefix + value + suffix,
    //                 free the old buffer; otherwise shift [pPos, mpEnd) up one
    //                 slot (fixing pValue when it aliases the moved range) and
    //                 write the value at pPos.
    void DoInsertValue(int* pPos, const int* pValue);

    // @ 0x82C470C8 -- grow capacity to nCapacity elements when it exceeds the
    //                 current capacity: DoRealloc a fresh buffer, free the old one,
    //                 and reseat begin/end/capEnd.
    void reserve(unsigned int nCapacity);

    // ---- special members --------------------------------------------------
    // The eastl::vector ctor/dtor the X360 folds inline into its owner
    // (RealmcCore::MemcardState), de-inlined here so that owner constructs and
    // destroys its maTaskStack member BY NAME instead of poking the
    // {begin,end,capEnd} words directly. These are NOT their own X360 functions
    // (no ledger entry, every call site inlined), so no other TU will ever
    // supply a body -- they are defined here rather than declared, exactly like
    // the element-level helpers below.

    // Default -- the empty vector. MEASURED in the MemcardState ctor
    // @ 0x82C47328: with r29 == this + 0xC (the embedded IntVector),
    //   0x82C47358  stw r30(=0), 0(r29)   -> mpBegin  = 0
    //   0x82C4735C  stw r30(=0), 4(r29)   -> mpEnd    = 0
    //   0x82C47360  stw r30(=0), 8(r29)   -> mpCapEnd = 0
    // The empty allocator at +0xC performs no stores; natural object alignment
    // supplies the remaining bytes, as in ARTIST.
    IntVector()
        : mpBegin(0)
        , mpEnd(0)
        , mpCapEnd(0)
    {
    }

    // Destructor -- free the owned buffer at its CAPACITY size. MEASURED in the
    // MemcardState dtor @ 0x82C46470, which inlines it over this + 0xC:
    //   0x82C464E0  lwz r4, 0xC(r31)          -> mpBegin
    //   0x82C464E4  cmplwi r4, 0 / beq        -> the null guard (mpBegin only;
    //                                            unlike String16 there is NO
    //                                            capacity > 1 sentinel check)
    //   0x82C464F0  lwz r10, 0x14(r31)        -> mpCapEnd
    //   0x82C464F4  subf r10, r4, r10         -> capEnd - begin (console bytes)
    //   0x82C464F8  srawi r10, r10, 2         -> element count (4-byte int)
    //   0x82C46500  slwi r5, r10, 2           -> byte size
    //   0x82C46508  lwz r11, 0xC(r11) / bctrl -> backend vtable slot +12 == Free
    // i.e. Free(mpBegin, (mpCapEnd - mpBegin) * 4). On the host the same element
    // count comes out of the pointer subtraction and is sized with sizeof(int),
    // matching DoInsertValue / reserve in RealmcContainers.cpp.
    ~IntVector()
    {
        if (mpBegin)
            g_pRealmcAllocator->Free(
                mpBegin, static_cast<std::size_t>(mpCapEnd - mpBegin) * sizeof(int));
    }

    // ---- element-level helpers de-inlined from RealmcCore::MemcardState ----
    // These reproduce the eastl::vector front()/back()/push_back()/pop_back()
    // operations the X360 folded inline into MemcardState's task-stack methods
    // (GetMainTask / GetCurrentTask / StartTask / StopTask / StopAndStartTask).
    // They are NOT their own X360 functions; homing them here keeps MemcardState
    // free of raw offset access into this container.

    // eastl::vector's empty() / front() / back(): the callers test empty() first and read the element in the other arm, so ARTIST
    // loads mpBegin again for the element (MemcardState::GetMainTask 0x82C452BC / 0x82C452EC).
    bool empty() const { return mpBegin == mpEnd; }
    int& front() { return *mpBegin; }
    int& back() { return *(mpEnd - 1); }

    // pop_back(): drop the last element (the X360 decrements mpEnd unconditionally).
    void pop_back() { --mpEnd; }

    // eastl::vector::push_back: below capacity advance mpEnd, then write the value
    //   at the old slot; at capacity grow through DoInsertValue (the console's
    //   branch order, 0x82C4745C).
    void push_back(const int& iValue)
    {
        if (mpEnd < mpCapEnd)
        {
            int* pSlot = mpEnd;
            ++mpEnd;
            if (pSlot)
                *pSlot = iValue;
        }
        else
        {
            DoInsertValue(mpEnd, &iValue);
        }
    }

private:
    // @ 0x82C46F60 (eastl::vector<int,RealmcCore::allocator>::DoRealloc<int*>) --
    // allocates the grown buffer and moves the live elements. Defined in this
    // container's own RealmcContainers.cpp, alongside reserve() which calls it.
    int* DoRealloc(unsigned int nCapacity, int* pBegin, int* pEnd);

    int*        mpBegin;         // +0x00
    int*        mpEnd;           // +0x04
    int*        mpCapEnd;        // +0x08
    allocator mAllocator; // +0x0C (empty allocator subobject)
};

} // namespace RealmcCore
