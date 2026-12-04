#pragma once

#include <cstddef>

namespace CommonSense { namespace SingleList {

template <typename T, typename Policy>
class SingleList
{
    typedef typename Policy::Allocator Allocator;

    struct Node
    {
        T mData;
        Node* mNext;

        explicit Node(const T& value) : mData(value), mNext(0) {}

        static void* operator new(size_t size) { return Allocator::Alloc(size); }
        static void operator delete(void* block, size_t size) { Allocator::Free(block, size); }
    };

public:
    class Iterator
    {
        friend class SingleList;
        Node* mNode;
        explicit Iterator(Node* node) : mNode(node) {}

    public:
        Iterator() : mNode(0) {}

        Iterator& operator++()
        {
            mNode = mNode->mNext;
            return *this;
        }

        T& operator*() const { return mNode->mData; }

        bool operator==(const Iterator& other) const { return mNode == other.mNode; }
        bool operator!=(const Iterator& other) const { return !(*this == other); }
    };

    SingleList() : mHead(0) {}
    ~SingleList()
    {
        while (mHead)
            PopFront();
    }

    bool Empty() const { return mHead == 0; }
    Iterator Begin() { return Iterator(mHead); }
    Iterator End() { return Iterator(); }

    void PushFront(const T& value)
    {
        Node* node = new Node(value);
        node->mNext = mHead;
        mHead = node;
    }

    // Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST keeps PopFront out of
    // line for SingleList<AptFile*, AptSingleListPolicy> (0x82AEC418, 84 B) and calls it from
    // AptLoader::Invalidate (0x82AEEA08) and from the inlined ~SingleList in ~AptLoader (0x82AFF9D0);
    // no inlined copy exists. At /O2 the XDK folds it into ~SingleList. Satisfies AptLoader::~AptLoader
    // 0x82AFF958. (PushFront and Erase are also out of line in ARTIST, 0x82AEC3A0 / 0x82AEC470, but
    // plain inline already gives the same bytes for every function here, so they carry no directive.)
    __declspec(noinline) void PopFront()
    {
        if (mHead)
        {
            Node* next = mHead->mNext;
            delete mHead;
            mHead = next;
        }
    }

    void EraseAfter(Iterator& previous)
    {
        Node* erased = previous.mNode->mNext;
        if (erased)
            previous.mNode->mNext = erased->mNext;
        delete erased;
    }

    void Erase(Iterator& position)
    {
        if (position.mNode == mHead)
        {
            PopFront();
            return;
        }
        for (Node* node = mHead; node; node = node->mNext)
        {
            if (node->mNext == position.mNode)
            {
                Iterator previous(node);
                EraseAfter(previous);
                return;
            }
        }
    }

private:
    SingleList(const SingleList&);
    SingleList& operator=(const SingleList&);

    Node* mHead;
};

}}
