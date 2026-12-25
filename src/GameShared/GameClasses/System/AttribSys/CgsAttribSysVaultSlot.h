#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"      // CgsResource::ID (mResourceId)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"  // CgsResource::ResourceHandle (ContainsVaultResource param)

namespace Attrib { class Vault; }
namespace Attrib { struct IGarbageCollector; }   // struct -- must match attribloadandgo.h's class-key (MSVC mangling)
namespace CgsMemory { class LinearMalloc; }

namespace CgsAttribSys
{
namespace AttribSysIO { struct RegisterVaultRequest; struct UnregisterVaultRequest; }
class StreamedVaultAllocator;

// Owning header for VaultSlot, reconstructed from the DecFIGS DWARF
// (CgsAttribSysVaultSlot.h). Carries the static vault-allocator registry (the
// spVaultAllocator pointer + its SetVaultAllocator setter, which VaultArray::Construct
// publishes into) plus the slot's instance bookkeeping the VaultSlot TU bodies:
//   miRefCount           -- live reference count; > 0 == occupied (IsOccupied).
//   miStreamedVaultIndex -- streamed-vault index, or -1 when the slot holds none.
//   mResourceId          -- the loaded vault's 64-bit resource-id hash.
// The Vault payload + the slot's remaining members belong to their own reconstruction
// and are added here (additively) when they land; only the members these four TU
// functions touch are modelled now.
struct VaultSlot
{
    static StreamedVaultAllocator* spVaultAllocator;
    static void SetVaultAllocator(StreamedVaultAllocator* lpAllocator);

    // VaultArray::Prepare inlines the reset and the per-slot allocator guard.
    void Construct();
    void Prepare(CgsMemory::LinearMalloc* lpAllocator);

    // @ 0x82802390 -- an occupied slot reports whether it holds a streamed vault;
    // an unoccupied slot asserts it carries no streamed-vault index.
    bool ContainsStreamedVault() const;

    // @ 0x828021F8 -- true when this (occupied) slot holds the given vault resource.
    bool ContainsVaultResource(CgsResource::ResourceHandle lVaultResHandle) const;

    // @ 0x8280E870 -- register interest in the request's vault. If this slot already holds
    // that vault, bumps the ref count; otherwise loads it. Returns the resulting ref count.
    s32 RegisterVault(const AttribSysIO::RegisterVaultRequest* lpRegisterRequest,
                      Attrib::IGarbageCollector* lpGarbageCollector);

    // DWARF CgsAttribSysVaultSlot.h:84 (body CgsAttribSysVaultSlot.cpp:127): drop one reference, unloading on the last.
    s32 UnregisterVault(const AttribSysIO::UnregisterVaultRequest* lpUnregisterRequest);

    // A slot is occupied while at least one reference is live.
    bool IsOccupied() const { return miRefCount > 0; }

    // Named read accessors for the VaultArray debug dump (@0x82803888) -- the X360
    // inlines the raw field loads there; with the full slot layout committed the dump
    // reads by name through these.
    CgsResource::ID        GetResourceId()         const { return mResourceId; }
    s32                    GetRefCount()           const { return miRefCount; }
    s32                    GetStreamedVaultIndex() const { return miStreamedVaultIndex; }

private:
    // @ 0x8280E060 -- load the request's vault into this (currently free) slot.
    // Body: CgsAttribSysVaultLoad.cpp (staged with the vault-array interior).
    void DoLoad(const AttribSysIO::RegisterVaultRequest* lpRegisterRequest,
                Attrib::IGarbageCollector* lpGarbageCollector);

public:
    // @ 0x8280F1B8 -- actually unload this slot's vault (the last reference):
    // deinitialize + destroy the vault, collect the database garbage, release
    // any streamed slot, free this slot. Body: CgsAttribSysVaultLoad.cpp.
    void DoUnload();

    // @ 0x82802288 / 0x82802330 -- adjust the slot's live reference count.
    void DecreaseRefCount();
    void IncreaseRefCount();

private:
    // DWARF CgsAttribSysVaultSlot.h:141 (body CgsAttribSysVaultSlot.cpp:311).
    static StreamedVaultAllocator* GetVaultAllocator();

    // ---- instance members (touched by the VaultSlot TU) ----
    // X360 layout: mResourceId @+0x00 (8B), mpVault @+0x08, miRefCount @+0x0C,
    // miStreamedVaultIndex @+0x10 -- slot stride 24 (matches VaultArray::operator<<'s
    // raw-offset dump). RegisterVault reads IsOccupied() at +0x0C.
    CgsResource::ID mResourceId;           // +0x00 the loaded vault's identity hash
    Attrib::Vault*  mpVault;               // +0x08 the loaded vault payload (0 when free)
    s32             miRefCount;            // +0x0C live ref count; > 0 == occupied
    s32             miStreamedVaultIndex;  // +0x10 streamed-vault index, or -1 for none
};
}

#ifndef CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_H_FILE
#define CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultSlot.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsAttribSys {
// @ 0x82802390 -- an occupied slot reports whether it holds a streamed vault. An
// unoccupied slot must never carry a streamed-vault index.
inline bool VaultSlot::ContainsStreamedVault() const
{
    if (!IsOccupied())
    {
        CGS_ASSERT_AT(miStreamedVaultIndex == -1, "miStreamedVaultIndex == -1", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_H_FILE, 245);
        return false;
    }

    return miStreamedVaultIndex != -1;
}

// @ 0x82802288 -- release one reference; the slot must currently be loaded.
inline void VaultSlot::DecreaseRefCount()
{
    CGS_ASSERT_STREAM_AT(miRefCount > 0, "Trying to decrease the ref count on a vault that isn't loaded", CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_H_FILE, 208);

    --miRefCount;
}

// @ 0x82802330 -- acquire one reference.
inline void VaultSlot::IncreaseRefCount()
{
    CGS_ASSERT_AT(miRefCount >= 0,
        "miRefCount >= 0",
            CGS_ARTIST_CGSATTRIBSYSVAULTSLOT_H_FILE, 222 /* ARTIST 0x82802358 */);

    ++miRefCount;
}
}
