#pragma once

// SDKs/EATech/include/EASTL/internal/red_black_tree.h
//
// EASTL's red-black tree, the container behind Attrib::TypeTable (DWARF attribdatabase.cpp:17,
// `struct Attrib::TypeTable : public set<Attrib::TypeDesc, less<TypeDesc>, AttribSysPackageAllocator>`).
// The declarations, member order and line numbers follow DWARF
// (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/internal/red_black_tree.h); each member
// carries its DWARF line. The out-of-line helpers (RBTreeInsert, RBTreeDecrement, the two rotations)
// are in red_black_tree.cpp.
//
// Only the members ARTIST instantiates for the one tree the game builds are written: the
// constructors, destructor, size / empty / begin / end, insert, clear / reset, find, and the node
// create / free / nuke / insert-value helpers. The rest of DWARF's surface (erase, bounds, copy,
// swap, validate, reverse iterators, the DoInsertKey family, the hinted insert) has no ARTIST body
// to follow and is not declared here.
//
// ARTIST evidence for the instance (eastl::rbtree<TypeDesc, TypeDesc, less<TypeDesc>,
// AttribSysPackageAllocator, use_self<TypeDesc>, false, true>):
//   find                       0x82807140 (140 B)
//   DoNukeSubtree              0x828074E0 (96 B, the recursion over the right child)
//   DoFreeNode                 0x82805570 (the tree's node free: the allocator's sized free of 0x28 B)
//   DoCreateNode(const value&) 0x82809108 (160 B: the node allocation, then the copy of the 0x18 B value)
//   DoInsertValueImpl          0x8280AB98 (152 B)
//   DoInsertValue(unique)      0x8280BCB8 (300 B)

#include <stddef.h>
#include <new>
#include "SDKs/EATech/include/EASTL/type_traits.h"
#include "SDKs/EATech/include/EASTL/utility.h"
#include "SDKs/EATech/include/EASTL/functional.h"
#include "SDKs/EATech/include/EASTL/allocator.h"

namespace eastl
{
    typedef unsigned int eastl_size_t;     // config.h:799 (uint32_t)

    // red_black_tree.h:57 (the colour constants are written as the literals 0 / 1 in ARTIST's bodies:
    // `stb r30,0xc(r7)` / `li r31,1`)
    enum RBTreeColor
    {
        kRBTreeColorRed,
        kRBTreeColorBlack
    };

    // red_black_tree.h:65
    enum RBTreeSide
    {
        kRBTreeSideLeft,
        kRBTreeSideRight
    };

    // red_black_tree.h:84
    struct rbtree_node_base
    {
        typedef rbtree_node_base this_type;

        this_type* mpNodeRight;     // red_black_tree.h:88
        this_type* mpNodeLeft;      // red_black_tree.h:89
        this_type* mpNodeParent;    // red_black_tree.h:90
        char       mColor;          // red_black_tree.h:91
    };

    // red_black_tree.h:99
    template <typename Value>
    struct rbtree_node : public rbtree_node_base
    {
        Value mValue;               // red_black_tree.h:100
    };

    // The shared (non-template) helpers, red_black_tree.cpp.
    rbtree_node_base* RBTreeDecrement(const rbtree_node_base* pNode);
    void RBTreeInsert(rbtree_node_base* pNode,
                      rbtree_node_base* pNodeParent,
                      rbtree_node_base* pNodeAnchor,
                      RBTreeSide insertionSide);

    // red_black_tree.h:135
    template <typename T, typename Pointer, typename Reference>
    struct rbtree_iterator
    {
        typedef rbtree_iterator<T, Pointer, Reference> this_type;
        typedef rbtree_iterator<T, T*, T&>             iterator;
        typedef rbtree_iterator<T, const T*, const T&> const_iterator;
        typedef eastl_size_t                           size_type;
        typedef T                                      value_type;
        typedef rbtree_node_base                       base_node_type;
        typedef rbtree_node<T>                         node_type;
        typedef Pointer                                pointer;
        typedef Reference                              reference;

        node_type* mpNode;          // red_black_tree.h:149

        rbtree_iterator() : mpNode(0) {}                                                                     // :509
        // DWARF red_black_tree.h:514 takes const rbtree_node<T>* and stores it as the iterator's non-const node pointer.
        explicit rbtree_iterator(const node_type* pNode)                                                      // :514
            : mpNode(static_cast<node_type*>(const_cast<node_type*>(pNode))) {}
        rbtree_iterator(const iterator& x) : mpNode(x.mpNode) {}                                              // :519

        reference operator*() const { return mpNode->mValue; }                                                // :525
        pointer operator->() const { return &mpNode->mValue; }                                                // :531
    };

    // red_black_tree.h:578
    template <typename T, typename PointerA, typename ReferenceA, typename PointerB, typename ReferenceB>
    inline bool operator==(const rbtree_iterator<T, PointerA, ReferenceA>& a,
                           const rbtree_iterator<T, PointerB, ReferenceB>& b)
    {
        return a.mpNode == b.mpNode;
    }

    // red_black_tree.h:596
    template <typename T, typename Pointer, typename Reference>
    inline bool operator!=(const rbtree_iterator<T, Pointer, Reference>& a,
                           const rbtree_iterator<T, Pointer, Reference>& b)
    {
        return a.mpNode != b.mpNode;
    }

    // red_black_tree.h:194
    template <typename Key, typename Value, typename Compare, typename ExtractKey, bool bUniqueKeys, typename RBTree>
    struct rb_base
    {
        typedef ExtractKey extract_key;

        Compare mCompare;                                           // red_black_tree.h:198

        rb_base() : mCompare() {}                                   // :201
        rb_base(const Compare& compare) : mCompare(compare) {}      // :202
    };

    // red_black_tree.h:315
    template <typename Key, typename Value, typename Compare, typename Allocator,
              typename ExtractKey, bool bMutableIterators, bool bUniqueKeys>
    class rbtree
        : public rb_base<Key, Value, Compare, ExtractKey, bUniqueKeys,
                         rbtree<Key, Value, Compare, Allocator, ExtractKey, bMutableIterators, bUniqueKeys> >
    {
    public:
        typedef eastl_size_t size_type;
        typedef Key key_type;
        typedef Value value_type;
        typedef rbtree_node<value_type> node_type;
        typedef typename type_select<bMutableIterators,
                    rbtree_iterator<value_type, value_type*, value_type&>,
                    rbtree_iterator<value_type, const value_type*, const value_type&> >::type iterator;
        typedef rbtree_iterator<value_type, const value_type*, const value_type&> const_iterator;
        typedef Allocator allocator_type;
        typedef Compare key_compare;
        typedef typename type_select<bUniqueKeys, eastl::pair<iterator, bool>, iterator>::type insert_return_type;
        typedef rbtree<Key, Value, Compare, Allocator, ExtractKey, bMutableIterators, bUniqueKeys> this_type;
        typedef rb_base<Key, Value, Compare, ExtractKey, bUniqueKeys, this_type> base_type;
        typedef integral_constant<bool, bUniqueKeys> has_unique_keys_type;
        typedef typename base_type::extract_key extract_key;

        static const size_t kKeyAlignment = __alignof(key_type);               // red_black_tree.h:340
        static const size_t kKeyAlignmentOffset = 0;                           // :341
        static const size_t kValueAlignment = __alignof(value_type);           // :342
        static const size_t kValueAlignmentOffset = 0;                         // :343

        rbtree_node_base mAnchor;                                              // red_black_tree.h:346
        size_type        mnSize;                                               // :347
        allocator_type   mAllocator;                                           // :348

        rbtree(const allocator_type& allocator);                               // :609
        rbtree(const Compare& compare, const allocator_type& allocator);       // :619
        ~rbtree();                                                             // :676

        size_type size() const;                                                // :701
        bool empty() const;                                                    // :706

        iterator begin();                                                      // :712
        const_iterator begin() const;                                          // :718
        iterator end();                                                        // :724
        const_iterator end() const;                                            // :730

        insert_return_type insert(const value_type& value);                    // :844

        void clear();                                                          // :1219
        void reset();                                                          // :1229

        iterator find(const key_type& k);                                      // :1300
        const_iterator find(const key_type& k) const;                          // :1332

    protected:
        node_type* DoAllocateNode();                                           // :1540
        void DoFreeNode(node_type* pNode);                                     // :1547
        node_type* DoCreateNode(const value_type& value);                      // :1591
        void DoNukeSubtree(node_type* pNode);                                  // :1680

        eastl::pair<iterator, bool> DoInsertValue(const value_type& value, true_type);    // :856
        iterator DoInsertValue(const value_type& value, false_type);                      // :914
        iterator DoInsertValueImpl(node_type* pNodeParent, const value_type& value, bool bForceToLeft); // :1165
    };

    // red_black_tree.h:609
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline rbtree<K, V, C, A, E, bM, bU>::rbtree(const allocator_type& allocator)
        : mAnchor(),
          mnSize(0),
          mAllocator(allocator)
    {
        reset();
    }

    // red_black_tree.h:619
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline rbtree<K, V, C, A, E, bM, bU>::rbtree(const C& compare, const allocator_type& allocator)
        : base_type(compare),
          mAnchor(),
          mnSize(0),
          mAllocator(allocator)
    {
        reset();
    }

    // red_black_tree.h:676
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline rbtree<K, V, C, A, E, bM, bU>::~rbtree()
    {
        DoNukeSubtree(static_cast<node_type*>(mAnchor.mpNodeParent));
    }

    // red_black_tree.h:701
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::size_type
    rbtree<K, V, C, A, E, bM, bU>::size() const
    {
        return mnSize;
    }

    // red_black_tree.h:706
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline bool rbtree<K, V, C, A, E, bM, bU>::empty() const
    {
        return (mnSize == 0);
    }

    // red_black_tree.h:712
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::iterator
    rbtree<K, V, C, A, E, bM, bU>::begin()
    {
        return iterator(static_cast<node_type*>(mAnchor.mpNodeLeft));
    }

    // red_black_tree.h:718
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::const_iterator
    rbtree<K, V, C, A, E, bM, bU>::begin() const
    {
        // DWARF :718: begin() const returns a const_iterator over the (const) anchor's leftmost node.
        return const_iterator(static_cast<node_type*>(const_cast<rbtree_node_base*>(mAnchor.mpNodeLeft)));
    }

    // red_black_tree.h:724
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::iterator
    rbtree<K, V, C, A, E, bM, bU>::end()
    {
        return iterator(static_cast<node_type*>(&mAnchor));
    }

    // red_black_tree.h:730
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::const_iterator
    rbtree<K, V, C, A, E, bM, bU>::end() const
    {
        // DWARF :730: end() const returns a const_iterator over the (const) anchor node.
        return const_iterator(static_cast<node_type*>(const_cast<rbtree_node_base*>(&mAnchor)));
    }

    // red_black_tree.h:844
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::insert_return_type
    rbtree<K, V, C, A, E, bM, bU>::insert(const value_type& value)
    {
        return DoInsertValue(value, has_unique_keys_type());
    }

    // red_black_tree.h:856
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    eastl::pair<typename rbtree<K, V, C, A, E, bM, bU>::iterator, bool>
    rbtree<K, V, C, A, E, bM, bU>::DoInsertValue(const value_type& value, true_type)
    {
        extract_key extractKey;

        node_type* pCurrent = static_cast<node_type*>(mAnchor.mpNodeParent);
        node_type* pLowerBound = static_cast<node_type*>(&mAnchor);
        node_type* pParent;

        bool bValueLessThanNode = true;

        while (pCurrent)
        {
            bValueLessThanNode = this->mCompare(extractKey(value), extractKey(pCurrent->mValue));
            pLowerBound = pCurrent;

            if (bValueLessThanNode)
                pCurrent = static_cast<node_type*>(pCurrent->mpNodeLeft);
            else
                pCurrent = static_cast<node_type*>(pCurrent->mpNodeRight);
        }

        pParent = pLowerBound;

        if (bValueLessThanNode)
        {
            if (pLowerBound != static_cast<node_type*>(mAnchor.mpNodeLeft))
            {
                pLowerBound = static_cast<node_type*>(RBTreeDecrement(pLowerBound));
            }
            else
            {
                const iterator itResult(DoInsertValueImpl(pLowerBound, value, false));
                return pair<iterator, bool>(itResult, true);
            }
        }

        if (this->mCompare(extractKey(pLowerBound->mValue), extractKey(value)))
        {
            const iterator itResult(DoInsertValueImpl(pParent, value, false));
            return pair<iterator, bool>(itResult, true);
        }

        return pair<iterator, bool>(iterator(pLowerBound), false);
    }

    // red_black_tree.h:914
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    typename rbtree<K, V, C, A, E, bM, bU>::iterator
    rbtree<K, V, C, A, E, bM, bU>::DoInsertValue(const value_type& value, false_type)
    {
        node_type* pCurrent = static_cast<node_type*>(mAnchor.mpNodeParent);
        node_type* pRangeEnd = static_cast<node_type*>(&mAnchor);
        extract_key extractKey;

        while (pCurrent)
        {
            pRangeEnd = pCurrent;

            if (this->mCompare(extractKey(value), extractKey(pCurrent->mValue)))
                pCurrent = static_cast<node_type*>(pCurrent->mpNodeLeft);
            else
                pCurrent = static_cast<node_type*>(pCurrent->mpNodeRight);
        }

        return DoInsertValueImpl(pRangeEnd, value, false);
    }

    // red_black_tree.h:1165
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    typename rbtree<K, V, C, A, E, bM, bU>::iterator
    rbtree<K, V, C, A, E, bM, bU>::DoInsertValueImpl(node_type* pNodeParent, const value_type& value, bool bForceToLeft)
    {
        RBTreeSide side;
        extract_key extractKey;

        if (bForceToLeft || (pNodeParent == &mAnchor) || this->mCompare(extractKey(value), extractKey(pNodeParent->mValue)))
            side = kRBTreeSideLeft;
        else
            side = kRBTreeSideRight;

        node_type* const pNodeNew = DoCreateNode(value);
        RBTreeInsert(pNodeNew, pNodeParent, &mAnchor, side);
        mnSize++;

        return iterator(pNodeNew);
    }

    // red_black_tree.h:1219
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline void rbtree<K, V, C, A, E, bM, bU>::clear()
    {
        DoNukeSubtree(static_cast<node_type*>(mAnchor.mpNodeParent));
        reset();
    }

    // red_black_tree.h:1229
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline void rbtree<K, V, C, A, E, bM, bU>::reset()
    {
        mAnchor.mpNodeRight = &mAnchor;
        mAnchor.mpNodeLeft = &mAnchor;
        mAnchor.mpNodeParent = 0;
        mAnchor.mColor = kRBTreeColorRed;
        mnSize = 0;
    }

    // red_black_tree.h:1300
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    typename rbtree<K, V, C, A, E, bM, bU>::iterator
    rbtree<K, V, C, A, E, bM, bU>::find(const key_type& k)
    {
        extract_key extractKey;

        node_type* pCurrent = static_cast<node_type*>(mAnchor.mpNodeParent);
        node_type* pRangeEnd = static_cast<node_type*>(&mAnchor);

        while (pCurrent)
        {
            if (!this->mCompare(extractKey(pCurrent->mValue), k))
            {
                pRangeEnd = pCurrent;
                pCurrent = static_cast<node_type*>(pCurrent->mpNodeLeft);
            }
            else
                pCurrent = static_cast<node_type*>(pCurrent->mpNodeRight);
        }

        if ((pRangeEnd != &mAnchor) && !this->mCompare(k, extractKey(pRangeEnd->mValue)))
            return iterator(pRangeEnd);
        return iterator(static_cast<node_type*>(&mAnchor));
    }

    // red_black_tree.h:1332
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::const_iterator
    rbtree<K, V, C, A, E, bM, bU>::find(const key_type& k) const
    {
        typedef rbtree<K, V, C, A, E, bM, bU> rbtree_type;
        // DWARF :1332: the const search is the non-const find (:1300) on the same tree; GetTypeDesc 0x82808118 reaches it through
        // a DatabasePrivate const reference and calls the one body at 0x82807140.
        return const_iterator(const_cast<rbtree_type*>(this)->find(k));
    }

    // red_black_tree.h:1540
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline typename rbtree<K, V, C, A, E, bM, bU>::node_type*
    rbtree<K, V, C, A, E, bM, bU>::DoAllocateNode()
    {
        return static_cast<node_type*>(allocate_memory(mAllocator, sizeof(node_type), kValueAlignment, kValueAlignmentOffset));
    }

    // red_black_tree.h:1547
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    inline void rbtree<K, V, C, A, E, bM, bU>::DoFreeNode(node_type* pNode)
    {
        pNode->mValue.~value_type();
        CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(pNode, sizeof(node_type));
    }

    // red_black_tree.h:1591
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    typename rbtree<K, V, C, A, E, bM, bU>::node_type*
    rbtree<K, V, C, A, E, bM, bU>::DoCreateNode(const value_type& value)
    {
        node_type* const pNode = DoAllocateNode();

        new (&pNode->mValue) value_type(value);

        return pNode;
    }

    // red_black_tree.h:1680
    template <typename K, typename V, typename C, typename A, typename E, bool bM, bool bU>
    void rbtree<K, V, C, A, E, bM, bU>::DoNukeSubtree(node_type* pNode)
    {
        while (pNode)
        {
            DoNukeSubtree(static_cast<node_type*>(pNode->mpNodeRight));

            node_type* const pNodeLeft = static_cast<node_type*>(pNode->mpNodeLeft);
            DoFreeNode(pNode);
            pNode = pNodeLeft;
        }
    }
}
