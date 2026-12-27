#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"

namespace CgsAttribSys
{
// CgsAttribSys::AttribSysPackageAllocator -- the EA AttribSys "package" allocator.
//
// A thin, accounting wrapper around a CgsMemory::HeapMalloc that the AttribSys
// vendor library hands to each of its memory "packages" (AttribSys itself,
// GameTalk, EASTL). The package allocator does not own any memory: Prepare()
// adopts a caller-supplied HeapMalloc plus an alignment, and Malloc/Free forward
// straight onto it while tracking running alloc/free byte totals. The user-package
// id is purely for the diagnostic name reported on an out-of-memory assert.
//
// Layout and method set are recovered from the DecFIGS DWARF
// (GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h); the
// member offsets are confirmed against the X360 asm:
//   mpHeapAllocator  +0x00   (lwz r3,0(this) feeds HeapMalloc::Malloc/Free)
//   mbHasAllocator   +0x04   (lbz r11,4(this) guards Malloc/Free/Prepare)
//   meUserPackage    +0x08   (lwz r11,8(this) selects the package name)
//   miAllocTotal     +0x0C   (running total bumped by Malloc by lnSize)
//   miFreeTotal      +0x10   (cleared by Prepare; the free-side counterpart)
//   miAlignment      +0x14   (lwz r5,0x14(this) -> HeapMalloc::Malloc alignment)
//
// X360-ledger attested member bodies (defined in this TU's .cpp):
//   Free(void*, size_t)            @ 0x828020C8
//   GetUserPackageName()           @ 0x821F0200
//   Malloc(size_t, int)            @ 0x821F0358
//   Prepare(HeapMalloc*, int32_t)  @ 0x828041B0
// The remaining DWARF-declared members (Construct/Destruct/Release/the other
// Malloc/Free/MallocAligned overloads) are declared so callers compile; their
// bodies live in their own TUs and are not part of this group.
class AttribSysPackageAllocator
{
public:
    // The default alignment AttribSys asks the package allocator for
    // (CgsAttribSysPackageAllocator.h:36).
    static const s32 KI_DEFAULT_ALIGNMENT = 16;

    // Which AttribSys consumer this allocator serves; selects the diagnostic name
    // (CgsAttribSysPackageAllocator.h:68).
    enum EAttribSysUserPackage
    {
        E_PACKAGE_ATTRIBSYS = 0,
        E_PACKAGE_GAMETALK  = 1,
        E_PACKAGE_EASTL     = 2,
    };

    // DWARF CgsAttribSysPackageAllocator.h:186 .. :194: the unprepared state. ARTIST expands it three times in
    // AttribSysMemoryManager::Prepare (0x828044B8..0x82804520), the package id stored first.
    void Construct(EAttribSysUserPackage leUserPackage)
    {
        meUserPackage   = leUserPackage;
        mpHeapAllocator = NULL;
        mbHasAllocator  = false;
        miAllocTotal    = 0;
        miFreeTotal     = 0;
    }

    // Adopt the supplied heap + alignment and reset the running totals. Asserts
    // the allocator has not already been prepared, that the heap is non-NULL, and
    // that the package id maps to a known name. X360 0x828041B0.
    bool Prepare(CgsMemory::HeapMalloc* lpHeapAllocator, s32 liAlignment);

    void Destruct();
    bool Release();

    // Allocate liSize bytes from the adopted heap at miAlignment, accounting the
    // bytes against miAllocTotal. Asserts the allocator is prepared, and on heap
    // exhaustion fires a "<package> memory overload" assert. X360 0x821F0358.
    void* Malloc(size_t lnSize, int liFlags);

    // DWARF :114, header-inline like the tagged Free below: the tag is unused. ARTIST's EditRecord::ProcessReplace sets the
    // zero flags before it moves the size (0x8280D62C, 0x8280D854), the order this forwarding gives.
    void* Malloc(s32 liSize, const char* /*lpcTag*/)
    {
        return Malloc(static_cast<size_t>(liSize), 0);
    }
    void* MallocAligned(size_t lnSize, size_t lnAlignment, size_t lnOffset, int liFlags);

    // Header-inline: the assert names this header, line 324 (0x828020F8 in the standalone copy 0x828020C8), and
    // GameTalkMessage::~GameTalkMessage 0x82837920 / AddKeyContent 0x828388C0 hold the body inline.
    void  Free(void* lpBlock)
    {
        CGS_ASSERT_AT(mbHasAllocator, "mbHasAllocator",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h",
            324);
        mpHeapAllocator->Free(lpBlock);
    }

    // Free a block previously returned by this allocator. The byte count is
    // accepted for interface symmetry but unused (the heap tracks block sizes
    // itself); only mbHasAllocator is asserted before forwarding. X360 0x828020C8.
    void  Free(void* lpBlock, size_t lnSize);

    // Header-inline (ARTIST 0x82802138 is the standalone copy; HashMap::RebuildTable 0x82807C18 inlines
    // it): the tagged overload accounts for the supplied size, the tag is unused.
    void  Free(void* lpBlock, s32 liSize, const char* /*lpcTag*/)
    {
        FreeSized(lpBlock, static_cast<size_t>(liSize));
    }

    // The size-accounting free -- the miFreeTotal counterpart of Malloc(size, flags)'s
    // miAllocTotal += size. Asserts this allocator is live (mbHasAllocator), forwards
    // to HeapMalloc::Free(mpHeapAllocator, block), then adds lnSize to miFreeTotal.
    // Distinct from Free(void*, size_t) @ 0x828020C8 (which does NOT account) and from
    // deallocate() (which accounts a fixed +12); this is the variable-size free that the
    // X360 inlines at the AttribSys edit teardown site (Attrib::EditRecord::~EditRecord
    // @ 0x8280DE58: the sbHasLinearAllocator assert is done by the GetAttribSysAllocator()
    // that hands back this instance, so only mbHasAllocator is asserted here). The exact
    // vendor symbol name is not independently attested; FreeSized names the reconstructed
    // inline. FLAG.
    // FAKEMATCH: ARTIST inlines the guard and byte accounting at the EASTL free sites.
    __forceinline void FreeSized(void* lpBlock, size_t lnSize)
    {
        CGS_ASSERT_AT(mbHasAllocator, "mbHasAllocator",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h",
            324 /* ARTIST 0x8280402C */);
        mpHeapAllocator->Free(lpBlock);
        miFreeTotal += static_cast<s32>(lnSize);
    }

    // @ 0x82803F18 -- EASTL container allocator adapter deallocate(void*, size_t): the hook
    // the EASTL list<Attrib::Collection*, AttribSysPackageAllocator> caller invokes as
    // mAllocator.deallocate(p, n). Asserts the AttribSys memory manager has been Prepare'd
    // (via HasMemoryBuffer(), the getter for the private sbHasLinearAllocator flag) and that
    // this allocator is live (mbHasAllocator), frees the block, and accounts +12 (one
    // list-node's worth) against miFreeTotal. Name MUST be 'deallocate' (the EASTL interface).
    void  deallocate(void* lpBlock, size_t lnSize);

private:
    // Diagnostic name for meUserPackage; NULL (with an assert) for an unknown id.
    // X360 0x821F0200.
    const char* GetUserPackageName();

    CgsMemory::HeapMalloc* mpHeapAllocator;   // +0x00
    bool                   mbHasAllocator;    // +0x04
    EAttribSysUserPackage  meUserPackage;     // +0x08
    s32                    miAllocTotal;      // +0x0C
    s32                    miFreeTotal;       // +0x10
    s32                    miAlignment;       // +0x14
};
}

#ifndef CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE
#define CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsAttribSys {
// @ 0x828041B0 - adopt the supplied heap + alignment and clear the running totals.
// Asserts (mbHasAllocator == false), (lpHeapAllocator != NULL) and a resolvable
// package name, then stores: mpHeapAllocator, miAlignment, clears miAllocTotal,
// sets mbHasAllocator = true, clears miFreeTotal. (X360 store order: +0x00, +0x14,
// +0x0C=0, +0x04=1, +0x10=0; returns 1.)
inline bool AttribSysPackageAllocator::Prepare(CgsMemory::HeapMalloc* lpHeapAllocator, s32 liAlignment)
{
    CGS_ASSERT_AT(mbHasAllocator == false,
        "mbHasAllocator == false", CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE, 214 /* ARTIST 0x828041E4 */);
    CGS_ASSERT_AT(lpHeapAllocator != NULL,
        "lpHeapAllocator != NULL", CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE, 215 /* ARTIST 0x82804208 */);
    CGS_ASSERT_AT(GetUserPackageName(),
        "GetUserPackageName()", CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE, 216 /* ARTIST 0x82804234 */);

    mpHeapAllocator = lpHeapAllocator;
    miAlignment     = liAlignment;
    miAllocTotal    = 0;
    mbHasAllocator  = true;
    miFreeTotal     = 0;
    return true;
}

// @ 0x821F0358 - allocate liSize bytes from the adopted heap at miAlignment.
// X360 calls HeapMalloc::Malloc(this->mpHeapAllocator, liSize, this->miAlignment)
// (r3=heap, r4=size, r5=miAlignment). On NULL return the original streams
// "<package> memory overload.\n" into the assert message buffer and fires the
// assert; the running miAllocTotal is bumped by liSize regardless. (liFlags is
// part of the AttribSys allocator interface but unused on this path.)
inline void* AttribSysPackageAllocator::Malloc(size_t liSize, int /*liFlags*/)
{
    CGS_ASSERT_AT(mbHasAllocator, "mbHasAllocator", CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE, 245);

    void* lpMemory = mpHeapAllocator->Malloc(liSize, miAlignment);
    CGS_ASSERT_STREAM_AT(lpMemory, GetUserPackageName() << " memory overload.\n", CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE, 249);
    miAllocTotal += liSize;
    return lpMemory;
}

// DWARF CgsAttribSysPackageAllocator.h:122 (members :300..:304). ARTIST holds no copy of this function
// and no out-of-line eastl::allocate_memory<AttribSysPackageAllocator> (allocator.h:115) either: the
// package allocator refuses aligned requests, allocate_memory reaches it only for alignment > 8, and
// ARTIST's calls are inlined with their constant alignment, so the aligned branch never survives to the
// image. The body is the DecFIGS PS3 build's, inlined in its allocate_memory (0xB035F8): the allocator-live
// assert (:300), then an always-failing assert naming the package (:302), then a null return (DWARF local
// lpNull, :304). Our objects emit allocate_memory's COMDAT, which references this symbol; a strict link
// without the body reports it unresolved (CgsAttribSysUnity.cpp).
inline void* AttribSysPackageAllocator::MallocAligned(size_t /*liSize*/, size_t /*liAlignment*/, size_t /*liOffset*/,
                                                int /*liFlags*/)
{
    CGS_ASSERT_AT(mbHasAllocator, "mbHasAllocator",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h",
        300);
    CGS_FAIL_STREAM_AT(GetUserPackageName() << " tried to make an aligned allocation.\n",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h",
        302);
    void* lpNull = NULL;
    return lpNull;
}

// @ 0x821F0200 - the diagnostic name for meUserPackage. Returns NULL (with an
// assert) for an id outside the known E_PACKAGE_* range. (X360 compares the raw
// +0x08 word: 0->"AttribSys", 1->"GameTalk", <3->"EASTL", else assert+NULL.)
inline const char* AttribSysPackageAllocator::GetUserPackageName()
{
    switch (meUserPackage)
    {
    case E_PACKAGE_ATTRIBSYS:
        return "AttribSys";
    case E_PACKAGE_GAMETALK:
        return "GameTalk";
    case E_PACKAGE_EASTL:
        return "EASTL";
    default:
        break;
    }

    CGS_FAIL_AT(
        "Unknown package.\n", CGS_ARTIST_CGSATTRIBSYSPACKAGEALLOCATOR_H_FILE, 450 /* ARTIST 0x821F022C */);
    return NULL;
}
}
