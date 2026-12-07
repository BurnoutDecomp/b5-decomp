#pragma once

// rw/core/base/rwptr/ptrnative.h -- the native-pointer flavour of RenderWare's RwPtr helpers: a stored pointer is a
// plain 32-bit address (rw::TargetPtr == uint32_t, DecFIGS ostypes.h:119), so the offset conversions are casts and
// the offset arithmetic is integer arithmetic on the address.
//
// DecFIGS DWARF (SDKs/EATech/include/cmn/rw/core/base/rwptr/ptrnative.h) places the seven templates at :69 / :79 / :89 /
// :99 / :109 / :119 / :129, each ten lines after the last, and instantiates them for every serialised-pointer type
// the FixUp / FixDown bodies convert (parameter names ptr / offset / base). ARTIST's FixUp bodies (for example
// BrnResource::WheelListResourceType::FixUp 0x8267DF28) compile the base form to one add of the load base to the stored
// pointer, and the FixDown bodies to one subtract.

#include "rw/core/base/ostypes.h"   // TargetPtr

namespace rw
{
    // ptrnative.h:69 -- the address of ptr as a target offset.
    template <typename T>
    inline TargetPtr RwPtrToOffset(const T* ptr)
    {
        return reinterpret_cast<TargetPtr>(ptr);
    }

    // ptrnative.h:79 -- the pointer a target offset names.
    template <typename T>
    inline T* RwPtrFromOffset(TargetPtr offset)
    {
        return reinterpret_cast<T*>(offset);
    }

    // ptrnative.h:89 -- ptr advanced by a byte offset.
    template <typename T>
    inline T* RwPtrAddOffset(T* ptr, TargetPtr offset)
    {
        return RwPtrFromOffset<T>(RwPtrToOffset(ptr) + offset);
    }

    // ptrnative.h:99 -- ptr moved back by a byte offset.
    template <typename T>
    inline T* RwPtrSubtractOffset(T* ptr, TargetPtr offset)
    {
        return RwPtrFromOffset<T>(RwPtrToOffset(ptr) - offset);
    }

    // ptrnative.h:109 -- ptr (a serialised offset) rebased onto a load address.
    template <typename ValueType>
    ValueType* RwPtrAddBasePtr(ValueType* ptr, const void* base)
    {
        return RwPtrAddOffset(ptr, RwPtrToOffset(base));
    }

    // ptrnative.h:119 -- ptr (an absolute address) turned back into an offset from a load address.
    template <typename ValueType>
    ValueType* RwPtrSubtractBasePtr(ValueType* ptr, const void* base)
    {
        return RwPtrSubtractOffset(ptr, RwPtrToOffset(base));
    }

    // ptrnative.h:129 -- the host view of a target pointer; native pointers are already host pointers.
    template <typename T>
    inline T* RwPtrToHostPtr(T* ptr)
    {
        return ptr;
    }
}
