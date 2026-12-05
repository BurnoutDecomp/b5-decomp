#include "GameShared/GameClasses/Sound/Playback/CgsRegistryResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"   // the REAL Playback::Registry (by-name size reads)
#include "rw/rwcore_structs.h"
#define CGS_ARTIST_CGSREGISTRYRESOURCETYPE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsRegistryResourceType.h"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::RegistryResourceType::GetSerialisedResourceDescriptor @ 0x82667DE8
//     (the shipped body was header-inline: its null assert cites
//      CgsRegistryResourceType.h:91)
//   CgsResource::RegistryResourceType::GetTypeID @ 0x82665908  (return 40960)
//
// (2026-08-25 wave 4: the anchors above were recovered -- the file used to carry a
// literal "@ 0x..." placeholder -- and the fabricated anon-namespace positional
// Registry it read through is retired: the asm's a3[1]/a3[2]/a3[4] word reads are
// mu32EntityCapacity / muDataSize / muStringTableSize on the REAL
// CgsSound::Playback::Registry (CgsRegistry.h word map), read by name. The old
// local names had all three MIS-mapped, and word-indexing is wrong on the host
// anyway -- the pointer members widen.)
//
// GetSerialisedResourceDescriptor returns the (size, 4) descriptor of the whole in-place
// image: size = Registry::GetAllocatedSize() = 4*(capacity + 7) + stringTableSize +
// dataSize -- the SEVEN-word console Registry header (slots begin at word 7,
// CgsRegistry.h:85-87) + the capacity slot array + the entity data blob + the string
// table. Only entry 0 carries it; the other four are the {0, 1} identity. (An earlier
// reading gave entries 3 and 4 the size too: the stores at 0x82667E78 / 0x82667E7C are
// the {size, 4} temporary's, not entries 3 / 4.)

namespace CgsResource
{
    static const uint32_t KU_REGISTRY_RESOURCE_TYPE_ID = 40960;

    // @ 0x82665908.
    uint32_t RegistryResourceType::GetTypeID() const
    {
        return KU_REGISTRY_RESOURCE_TYPE_ID;
    }

    // @ 0x82667DE8.
    ResourceDescriptor RegistryResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const CgsSound::Playback::Registry* lpRegistry =
            static_cast<const CgsSound::Playback::Registry*>(lpResource);
        // Verbatim assert (the shipped inline cites CgsRegistryResourceType.h:91).
        CGS_ASSERT_AT(lpRegistry != 0, "lpRegistry", CGS_ARTIST_CGSREGISTRYRESOURCETYPE_H_FILE, 91);

        // ARTIST 0x82667E2C..0x82667E5C reads the allocated size inline, `(capacity + 7) * 4 + muStringTableSize +
        // muDataSize` (DWARF calls Registry::GetAllocatedSize()), and returns a (size, 4) temporary: all five entries
        // are seeded {0, 1} first, entry 0 included (0x82667E4C..0x82667E88), then the temporary replaces entry 0.
        return ResourceDescriptor(static_cast<u32>(lpRegistry->GetAllocatedSize()), 4);
    }
}
