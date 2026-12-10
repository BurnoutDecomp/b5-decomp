#pragma once

#include <stddef.h>

// SDKs/EATech/include/EASTL/iterator.h
//
// The pointer specialization of iterator_traits, the only iterator type the AttribSys vector's copy helpers
// are instantiated with (DWARF algorithm.h:1103 copy_chooser<const Attrib::TypeDesc**, const Attrib::TypeDesc**>).
namespace eastl
{
    template <typename Iterator>
    struct iterator_traits;

    template <typename T>
    struct iterator_traits<T*>
    {
        typedef T         value_type;
        typedef ptrdiff_t difference_type;
        typedef T*        pointer;
        typedef T&        reference;
    };
}
