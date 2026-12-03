#pragma once

#include <stddef.h>
#include <new>
#include "SDKs/EATech/include/EASTL/allocator.h"

namespace eastl
{
    // Native EASTL list layout. ARTIST 0x8280C65C and 0x8280C6A0 build
    // a sentinel followed by the allocator, with no cached size field.
    struct ListNodeBase
    {
        ListNodeBase* mpNext;
        ListNodeBase* mpPrev;

        void insert(ListNodeBase* lpNext)
        {
            mpNext = lpNext;
            mpPrev = lpNext->mpPrev;
            lpNext->mpPrev->mpNext = this;
            lpNext->mpPrev = this;
        }

        void remove()
        {
            mpPrev->mpNext = mpNext;
            mpNext->mpPrev = mpPrev;
        }
    };

    template <typename T>
    struct ListNode : public ListNodeBase
    {
        T mValue;
    };

    template <typename T, typename Pointer, typename Reference>
    struct ListIterator
    {
        ListNodeBase* mpNode;

        explicit ListIterator(ListNodeBase* lpNode) : mpNode(lpNode) {}
        Reference operator*() const { return static_cast<ListNode<T>*>(mpNode)->mValue; }
        ListIterator& operator++() { mpNode = mpNode->mpNext; return *this; }
        bool operator==(const ListIterator& lrOther) const { return mpNode == lrOther.mpNode; }
        bool operator!=(const ListIterator& lrOther) const { return mpNode != lrOther.mpNode; }
    };

    template <typename Iterator, typename T>
    Iterator find(Iterator lFirst, Iterator lLast, const T& lrValue)
    {
        for (; lFirst != lLast; ++lFirst)
        {
            if (*lFirst == lrValue)
                break;
        }
        return lFirst;
    }

    template <typename T, typename Allocator>
    class ListBase
    {
    protected:
        typedef ListNode<T> node_type;

        // EASTL 0.99.00 list.h:188-189.
        static const size_t kAlignment = __alignof(T);
        static const size_t kAlignmentOffset = 0;

        explicit ListBase(const Allocator& lrAllocator)
            : mNode(), mAllocator(lrAllocator)
        {
            mNode.mpNext = &mNode;
            mNode.mpPrev = &mNode;
        }

        ~ListBase()
        {
            DoClear();
        }

        node_type* DoAllocateNode()
        {
            return static_cast<node_type*>(allocate_memory(mAllocator, sizeof(node_type), kAlignment, kAlignmentOffset));
        }

        void DoFreeNode(node_type* lpNode);
        void DoClear();

        ListNodeBase mNode;
        Allocator mAllocator;

    private:
        ListBase(const ListBase&);
        ListBase& operator=(const ListBase&);
    };

    // Burnout's EASTL 0.99.00 (list.h:651) frees a node through the AttribSys EASTL allocator's
    // accounting free (the tree's FreeSized).
    template <typename T, typename Allocator>
    void ListBase<T, Allocator>::DoFreeNode(node_type* lpNode)
    {
        CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(lpNode, sizeof(node_type));
    }

    template <typename T, typename Allocator>
    void ListBase<T, Allocator>::DoClear()
    {
        ListNodeBase* lpNode = mNode.mpNext;
        while (lpNode != &mNode)
        {
            node_type* lpRetired = static_cast<node_type*>(lpNode);
            lpNode = lpNode->mpNext;
            lpRetired->~node_type();
            CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(lpRetired, sizeof(node_type));
        }
    }

    template <typename T, typename Allocator>
    class list : public ListBase<T, Allocator>
    {
        typedef ListBase<T, Allocator> base_type;
        typedef typename base_type::node_type node_type;

    public:
        typedef ListIterator<T, T*, T&> iterator;

        explicit list(const Allocator& lrAllocator = Allocator())
            : base_type(lrAllocator) {}

        iterator begin() { return iterator(this->mNode.mpNext); }
        iterator end() { return iterator(&this->mNode); }
        bool empty() const { return this->mNode.mpNext == &this->mNode; }

        size_t size() const
        {
            size_t lnCount = 0;
            for (const ListNodeBase* lpNode = this->mNode.mpNext;
                 lpNode != &this->mNode; lpNode = lpNode->mpNext)
                ++lnCount;
            return lnCount;
        }

        void push_back(const T& lrValue)
        {
            DoCreateNode(lrValue)->insert(&this->mNode);
        }

        void pop_front()
        {
            node_type* lpNode = static_cast<node_type*>(this->mNode.mpNext);
            lpNode->remove();
            lpNode->~node_type();
            this->DoFreeNode(lpNode);
        }

        T& front() { return *begin(); }

    protected:
        ListNode<T>* DoCreateNode(const T& lrValue);
    };

    template <typename T, typename Allocator>
    ListNode<T>* list<T, Allocator>::DoCreateNode(const T& lrValue)
    {
        node_type* lpNode = this->DoAllocateNode();
        ::new (static_cast<void*>(&lpNode->mValue)) T(lrValue);
        return lpNode;
    }
}
