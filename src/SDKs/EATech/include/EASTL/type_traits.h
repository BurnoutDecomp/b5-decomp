#pragma once

// SDKs/EATech/include/EASTL/type_traits.h
//
// The pieces of EASTL's type_traits.h the AttribSys containers instantiate. DWARF
// (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/type_traits.h:173-174) records
// `struct eastl::integral_constant<bool,true>` and `<bool,false>` with their `value`; the tree's
// DoInsertValue / DoInsertKey overloads (red_black_tree.h:856..1127) are selected on them. The
// selector DWARF names at type_compound.h:279 picks the iterator type from bMutableIterators.

namespace eastl
{
    // type_traits.h:173
    template <typename T, T v>
    struct integral_constant
    {
        static const T value = v;                   // type_traits.h:174
        typedef T value_type;
        typedef integral_constant<T, v> type;
    };

    typedef integral_constant<bool, true>  true_type;
    typedef integral_constant<bool, false> false_type;

    // type_compound.h:279: the compile-time `if` rbtree uses for its iterator typedef.
    template <bool bCondition, typename ConditionIsTrueType, typename ConditionIsFalseType>
    struct type_select
    {
        typedef ConditionIsTrueType type;
    };

    template <typename ConditionIsTrueType, typename ConditionIsFalseType>
    struct type_select<false, ConditionIsTrueType, ConditionIsFalseType>
    {
        typedef ConditionIsFalseType type;
    };

    // type_properties.h: a type whose copy is a plain byte copy (a pointer is one). The vector's copy and
    // uninitialized_copy_ptr choose memcpy / memmove on it (ARTIST 0x8280C920 and 0x8280C0EC call them).
    template <typename T>
    struct has_trivial_copy : integral_constant<bool, __has_trivial_copy(T)> {};

    template <typename T>
    struct has_trivial_copy<T*> : true_type {};
    template <> struct has_trivial_copy<int> : public true_type {};   // Realmc's vector<int>: memcpy / memmove, 0x82C46E54, 0x82C46FBC
}
