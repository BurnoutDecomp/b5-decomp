#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultSlot.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultSlot.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h" // CgsResource::ResourceHandle::GetResourceId
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h" // AttribSysIO::RegisterVaultRequest
#define CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultSlot.cpp"
// CgsAttribSys::VaultSlot member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.
// A VaultSlot tracks one loaded (or free) vault: a live reference count, an optional
// streamed-vault index, and the loaded vault's resource id. A slot is "occupied" when
// its reference count is above zero.

namespace CgsAttribSys
{

// The static streamed-vault-allocator registry (X360 dword_83011B60): published by
// VaultArray::Construct (which inlines this setter as a direct store), read by DoLoad's
// streamed-vault path.
StreamedVaultAllocator* VaultSlot::spVaultAllocator = 0;

void VaultSlot::SetVaultAllocator(StreamedVaultAllocator* lpAllocator)
{
    spVaultAllocator = lpAllocator;
}

StreamedVaultAllocator* VaultSlot::GetVaultAllocator()
{
    return spVaultAllocator;
}

void VaultSlot::Construct()
{
    mpVault              = 0;
    miRefCount           = 0;
    miStreamedVaultIndex = -1;
    mResourceId.SetHash(0);
}

void VaultSlot::Prepare(CgsMemory::LinearMalloc* lpAllocator)
{
    CGS_ASSERT_AT(lpAllocator != 0, "lpAllocator != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 52);
}

// @ 0x82802390 -- an occupied slot reports whether it holds a streamed vault. An
// unoccupied slot must never carry a streamed-vault index.
bool VaultSlot::ContainsStreamedVault() const
{
    if (!IsOccupied())
    {
        CGS_ASSERT_AT(miStreamedVaultIndex == -1, "miStreamedVaultIndex == -1", CGS_ARTIST_FILE, 245);
        return false;
    }

    return miStreamedVaultIndex != -1;
}

// @ 0x828021F8 -- only an occupied slot can match a resource. The 64-bit resource-id
// hashes are compared directly (X360 cmpld of the full ID).
bool VaultSlot::ContainsVaultResource(CgsResource::ResourceHandle lVaultResHandle) const
{
    if (!IsOccupied())
        return false;

    return mResourceId == lVaultResHandle.GetResourceId();
}

// @ 0x8280E870 -- register interest in the request's vault. Validates the request, then
// either bumps the ref count (if this slot already holds that vault) or loads it. Returns
// the resulting ref count. Called by VaultArray::RegisterVault.
s32 VaultSlot::RegisterVault(const AttribSysIO::RegisterVaultRequest* lpRegisterRequest,
                            Attrib::IGarbageCollector* lpGarbageCollector)
{
    CGS_ASSERT_AT(lpRegisterRequest != 0, "lpRegisterRequest != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 89);
    CGS_ASSERT_AT(lpGarbageCollector != 0, "lpGarbageCollector != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 90);

    CgsResource::ResourceHandle lVaultResHandle = lpRegisterRequest->mVaultResourceHandle;

    CGS_ASSERT_AT(!(IsOccupied() && !ContainsVaultResource(lVaultResHandle)),
        "!( IsOccupied() && !ContainsVaultResource( lVaultResHandle ) )", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 96);

    if (ContainsVaultResource(lVaultResHandle))
        IncreaseRefCount();
    else
        DoLoad(lpRegisterRequest, lpGarbageCollector);

    return miRefCount;
}

// DWARF CgsAttribSysVaultSlot.cpp:127. ARTIST expands it in VaultArray::UnregisterVault (0x8280F860..0x8280F878).
s32 VaultSlot::UnregisterVault(const AttribSysIO::UnregisterVaultRequest* /*lpUnregisterRequest*/)
{
    if (miRefCount > 1)
        DecreaseRefCount();
    else
        DoUnload();

    return miRefCount;
}

// @ 0x82802288 -- release one reference; the slot must currently be loaded.
void VaultSlot::DecreaseRefCount()
{
    CGS_ASSERT_STREAM_AT(miRefCount > 0, "Trying to decrease the ref count on a vault that isn't loaded", CGS_ARTIST_FILE, 208);

    --miRefCount;
}

// @ 0x82802330 -- acquire one reference.
void VaultSlot::IncreaseRefCount()
{
    CGS_ASSERT_AT(miRefCount >= 0,
        "miRefCount >= 0",
            CGS_ARTIST_FILE, 222 /* ARTIST 0x82802358 */);

    ++miRefCount;
}

} // namespace CgsAttribSys

#undef CGS_ARTIST_FILE
