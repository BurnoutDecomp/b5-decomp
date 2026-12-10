#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultArray.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultSlot.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStreamBase (operator<< dump)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"       // CgsCore::SPrintf (resource-id hex)
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"    // LinearMalloc::Malloc (Prepare's slot carve)
#define CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultArray.cpp"
namespace CgsAttribSys
{
void VaultArray::Construct(Attrib::IGarbageCollector* lpGarbageCollector)
{
    CGS_ASSERT_AT(lpGarbageCollector != 0, "lpGarbageCollector != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 45);

    mpGarbageCollector = lpGarbageCollector;
    mpaSlots = 0;
    miNumSlots = 0;
    mbPrepared = false;
    mVaultAllocator.Construct();
    VaultSlot::SetVaultAllocator(&mVaultAllocator);
}

// @ 0x82805CB0 -- reserve liMaxNumVaults slots from the AttribSys linear allocator and
// ready the streamed-vault allocator. Asserts single-Prepare, a positive slot count and
// the allocator; carves 24 bytes per slot (the X360 stride; the x64 slot is wider --
// semantic parity by sizeof), Constructs each slot free, Prepares the embedded
// StreamedVaultAllocator, then raises mbPrepared.
void VaultArray::Prepare(s32 liNumSlots, CgsMemory::LinearMalloc* lpAllocator)
{
    CGS_ASSERT_STREAM_AT(!mbPrepared, "Trying to call Prepare() more than once",
        CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 75);
    CGS_ASSERT_AT(liNumSlots > 0, "liNumSlots > 0", CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 76);
    CGS_ASSERT_AT(lpAllocator != 0, "lpAllocator != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 77);

    // DWARF CgsAttribSysVaultArray.cpp:84 (liSlotArraySize) and :95 (liI).
    s32 liSlotArraySize;
    miNumSlots = liNumSlots;
    liSlotArraySize = static_cast<s32>(sizeof(VaultSlot)) * liNumSlots;
    mpaSlots   = static_cast<VaultSlot*>(lpAllocator->Malloc(static_cast<size_t>(liSlotArraySize)));
    CGS_ASSERT_AT(mpaSlots != 0, "mpaSlots != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 90);

    for (s32 liI = 0; liI < miNumSlots; ++liI)
    {
        mpaSlots[liI].Construct();
        mpaSlots[liI].Prepare(lpAllocator);
    }

    mVaultAllocator.Prepare(lpAllocator);
    mbPrepared = true;
}

// @ 0x82803888 -- operator<<(CgsDev::StrStreamBase&, const VaultArray&): the debug dump of the
// whole vault array. Streams a header, then per slot a line describing empty/occupied, the 64-bit
// resource id (8 hex bytes), the live ref count, and -- for occupied slots -- whether it backs a
// streamed vault and that vault's stream index.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The X360 inlines StrStreamBase::operator<<(s32)'s
// print-mode juggling at each integer insertion; that same operator is reconstructed in the
// CgsStrStream TU, so streaming an s32 via `lStream << value` reproduces the inlined sequence.
// The X360 loads the slot fields raw (resourceId @+0x00 8B, miRefCount @+0x0C,
// miStreamedVaultIndex @+0x10; stride 24); with the FULL VaultSlot layout now committed the
// dump reads the same fields by NAME (the x64 gate's semantic-parity form).
// The occupied-slot ContainsStreamedVault() call mirrors the asm's bl on the slot pointer.
CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lStream, const VaultArray& lVaultArray)
{
    lStream << "\n\nCgsAttribSys::VaultArray:\n";

    for (s32 liSlot = 0; liSlot < lVaultArray.miNumSlots; ++liSlot)
    {
        const VaultSlot& lrSlot      = lVaultArray.mpaSlots[liSlot];
        const s32        liRefCount  = lrSlot.GetRefCount();
        const u8*        lpResourceId =
            reinterpret_cast<const u8*>(&lrSlot.GetResourceId());   // 8 raw id bytes

        lStream << "\nSlot ";
        lStream << liSlot;

        char lacHex[32];
        CgsCore::SPrintf(lacHex, 32, "%02x%02x%02x%02x%02x%02x%02x%02x",
                         lpResourceId[0], lpResourceId[1], lpResourceId[2], lpResourceId[3],
                         lpResourceId[4], lpResourceId[5], lpResourceId[6], lpResourceId[7]);

        if (liRefCount <= 0)
        {
            lStream << ": empty, ResourceId = ";
            lStream << lacHex;
            lStream << ", RefCount = ";
            lStream << liRefCount;
        }
        else
        {
            lStream << ": occupied, ResourceId = ";
            lStream << lacHex;
            lStream << ", RefCount = ";
            lStream << liRefCount;
            lStream << ", StreamedVault = ";
            lStream << (lrSlot.ContainsStreamedVault() ? "true" : "false");
            lStream << ", StreamVaultIndex = ";
            lStream << lrSlot.GetStreamedVaultIndex();
        }
    }

    return lStream;
}

// @ 0x828036A8 -- find the slot for the request's vault. Walk the array once:
// remember the first free slot and return an occupied slot immediately if it
// holds the same resource. Assert when the array is unprepared or exhausted.
s32 VaultArray::GetFreeSlotIndex(CgsResource::ResourceHandle lVaultResHandle)
{
    CGS_ASSERT_STREAM_AT(mbPrepared, "Trying to access a vault slot before Prepare() has been called",
        CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 126);

    s32 liFirstFree = -1;
    for (s32 liSlot = 0; liSlot < GetNumSlots(); ++liSlot)
    {
        if (!mpaSlots[liSlot].IsOccupied() && liFirstFree < 0)
            liFirstFree = liSlot;

        if (mpaSlots[liSlot].ContainsVaultResource(lVaultResHandle))
            return liSlot;
    }

    CGS_ASSERT_STREAM_AT(liFirstFree >= 0, "Ran out of free vault slots",
        CGS_ARTIST_CGSATTRIBSYSVAULTARRAY_FILE, 147);
    return liFirstFree;
}
}
