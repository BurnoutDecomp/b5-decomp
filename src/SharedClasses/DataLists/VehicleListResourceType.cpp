#include "SharedClasses/DataLists/VehicleListResourceType.h"
#include "SharedClasses/DataLists/VehicleList.h"        // BrnResource::VehicleListResource (single home)
#include "SharedClasses/DataLists/VehicleListEntry.h"   // BrnResource::VehicleListEntry (single home)
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "rw/core/base/rwptr/ptrnative.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::VehicleListResourceType::FixDown                         @ 0x8267DF10
//   BrnResource::VehicleListResourceType::FixUp                           @ 0x8267DD60
//   BrnResource::VehicleListResourceType::GetTypeID                       @ 0x82675798
//   BrnResource::VehicleListResourceType::GetSerialisedResourceDescriptor @ 0x8267B540
//
// FixDown/FixUp rebase the entry-array pointer by the delta (the rw::Resource's load
// base); FixUp then destructs the embedded attrib/voice-over keys of each entry.

namespace BrnResource
{
    // VehicleListEntry (incl. its embedded BaseCollisionGenerator keys) lives in the shared
    // SharedClasses/DataLists/VehicleListEntry.h home; VehicleListResource lives in
    // SharedClasses/DataLists/VehicleList.h (both included above). This TU used to carry a
    // file-local re-declaration of VehicleListResource -- exactly the local-re-declaration
    // fork this project has been bitten by before -- so it now includes the one home instead.

    // DWARF VehicleListEntry.cpp:139: nothing on the console.
    void VehicleListEntry::FixDown(void* lpBase)
    {
    }

    // DWARF VehicleListEntry.cpp:38.
    void VehicleListEntryAudioData::FixUp(void* lpBase)
    {
        mExhaustEntityKey.FixUp();
        mEngineEntityKey.FixUp();
        mWonCarVoiceOverKey.FixUp();
        mRivalReleasedVoiceOverKey.FixUp();
    }

    // DWARF VehicleListEntry.cpp:118 (PS3 :124 / :127).
    void VehicleListEntry::FixUp(void* lpBase)
    {
        mAudioData.FixUp(lpBase);
        mAttribCollectionKey.FixUp();
    }

    static const uint32_t KU_VEHICLE_LIST_RESOURCE_TYPE_ID = 65541;

    // sizeof(VehicleListEntry) == 0xF0 (240): GetSerialisedResourceDescriptor multiplies the
    // vehicle count by 240 then adds the 16-byte header (muNumVehicles + mpEntries + 8-byte pad).
    static const u32 KU_VEHICLE_LIST_ENTRY_SIZE = 240;
    static const u32 KU_VEHICLE_LIST_HEADER_SIZE = 16;

    uint32_t VehicleListResourceType::GetTypeID() const
    {
        return KU_VEHICLE_LIST_RESOURCE_TYPE_ID;
    }

    // X360 0x8267B540 (store-for-store). Builds the five-entry serialised descriptor for a
    // VehicleListResource. The total serialised size is the 16-byte header plus 240 bytes per
    // vehicle entry (*lpResource is muNumVehicles, read at offset 0):
    //   entry0    = { size = 16 + 240 * numVehicles, align = 16 }
    //   entry1..4 = { size = 0, align = 1 }
    // The X360 first writes all five alignments (1) and four trailing sizes (0), then a single
    // 64-bit store of {size = 16 + 240*n, align = 16} overwrites entry0 -- so entry0 carries the
    // real size/alignment and the remaining four stay {0,1}. (The Hex-Rays pseudocode's
    // "result[2] = v3+16 ..." is a misread of that final std overwriting only entry0; the asm
    // stores r10 = 0 to entries 1-4's sizes.)
    CgsResource::ResourceDescriptor
    VehicleListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const VehicleListResource* lpListResource = static_cast<const VehicleListResource*>(lpResource);
        const u32 luSize = KU_VEHICLE_LIST_ENTRY_SIZE * lpListResource->muNumVehicles
            + KU_VEHICLE_LIST_HEADER_SIZE;
        return CgsResource::ResourceDescriptor(luSize, 16);
    }

    void VehicleListResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        VehicleListResource* lpListResource = static_cast<VehicleListResource*>(lpResource);

        for (u32 liIndex = 0; liIndex < lpListResource->muNumVehicles; ++liIndex)
        {
            lpListResource->mpEntries[liIndex].FixDown(lrResource.GetMemoryResource());
        }

        lpListResource->mpEntries = rw::RwPtrSubtractBasePtr(lpListResource->mpEntries, lrResource.GetMemoryResource());
    }

    void VehicleListResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        VehicleListResource* lpListResource = static_cast<VehicleListResource*>(lpResource);
        lpListResource->mpEntries = rw::RwPtrAddBasePtr(lpListResource->mpEntries, lrResource.GetMemoryResource());

        for (u32 liIndex = 0; liIndex < lpListResource->muNumVehicles; ++liIndex)
        {
            lpListResource->mpEntries[liIndex].FixUp(lrResource.GetMemoryResource());
        }
    }
}
