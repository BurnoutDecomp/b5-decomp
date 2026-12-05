#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultResourceType.h"
#include "rw/rwcore_structs.h"   // rw::BaseResourceDescriptors<5> complete for the body
#include "types.hpp"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysResource.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::AttribSysVaultResourceType::GetSerialisedResourceDescriptor @ 0x828EBA48
//
// The serialised vault blob's header words give its two contributing spans: word [1]
// plus word [3], plus a fixed 16-byte header, is the whole-resource byte size. The X360
// returns it as entry 0 with alignment 16; the other four entries are the identity {0, 1}.
// Word access mirrors the X360 reads of the opaque serialised header.

namespace CgsResource
{
    // The AttribSysVault registry id. The X360 handler's GetTypeID virtual (vtable
    // off_820A1400, registered as "AttribSysVaultResourceType" @0x82667EA8 slot #37,
    // between AttribSysSchema and Model) has no standalone export (ICF-folds with the
    // other `return 28` bodies); the id is attested by the shipped bundles themselves:
    // WORLDVAULT.BIN/SURFACELIST.BIN carry their one resource as type 0x1c, and
    // SURFACELIST.BIN's ResourceStringTable names that rid type="AttribSysVault".
    static const uint32_t KU_ATTRIB_SYS_VAULT_RESOURCE_TYPE_ID = 28;

    uint32_t AttribSysVaultResourceType::GetTypeID() const
    {
        return KU_ATTRIB_SYS_VAULT_RESOURCE_TYPE_ID;
    }

    // ARTIST vtable 0x820A1410 -> 0x828E1598, shared with schema FixUp.
    void AttribSysVaultResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        AttribSysVaultResource* lpVault = static_cast<AttribSysVaultResource*>(lpResource);
        const u32 luBase = GetLoadBase(lrResource);
        if (lpVault->mpau8VltData != 0)
            lpVault->mpau8VltData = reinterpret_cast<u8*>(
                reinterpret_cast<uintptr_t>(lpVault->mpau8VltData) + luBase);
        if (lpVault->mpau8BinData != 0)
            lpVault->mpau8BinData = reinterpret_cast<u8*>(
                reinterpret_cast<uintptr_t>(lpVault->mpau8BinData) + luBase);
    }

    ResourceDescriptor AttribSysVaultResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const u32* lpWords = static_cast<const u32*>(lpResource);
        const u32  luSize  = lpWords[3] + lpWords[1] + 16u;   // X360: *(a3+12) + *(a3+4) + 16

        // A returned temporary, DWARF resourcetarget.h:105: ARTIST seeds all five entries {0, 1} (0x828EBA64..0x828EBA94)
        // and replaces entry 0 with the {size, 16} temporary. (The old reading that the span lands in every entry
        // mistook the temporary's stores.)
        return ResourceDescriptor(luSize, 16);
    }
}
