#pragma once
#include "types.hpp"

namespace Snd9
{
    typedef void (*ServiceCallback)();
    typedef void (*VariableTimerCallback)(void* apUser);
    struct VariableTimerClient;
}

// The audio PDB's intrusive doubly linked list (global classes CListDNode and CListDStack: the node's SetNext / SetPrev /
// GetNext / GetPrev and the stack's Reset / IsEmpty / GetHead / Push / Remove, all inline; only the members a body here
// uses are declared). The stack is one pointer to the first node.
struct CListDNode
{
    void SetNext(CListDNode* apNode) { pnext = apNode; }
    void SetPrev(CListDNode* apNode) { pprev = apNode; }
    CListDNode* GetNext() { return pnext; }
    CListDNode* GetPrev() { return pprev; }

    CListDNode* pnext;
    CListDNode* pprev;
};

struct CListDStack
{
    CListDNode* GetHead() { return phead; }

    // Put a node at the head of the list (ARTIST inlines it in mp3PlayFile 0x82B84064..0x82B84088).
    void Push(CListDNode* apNode)
    {
        apNode->SetNext(phead);
        apNode->SetPrev(0);
        if (phead)
            phead->SetPrev(apNode);
        phead = apNode;
    }

    // Take a node off the list: the head moves on when the node is the head, the neighbours are joined, the node's links
    // are cleared. ARTIST inlines it (mp3Stop 0x82B81E70..0x82B81EB0: compare with the head, cmpwi on the neighbours).
    void Remove(CListDNode* apNode)
    {
        if (apNode == phead)
            phead = phead->GetNext();
        if (apNode->GetPrev())
            apNode->GetPrev()->SetNext(apNode->GetNext());
        if (apNode->GetNext())
            apNode->GetNext()->SetPrev(apNode->GetPrev());
        apNode->SetNext(0);
        apNode->SetPrev(0);
    }

    CListDNode* phead;
};

namespace Snd9
{
    // PDB Snd9::VariableTimerClient (0x10 bytes): the list node first, then the callback and its argument.
    struct VariableTimerClient
    {
        CListDNode ln;
        VariableTimerCallback pClientFunc;
        void* pClientData;
    };
    extern CListDStack gVariableTimerList; // ARTIST 0x83277CB0 (the audio MAP's Snd9::gVariableTimerList)
}
