#pragma once

// SDKs/EATech/include/EASTL/utility.h
//
// eastl::pair and the key extractors the red-black tree uses. DWARF
// (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/utility.h) places `pair` at :69 (members
// first / second :73-:74, constructors :146 / :154 / :162) and `use_self` at :102.

namespace eastl
{
    // utility.h:69
    template <typename T1, typename T2>
    struct pair
    {
        typedef T1 first_type;
        typedef T2 second_type;

        T1 first;     // utility.h:73
        T2 second;    // utility.h:74

        pair() : first(), second() {}                                            // utility.h:146
        pair(const T1& x) : first(x), second() {}                                // utility.h:154
        pair(const T1& x, const T2& y) : first(x), second(y) {}                  // utility.h:162
    };

    // utility.h:102
    template <typename T>
    struct use_self
    {
        const T& operator()(const T& x) const { return x; }                      // utility.h:105
    };

    // utility.h:117
    template <typename Pair>
    struct use_first
    {
        const typename Pair::first_type& operator()(const Pair& x) const { return x.first; }   // utility.h:120
    };
}
