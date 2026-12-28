// ARTIST native Csis ABI; DecFIGS corroborates member/signature names.
// The Csis runtime's intrusive doubly linked stack (DWARF csis 2.12.00 source/extern/slinklist.h: CListDNode :28,
// CListDStack :96). Every descriptor's `clients` word and every client record's first two words are these types, so
// the Subscribe / Unsubscribe functions of Class, Function and GlobalVariable are Push / Remove over the descriptor's
// stack. The `padTo64Bit` words DWARF lists belong to the 64-bit build; ARTIST's nodes are two words and its stack is
// one (ClassData::mUpdateClients at +8 and mDestroyClients at +0xC, 16 bytes in all).
#pragma once

#include "types.hpp"

struct CListDNode
{
private:
    CListDNode* pnext; // slinklist.h:37
    CListDNode* pprev; // slinklist.h:42

public:
    void        SetNext(CListDNode* pNode) { pnext = pNode; } // :45
    void        SetPrev(CListDNode* pNode) { pprev = pNode; } // :46
    CListDNode* GetNext() { return pnext; }                   // :47
    CListDNode* GetPrev() { return pprev; }                   // :48
};

struct CListDStack
{
private:
    CListDNode* phead; // slinklist.h:101

public:
    CListDStack() : phead(0) {} // :104

    void Reset() { phead = 0; } // :106

    // The X360 audio PDB: IsEmpty.
    bool IsEmpty() { return phead == 0; }

    CListDNode* GetHead() { return phead; } // :110

    // :112. ARTIST's Class / Function / GlobalVariable Subscribe*Fast bodies (0x82B0F5F0, 0x82B0FBA8, 0x82B0FF30):
    // clear the node's back link, link it before the old head, point the old head back at it, take the head.
    void Push(CListDNode* pNode)
    {
        pNode->SetNext(phead);
        pNode->SetPrev(0);
        if (phead)
            phead->SetPrev(pNode);
        phead = pNode;
    }

    // :148. ARTIST's Unsubscribe*Fast bodies (0x82B0F630, 0x82B0FC18, 0x82B0FFB8): the head moves on when the node is
    // the head, then the node's neighbours are joined; the accessor results are tested directly (signed compare on the
    // pointer, `cmpwi`).
    void Remove(CListDNode* pNode)
    {
        if (pNode == phead)
            phead = phead->GetNext();
        if (pNode->GetPrev())
            pNode->GetPrev()->SetNext(pNode->GetNext());
        if (pNode->GetNext())
            pNode->GetNext()->SetPrev(pNode->GetPrev());
    }
};

CGS_STATIC_ASSERT(sizeof(CListDNode) == 8, "ARTIST list node: next, prev");
CGS_STATIC_ASSERT(sizeof(CListDStack) == 4, "ARTIST list stack: head");

namespace Csis
{
// Every client record (DWARF csis.h:496 FunctionClient, :520 ClassConstructorClient, :545 ClassDestructorClient: a
// `void* reserved[2]` ahead of the callback and its context) starts with the two words of a CListDNode.
template <class TClient>
inline CListDNode* AsListNode(TClient* pClient)
{
    // DWARF csis.h:496 / :520 / :545: the client's first member (void* reserved[2]) is the node's two words.
    return reinterpret_cast<CListDNode*>(pClient);
}
// The inverse: the record a stack's head or a node's neighbour belongs to.
template <class TClient>
inline TClient* FromListNode(CListDNode* pNode)
{
    // DWARF csis.h:496 / :520 / :545: the same two words, read back as the client record they head.
    return reinterpret_cast<TClient*>(pNode);
}
} // namespace Csis
