#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // CgsDev::Assert Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStream (OOM message build)
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"     // CgsMemory::HeapMalloc
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h" // AttribSysMemoryManager::HasMemoryBuffer (deallocate)

// The recorded assert location is the header's historical path: the member bodies were header-inline in ARTIST (the
// file string at 0x82000D58, loaded by Free at 0x828020F8, reads exactly this text).
#define CGS_ARTIST_PKGALLOC_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h"

namespace CgsAttribSys
{
// Reset to the unprepared state for the given consumer package (the X360 inlines these
// stores into AttribSysMemoryManager::Prepare @0x828043B8 right before each package's
// Prepare call -- no standalone symbol): null heap, not-live, package id, zeroed totals.
void AttribSysPackageAllocator::Construct(EAttribSysUserPackage leUserPackage)
{
    mpHeapAllocator = NULL;
    mbHasAllocator  = false;
    meUserPackage   = leUserPackage;
    miAllocTotal    = 0;
    miFreeTotal     = 0;
}

// @ 0x828041B0 - adopt the supplied heap + alignment and clear the running totals.
// Asserts (mbHasAllocator == false), (lpHeapAllocator != NULL) and a resolvable
// package name, then stores: mpHeapAllocator, miAlignment, clears miAllocTotal,
// sets mbHasAllocator = true, clears miFreeTotal. (X360 store order: +0x00, +0x14,
// +0x0C=0, +0x04=1, +0x10=0; returns 1.)
bool AttribSysPackageAllocator::Prepare(CgsMemory::HeapMalloc* lpHeapAllocator, s32 liAlignment)
{
    CGS_ASSERT_AT(mbHasAllocator == false,
        "mbHasAllocator == false", CGS_ARTIST_PKGALLOC_H_FILE, 214 /* ARTIST 0x828041E4 */);
    CGS_ASSERT_AT(lpHeapAllocator != NULL,
        "lpHeapAllocator != NULL", CGS_ARTIST_PKGALLOC_H_FILE, 215 /* ARTIST 0x82804208 */);
    CGS_ASSERT_AT(GetUserPackageName(),
        "GetUserPackageName()", CGS_ARTIST_PKGALLOC_H_FILE, 216 /* ARTIST 0x82804234 */);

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
void* AttribSysPackageAllocator::Malloc(size_t lnSize, int /*liFlags*/)
{
    const s32 liSize = static_cast<s32>(lnSize);

    CGS_ASSERT_AT(mbHasAllocator, "mbHasAllocator", CGS_ARTIST_PKGALLOC_H_FILE, 245);

    void* lpResult = mpHeapAllocator->Malloc(liSize, miAlignment);
    if (!lpResult)
    {
        // X360 built this message into CgsDev::Assert::gpcMessageBuffer via an inline
        // StrStream; reconstructed with a local message buffer (the CgsIDCompress
        // precedent). StrStream::operator<<(const char*) null-guards to "<NULLSTRING>",
        // matching the asm aNullstring fallback at 0x821F0418.
        char lacMessage[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
        CgsDev::StrStream lStrStream(lacMessage, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
        lStrStream << GetUserPackageName();
        lStrStream << " memory overload.\n";

        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            lStrStream.GetBuffer(),
            CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysPackageAllocator.h",
            249));
        CgsDev::Assert::EndAssert();
    }

    miAllocTotal += liSize;
    return lpResult;
}

// DWARF CgsAttribSysPackageAllocator.h:122 (members :300..:304). ARTIST holds no copy of this function
// and no out-of-line eastl::allocate_memory<AttribSysPackageAllocator> (allocator.h:115) either: the
// package allocator refuses aligned requests, allocate_memory reaches it only for alignment > 8, and
// ARTIST's calls are inlined with their constant alignment, so the aligned branch never survives to the
// image. The body is the DecFIGS PS3 build's, inlined in its allocate_memory (0xB035F8): the allocator-live
// assert (:300), then an always-failing assert naming the package (:302), then a null return (DWARF local
// lpNull, :304). Our objects emit allocate_memory's COMDAT, which references this symbol; a strict link
// without the body reports it unresolved (CgsAttribSysUnity.cpp).
void* AttribSysPackageAllocator::MallocAligned(size_t /*liSize*/, size_t /*liAlignment*/, size_t /*liOffset*/,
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

// ARTIST 0x82802138: the tagged Free(void*, s32, const char*) is header-inline (CgsAttribSysPackageAllocator.h).

void AttribSysPackageAllocator::Free(void* lpBlock, size_t /*lnSize*/)
{
    Free(lpBlock);
}

// ARTIST 0x828020C8 also serves the untagged size overload. The heap tracks the
// block size itself, so this path just checks the allocator and returns the block.
void AttribSysPackageAllocator::Free(void* lpBlock)
{
    CGS_ASSERT_AT(mbHasAllocator,
        "mbHasAllocator", CGS_ARTIST_PKGALLOC_H_FILE, 324 /* ARTIST 0x828020F8 */);

    mpHeapAllocator->Free(lpBlock);
}

// @ 0x82803F18 -- AttribSysPackageAllocator::deallocate(void*, size_t): the EASTL container
// allocator adapter's deallocate hook. Caller: the AttribSys database garbage-collect path
// with list<Attrib::Collection*, AttribSysPackageAllocator>. Asserts the AttribSys memory
// manager has been Prepare'd (sbHasLinearAllocator, CgsAttribSysMemoryManager.h:173 -- read
// through the committed HasMemoryBuffer() getter because sbHasLinearAllocator is PRIVATE) and
// the package allocator is live (mbHasAllocator @ +0x04, CgsAttribSysPackageAllocator.h:324),
// frees the block through the adopted heap, and adds 12 (one list-node's worth) to miFreeTotal
// @ +0x10. Both asserts collapse to one CGS_ASSERT each (file/line dropped per house rule).
//
// NOTE (verifier): the X360 reaches the package-allocator instance by FIXED static address
// (dword_83011B7C, a dedicated EASTL-package static) and IGNORES its own `this`. Modelled here
// as a normal member so the EASTL list can call it on its stored (prepared, singleton)
// allocator; behaviour matches provided the stored allocator is the prepared instance. The
// size argument is accepted for the EASTL interface but unused (only the +12 accounting fires).
void AttribSysPackageAllocator::deallocate(void* lpBlock, size_t /*lnSize*/)
{
    CGS_ASSERT(AttribSysMemoryManager::HasMemoryBuffer(), "sbHasLinearAllocator");
    CGS_ASSERT(mbHasAllocator, "mbHasAllocator");

    mpHeapAllocator->Free(lpBlock);
    miFreeTotal += 12;
}

// @ 0x821F0200 - the diagnostic name for meUserPackage. Returns NULL (with an
// assert) for an id outside the known E_PACKAGE_* range. (X360 compares the raw
// +0x08 word: 0->"AttribSys", 1->"GameTalk", <3->"EASTL", else assert+NULL.)
const char* AttribSysPackageAllocator::GetUserPackageName()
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
        "Unknown package.\n", CGS_ARTIST_PKGALLOC_H_FILE, 450 /* ARTIST 0x821F022C */);
    return NULL;
}
}
