#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultAllocator.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"   // ResourceHandle (GetFreeSlotIndex)

namespace Attrib { struct IGarbageCollector; }   // struct -- must match attribloadandgo.h's class-key (MSVC mangling)
namespace CgsMemory { class LinearMalloc; }
namespace CgsDev { struct StrStreamBase; }
namespace CgsAttribSys { namespace AttribSysIO { struct RegisterVaultRequest;
                                                 struct UnregisterVaultRequest; } }

namespace CgsAttribSys
{
struct VaultArray;
struct VaultSlot;   // pointer-only here; reconstructed in its own TU

// @ 0x82803888 -- debug dump of the whole vault array (header + per-slot line describing
// empty/occupied, the 64-bit resource id, the ref count, and the streamed-vault state). A
// namespace-scope free operator; declared friend of VaultArray so it can read the private
// mpaSlots/miNumSlots. Body in CgsAttribSysVaultArray.cpp.
CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lStream, const VaultArray& lVaultArray);

// Layout from the DecFIGS DWARF (CgsAttribSysVaultArray.h). Construct, Prepare and
// UnregisterVault are declared here (the slice AttribSysModule needs); the remaining
// accessors are added when their TUs are reconstructed.
class VaultArray
{
public:
    void Construct(Attrib::IGarbageCollector* lpGarbageCollector);

    // Reserve liMaxNumVaults slots out of the linear allocator and ready the streamed
    // vault allocator (called from AttribSysModule::Prepare).
    void Prepare(s32 liMaxNumVaults, CgsMemory::LinearMalloc* lpLinearAllocator);

    // @ 0x8280E978 -- register the request's vault into a slot (ref-count bump or
    // VaultSlot::DoLoad; called from AttribSysModule::RegisterVault). Body in
    // CgsAttribSysVaultLoad.cpp; the PC AttribSysModule skips the call while the schema
    // is unloaded.
    void RegisterVault(AttribSysIO::RegisterVaultRequest* lpRegisterVaultRequest);

    // Drop the vault named by the request from the array (called from
    // AttribSysModule::UnregisterVault / ProcessInputs).
    void UnregisterVault(AttribSysIO::UnregisterVaultRequest* lpUnregisterVaultRequest);

    // @ 0x828036A8 -- find the slot for the request's vault: an occupied slot
    // already holding that resource wins (ref-count bump), else the first free
    // slot; asserts when neither exists ("Ran out of free vault slots") or the
    // array is unprepared. Body in CgsAttribSysVaultArray.cpp.
    s32 GetFreeSlotIndex(CgsResource::ResourceHandle lVaultResHandle);

    s32 GetNumSlots()
    {
        CGS_ASSERT_STREAM_AT(mbPrepared,
            "Trying to query the number of vault slots before Prepare() has been called",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\attribsys\\CgsAttribSysVaultArray.h", 115);
        return miNumSlots;
    }

    // The debug dump reads the private mpaSlots/miNumSlots (@ 0x82803888).
    friend CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lStream,
                                             const VaultArray& lVaultArray);

private:
    VaultSlot*                 mpaSlots;
    Attrib::IGarbageCollector* mpGarbageCollector;
    StreamedVaultAllocator     mVaultAllocator;
    s32                        miNumSlots;
    bool                       mbPrepared;
};
}
