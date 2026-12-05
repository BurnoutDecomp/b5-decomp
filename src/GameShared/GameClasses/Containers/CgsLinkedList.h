#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed "run out of nodes" assert

// ARTIST bakes this spelling of the header path into the asserts of LinkedListHelper::AddHead /
// AddTail / Find (0x820B07C4: ResourceRegistrar's helpers 0x826A5E88, 0x826DC838, 0x826EB100,
// the language manager's 0x828622F8, Find 0x826A5F48).
#define CGS_ARTIST_LINKEDLIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsLinkedList.h"

// CgsContainers::BaseLinkedList - the non-template base of the intrusive doubly-
// linked list family (LinkedList<T>, LinkedListHelper<T,N>). It owns the head /
// tail / count state and all of the pointer surgery; the templated LinkedList<T>
// wrapper (declared in the DWARF but inlined at every call site, so not emitted
// here) just casts BaseLinkedListNode* to/from LinkedListNode<T>*.
//
// LAYOUT (DecFIGS DWARF, CgsLinkedList.h):
//   BaseLinkedListNode { +0 mpNext, +4 mpPrev }                       (protected)
//   BaseLinkedList     { +0 mpFirst, +4 mpLast, +8 miCount }          (protected)
//
// miCount carries the sentinel 0x7FFFFFFF before InternalInit() runs; every
// accessor asserts against it ("BaseLinkedList accessed when uninitialised").
//
// DECOMPILED from the X360 build (BURNOUT_X360_ARTIST.XEX). Bodies are in
// CgsLinkedList.cpp; the byte addresses are 0x821F0E48 (CountElements) and the
// 0x82814CE8..0x82815708 block (the Internal* surgery). InternalInit walks the
// caller's node array by a BYTE stride (liStride) because the real nodes are
// LinkedListNode<T> subclasses larger than BaseLinkedListNode.

namespace CgsContainers
{
    struct BaseLinkedList;

    // CgsLinkedList.h:56 - one intrusive link. The next/prev pointers are
    // protected; BaseLinkedList is a friend so its Internal* surgery can relink
    // nodes without exposing the pointers publicly.
    struct BaseLinkedListNode
    {
        friend struct BaseLinkedList;

    public:
        // CgsLinkedList.h:64 (DWARF). Public next accessor used to walk a sublist by hand.
        // The X360 LinkedListHelper iteration (e.g. ResourceRegistrar::UpdateRequests
        // @0x826B0560 / UpdateQueued @0x82702108 / GetResource @0x826B0B08) walks the live
        // list by chasing each node's mpNext directly (Hex-Rays `Head = *Head`); this exposes
        // that load without un-protecting the raw pointer pair.
        BaseLinkedListNode* GetNextNode() const { return mpNext; }

    protected:
        // CgsLinkedList.h:60
        BaseLinkedListNode* mpNext;
        // CgsLinkedList.h:61
        BaseLinkedListNode* mpPrev;
    };

    // CgsLinkedList.h:75
    struct BaseLinkedList
    {
    public:
        // CgsLinkedList.h:78 - start uninitialised (miCount == sentinel).
        BaseLinkedList()
            : miCount(KI_UNINITIALISED)
        {
        }

        // CgsLinkedList.h:82 - cached live element count (0x821F0E48).
        s32 CountElements() const;

        // CgsLinkedList.h:85
        bool IsEmpty() const { return miCount == 0; }

    protected:
        // CgsLinkedList.h:97
        void InternalInit(BaseLinkedListNode* lpNodes, s32 liNodeCount, s32 liStride);

        // CgsLinkedList.h:100
        BaseLinkedListNode* InternalGetHead() const;

        // CgsLinkedList.h:103
        BaseLinkedListNode* InternalGetTail() const;

        // CgsLinkedList.h:107
        void InternalAddHead(BaseLinkedListNode* lpNode);

        // CgsLinkedList.h:111
        void InternalAddTail(BaseLinkedListNode* lpNode);

        // CgsLinkedList.h:116 - declared-only here; out-of-line body owned by another TU.
        void InternalAddAfter(BaseLinkedListNode* lpNodeInList, BaseLinkedListNode* lpNewNode);

        // CgsLinkedList.h:121
        void InternalAddBefore(BaseLinkedListNode* lpNodeInList, BaseLinkedListNode* lpNewNode);

        // CgsLinkedList.h:124
        BaseLinkedListNode* InternalRemoveHead();

        // CgsLinkedList.h:127 - declared-only here; out-of-line body owned by another TU.
        BaseLinkedListNode* InternalRemoveTail();

        // CgsLinkedList.h:131
        void InternalRemoveNode(BaseLinkedListNode* lpNode);

        // CgsLinkedList.h:135
        s32 InternalGetNodeIndex(BaseLinkedListNode* lpNode);

        // CgsLinkedList.h:89
        BaseLinkedListNode* mpFirst;
        // CgsLinkedList.h:90
        BaseLinkedListNode* mpLast;
        // CgsLinkedList.h:91
        s32 miCount;

    private:
        // Sentinel stored in miCount until InternalInit() runs.
        static const s32 KI_UNINITIALISED = 0x7FFFFFFF;
    };

    // CgsLinkedList.h:148 - one pooled list node: the two intrusive link pointers (inherited from
    // BaseLinkedListNode at +0 / +4) followed by the element payload at +8.
    //
    // DWARF declares mData private (h:166) behind GetData / SetData / GetNext / GetPrev
    // (h:428..:455). It stays public here only because CgsHashTable.h, the language manager and
    // the sound registrar still read it directly; new code goes through the accessors.
    template <typename T>
    struct LinkedListNode : public BaseLinkedListNode
    {
        T mData;

        // CgsLinkedList.h:428 / :435
        T*       GetData()       { return &mData; }
        const T* GetData() const { return &mData; }

        // CgsLinkedList.h:442
        void SetData(const T* lpData) { mData = *lpData; }

        // CgsLinkedList.h:449 / :455
        LinkedListNode* GetNext() const { return static_cast<LinkedListNode*>(mpNext); }
        LinkedListNode* GetPrev() const { return static_cast<LinkedListNode*>(mpPrev); }
    };

    // CgsLinkedList.h:179 - LinkedList<T>: a BaseLinkedList whose nodes are LinkedListNode<T>, with the typed Init /
    // GetHead / GetTail / AddHead / AddTail / AddAfter / AddBefore / RemoveHead / RemoveTail / RemoveNode / GetNodeIndex
    // over the Internal* surgery (h:464..:543). DWARF spells the hash table's bins with it
    // (LinkedList<HashTableElementData<K, V>>) and the LinkedListHelper's free and used lists (LinkedList<T>).
    template <typename T>
    struct LinkedList : public BaseLinkedList
    {
        typedef LinkedListNode<T> Node;

        // CgsLinkedList.h:464
        void Init(Node* lpNodes, s32 liNodeCount)
        {
            InternalInit(lpNodes, liNodeCount, static_cast<s32>(sizeof(Node)));
        }

        // CgsLinkedList.h:471 / :478
        Node* GetHead() const { return static_cast<Node*>(InternalGetHead()); }
        Node* GetTail() const { return static_cast<Node*>(InternalGetTail()); }

        // CgsLinkedList.h:486 / :494 / :503 / :512
        void AddHead(Node* lpNewNode) { InternalAddHead(lpNewNode); }
        void AddTail(Node* lpNewNode) { InternalAddTail(lpNewNode); }
        void AddAfter(Node* lpNodeInList, Node* lpNewNode) { InternalAddAfter(lpNodeInList, lpNewNode); }
        void AddBefore(Node* lpNodeInList, Node* lpNewNode) { InternalAddBefore(lpNodeInList, lpNewNode); }

        // CgsLinkedList.h:520 / :527 / :535
        Node* RemoveHead() { return static_cast<Node*>(InternalRemoveHead()); }
        Node* RemoveTail() { return static_cast<Node*>(InternalRemoveTail()); }
        void RemoveNode(Node* lpNode) { InternalRemoveNode(lpNode); }

        // CgsLinkedList.h:543
        s32 GetNodeIndex(Node* lpNode) const { return const_cast<LinkedList*>(this)->InternalGetNodeIndex(lpNode); }
    };

    // CgsLinkedList.h:240 - LinkedListHelper<T, N>: a pool of N LinkedListNode<T> shared by two
    // lists, one of the free nodes and one of the nodes in use (the pointer-linked sibling of
    // IndexedLinkedList). Members and methods follow DWARF (h:240..:413); the bodies are the ones
    // ARTIST's instances show:
    //   - the constructor stores N, runs the pool's and the two lists' constructors and then
    //     Clear()s (ResourceRegistrar::ResourceRegistrar 0x827E2918, the out-of-line
    //     <RequestedResource,124> constructor 0x827E17B0);
    //   - Clear() reads the count back from miNumNodes (ResourceRegistrar::Construct 0x826B0470,
    //     LanguageManager::Construct 0x82862490);
    //   - operator= clears, then appends each used node of the other helper (0x826AAA28);
    //   - AddHead / AddTail take a node off the free list and fire the streamed "run out of nodes"
    //     assert, with no early return: ARTIST's AddTail (0x826A5E88, 0x826EB100, 0x828622F8)
    //     falls through into the data store with a null node, as DWARF h:303 has it.
    // The public name for the used-to-free move is DWARF's RemoveNode (h:365); the tree's old
    // RecycleNode was this spelling.
    //
    template <typename T, u32 N>
    class LinkedListHelper
    {
    public:
        typedef LinkedListNode<T> Node;

    private:
    public:
        // CgsLinkedList.h:246
        LinkedListHelper()
            : miNumNodes(static_cast<s32>(N))
        {
            Clear();
        }

        // CgsLinkedList.h:254
        LinkedListHelper& operator=(const LinkedListHelper& rhs)
        {
            Clear();

            Node* lCurrentNode = rhs.GetHead();
            for (s32 lCount = 0; lCount < rhs.CountElements(); ++lCount)
            {
                AddTail(*lCurrentNode->GetData());
                lCurrentNode = lCurrentNode->GetNext();
            }
            return *this;
        }

        // CgsLinkedList.h:269 - the free list owns every node, the used list is empty.
        void Clear()
        {
            mFreeNodes.Init(maNodes, miNumNodes);
            mUsedNodes.Init(0, 0);
        }

        // CgsLinkedList.h:276 / :282 - first / last node in use (0 when empty).
        Node* GetHead() const { return mUsedNodes.GetHead(); }
        Node* GetTail() const { return mUsedNodes.GetTail(); }

        // CgsLinkedList.h:289 - pool-bounded push at the head of the used list.
        Node* AddHead(const T& lItem)
        {
            Node* lpNode = mFreeNodes.RemoveHead();
            CGS_ASSERT_STREAM_AT(lpNode, "We've run out of nodes.", CGS_ARTIST_LINKEDLIST_FILE, 293);
            lpNode->SetData(&lItem);
            mUsedNodes.AddHead(lpNode);
            return lpNode;
        }

        // CgsLinkedList.h:303 - pool-bounded append to the used list. An exhausted pool fires the
        // assert and then writes through the null node, on the console too (0x826A5EA8..0x826A5F34).
        Node* AddTail(const T& lItem)
        {
            Node* lpNode = mFreeNodes.RemoveHead();
            CGS_ASSERT_STREAM_AT(lpNode, "We've run out of nodes.", CGS_ARTIST_LINKEDLIST_FILE, 307);
            lpNode->SetData(&lItem);
            mUsedNodes.AddTail(lpNode);
            return lpNode;
        }

        // CgsLinkedList.h:350 - move the head of the used list back to the free list.
        void RemoveHead()
        {
            mFreeNodes.AddHead(mUsedNodes.RemoveHead());
        }

        // CgsLinkedList.h:365 - move one node of the used list back to the free list.
        void RemoveNode(Node* lpNode)
        {
            mUsedNodes.RemoveNode(lpNode);
            mFreeNodes.AddHead(lpNode);
        }

        // CgsLinkedList.h:380 - the first used node whose payload equals lItem (ARTIST 0x826A5F48).
        Node* Find(const T& lItem) const
        {
            for (Node* lpIterator = mUsedNodes.GetHead(); lpIterator != 0; lpIterator = lpIterator->GetNext())
            {
                CGS_ASSERT_AT(lpIterator->GetData(), "lpIterator->GetData()", CGS_ARTIST_LINKEDLIST_FILE, 385);
                if (*lpIterator->GetData() == lItem)
                {
                    return lpIterator;
                }
            }
            return 0;
        }

        // CgsLinkedList.h:396 / :402
        s32  CountElements() const { return mUsedNodes.CountElements(); }
        bool IsEmpty() const       { return mUsedNodes.IsEmpty(); }

    private:
        // CgsLinkedList.h:410..:413 (DWARF order; ARTIST's +0 count word, the pool from +4, the two
        // lists after it, e.g. the registrar's <IResourceRequester*,16> at +0xC4 / +0xD0).
        s32     miNumNodes;
        Node    maNodes[N];
        LinkedList<T> mFreeNodes;
        LinkedList<T> mUsedNodes;
    };
}
