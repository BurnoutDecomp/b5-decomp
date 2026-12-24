#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x828072E0 loads the absolute CgsResourcePtr.h path (string 0x8201AE48).
// ===========================================================================
// CgsAttribSysVaultLoad.cpp -- the vault-array load/unload interior:
//   CgsAttribSys::VaultArray::RegisterVault   @ 0x8280E978
//   CgsAttribSys::VaultArray::UnregisterVault @ 0x8280F6C8
//   CgsAttribSys::VaultSlot::DoLoad           @ 0x8280E060
//   CgsAttribSys::VaultSlot::DoUnload         @ 0x8280F1B8
//
// The bodies belong naturally to their home TUs (CgsAttribSysVaultArray.cpp /
// CgsAttribSysVaultSlot.cpp); they are kept together in this one.
// ===========================================================================
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultArray.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultSlot.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultAllocator.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h"       // Register/UnregisterVaultRequest
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"  // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysResource.h"      // CgsResource::AttribSysVaultResource
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"              // ResourcePtr (CreateFromHandle binding)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#ifndef CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE
#define CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultSlot.cpp"

#endif
#ifndef CGS_ARTIST_CGSATTRIBSYSVAULTALLOCATOR_FILE
#define CGS_ARTIST_CGSATTRIBSYSVAULTALLOCATOR_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultAllocator.cpp"
#endif
#include "GameShared/GameClasses/Development/CgsStrStream.h"                    // StrStreamBase (debug prints)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                      // gpDebugPrint / gxMessageFilterFlags
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/export/attribexportmanager.h"   // Attrib::Database (export policies)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribloadandgo.h" // Attrib::Vault
#define CGS_ARTIST_FILE_ATTRIBSYS_H "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/attribsys.h"
#include <new>      // placement new (Vault over the package-allocator block)
#include <xtl.h>  // XMemCpy (GetFreeSlot)

namespace CgsAttribSys
{
// @ 0x8280E060 -- load the request's vault into this (currently free) slot:
// bind the vault resource from the handle, carve the Attrib::Vault object from
// the AttribSys package allocator, construct it over the resource's .vlt image
// (type from the request; the world data vaults are RESIDENT), resolve the .bin
// dependency (a STREAMED vault first stages the bin into a streamed-vault slot),
// Initialize it into the live attribute database, then take the first reference
// and record the resource identity.
void VaultSlot::DoLoad(const AttribSysIO::RegisterVaultRequest* lpRegisterRequest,
                       Attrib::IGarbageCollector* lpGarbageCollector)
{
    CGS_ASSERT_AT(!IsOccupied(), "!IsOccupied()", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 158);
    CGS_ASSERT_AT(lpGarbageCollector != 0, "lpGarbageCollector != NULL", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 161);

    // DWARF CgsAttribSysVaultSlot.cpp:165 lVaultResHandle, :168 lResPtr, :172 lpAllocedMem, :175 lpVaultMem.
    CgsResource::ResourceHandle lVaultResHandle = lpRegisterRequest->mVaultResourceHandle;
    CgsResource::ResourcePtr<CgsResource::AttribSysVaultResource> lResPtr(lVaultResHandle);

    void* lpAllocedMem = AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(sizeof(Attrib::Vault), 0);
    Attrib::Vault* lpVaultMem = static_cast<Attrib::Vault*>(lpAllocedMem);
    CGS_ASSERT_AT(mpVault == 0, "mpVault == NULL", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 177);

    mpVault = new (lpVaultMem) Attrib::Vault(
        Attrib::Database::GetExportPolicies(),
        0,
        lResPtr->mpau8VltData,
        lResPtr->muVltSizeInBytes,
        1,
        lpGarbageCollector);
    CGS_ASSERT_AT(mpVault == lpVaultMem, "mpVault == lpVaultMem", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 189);

    if (mpVault->HasUnresolvedDependency())
    {
        u8* lpau8BinData = lResPtr->mpau8BinData;
        if (lpRegisterRequest->meVaultType == AttribSysIO::E_VAULT_TYPE_STREAMED)
        {
            // Streamed vaults stage the bin payload into a streamed-vault slot.
            miStreamedVaultIndex = GetVaultAllocator()->GetFreeSlot(lResPtr->mpau8BinData, lResPtr->muBinSizeInBytes);
            lpau8BinData = GetVaultAllocator()->GetSlotMemory(miStreamedVaultIndex);
        }
        mpVault->ResolveDependency(0, lpau8BinData, lResPtr->muBinSizeInBytes, 1);
    }
    CGS_ASSERT_AT(!mpVault->HasUnresolvedDependency(),
                  "!mpVault->HasUnresolvedDependency()", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 222);

    mpVault->Initialize();
    ++miRefCount;
    mResourceId = lVaultResHandle.GetResourceId();

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\n[ATTRIBSYS LOAD] Just loaded vault resource with ID "
            << CgsDev::E_PRINTMODE_HEXONCE << mResourceId
            << ", for the first time, ref count is " << miRefCount << "\n";
    }
}

// @ 0x8280F1B8 -- actually unload this slot's vault (last reference): tear the
// vault out of the live database, drop its object refcount (destroying the
// 88-byte object through the deleting destructor on the final drop), collect
// the database garbage, release any streamed-vault slot, then free the slot.
void VaultSlot::DoUnload()
{
    CGS_ASSERT_AT(miRefCount == 1, "miRefCount == 1", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_FILE, 259);

    mpVault->Deinitialize();
    mpVault->Release(0);

    Attrib::Database::Get().CollectGarbage();

    if (ContainsStreamedVault())
    {
        GetVaultAllocator()->ReleaseSlot(miStreamedVaultIndex);
        miStreamedVaultIndex = -1;
    }

    DecreaseRefCount();
    mpVault = 0;

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\n[ATTRIBSYS UNLOAD] Actually unloaded vault resource with ID "
            << CgsDev::E_PRINTMODE_HEXONCE << mResourceId
            << ", ref count is " << miRefCount << "\n";
    }

    mResourceId.SetHash(0);
}

// @ 0x8280E978 -- register the request's vault into a slot: the slot already
// holding the resource (ref-count bump) or the first free one (VaultSlot::DoLoad).
void VaultArray::RegisterVault(AttribSysIO::RegisterVaultRequest* lpRegisterVaultRequest)
{
    CGS_ASSERT_STREAM_AT(mbPrepared, "Trying to register a vault slot before Prepare() has been called",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultArray.cpp", 168);

    const s32 liSlot =
        GetFreeSlotIndex(lpRegisterVaultRequest->mVaultResourceHandle);
    VaultSlot& lrSlot = mpaSlots[liSlot];
    lrSlot.RegisterVault(lpRegisterVaultRequest, mpGarbageCollector);

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        const s32 liRefCount = lrSlot.GetRefCount();
        const CgsResource::ID lResourceId = lrSlot.GetResourceId();
        *CgsDev::Log::gpDebugPrint << "\n[ATTRIBSYS LOAD]: Increased ref count on slot " << liSlot
            << " containing resource " << CgsDev::E_PRINTMODE_HEXONCE << lResourceId
            << " to " << liRefCount << "\n";
    }
}

// @ 0x8280F6C8 -- drop the vault named by the request: the slot that holds the resource gives up one reference
// (DWARF locals liI :203, lpCurrentSlot :209).
void VaultArray::UnregisterVault(AttribSysIO::UnregisterVaultRequest* lpUnregisterRequest)
{
    CGS_ASSERT_STREAM_AT(mbPrepared, "Trying to unregister a vault slot before Prepare() has been called",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultArray.cpp", 200);

    for (s32 liI = 0; liI < GetNumSlots(); ++liI)
    {
        VaultSlot* lpCurrentSlot = &mpaSlots[liI];
        if (lpCurrentSlot->ContainsVaultResource(lpUnregisterRequest->mVaultResourceHandle))
        {
            lpCurrentSlot->UnregisterVault(lpUnregisterRequest);

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "\n[ATTRIBSYS UNLOAD]: Decreased ref count on slot " << liI
                    << " containing resource " << CgsDev::E_PRINTMODE_HEXONCE << lpCurrentSlot->GetResourceId()
                    << " to " << lpCurrentSlot->GetRefCount() << "\n";
            }
            return;
        }
    }

    CGS_FAIL_STREAM_AT("Tried to unregister a vault that wasn't loaded into a slot",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultArray.cpp", 225);
}

// @ 0x82808638 -- claim the first free streamed-vault slot and copy the vault's bin payload into its 4 KiB bin (DWARF
// CgsAttribSysVaultAllocator.cpp:96, locals liFreeSlotIndex :99, lpDestination :108, lpSource :109, liBytes :110).
s32 StreamedVaultAllocator::GetFreeSlot(u8* lpau8BinData, u32 lu16BinSizeInBytes)
{
    s32 liFreeSlotIndex = mUsedStreamedVaults.GetFirstZeroBit();
    CGS_ASSERT_STREAM_AT(liFreeSlotIndex != UsedStreamedVaults::KI_INVALID_BITINDEX, "Ran out of free streamed vault slots",
        CGS_ARTIST_CGSATTRIBSYSVAULTALLOCATOR_FILE, 101);

    mUsedStreamedVaults.SetBit(liFreeSlotIndex);

    void* lpDestination = GetSlotMemory(liFreeSlotIndex);
    void* lpSource = lpau8BinData;
    s32 liBytes = lu16BinSizeInBytes;
    CGS_ASSERT_STREAM_AT(liBytes < KI_MAX_STREAMED_VAULT_BIN_SIZE,
        "Size of streamed vault .bin is too large (actual size = " << liBytes << " bytes, max = " << KI_MAX_STREAMED_VAULT_BIN_SIZE << ")",
        CGS_ARTIST_CGSATTRIBSYSVAULTALLOCATOR_FILE, 112);
    XMemCpy(lpDestination, lpSource, liBytes);

    return liFreeSlotIndex;
}
}

#undef CGS_ARTIST_FILE_ATTRIBSYS_H
