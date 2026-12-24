#pragma once

// SDKs/EATech/include/EASTL/heap.h
//
// Burnout's EASTL 0.99.00 heap.h, the part ExportManager::Seal's sort instantiates (via partial_sort, sort.h:564).
// DecFIGS homes promote_heap (heap.h:61), adjust_heap (:110), pop_heap (:226), make_heap (:275) and sort_heap (:336)
// for <Attrib::ExportManager::ExportPolicyPair*, std::ptrdiff_t, ExportPolicyPair>; the value parameters are BY VALUE
// as DWARF prints them. The text follows EASTL's own templates (vendor/EASTL/include/EASTL/heap.h), in the older form
// ARTIST compiles (values by value, no moves). Checked against ARTIST's out-of-line instances: promote_heap 0x82804128, adjust_heap 0x82807540,
// make_heap 0x828092A8, sort_heap 0x82809320 (pop_heap is inlined there).

#include <stddef.h>
#include "SDKs/EATech/include/EASTL/iterator.h"

namespace eastl
{
    // heap.h:61 -- 0x82804128: walk up from position while the parent is less than value (parent = (position - 1) >> 1,
    // srawi), moving each parent down; then store value.
    template <typename RandomAccessIterator, typename Distance, typename T>
    inline void promote_heap(RandomAccessIterator first, Distance topPosition, Distance position, T value)
    {
        for (Distance parentPosition = (position - 1) >> 1;
             (position > topPosition) && (*(first + parentPosition) < value);
             parentPosition = (position - 1) >> 1)
        {
            *(first + position) = *(first + parentPosition);
            position = parentPosition;
        }

        *(first + position) = value;
    }

    // heap.h:110 -- 0x82807540: sift the hole down to a leaf through the larger child (child = 2 * position + 2, the
    // left sibling taken when the right is less), handle the lone last child (child == heapSize), then promote value.
    template <typename RandomAccessIterator, typename Distance, typename T>
    void adjust_heap(RandomAccessIterator first, Distance topPosition, Distance heapSize, Distance position, T value)
    {
        Distance childPosition = (2 * position) + 2;

        for (; childPosition < heapSize; childPosition = (2 * childPosition) + 2)
        {
            if (*(first + childPosition) < *(first + (childPosition - 1)))
                --childPosition;
            *(first + position) = *(first + childPosition);
            position = childPosition;
        }

        if (childPosition == heapSize)
        {
            *(first + position) = *(first + (childPosition - 1));
            position = childPosition - 1;
        }

        eastl::promote_heap<RandomAccessIterator, Distance, T>(first, topPosition, position, value);
    }

    // heap.h:226 -- inlined in sort_heap 0x82809320: move the top to the back and re-adjust the heap of n - 1.
    template <typename RandomAccessIterator>
    inline void pop_heap(RandomAccessIterator first, RandomAccessIterator last)
    {
        typedef typename eastl::iterator_traits<RandomAccessIterator>::difference_type difference_type;
        typedef typename eastl::iterator_traits<RandomAccessIterator>::value_type      value_type;

        const value_type tempBottom(*(last - 1));
        *(last - 1) = *first;
        eastl::adjust_heap<RandomAccessIterator, difference_type, value_type>
            (first, (difference_type)0, (difference_type)(last - first - 1), 0, tempBottom);
    }

    // heap.h:275 -- 0x828092A8: heapSize >= 2, parent = ((heapSize - 2) >> 1) + 1, then adjust every parent down to 0.
    template <typename RandomAccessIterator>
    void make_heap(RandomAccessIterator first, RandomAccessIterator last)
    {
        typedef typename eastl::iterator_traits<RandomAccessIterator>::difference_type difference_type;
        typedef typename eastl::iterator_traits<RandomAccessIterator>::value_type      value_type;

        const difference_type heapSize = last - first;

        if (heapSize >= 2)
        {
            difference_type parentPosition = ((heapSize - 2) >> 1) + 1;

            do {
                --parentPosition;
                eastl::adjust_heap<RandomAccessIterator, difference_type, value_type>
                    (first, parentPosition, heapSize, parentPosition, *(first + parentPosition));
            } while (parentPosition != 0);
        }
    }

    // heap.h:336 -- 0x82809320: pop while more than one element remains.
    template <typename RandomAccessIterator>
    inline void sort_heap(RandomAccessIterator first, RandomAccessIterator last)
    {
        for (; (last - first) > 1; --last)
            eastl::pop_heap<RandomAccessIterator>(first, last);
    }
}
