#pragma once

// ===========================================================================
// EATech Apt -- AptCharacterLevelInst: the character instance for a "level"
// (top-level movie / root) character in the render spine.
//
// It is a leaf of the AptCharacterInst family (AptCIH -> AptCharacterInst ->
// AptRenderItem). It carries NO extra instance data over the base: the only
// thing that distinguishes the level instance is its C++ type (its vtable) --
// every const read and every writable-item path is the inherited
// AptCharacterInst behaviour, driving the same AptRenderItem.
//
// NO LegacySrc source and NO DecFIGS DWARF exist for this class. SHAPE is
// reconstructed STRICTLY from the X360 ARTIST.XEX, which exposes only the
// compiler-generated teardown thunk:
//     AptCharacterLevelInst::`vector deleting destructor'  @ 0x82AF8728
//
// LAYOUT: AptCharacterLevelInst adds NO members -- it is exactly an
// AptCharacterInst (4 dwords / 16 bytes on the console). The thunk proves the
// size: when its delete flag is set it frees the block with
// DOGMA_PoolManager::Deallocate(<non-GC pool>, this, 16), and 16 == the base
// AptCharacterInst sizeof, so the leaf contributes no data of its own.
//
// The vector deleting destructor (@0x82AF8728) is a compiler thunk ("delete
// this" codegen: chain ~AptCharacterInst(), then -- iff the delete flag (a2 & 1)
// is set -- free the 16-byte block via the inherited non-GC pool allocator). It
// is regenerated from the base's virtual destructor and the sized operator delete below,
// so it is not hand-written here (project policy: deleting-destructor thunks are
// dropped). The asm calls AptCharacterInst::~AptCharacterInst() directly and
// adds no member teardown, confirming the leaf has no own destructor body.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptCharacterInst.h"   // AptCharacterInst base
#include "SDKs/EATech/Apt/DogmaAllocator.h"              // gpAptSharedPtrPool (off_8324D808)

struct AptCharacterLevelInst : public AptCharacterInst
{
    // Trivial: AptCharacterLevelInst owns no extra members, so teardown is just
    // the chained ~AptCharacterInst (which the C++ destructor emits, along with
    // the pooled-block free the deleting destructor wraps; vtable 0x82145FD0).
    explicit AptCharacterLevelInst(AptCharacter* pCharacter) : AptCharacterInst(pCharacter) {}

    // CreateCharacterInst 0x82AFFF70 allocates 16 bytes from the pool (off_8324D808) for the
    // character-less (level) case; the deleting destructor 0x82AF8728 returns them with Deallocate(pool, this, 16).
    static void* operator new(size_t size) { return gpAptSharedPtrPool->Allocate(size); }
    static void  operator delete(void* p, size_t size) { gpAptSharedPtrPool->Deallocate(p, size); }
};
