#pragma once

// SDKs/EATech/include/EASTL/map.h
//
// eastl::map over the red-black tree. DWARF (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/map.h:65)
// records `struct eastl::map<Attrib::EditSpecifier, Attrib::EditRecord, less<EditSpecifier>, AttribSysPackageAllocator>
// : public rbtree<EditSpecifier, pair<const EditSpecifier, EditRecord>, less<EditSpecifier>, AttribSysPackageAllocator,
// use_first<pair<const EditSpecifier, EditRecord> >, true, true>` with the constructors at :199 / :204. Only the
// constructors are written; the one map (the live link edit table) is only searched and inserted into.

#include "SDKs/EATech/include/EASTL/internal/red_black_tree.h"

namespace eastl
{
    // map.h:65
    template <typename Key, typename T, typename Compare, typename Allocator>
    class map
        : public rbtree<Key, eastl::pair<const Key, T>, Compare, Allocator,
                        eastl::use_first<eastl::pair<const Key, T> >, true, true>
    {
    public:
        typedef rbtree<Key, eastl::pair<const Key, T>, Compare, Allocator,
                       eastl::use_first<eastl::pair<const Key, T> >, true, true> base_type;
        typedef typename base_type::allocator_type allocator_type;

        // map.h:199. The default allocator argument stays uninitialised, as eastl::set's: ARTIST copies six stack words
        // into the edit table (0x8280FD80..0x8280FDAC).
        map(const allocator_type& allocator = allocator_type())
            : base_type(allocator)
        {
        }

        map(const Compare& compare, const allocator_type& allocator)            // map.h:204
            : base_type(compare, allocator)
        {
        }
    };
}
