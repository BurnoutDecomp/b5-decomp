#pragma once

#include <stddef.h>
#include "SDKs/EATech/include/EASTL/type_traits.h"
#include "SDKs/EATech/include/EASTL/iterator.h"

// SDKs/EATech/include/EASTL/internal/generic_iterator.h
//
// The class wrapper around a pointer iterator (DWARF generic_iterator.h:49, instance
// generic_iterator<const Attrib::TypeDesc**, void>). uninitialized_copy_ptr (memory.h:197) wraps its three pointers
// in it; ARTIST's vector::DoInsertValue 0x8280C048 expands the whole chain.
namespace eastl
{
    template <typename Iterator, typename Container = void>
    class generic_iterator
    {
    protected:
        Iterator mIterator;     // generic_iterator.h:51

    public:
        typedef typename iterator_traits<Iterator>::value_type      value_type;
        typedef typename iterator_traits<Iterator>::difference_type difference_type;
        typedef typename iterator_traits<Iterator>::reference       reference;
        typedef typename iterator_traits<Iterator>::pointer         pointer;

        generic_iterator() : mIterator(Iterator()) {}                           // :63
        explicit generic_iterator(const Iterator& x) : mIterator(x) {}          // :66
        reference operator*() const { return *mIterator; }                      // :73
        generic_iterator& operator++() { ++mIterator; return *this; }           // :79
        const Iterator& base() const { return mIterator; }                      // :106
    };

    template <typename Iterator, typename Container>
    struct iterator_traits<generic_iterator<Iterator, Container> >
    {
        typedef typename iterator_traits<Iterator>::value_type      value_type;
        typedef typename iterator_traits<Iterator>::difference_type difference_type;
        typedef typename iterator_traits<Iterator>::pointer         pointer;
        typedef typename iterator_traits<Iterator>::reference       reference;
    };

    // The trait behind copy's locals bInputIsGenericIterator / bOutputIsGenericIterator (algorithm.h:1187, :1188).
    template <typename T>
    struct is_generic_iterator : false_type {};

    template <typename Iterator, typename Container>
    struct is_generic_iterator<generic_iterator<Iterator, Container> > : true_type {};
}
