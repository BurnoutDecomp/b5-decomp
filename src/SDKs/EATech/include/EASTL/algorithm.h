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

namespace eastl
{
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
}
