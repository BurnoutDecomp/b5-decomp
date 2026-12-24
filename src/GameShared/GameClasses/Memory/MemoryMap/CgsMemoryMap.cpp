#include "GameShared/GameClasses/Memory/MemoryMap/CgsMemoryMap.h"
#include "rw/core/base/rwptr/ptrnative.h"                                 // rw::RwPtrAddBasePtr
#include "GameShared/GameClasses/Core/CgsAssert.h"                       // CgsDev::Assert Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h"             // CgsDev::StrStream (runtime-formatted assert message)
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Memory/MemoryMap/CgsMemoryMap.h"
// Reconstructed from the DecFIGS DWARF (CgsMemoryMap.h/.cpp) + the X360 pseudocode
//   CgsMemory::MemoryMap::FixUp @ 0x8286C8B8
//
// Relocate the on-disk memory map's seven element-array pointers (mpBanks ..
// mpRWGeneralAllocators) by the resource load base. The X360 first asserts the loaded
// version equals KI_MEMORY_MAP_VERSION (== 0). A null table pointer stays null.

namespace CgsMemory
{

// CgsMemoryMap.h:48 - the assert message reads "current version is 0".
const s32 MemoryMap::KI_MEMORY_MAP_VERSION = 0;

// CgsMemoryMap.cpp / X360 @ 0x8286C8B8
void MemoryMap::FixUp(const rw::Resource& lBaseResource)
{
    u32 luIndex;   // DWARF :41; the PS3 line table shows no use of it

    CGS_ASSERT_STREAM_AT(miVersion == KI_MEMORY_MAP_VERSION,
        "Memory map is version " << miVersion << ", current version is " << KI_MEMORY_MAP_VERSION << "\n",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\memorymap\\CgsMemoryMap.cpp", 43);

    // PS3 line table CgsMemoryMap.cpp:45..:51, one line per table. ARTIST 0x8286C99C..0x8286CA88 reads the load base
    // again for each non-null table and stores null for the others.
    mpBanks               = mpBanks ? rw::RwPtrAddBasePtr(mpBanks, lBaseResource.GetMemoryResource()) : 0;
    mpPools               = mpPools ? rw::RwPtrAddBasePtr(mpPools, lBaseResource.GetMemoryResource()) : 0;
    mpRawResources        = mpRawResources ? rw::RwPtrAddBasePtr(mpRawResources, lBaseResource.GetMemoryResource()) : 0;
    mpLinearAllocators    = mpLinearAllocators ? rw::RwPtrAddBasePtr(mpLinearAllocators, lBaseResource.GetMemoryResource()) : 0;
    mpHeapAllocators      = mpHeapAllocators ? rw::RwPtrAddBasePtr(mpHeapAllocators, lBaseResource.GetMemoryResource()) : 0;
    mpRWLinearAllocators  = mpRWLinearAllocators ? rw::RwPtrAddBasePtr(mpRWLinearAllocators, lBaseResource.GetMemoryResource()) : 0;
    mpRWGeneralAllocators = mpRWGeneralAllocators ? rw::RwPtrAddBasePtr(mpRWGeneralAllocators, lBaseResource.GetMemoryResource()) : 0;
}

// CgsMemoryMap.h:66 / X360 @ 0x82663C88 (BrnResource::GameDataModule::CreateBanks)
// Return the bank record at liIndex. The X360 bounds-checks against (muNumBanks - 1) and
// indexes the array at (liIndex + 1): bank slot 0 is the reserved root, so the public
// indices map to mpBanks[1 .. muNumBanks-1]. The out-of-range message embeds the index, so
// it is rendered through a CgsDev::StrStream and fired with the Begin/Fire/End triad
// (matching FixUp above), NOT CGS_ASSERT.
const MemoryMapBank* MemoryMap::GetBank(s32 liIndex) const
{
    if (liIndex >= static_cast<s32>(muNumBanks) - 1)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lStrStream << "Bank index " << liIndex << " is out of range\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
            175)); // ARTIST 0x82663D40
        CgsDev::Assert::EndAssert();
    }

    // result = 84 * (liIndex + 1) + mpBanks  (X360: mulli 0x54 then add the array base)
    return mpBanks + (liIndex + 1);
}

// CgsMemoryMap.h:188 / X360 @ 0x82663D60 (BrnResource::GameDataModule::CreatePools)
// Return the pool record at liIndex. The X360 bounds-checks against muNumPools and indexes
// the array directly. Same StrStream-formatted assert idiom as GetBank.
const MemoryMapPool* MemoryMap::GetPool(s32 liIndex) const
{
    if (liIndex >= static_cast<s32>(muNumPools))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lStrStream << "Pool index " << liIndex << " is out of range\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
            188)); // ARTIST 0x82663E14
        CgsDev::Assert::EndAssert();
    }

    // result = mpPools + liIndex. X360 rows stride 0xAC; native rows follow the
    // canonical CreatePoolRequest size, including the widened queue pointer on PC.
    return mpPools + liIndex;
}



}

#undef CGS_ARTIST_FILE
