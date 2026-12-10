#pragma once

// SDKs/EATech/include/EASTL/functional.h
//
// `less`, the ordering the AttribSys type table uses. DWARF
// (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/functional.h) places binary_function at :33
// and `struct less<T> : public binary_function<T,T,bool>` at :133 with `operator()(const T&, const T&)
// const` at :134.

namespace eastl
{
    // functional.h:33
    template <typename Argument1, typename Argument2, typename Result>
    struct binary_function
    {
        typedef Argument1 first_argument_type;
        typedef Argument2 second_argument_type;
        typedef Result    result_type;
    };

    // functional.h:133
    template <typename T>
    struct less : public binary_function<T, T, bool>
    {
        bool operator()(const T& a, const T& b) const { return a < b; }         // functional.h:134
    };
}
