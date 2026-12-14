#pragma once

// =====================================================================
//  AptPseudoCIH.h  --  EA APT (ActionScript Player Technology) middleware
//
//  AptPseudoCIH_t ("pseudo character-instance header") is the small
//  display-list node APT builds while interpreting a frame's place-object
//  commands. It wraps an optional AptPseudoData_t snapshot (built only when
//  the source character-info record is a placeable display object, tag == 3)
//  plus a couple of list-link slots.
//
//  NO DWARF exists for this class (X360-only; not in the PS3 DecFIGS dump nor
//  in the EATech public Apt.h). All shape below is derived STRICTLY from the
//  X360 binary:
//      AptPseudoCIH_t::AptPseudoCIH_t   @ 0x82AE47C0  (ctor)
//      AptPseudoCIH_t::~AptPseudoCIH_t  @ 0x82AE5AA0  (dtor)
//
//  LAYOUT (20 bytes, dword offsets reproduced from the ctor/dtor stores):
//      +0x00  mpSource     source character-info record (ctor arg a2)
//      +0x04  mpPseudoData AptPseudoData_t* snapshot (pool-allocated) or null
//      +0x08  mnDepth      signed placement depth (ctor arg a4)
//      +0x0C  mpNext       list link (zeroed by ctor)
//      +0x10  mpPrev       list link (zeroed by ctor)
//
//  The AptPseudoData_t (28 bytes) is allocated from the shared Apt DOGMA pool
//  (gpAptPseudoDataPool == X360 off_8324D808, the same pool the other Apt
//  display-list nodes use) and freed back to it by the dtor.
// =====================================================================

#include <cstddef>

#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptPseudoData.h"   // AptPseudoData_t, AptPlaceObjectInfo_t
#include "SDKs/EATech/Apt/DogmaAllocator.h"          // DOGMA_PoolManager

// ---------------------------------------------------------------------------
// off_8324D808 is the DOGMA_PoolManager* that backs the fixed-size Apt
// display-list node allocations (AptPseudoData_t here, and the
// AptSharedPtr<AptFile>/AptValue families elsewhere -- all reference the same
// off_8324D808 slot). Defined in AptGlobals.cpp; constructed + wired by
// AptAllocatorInitialize @0x82ADD118 (AptInit.cpp). (Sibling TUs declare the
// same global under their own name; the single underlying object is shared.)
// ---------------------------------------------------------------------------
extern DOGMA_PoolManager* gpAptPseudoDataPool;   // off_8324D808

// ---------------------------------------------------------------------------
// The source character-info record AptPseudoCIH_t wraps. The ctor reads only
// its leading 32-bit type tag (must equal 3 -- the placeable display-object
// type -- for a snapshot to be built); the AptPseudoData_t ctor then consumes
// the rest of the record as an AptPlaceObjectInfo_t. The leading tag aliases
// AptPlaceObjectInfo_t::maPad00 (offset 0), so the same record type serves
// both reads -- and the optional fields are reached through GetBody(), which
// applies the align8(record+4) body rule.
// ---------------------------------------------------------------------------
struct AptCharacterInfo_t : public AptPlaceObjectInfo_t
{
    // Type tag lives at offset 0 (== AptPlaceObjectInfo_t::muTag) on both ABIs --
    // it is written before the body alignment pad. The value 3 selects the
    // placeable display-object path.
    // The reference types it as the AptControlType enum (signed): ARTIST compares it with cmpwi (mergeState 0x82B0B4F8, 0x82B0B6B4,
    // 0x82B0B730, 0x82B0B768).
    s32 GetTypeTag() const { return static_cast<s32>(muTag); }

    enum { KU_TypePlaceableDisplayObject = 3 };
};

struct AptPseudoCIH_t
{
    // ---- layout (20 bytes; offsets verified against the X360 ctor/dtor) ----
    AptCharacterInfo_t* mpSource;      // [0x00] source char-info record (ctor a2)
    AptPseudoData_t*    mpPseudoData;  // [0x04] pool-allocated snapshot, or null
    s32                 mnDepth;       // [0x08] signed placement depth
    AptPseudoCIH_t*     mpNext;        // [0x0C] display-list link (ctor-zeroed)
    AptPseudoCIH_t*     mpPrev;        // [0x10] display-list link (ctor-zeroed)

    AptPseudoCIH_t* GetDisplayListNext() { return mpNext; }
    AptPseudoCIH_t* GetDisplayListPrevious() { return mpPrev; }
    void SetDisplayListNext(AptPseudoCIH_t* lpNext) { mpNext = lpNext; }
    void SetDisplayListPrevious(AptPseudoCIH_t* lpPrev) { mpPrev = lpPrev; }

    // ctor @ 0x82AE47C0. Stores the source and depth, and -- iff the source is a
    // placeable display object (tag == 3) -- pool-allocates and constructs an
    // AptPseudoData_t snapshot from it. li16CharacterId / lpData feed the
    // snapshot. Returns *this in the X360 fastcall convention.
    AptPseudoCIH_t(AptCharacterInfo_t* lpSource,
                   s16                 li16CharacterId,
                   s32                 liDepth,
                   void*               lpData);

    // dtor @ 0x82AE5AA0. Zeroes the source/link slots, and if a snapshot exists
    // clears its first three dwords and frees it back to the pool.
    ~AptPseudoCIH_t();

    static void* operator new(size_t luSize)
    {
        return gpAptPseudoDataPool->Allocate(luSize);
    }

    // The ARTIST node-delete paths return the sized block to its DOGMA pool.
    static void operator delete(void* lpNode, size_t luSize)
    {
        gpAptPseudoDataPool->Deallocate(lpNode, luSize);
    }
};

// ARTIST 0x82AEB02C–0x82AEB050 directly uses these doubly-linked node offsets.
CGS_STATIC_ASSERT(sizeof(AptPseudoCIH_t) == 0x14, "ARTIST AptPseudoCIH_t size");
CGS_STATIC_ASSERT(offsetof(AptPseudoCIH_t, mnDepth) == 0x08, "ARTIST AptPseudoCIH_t depth");
CGS_STATIC_ASSERT(offsetof(AptPseudoCIH_t, mpNext) == 0x0C, "ARTIST AptPseudoCIH_t next");
CGS_STATIC_ASSERT(offsetof(AptPseudoCIH_t, mpPrev) == 0x10, "ARTIST AptPseudoCIH_t previous");
