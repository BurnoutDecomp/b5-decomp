#include "SharedClasses/Sound/World/BrnStaticSoundMapResourceType.h"

#include <cstddef>   // native field offsets

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::BaseResourceDescriptors<5> complete for the descriptor body
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr
#include "SharedClasses/Sound/World/BrnStaticSoundMap.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace BrnSound
{
namespace World
{

// Resource registry type id for the StaticSoundMap resource (0x10016).
// Recovered verbatim from GetTypeID @ 0x826755F8.
static const u32 KU_STATIC_SOUND_MAP_RESOURCE_TYPE_ID = 65558;

// GetTypeID @ 0x826755F8 — `return 65558;` (the DWARF attests virtual uint32_t).
uint32_t StaticSoundMapResourceType::GetTypeID() const
{
    return KU_STATIC_SOUND_MAP_RESOURCE_TYPE_ID;
}

// GetSerialisedResourceDescriptor @ 0x8267AFC0. The serialised StaticSoundMap
// occupies one 16-byte-aligned block: header + 16-byte entities + 4-byte grid
// cells. The X360 reads three serialised dwords:
//   r8 = miNumSubRegionsX (+0x28), r7 = miNumSubRegionsZ (+0x2C), r9 = miNumEntities (+0x34)
// and computes  size = 4 * ( miNumSubRegionsX * miNumSubRegionsZ + 4 * (miNumEntities + 4) )
//             ==  0x40 (the console header) + 16*miNumEntities + 4*gridCells.
// Native header size is pinned below; the records keep their original strides.
CgsResource::ResourceDescriptor
StaticSoundMapResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
{
    const StaticSoundMap* lpMap = static_cast<const StaticSoundMap*>(lpResource);

    const u32 luGridCells  = static_cast<u32>(lpMap->miNumSubRegionsX)
                           * static_cast<u32>(lpMap->miNumSubRegionsZ);
    const u32 luSize       = static_cast<u32>(sizeof(StaticSoundMap))      // X360: 0x40
                           + (static_cast<u32>(lpMap->miNumEntities) << 4) // 16-byte entities
                           + (luGridCells << 2);                           // 4-byte grid cells

    CgsResource::ResourceDescriptor lDescriptor;
    lDescriptor.m_baseResourceDescriptors[0].m_size      = luSize;  // entry0 size
    lDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10u;   // entry0 align
    for (u32 luBlock = 1; luBlock < 5u; ++luBlock)
    {
        lDescriptor.m_baseResourceDescriptors[luBlock].m_size      = 0u;   // entry1..4 {0,1}
        lDescriptor.m_baseResourceDescriptors[luBlock].m_alignment = 1u;
    }
    return lDescriptor;
}

// ARTIST826775C8 adds resource segment0 to both stored offsets, then validates entities.
void StaticSoundMapResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
{
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, mMin) == 0x00), "ARTIST min");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, mMax) == 0x10), "ARTIST max");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, mfSubRegionSize) == 0x20), "ARTIST cell size");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, mpSubRegions) == 0x24), "ARTIST cells");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, miNumSubRegionsX) == 0x28), "ARTIST grid X");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, miNumSubRegionsZ) == 0x2c), "ARTIST grid Z");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, mpEntities) == 0x30), "ARTIST entities");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, miNumEntities) == 0x34), "ARTIST entity count");
    CGS_STATIC_ASSERT((offsetof(StaticSoundMap, meRootType) == 0x38), "ARTIST root type");
    CGS_STATIC_ASSERT((sizeof(StaticSoundMap) == 0x40), "ARTIST map extent");

    StaticSoundMap* lpMap = static_cast<StaticSoundMap*>(lpResource);

    // DWARF _compile/BrnSharedClassesUnity.cpp:3177: locals lpMap (:226) and `void* lpBaseAddr` (:227), and the call list
    // names CgsResource::Type::FixUpPointer<StaticSoundEntity> / <SubRegionDescriptor>: both stored offsets are rebased
    // through that member template (CgsResourceType.h:346), not through the rw::RwPtr helpers.
    void* lpBaseAddr = lBaseResource.GetMemoryResource();
    lpMap->mpEntities = FixUpPointer(lpMap->mpEntities, lpBaseAddr);
    lpMap->mpSubRegions = FixUpPointer(lpMap->mpSubRegions, lpBaseAddr);

    // DWARF locals liCurrentEntity (:245) and `const StaticSoundEntity& lEntity` (:248): the walk calls GetEntity, whose
    // two asserts (BrnStaticSoundMap.cpp:222 / :223) ARTIST inlines here from the unity (0x82677620..0x82677664; the
    // out-of-line copy 0x82675578 serves other callers) and whose result nothing reads (the entity FixUp members DWARF
    // lists, BrnStaticSoundMap.cpp:81 / :117, are empty on a big-endian target).
    for (s32 liCurrentEntity = 0; liCurrentEntity < lpMap->GetNumEntities(); ++liCurrentEntity)
    {
        const StaticSoundEntity& lEntity = lpMap->GetEntity(liCurrentEntity);
    }

    // DWARF liNumSubRegions (:252) with the nested out-parameter pair liNumSubRegionsX / liNumSubRegionsZ (:254 / :255)
    // that GetNumSubRegions fills (BrnStaticSoundMap.h:267), and the counted walk liCurrentSubRegion (:261). The loop body
    // is empty: ARTIST ends after the entity walk (0x82677674). The locals are part of the shape: without them the XDK adds
    // the first rebased pointer as `ptr + base` where ARTIST has `base + ptr` (0x826775E8; D18).
    s32 liNumSubRegions;
    {
        s32 liNumSubRegionsX;
        s32 liNumSubRegionsZ;
        lpMap->GetNumSubRegions(liNumSubRegionsX, liNumSubRegionsZ);
        liNumSubRegions = liNumSubRegionsX * liNumSubRegionsZ;
    }
    for (s32 liCurrentSubRegion = 0; liCurrentSubRegion < liNumSubRegions; ++liCurrentSubRegion)
    {
    }
}

}
}
