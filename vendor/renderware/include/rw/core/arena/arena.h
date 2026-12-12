#pragma once

// rw/core/arena/arena.h -- the head of rw::core::arena::ArenaIterator, as far as the collision fix-ups read it.
//
// The iterator is the context a serialised arena's fix-up walks with (DWARF SDKs/EATech/include/cmn/rw/core/arena/
// arena.h:971, `struct ArenaIterator`). Its `offset` member (arena.h:1082, public) is the dump address the
// resource was written for: every collision Fixup rebases a stored pointer by it (KDTree::Fixup ARTIST
// 0x82BBBBE0, TriangleKDTreeProcedural::Fixup 0x82BB1168 and ClusteredMesh::Fixup 0x82BB31B8 all load
// `lwz r11, 0x90(r4)`).
//
// Layout (32-bit big-endian). DWARF's dump prints ArenaIterator over RefixContextImpl alone, which would put
// `offset` at +0x84; ARTIST reads it at +0x90, the 12 bytes of the FixupContextImpl base that LegacySrc rw/core/arena/
// arena.h:933 lists first (`class ArenaIterator : public FixupContextImpl, public RefixContextImpl`; members
// arena.h:712-770 / :771-830 / :1081-1082). The class is viewed only up to `offset`: nothing in the game builds an
// ArenaIterator (the two resource types hand the fix-ups a zeroed byte block of their own, DWARF
// CgsKdTreeResourceType.cpp:338 mau8FakeIter), so the private tail is not declared.

#include "types.hpp"
#include "rw/rwcore_structs.h"

namespace rw
{
struct IResourceAllocator;

namespace core
{
namespace atom
{
struct StaticAtomTable;
struct DynamicAtomTable;
struct FixupAtoms;
struct UnfixRefixAtoms;
} // namespace atom

namespace arena
{
struct Arena;

// arena.h:280 / :293 (LegacySrc rw/core/arena/arena.h:280 / :293).
typedef u32 (*RwWriteCB)(void* ptr, u32 size, u32 prePad);
typedef u32 (*RwWriteCBWithData)(void* ptr, u32 size, u32 prePad, void* data);

// DWARF arena.h:392 (members :777 / :782 / :786).
struct FixupContextImpl
{
    u32*                          m_isFixupOk;
    const atom::StaticAtomTable*  m_fixupAtomTable;
    atom::FixupAtoms*             fixupAtomCallback;
};

// DWARF arena.h:429 (members :827 .. :847).
struct RefixContextImpl
{
    ResourceDescriptor            m_alignmentRequirements;
    RwWriteCB                     m_writeCB;
    RwWriteCBWithData             m_writeCBWithData;
    void*                         m_writeCBData;
    IResourceAllocator*           m_refixStorageAllocator;
    Resource                      m_refixStorage;
    ResourceDescriptor            m_refixStorageUsage;
    const atom::DynamicAtomTable* m_refixAtomTable;
    atom::UnfixRefixAtoms*        m_refixAtomCallback;
    void*                         m_baseObjectPtr;
};

struct ArenaIterator : public FixupContextImpl, public RefixContextImpl
{
    Arena* m_arena;   // arena.h:1081
    void*  offset;    // arena.h:1082
};

CGS_STATIC_ASSERT((sizeof(FixupContextImpl) == 0x0C), "ArenaIterator's FixupContextImpl base");
CGS_STATIC_ASSERT((sizeof(RefixContextImpl) == 0x80), "ArenaIterator's RefixContextImpl base");
CGS_STATIC_ASSERT((offsetof(ArenaIterator, offset) == 0x90), "ARTIST KDTree::Fixup 0x82BBBBEC reads the iterator's offset at +0x90");

} // namespace arena
} // namespace core
} // namespace rw
