#pragma once

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor (GetResourceDescriptor)

// ===========================================================================
// rw::BitTable -- a flat packed bit grid used by the RenderWare collision /
// scene-management layer (CgsSceneManager::CullingGroupManager builds one as a
// "culling table").
//
// OWNING HOME for the single BitTable function the X360 binary defines:
//     rw::BitTable::Initialize  @ 0x82BA7F38
//
// No DWARF hints exist for this TU, so the LAYOUT below is
// reconstructed directly from the X360 PPC asm. Initialize takes a pointer to a
// caller-allocated backing store (passed as `_DWORD **a1`, i.e. &mpStorage) and
// the grid dimensions, writes a small header into that store, then zero-fills
// the bit words.
//
// The backing store layout (the words Initialize writes), as seen in the asm:
//     +0x00  muWidth        : a2 (column count)               stw r4,0(r11)
//     +0x04  muHeight       : a3 (row count)                  stw r5,4(r11)
//     +0x08  muWordCount    : (width*height + 31) >> 5         stw r10,8(r11)
//     +0x0C  maBits[]       : muWordCount 32-bit words, all zeroed
// so the bit grid needs ceil(width*height / 32) 32-bit words after the header.
// ===========================================================================

namespace rw
{

// Forward decl -- the full descriptor lives in rw/rwcore_structs.h. GetResourceDescriptor
// takes it by pointer, so a forward declaration suffices in this header.
struct BaseResourceDescriptor;

class BitTable
{
public:
    // The 12-byte header that prefixes the packed bit words in the backing store.
    struct Storage
    {
        u32 muWidth;        // +0x00  column count
        u32 muHeight;       // +0x04  row count
        u32 muWordCount;    // +0x08  number of 32-bit words in maBits
        u32 maBits[1];      // +0x0C  first of muWordCount packed bit words

        // DWARF bittable.h:242 `void ClearTable()`: zero every packed word. ARTIST inlines it into
        // CullingGroupManager::CreateCullingTable 0x828BAC5C..0x828BAC84 on the pointer Initialize returned
        // (the base stays in r3; only muWordCount is reloaded after each store).
        void ClearTable()
        {
            for (u32 luWord = 0; luWord < muWordCount; ++luWord)
                maBits[luWord] = 0;
        }
    };

    // @ 0x82BA7F38 -- initialise the bit grid in *lppStorage to liWidth x
    // liHeight, zeroing every packed word. Returns the backing store pointer
    // (null when *lppStorage is null). X360 __fastcall: r3=&storage, r4=width,
    // r5=height.
    static Storage* Initialize(const rw::Resource& lrResource, int liWidth, int liHeight);

    // DWARF bittable.h:102 `ResourceDescriptor GetResourceDescriptor(uint32_t, uint32_t)`, with `uint32_t size` as its
    // local (the unity's scope comment names bittable.h:105): a header-inline member. ARTIST folds it into
    // CullingGroupManager::CreateCullingTable 0x828BAB48 as the literal lane {0x54, 4} (24 x 24: 12 + 18 * 4
    // bytes, align 4) over four {0, 1} lanes, and keeps no out-of-line copy of it. GetSize / GetAlignment are
    // DWARF :125 / :141: the 12-byte header plus ceil(rows * columns / 32) packed 32-bit words, 4-aligned.
    static u32 GetSize(u32 luNumRows, u32 luNumColumns)
    {
        return 12u + ((((luNumRows * luNumColumns) + 31u) >> 5) * 4u);
    }
    static u32 GetAlignment(u32, u32) { return 4u; }
    static rw::ResourceDescriptor GetResourceDescriptor(u32 luNumRows, u32 luNumColumns)
    {
        const u32 size = GetSize(luNumRows, luNumColumns);
        return rw::ResourceDescriptor(size, GetAlignment(luNumRows, luNumColumns));
    }
};

} // namespace rw
