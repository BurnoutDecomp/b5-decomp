#pragma once

// SDKs/EATech/include/EASTL/algorithm.h
//
// Burnout's EASTL 0.99.00 algorithm.h, the part the AttribSys code instantiates. DecFIGS homes
// `lower_bound<const Attrib::Definition*, Attrib::Definition>` and
// `lower_bound<Attrib::ExportManager::ExportPolicyPair*, Attrib::ExportManager::ExportPolicyPair>`
// at EASTL/algorithm.h:2296 (the overload without a Compare argument; ARTIST keeps one out-of-line
// instance of each, 0x82808E68 and 0x82808FE8). The text follows EASTL's own lower_bound (the same
// template ships in vendor/EASTL/include/EASTL/algorithm.h): a binary search over [first, last) for
// the first element that is not less than `value`, on the element type's operator<. The two
// iterator helpers EASTL calls, eastl::distance and eastl::advance, are spelled as the pointer
// arithmetic they reduce to for the random-access pointers the AttribSys tables use (the vendor
// EABase does not configure for the Xbox 360, so the vendor header cannot be included here).

#include <stddef.h>
#include <string.h>
#include "SDKs/EATech/include/EASTL/type_traits.h"
#include "SDKs/EATech/include/EASTL/iterator.h"
#include "SDKs/EATech/include/EASTL/internal/generic_iterator.h"

namespace eastl
{
    // max_alt: the form of max EASTL's containers use, under a name the windows.h macro does not touch (deque::DoInit,
    // vendor/EASTL/include/EASTL/deque.h:846). By reference here: ARTIST stores both operands and selects an address
    // (0x82C455E4..0x82C45600).
    template <typename T>
    inline const T& max_alt(const T& a, const T& b)
    {
        return a < b ? b : a;
    }

    // algorithm.h:1093 / :1128 (DWARF do_copy): the byte-copy and element-wise forms, chosen on the element's copy
    // trait by copy_chooser (:1103, local bHasTrivialCopy :1109). EASTL 0.99.00 copies trivial elements with memcpy
    // (ARTIST 0x8280C920, the erase of vector<const TypeDesc*>).
    template <typename T>
    T* do_copy(const T* first, const T* last, T* result, true_type)
    {
        return static_cast<T*>(memcpy(result, first, static_cast<size_t>(reinterpret_cast<const char*>(last) - reinterpret_cast<const char*>(first)))) + (last - first);
    }

    template <typename InputIterator, typename OutputIterator>
    OutputIterator do_copy(InputIterator lFirst, InputIterator lLast, OutputIterator lResult, false_type)
    {
        for (; lFirst != lLast; ++lResult, ++lFirst)
            *lResult = *lFirst;
        return lResult;
    }

    // algorithm.h:1103
    template <typename InputIterator, typename OutputIterator>
    OutputIterator copy_chooser(InputIterator lFirst, InputIterator lLast, OutputIterator lResult)
    {
        typedef typename iterator_traits<InputIterator>::value_type value_type;
        const bool bHasTrivialCopy = has_trivial_copy<value_type>::value;   // algorithm.h:1109
        return do_copy(lFirst, lLast, lResult, integral_constant<bool, bHasTrivialCopy>());
    }

    // algorithm.h:1158 (DWARF do_copy<generic_iterator<const TypeDesc**>, ...>): three wrapped pointers are copied as the
    // pointers they hold and the end is wrapped again.
    template <typename Iterator>
    generic_iterator<Iterator> do_copy(generic_iterator<Iterator> lFirst, generic_iterator<Iterator> lLast,
        generic_iterator<Iterator> lResult, true_type /*lbInput*/, true_type /*lbOutput*/)
    {
        Iterator lpEnd = copy_chooser(lFirst.base(), lLast.base(), lResult.base());
        return generic_iterator<Iterator>(lpEnd);
    }

    template <typename InputIterator, typename OutputIterator, bool bInput, bool bOutput>
    OutputIterator do_copy(InputIterator lFirst, InputIterator lLast, OutputIterator lResult,
        integral_constant<bool, bInput>, integral_constant<bool, bOutput>)
    {
        return copy_chooser(lFirst, lLast, lResult);
    }

    // algorithm.h:1182, with DWARF's two locals (:1187, :1188).
    template <typename InputIterator, typename OutputIterator>
    OutputIterator copy(InputIterator lFirst, InputIterator lLast, OutputIterator lResult)
    {
        const bool bInputIsGenericIterator(is_generic_iterator<InputIterator>::value);
        const bool bOutputIsGenericIterator(is_generic_iterator<OutputIterator>::value);
        return do_copy(lFirst, lLast, lResult, integral_constant<bool, bInputIsGenericIterator>(),
            integral_constant<bool, bOutputIsGenericIterator>());
    }

    // algorithm.h:1253 (do_copy_backward): memmove of the whole range for a trivially copyable element, ARTIST
    // 0x8280C0EC (the in-place arm of vector::DoInsertValue moves [position, end - 1) up one slot).
    template <typename BidirectionalIterator1, typename BidirectionalIterator2>
    BidirectionalIterator2 do_copy_backward(BidirectionalIterator1 lFirst, BidirectionalIterator1 lLast,
                                            BidirectionalIterator2 lResult, true_type)
    {
        // ARTIST 0x8280C0D8..0x8280C0EC: the byte count is the raw pointer difference and the destination the result
        // end moved back by the element count.
        return static_cast<BidirectionalIterator2>(memmove(lResult - (lLast - lFirst), lFirst,
            static_cast<size_t>(reinterpret_cast<const char*>(lLast) - reinterpret_cast<const char*>(lFirst))));
    }

    template <typename BidirectionalIterator1, typename BidirectionalIterator2>
    BidirectionalIterator2 do_copy_backward(BidirectionalIterator1 lFirst, BidirectionalIterator1 lLast,
                                            BidirectionalIterator2 lResult, false_type)
    {
        while (lLast != lFirst)
            *--lResult = *--lLast;
        return lResult;
    }

    // algorithm.h:1228
    template <typename BidirectionalIterator1, typename BidirectionalIterator2>
    BidirectionalIterator2 copy_backward_chooser(BidirectionalIterator1 lFirst, BidirectionalIterator1 lLast,
                                                 BidirectionalIterator2 lResult)
    {
        typedef typename iterator_traits<BidirectionalIterator1>::value_type value_type;
        const bool bHasTrivialCopy = has_trivial_copy<value_type>::value;   // algorithm.h:1234
        return do_copy_backward(lFirst, lLast, lResult, integral_constant<bool, bHasTrivialCopy>());
    }

    // algorithm.h:1305
    template <typename BidirectionalIterator1, typename BidirectionalIterator2>
    BidirectionalIterator2 copy_backward(BidirectionalIterator1 lFirst, BidirectionalIterator1 lLast,
                                         BidirectionalIterator2 lResult)
    {
        return copy_backward_chooser(lFirst, lLast, lResult);
    }

    // algorithm.h:1569 (DWARF: find<Attrib::AssetID*, Attrib::ExportID> and the ListIterator instances beside it): the
    // linear search of [first, last) for the first element equal to value.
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

    template <typename ForwardIterator, typename T>
    ForwardIterator lower_bound(ForwardIterator first, ForwardIterator last, const T& value)
    {
        ptrdiff_t d = last - first;   // eastl::distance(first, last)

        while (d > 0)
        {
            ForwardIterator i = first;
            ptrdiff_t d2 = d >> 1;    // '>>1' rather than '/2': EASTL's own note on the MSVC code for '/2'

            i += d2;                  // eastl::advance(i, d2)

            if (*i < value)
            {
                first = ++i;
                d -= d2 + 1;
            }
            else
                d = d2;
        }
        return first;
    }
    // algorithm.h:817 -- 0x82804078 (median<ExportPolicyPair>, quick_sort_impl's pivot): the middle of three by operator<.
    template <typename T>
    inline const T& median(const T& a, const T& b, const T& c)
    {
        if (a < b)
        {
            if (b < c)
                return b;
            else if (a < c)
                return c;
            else
                return a;
        }
        else if (a < c)
            return a;
        else if (b < c)
            return c;
        return b;
    }

    // algorithm.h:923 -- inlined in get_partition 0x8280AC30 (the element swap).
    template <typename ForwardIterator1, typename ForwardIterator2>
    inline void iter_swap(ForwardIterator1 a, ForwardIterator2 b)
    {
        typedef typename eastl::iterator_traits<ForwardIterator1>::value_type value_type_a;

        value_type_a temp(*a);
        *a = *b;
        *b = temp;
    }
}
