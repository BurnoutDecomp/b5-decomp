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

        // The successor as a value. ARTIST's AptLoader::Invalidate shows it (0x82AEEA18, 0x82AEEA30: the step reuses the link the
        // test read); no build keeps the name.
        Iterator Next() const { return Iterator(mNode->mNext); }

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

    void PopFront()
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
        if (previous.mNode->mNext)   // the member, not the local: 0x82AF83D4 and 0x82AF83E4 test it separately
            previous.mNode->mNext = previous.mNode->mNext->mNext;
        delete erased;
    }

    void Erase(Iterator& position)
    {
        if (position.mNode == mHead)
        {
            PopFront();
            return;
        }
        Iterator previous(mHead);
        while (previous.mNode)
        {
            if (previous.mNode->mNext == position.mNode)
                break;
            ++previous;
        }
        EraseAfter(previous);
    }

private:
    SingleList(const SingleList&);
    SingleList& operator=(const SingleList&);

    Node* mHead;
};

}}
