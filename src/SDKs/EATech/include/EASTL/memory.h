#pragma once

#include <new>
#include "SDKs/EATech/include/EASTL/type_traits.h"
#include "SDKs/EATech/include/EASTL/iterator.h"
#include "SDKs/EATech/include/EASTL/algorithm.h"

// SDKs/EATech/include/EASTL/memory.h
//
// The one piece of EASTL's memory.h the AttribSys vector instantiates. DWARF
// (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/memory.h:3-4) homes uninitialized_copy_ptr at
// memory.h:197 and its integral_constant<bool,true> implementation at memory.h:133. The pointer form is the only
// one ARTIST instantiates (vector<const Attrib::TypeDesc*>); for a trivially copyable element the
// implementation is eastl::copy of the range (ARTIST 0x8280C0F0..0x8280C148: one memcpy, the result advanced by
// the element count).
namespace eastl
{
    // memory.h:133
    template <typename InputIterator, typename ForwardIterator>
    ForwardIterator uninitialized_copy_impl(InputIterator lFirst, InputIterator lLast, ForwardIterator lResult, true_type)
    {
        return eastl::copy(lFirst, lLast, lResult);
    }

    template <typename InputIterator, typename ForwardIterator>
    ForwardIterator uninitialized_copy_impl(InputIterator lFirst, InputIterator lLast, ForwardIterator lResult, false_type)
    {
        typedef typename iterator_traits<InputIterator>::value_type value_type;
        for (; lFirst != lLast; ++lFirst, ++lResult)
            ::new(static_cast<void*>(lResult)) value_type(*lFirst);
        return lResult;
    }

    // memory.h:197
    template <typename InputIterator, typename ForwardIterator>
    ForwardIterator uninitialized_copy_ptr(InputIterator lFirst, InputIterator lLast, ForwardIterator lResult)
    {
        typedef typename iterator_traits<InputIterator>::value_type value_type;
        const generic_iterator<ForwardIterator, void> i(uninitialized_copy_impl(
            generic_iterator<InputIterator, void>(lFirst), generic_iterator<InputIterator, void>(lLast),
            generic_iterator<ForwardIterator, void>(lResult),
            integral_constant<bool, has_trivial_copy<value_type>::value>()));   // memory.h:200
        return i.base();
    }
}
