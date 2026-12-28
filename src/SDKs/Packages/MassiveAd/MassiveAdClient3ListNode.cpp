// The node of the advertising client's lists, 0x82BD3808..0x82BD3840 (the SDK library compiles it alone, in massivelistnode.obj:
// CMassiveList::Remove 0x82BCF0D8 calls the destructor and operator delete instead of expanding them).

#include "MassiveAdClient3.h"

namespace MassiveAdClient3
{

// ---------------------------------------------------------------------------
// CMassiveListNode::CMassiveListNode @ 0x82BD3808
//
// X360 store order: mpOwner first (+8 = a2), then mpNext (+0 = 0) and
// mpPrev (+4 = 0).
// ---------------------------------------------------------------------------
CMassiveListNode::CMassiveListNode(void* pOwner)
{
    mpOwner = pOwner;   // result[2] = a2
    mpNext  = 0;        // *result   = 0
    mpPrev  = 0;        // result[1] = 0
}

// ---------------------------------------------------------------------------
// CMassiveListNode::~CMassiveListNode @ 0x82BD3820
//
// Clears the owner pointer; the list links are unlinked by CMassiveList::Remove
// before the node is destroyed.
// ---------------------------------------------------------------------------
CMassiveListNode::~CMassiveListNode()
{
    mpOwner = 0;   // *(result + 8) = 0
}

// ---------------------------------------------------------------------------
// CMassiveListNode::operator new @ 0x82BD3830
//
// Thunk straight into the MassiveAd heap hook.
// ---------------------------------------------------------------------------
void* CMassiveListNode::operator new(std::size_t nSize)
{
    return MassiveMalloc(nSize);
}

void CMassiveListNode::operator delete(void* pMemory)
{
    if (pMemory)
        MassiveFree(pMemory);
}

} // namespace MassiveAdClient3
