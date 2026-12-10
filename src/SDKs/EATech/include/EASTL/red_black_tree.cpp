// SDKs/EATech/include/EASTL/red_black_tree.cpp
//
// EASTL's shared red-black tree helpers. ARTIST keeps four of them: RBTreeDecrement 0x82B445E8,
// RBTreeRotateLeft 0x82B44660, RBTreeRotateRight 0x82B446C8 and RBTreeInsert 0x82B44730 (the PS3
// build's symbols for the same bodies are eastl::RBTreeRotateLeft / RBTreeRotateRight / RBTreeInsert,
// ._ZN5eastl16RBTreeRotateLeftEPNS_16rbtree_node_baseES1_ and its siblings). The tree's templates are
// in internal/red_black_tree.h.

#include "SDKs/EATech/include/EASTL/internal/red_black_tree.h"

namespace eastl
{
    rbtree_node_base* RBTreeRotateLeft(rbtree_node_base* pNode, rbtree_node_base* pNodeRoot);
    rbtree_node_base* RBTreeRotateRight(rbtree_node_base* pNode, rbtree_node_base* pNodeRoot);

    // ARTIST 0x82B445E8 (116 B): the previous node in key order.
    rbtree_node_base* RBTreeDecrement(const rbtree_node_base* pNode)
    {
        if ((pNode->mpNodeParent->mpNodeParent == pNode) && (pNode->mColor == kRBTreeColorRed))
            return pNode->mpNodeRight;
        else if (pNode->mpNodeLeft)
        {
            rbtree_node_base* pNodeTemp = pNode->mpNodeLeft;

            while (pNodeTemp->mpNodeRight)
                pNodeTemp = pNodeTemp->mpNodeRight;

            return pNodeTemp;
        }

        rbtree_node_base* pNodeTemp = pNode->mpNodeParent;

        while (pNode == pNodeTemp->mpNodeLeft)
        {
            pNode = pNodeTemp;
            pNodeTemp = pNodeTemp->mpNodeParent;
        }

        // The PS3 symbol takes const rbtree_node_base* and returns btree_node_base* (._ZN5eastl15RBTreeDecrement...), as ARTIST's callers use it.
        return const_cast<rbtree_node_base*>(pNodeTemp);
    }

    // ARTIST 0x82B44660 (100 B): a left rotation about pNode; returns the (possibly new) root.
    rbtree_node_base* RBTreeRotateLeft(rbtree_node_base* pNode, rbtree_node_base* pNodeRoot)
    {
        rbtree_node_base* const pNodeTemp = pNode->mpNodeRight;

        pNode->mpNodeRight = pNodeTemp->mpNodeLeft;

        if (pNodeTemp->mpNodeLeft)
            pNodeTemp->mpNodeLeft->mpNodeParent = pNode;
        pNodeTemp->mpNodeParent = pNode->mpNodeParent;

        if (pNode == pNodeRoot)
            pNodeRoot = pNodeTemp;
        else if (pNode == pNode->mpNodeParent->mpNodeLeft)
            pNode->mpNodeParent->mpNodeLeft = pNodeTemp;
        else
            pNode->mpNodeParent->mpNodeRight = pNodeTemp;

        pNodeTemp->mpNodeLeft = pNode;
        pNode->mpNodeParent = pNodeTemp;

        return pNodeRoot;
    }

    // ARTIST 0x82B446C8 (100 B): a right rotation about pNode; returns the (possibly new) root.
    rbtree_node_base* RBTreeRotateRight(rbtree_node_base* pNode, rbtree_node_base* pNodeRoot)
    {
        rbtree_node_base* const pNodeTemp = pNode->mpNodeLeft;

        pNode->mpNodeLeft = pNodeTemp->mpNodeRight;

        if (pNodeTemp->mpNodeRight)
            pNodeTemp->mpNodeRight->mpNodeParent = pNode;
        pNodeTemp->mpNodeParent = pNode->mpNodeParent;

        if (pNode == pNodeRoot)
            pNodeRoot = pNodeTemp;
        else if (pNode == pNode->mpNodeParent->mpNodeRight)
            pNode->mpNodeParent->mpNodeRight = pNodeTemp;
        else
            pNode->mpNodeParent->mpNodeLeft = pNodeTemp;

        pNodeTemp->mpNodeRight = pNode;
        pNode->mpNodeParent = pNodeTemp;

        return pNodeRoot;
    }

    // ARTIST 0x82B44730 (380 B): link pNode under pNodeParent on the given side, then rebalance.
    void RBTreeInsert(rbtree_node_base* pNode,
                      rbtree_node_base* pNodeParent,
                      rbtree_node_base* pNodeAnchor,
                      RBTreeSide insertionSide)
    {
        rbtree_node_base*& pNodeRootRef = pNodeAnchor->mpNodeParent;

        pNode->mpNodeParent = pNodeParent;
        pNode->mpNodeRight = 0;
        pNode->mpNodeLeft = 0;
        pNode->mColor = kRBTreeColorRed;

        if (insertionSide == kRBTreeSideLeft)
        {
            pNodeParent->mpNodeLeft = pNode;

            if (pNodeParent == pNodeAnchor)
            {
                pNodeAnchor->mpNodeParent = pNode;
                pNodeAnchor->mpNodeRight = pNode;
            }
            else if (pNodeParent == pNodeAnchor->mpNodeLeft)
                pNodeAnchor->mpNodeLeft = pNode;
        }
        else
        {
            pNodeParent->mpNodeRight = pNode;

            if (pNodeParent == pNodeAnchor->mpNodeRight)
                pNodeAnchor->mpNodeRight = pNode;
        }

        while ((pNode != pNodeRootRef) && (pNode->mpNodeParent->mColor == kRBTreeColorRed))
        {
            rbtree_node_base* const pNodeParentParent = pNode->mpNodeParent->mpNodeParent;

            if (pNode->mpNodeParent == pNodeParentParent->mpNodeLeft)
            {
                rbtree_node_base* const pNodeTemp = pNodeParentParent->mpNodeRight;

                if (pNodeTemp && (pNodeTemp->mColor == kRBTreeColorRed))
                {
                    pNode->mpNodeParent->mColor = kRBTreeColorBlack;
                    pNodeTemp->mColor = kRBTreeColorBlack;
                    pNodeParentParent->mColor = kRBTreeColorRed;
                    pNode = pNodeParentParent;
                }
                else
                {
                    if (pNode == pNode->mpNodeParent->mpNodeRight)
                    {
                        pNode = pNode->mpNodeParent;
                        pNodeRootRef = RBTreeRotateLeft(pNode, pNodeRootRef);
                    }

                    pNode->mpNodeParent->mColor = kRBTreeColorBlack;
                    pNodeParentParent->mColor = kRBTreeColorRed;
                    pNodeRootRef = RBTreeRotateRight(pNodeParentParent, pNodeRootRef);
                }
            }
            else
            {
                rbtree_node_base* const pNodeTemp = pNodeParentParent->mpNodeLeft;

                if (pNodeTemp && (pNodeTemp->mColor == kRBTreeColorRed))
                {
                    pNode->mpNodeParent->mColor = kRBTreeColorBlack;
                    pNodeTemp->mColor = kRBTreeColorBlack;
                    pNodeParentParent->mColor = kRBTreeColorRed;
                    pNode = pNodeParentParent;
                }
                else
                {
                    if (pNode == pNode->mpNodeParent->mpNodeLeft)
                    {
                        pNode = pNode->mpNodeParent;
                        pNodeRootRef = RBTreeRotateRight(pNode, pNodeRootRef);
                    }

                    pNode->mpNodeParent->mColor = kRBTreeColorBlack;
                    pNodeParentParent->mColor = kRBTreeColorRed;
                    pNodeRootRef = RBTreeRotateLeft(pNodeParentParent, pNodeRootRef);
                }
            }
        }

        pNodeRootRef->mColor = kRBTreeColorBlack;
    }
}
