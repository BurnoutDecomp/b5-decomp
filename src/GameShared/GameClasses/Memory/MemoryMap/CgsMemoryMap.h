#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "GameShared/GameClasses/Memory/CgsMemoryBank.h"
#include "GameShared/GameClasses/Memory/CgsMemoryModuleIO.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"

// Forward declare the rw::Resource passed by reference to FixUp/FixDown. The relocation
// reads only its load base via CgsResource::GetLoadBase; the .cpp pulls the complete
// rw header transitively. A declaration here keeps the header dependency-light.
namespace rw
{
    struct Resource;
}

// CgsMemoryMap.h - the on-disk memory map: a streamed-in description of the title's
// memory banks, pools, raw resources and the four allocator families. Reconstructed
// from the DecFIGS DWARF (CgsMemoryMap.h) + the X360 FixUp pseudocode @ 0x8286C8B8.
//
// The X360 header stores nine leading counts/ids and seven 32-bit relative table pointers.
// The image (BrnResource::gauMemoryMapImage, ARTIST 0x82F2A788) holds the table pointers as
// offsets from its start; FixUp adds the load base once before any table consumer runs.
namespace CgsMemory
{
    // The map rows use the canonical records they contain. The X360 bank row is its five-lane
    // MemoryBank::Params (84 bytes); the pool row is the resource CreatePoolRequest. Native
    // pointer-bearing request rows widen with their canonical request types on PC.
    struct MemoryMapBaseBank
    {
    };

    struct MemoryMapBank : public MemoryMapBaseBank
    {
        const MemoryBank::Params* GetParams() const { return &mBankParams; }

    private:
        MemoryBank::Params mBankParams;
    };

    struct MemoryMapPool : public MemoryMapBaseBank
    {
        const CgsResource::Events::CreatePoolRequest* GetRequest() const { return &mRequest; }

    private:
        CgsResource::Events::CreatePoolRequest mRequest;
    };

    struct MemoryMapRawResource : public MemoryMapBaseBank
    {
        const MemoryIO::CreateResourceRequest* GetRequest() const { return &mRequest; }

    private:
        MemoryIO::CreateResourceRequest mRequest;
    };

    struct MemoryMapLinearAllocator : public MemoryMapBaseBank
    {
        const MemoryIO::CreateAllocatorRequest* GetRequest() const { return &mRequest; }

    private:
        MemoryIO::CreateAllocatorRequest mRequest;
    };

    struct MemoryMapHeapAllocator : public MemoryMapBaseBank
    {
        const MemoryIO::CreateAllocatorRequest* GetRequest() const { return &mRequest; }

    private:
        MemoryIO::CreateAllocatorRequest mRequest;
    };

    struct MemoryMapRWLinearAllocator : public MemoryMapBaseBank
    {
        const MemoryIO::CreateLinearAllocatorRequest* GetRequest() const { return &mRequest; }

    private:
        MemoryIO::CreateLinearAllocatorRequest mRequest;
    };

    struct MemoryMapRWGeneralAllocator : public MemoryMapBaseBank
    {
        const MemoryIO::CreateGeneralAllocatorRequest* GetRequest() const { return &mRequest; }

    private:
        MemoryIO::CreateGeneralAllocatorRequest mRequest;
    };

    CGS_STATIC_ASSERT((sizeof(MemoryMapBank) == sizeof(MemoryBank::Params)), "memory-map bank is the canonical Params row");
    CGS_STATIC_ASSERT((sizeof(MemoryMapPool) == sizeof(CgsResource::Events::CreatePoolRequest)), "memory-map pool is the canonical CreatePoolRequest row");
    CGS_STATIC_ASSERT((sizeof(MemoryMapRawResource) == sizeof(MemoryIO::CreateResourceRequest)), "memory-map raw resource uses the canonical request row");
    CGS_STATIC_ASSERT((sizeof(MemoryMapLinearAllocator) == sizeof(MemoryIO::CreateAllocatorRequest)), "memory-map linear allocator uses the canonical request row");
    CGS_STATIC_ASSERT((sizeof(MemoryMapHeapAllocator) == sizeof(MemoryIO::CreateAllocatorRequest)), "memory-map heap allocator uses the canonical request row");
    CGS_STATIC_ASSERT((sizeof(MemoryMapRWLinearAllocator) == sizeof(MemoryIO::CreateLinearAllocatorRequest)), "memory-map rw-linear allocator uses the canonical request row");
    CGS_STATIC_ASSERT((sizeof(MemoryMapRWGeneralAllocator) == sizeof(MemoryIO::CreateGeneralAllocatorRequest)), "memory-map rw-general allocator uses the canonical request row");

    // CgsMemoryMap.h:45
    struct MemoryMap
    {
        // CgsMemoryMap.h:48 - the only supported on-disk version. The X360 FixUp asserts
        // the loaded miVersion equals this (the assert text reads "current version is 0").
        static const s32 KI_MEMORY_MAP_VERSION;   // = 0

        // CgsMemoryMap.h:50 - the allocator families enumerated by the map.
        enum EAllocatorType
        {
            E_ALLOCATORTYPE_RAW      = 0,
            E_ALLOCATORTYPE_LINEAR   = 1,
            E_ALLOCATORTYPE_HEAP     = 2,
            E_ALLOCATORTYPE_RWLINEAR = 3,
            E_ALLOCATORTYPE_RWHEAP   = 4
        };

        // CgsMemoryMap.h:60 - relocate the seven element-array pointers by the resource
        // load base. Defined in this TU.
        void FixUp(const rw::Resource& lrResource);

        // CgsMemoryMap.h:63 - the inverse (subtract the load base). DEFERRED to its own TU.
        void FixDown(const rw::Resource& lrResource);

        // CgsMemoryMap.h:66-123 - typed table accessors. X360 GetBank/GetPool body pins the
        // index rules; native pointer arithmetic uses the canonical record sizes above.
        // The scalar getters are in-class: DWARF defines them in this header (h:66/69/78/93/99/105/
        // 111/117/123) and ARTIST has no copy of any (GameDataModule::CreatePools 0x8266DBFC reads
        // the pool count at +0xC in line).
        s32 GetVersion() const { return miVersion; }
        s32 GetPlatform() const { return miPlatform; }
        // CgsMemoryMap.h:72 - header-inline (the _compile dump has the member with no body): the root bank
        // is the first row of the bank table; GetBank(i) starts one row later (mpBanks + i + 1).
        // ARTIST reads the pointer in place (Allocators::Construct 0x8266AF08 lwz 0x24 of the image).
        const MemoryMapBank* GetRootBank() const { return mpBanks; }
        const MemoryMapBank* GetBank(s32 liIndex) const;
        s32 GetNumBanks() const { return static_cast<s32>(muNumBanks) - 1; }
        const MemoryMapPool* GetPool(s32 liIndex) const;
        const MemoryMapPool* GetPool(const char* lpcName) const;
        s32 GetPoolIndex(const char* lpcName) const;
        const MemoryMapPool* GetPoolById(s32 liId) const;
        s32 GetNumPools() const { return static_cast<s32>(muNumPools); }
        // The five typed accessors below are header-inline: DWARF declares them at CgsMemoryMap.h:96..:120 and no .cpp dump
        // defines them; ARTIST expands GetRawResource / GetLinearAllocator / ... in BrnResource::DebugComponent::Update.
        const MemoryMapRawResource* GetRawResource(s32 liIndex) const { return mpRawResources + liIndex; }
        s32 GetNumRawResources() const { return static_cast<s32>(muNumRawResources); }
        const MemoryMapLinearAllocator* GetLinearAllocator(s32 liIndex) const { return mpLinearAllocators + liIndex; }
        s32 GetNumLinearAllocators() const { return static_cast<s32>(muNumLinearAllocators); }
        const MemoryMapHeapAllocator* GetHeapAllocator(s32 liIndex) const { return mpHeapAllocators + liIndex; }
        s32 GetNumHeapAllocators() const { return static_cast<s32>(muNumHeapAllocators); }
        const MemoryMapRWLinearAllocator* GetRWLinearAllocator(s32 liIndex) const { return mpRWLinearAllocators + liIndex; }
        s32 GetNumRWLinearAllocators() const { return static_cast<s32>(muNumRWLinearAllocators); }
        const MemoryMapRWGeneralAllocator* GetRWGeneralAllocator(s32 liIndex) const { return mpRWGeneralAllocators + liIndex; }
        s32 GetNumRWGeneralAllocators() const { return static_cast<s32>(muNumRWGeneralAllocators); }

    private:

        // ---- console-faithful member layout (X360 dword index in the comments) ----

        s32 miVersion;                       // :127  dword 0
        s32 miPlatform;                      // :128  dword 1
        u32 muNumBanks;                      // :130  dword 2
        u32 muNumPools;                      // :131  dword 3
        u32 muNumRawResources;               // :132  dword 4
        u32 muNumLinearAllocators;           // :133  dword 5
        u32 muNumHeapAllocators;             // :134  dword 6
        u32 muNumRWLinearAllocators;         // :135  dword 7
        u32 muNumRWGeneralAllocators;        // :136  dword 8

        MemoryMapBank*               mpBanks;               // :138  dword 9  (relocated)
        MemoryMapPool*               mpPools;               // :139  dword 10 (relocated)
        MemoryMapRawResource*        mpRawResources;        // :140  dword 11 (relocated)
        MemoryMapLinearAllocator*    mpLinearAllocators;    // :141  dword 12 (relocated)
        MemoryMapHeapAllocator*      mpHeapAllocators;      // :142  dword 13 (relocated)
        MemoryMapRWLinearAllocator*  mpRWLinearAllocators;  // :143  dword 14 (relocated)
        MemoryMapRWGeneralAllocator* mpRWGeneralAllocators; // :144  dword 15 (relocated)
    };
}

#ifndef CGS_ARTIST_CGSMEMORYMAP_H_FILE
#define CGS_ARTIST_CGSMEMORYMAP_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Memory/MemoryMap/CgsMemoryMap.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsMemory {
// CgsMemoryMap.h:66 / X360 @ 0x82663C88 (BrnResource::GameDataModule::CreateBanks)
// Return the bank record at liIndex. The X360 bounds-checks against (muNumBanks - 1) and
// indexes the array at (liIndex + 1): bank slot 0 is the reserved root, so the public
// indices map to mpBanks[1 .. muNumBanks-1]. The out-of-range message embeds the index, so
// it is rendered through a CgsDev::StrStream and fired with the Begin/Fire/End triad
// (matching FixUp above), NOT CGS_ASSERT.
inline const MemoryMapBank* MemoryMap::GetBank(s32 liIndex) const
{
    if (liIndex >= static_cast<s32>(muNumBanks) - 1)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lStrStream << "Bank index " << liIndex << " is out of range\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_CGSMEMORYMAP_H_FILE,
            175)); // ARTIST 0x82663D40
        CgsDev::Assert::EndAssert();
    }

    // result = 84 * (liIndex + 1) + mpBanks  (X360: mulli 0x54 then add the array base)
    return mpBanks + (liIndex + 1);
}

// CgsMemoryMap.h:188 / X360 @ 0x82663D60 (BrnResource::GameDataModule::CreatePools)
// Return the pool record at liIndex. The X360 bounds-checks against muNumPools and indexes
// the array directly. Same StrStream-formatted assert idiom as GetBank.
inline const MemoryMapPool* MemoryMap::GetPool(s32 liIndex) const
{
    if (liIndex >= static_cast<s32>(muNumPools))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lStrStream << "Pool index " << liIndex << " is out of range\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_CGSMEMORYMAP_H_FILE,
            188)); // ARTIST 0x82663E14
        CgsDev::Assert::EndAssert();
    }

    // result = mpPools + liIndex. X360 rows stride 0xAC; native rows follow the
    // canonical CreatePoolRequest size, including the widened queue pointer on PC.
    return mpPools + liIndex;
}
}
