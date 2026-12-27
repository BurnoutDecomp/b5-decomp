#pragma once

// EA::Allocator::IAllocator and EA::TagValuePair -- the Lion package's tagged
// allocation interface (SDKs/Packages/Lion/Final/Allocator/include/allocator/iallocator.h).
//
// This is the allocator contract the Lion runtime allocates through (cLionBlockAlloc,
// LionSmallAlloc, cLionChunkManager all hold an EA::Allocator::ITaggedAllocator* and call
// Alloc(size, TagValuePair) / Free(ptr, size)). It is EA vendor code: members and methods
// follow EA's CoreAllocator convention (PascalCase, m-prefixed members), not the project
// Brn/Cgs K..._ naming.
//
// Surface recovered from the X360 DWARF
// (references/DecFIGS/dwarfdump/SDKs/Packages/Lion/Final/Allocator/include/allocator/iallocator.h):
//   struct TagValuePair { U32 mTag; union { int/size_t/float/const void* } mValue;
//                         const TagValuePair* mNext; ctors per value type; operator+ chains. }
//   struct IAllocator (abstract): { virtual Alloc(size_t, const TagValuePair&),
//                                   virtual Free(void*, size_t),
//                                   virtual AddRef(), virtual Release(), virtual ~IAllocator() }
//
// The X360 build chains allocation hints by value: each TagValuePair carries a tag id, a
// value, and a pointer to the next pair; operator+ links two pairs into a list which the
// concrete allocator walks for debug-name / flags metadata.

#include "types.hpp"

#include <cstddef>  // size_t

namespace EA
{

// EA::TagValuePair -- a single (tag, value) hint plus a forward link, used to pass a
// variable-length list of allocation hints (debug name, flags, group id, ...) into Alloc.
struct TagValuePair
{
    u32 mTag;

    union
    {
        s32         mInt;
        size_t      mSize;
        f32         mFloat;
        const void* mPointer;
    } mValue;

    const TagValuePair* mNext;

    // Each constructor stores the tag, the value, then the link (cParticleEmitterManager::AppInit 0x829134E4..0x829134EC).
    TagValuePair(u32 auTag, s32 aiValue)
        : mTag(auTag)
    {
        mValue.mInt = aiValue;
        mNext = 0;
    }

    TagValuePair(u32 auTag, size_t auValue)
        : mTag(auTag)
    {
        mValue.mSize = auValue;
        mNext = 0;
    }

    TagValuePair(u32 auTag, f32 afValue)
        : mTag(auTag)
    {
        mValue.mFloat = afValue;
        mNext = 0;
    }

    TagValuePair(u32 auTag, const void* apValue)
        : mTag(auTag)
    {
        mValue.mPointer = apValue;
        mNext = 0;
    }

    // Prepend the right-hand tag. ARTIST 0x829089D0..0x829089F8 terminates
    // NAME, then links FILE to NAME and LINE to FILE for NAME + FILE + LINE.
    const TagValuePair& operator+(const TagValuePair& arRhs) const
    {
        const_cast<TagValuePair&>(arRhs).mNext = this;
        return arRhs;
    }
};

namespace Allocator
{

// EA::Allocator::IAllocator -- abstract tagged allocation interface.
struct IAllocator
{
    virtual void* Alloc(size_t anSize, const TagValuePair& arTags) = 0;
    virtual void  Free(void* apData, size_t anSize) = 0;
    virtual s32   AddRef() = 0;
    virtual s32   Release() = 0;

    // DWARF iallocator.h:183: a protected virtual destructor with no out-of-line definition, so it is header-inline.
    // ARTIST therefore inlines it into every derived destructor (IInternalAllocator's deleting destructor 0x822898A0
    // stores both base vtables and calls nothing) and keeps one deleting copy, 0x82277E80, for its vtable.
protected:
    virtual ~IAllocator() {}
};

}  // namespace Allocator
}  // namespace EA

// Tag ids of the allocation hints the Lion runtime chains into Alloc: the debug name, the
// source file and the source line (ARTIST loads them as immediates, e.g. cLionBlockAlloc::Init
// 0x8290A8C8/0x8290A8D8/0x8290A8E0: li 6 / li 5 / li 1). Defined once here: the Lion runtime is
// one unity TU (Lion_Unity.cpp) whose members share them.
const u32 KU_TAG_NAME = 1;
const u32 KU_TAG_FILE = 5;
const u32 KU_TAG_LINE = 6;
