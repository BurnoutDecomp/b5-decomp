#pragma once

// SDKs/EATech/include/EASTL/sort.h
//
// Burnout's EASTL 0.99.00 sort.h, the part ExportManager::Seal (DWARF attribloadandgo.cpp:50) instantiates through
// eastl::sort<ExportPolicyPair*>. DecFIGS homes kQuickSortLimit (sort.h:468), Log2 (:471), get_partition (:490),
// insertion_sort_simple (:530), partial_sort (:564), quick_sort_impl (:650), quick_sort (:700), sort (:745) and
// insertion_sort (:166). The text follows EASTL's own templates (vendor/EASTL/include/EASTL/sort.h), in the older form
// ARTIST compiles: the pivot and the recursion count by value, no moves. Checked against ARTIST's out-of-line instances: insertion_sort 0x82803E20,
// insertion_sort_simple 0x82803EA0, get_partition 0x8280AC30, partial_sort 0x8280ACB0, quick_sort_impl 0x8280BDE8,
// quick_sort 0x8280C1C0 (Log2 inlined there; sort inlined into its caller).

#include <stddef.h>
#include "SDKs/EATech/include/EASTL/iterator.h"
#include "SDKs/EATech/include/EASTL/algorithm.h"   // median (:817), iter_swap (:923)
#include "SDKs/EATech/include/EASTL/heap.h"        // make_heap / adjust_heap / sort_heap (partial_sort)

namespace eastl
{
    // sort.h:166 -- 0x82803E20: guarded insertion sort (stops at first). Written from ARTIST's loop with the names of
    // vendor/EASTL's version: it tests the insert position against first (0x82803E40, E78) and steps both positions (E70, E80).
    template <typename BidirectionalIterator>
    void insertion_sort(BidirectionalIterator first, BidirectionalIterator last)
    {
        typedef typename eastl::iterator_traits<BidirectionalIterator>::value_type value_type;

        if (first != last)
        {
            BidirectionalIterator i = first;

            for (++i; i != last; ++i)
            {
                const value_type      insertValue(*i);
                BidirectionalIterator insertPosition = i;
                BidirectionalIterator movePosition = i;

                for (--movePosition; insertPosition != first && insertValue < *movePosition; --insertPosition, --movePosition)
                    *insertPosition = *movePosition;

                *insertPosition = insertValue;
            }
        }
    }

    // sort.h:468
    static const int kQuickSortLimit = 28;

    // sort.h:471 -- inlined in quick_sort 0x8280C1C0 (count the shifts to zero, minus one).
    template <typename Size>
    inline Size Log2(Size n)
    {
        int i;
        for (i = 0; n; ++i)
            n >>= 1;
        return i - 1;
    }

    // sort.h:490 -- 0x8280AC30: Hoare partition around a by-value pivot.
    template <typename RandomAccessIterator, typename T>
    inline RandomAccessIterator get_partition(RandomAccessIterator first, RandomAccessIterator last, T pivotValue)
    {
        for (; ; ++first)
        {
            while (*first < pivotValue)
                ++first;

            --last;

            while (pivotValue < *last)
                --last;

            if (first >= last)
                return first;

            eastl::iter_swap(first, last);
        }
    }

    // sort.h:530 -- 0x82803EA0: unguarded insertion sort (a smaller element is known to precede the range).
    template <typename RandomAccessIterator>
    inline void insertion_sort_simple(RandomAccessIterator first, RandomAccessIterator last)
    {
        typedef typename eastl::iterator_traits<RandomAccessIterator>::value_type value_type;

        for (RandomAccessIterator current = first; current != last; ++current)
        {
            RandomAccessIterator end(current), prev(current);
            const value_type     value(*current);

            for (--prev; value < *prev; --end, --prev)
                *end = *prev;

            *end = value;
        }
    }

    // sort.h:564 -- 0x8280ACB0: heap-select the smallest (middle - first) elements, then sort that heap.
    template <typename RandomAccessIterator>
    inline void partial_sort(RandomAccessIterator first, RandomAccessIterator middle, RandomAccessIterator last)
    {
        typedef typename eastl::iterator_traits<RandomAccessIterator>::difference_type difference_type;
        typedef typename eastl::iterator_traits<RandomAccessIterator>::value_type      value_type;

        eastl::make_heap<RandomAccessIterator>(first, middle);

        for (RandomAccessIterator i = middle; i < last; ++i)
        {
            if (*i < *first)
            {
                const value_type temp(*i);
                *i = *first;
                eastl::adjust_heap<RandomAccessIterator, difference_type, value_type>
                    (first, difference_type(0), difference_type(middle - first), difference_type(0), temp);
            }
        }

        eastl::sort_heap<RandomAccessIterator>(first, middle);
    }

    // sort.h:650 -- 0x8280BDE8: introsort loop (median-of-three pivot), heap sort when the recursion budget runs out.
    template <typename RandomAccessIterator, typename Size>
    inline void quick_sort_impl(RandomAccessIterator first, RandomAccessIterator last, Size kRecursionCount)
    {
        while (((last - first) > kQuickSortLimit) && (kRecursionCount > 0))
        {
            const RandomAccessIterator position(eastl::get_partition(first, last,
                eastl::median(*first, *(first + (last - first) / 2), *(last - 1))));

            eastl::quick_sort_impl(position, last, --kRecursionCount);
            last = position;
        }

        if (kRecursionCount == 0)
            eastl::partial_sort(first, last, last);
    }

    // sort.h:700 -- 0x8280C1C0: quick sort to runs of kQuickSortLimit, then insertion sort.
    template <typename RandomAccessIterator>
    void quick_sort(RandomAccessIterator first, RandomAccessIterator last)
    {
        typedef typename eastl::iterator_traits<RandomAccessIterator>::difference_type difference_type;

        if (first != last)
        {
            eastl::quick_sort_impl(first, last, 2 * Log2(last - first));

            if ((last - first) > (difference_type)kQuickSortLimit)
            {
                eastl::insertion_sort(first, first + kQuickSortLimit);
                eastl::insertion_sort_simple(first + kQuickSortLimit, last);
            }
            else
                eastl::insertion_sort(first, last);
        }
    }

    // sort.h:745
    template <typename RandomAccessIterator>
    inline void sort(RandomAccessIterator first, RandomAccessIterator last)
    {
        eastl::quick_sort<RandomAccessIterator>(first, last);
    }
}
