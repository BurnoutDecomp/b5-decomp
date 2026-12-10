#pragma once

// SDKs/EATech/include/EASTL/set.h
//
// eastl::set over the red-black tree. DWARF (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/set.h:74)
// records `struct eastl::set<Attrib::TypeDesc, less<TypeDesc>, AttribSysPackageAllocator>
// : public rbtree<TypeDesc, TypeDesc, less<TypeDesc>, AttribSysPackageAllocator, use_self<TypeDesc>, false, true>`
// with the constructors at :185 / :193 and erase / count / equal_range at :219..:283. Only the
// constructors are written; the game's one set is only inserted into and searched (see red_black_tree.h).

#include "SDKs/EATech/include/EASTL/internal/red_black_tree.h"

namespace eastl
{
    // set.h:74
    template <typename Key, typename Compare, typename Allocator>
    class set
        : public rbtree<Key, Key, Compare, Allocator, eastl::use_self<Key>, false, true>
    {
    public:
        typedef rbtree<Key, Key, Compare, Allocator, eastl::use_self<Key>, false, true> base_type;
        typedef typename base_type::allocator_type allocator_type;

        // set.h:185. The default allocator argument is `allocator_type()`: the package allocator is a
        // plain struct with no constructor, and the XDK's `T()` leaves it uninitialised, as ARTIST's
        // copy of six stack words into the set (0x8280C65C..0x8280C69C) shows.
        set(const allocator_type& allocator = allocator_type())
            : base_type(allocator)
        {
        }

        set(const Compare& compare, const allocator_type& allocator)            // set.h:193
            : base_type(compare, allocator)
        {
        }
    };
}
