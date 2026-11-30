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

    __declspec(noinline) void PushFront(const T& value)
    {
        Node* node = new Node(value);
        node->mNext = mHead;
        mHead = node;
    }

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

    __declspec(noinline) void Erase(Iterator& position)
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
