#include "GameShared/GameClasses/System/Resource/CgsResourceIdListResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceIdList.h"    // CgsResource::ResourceIdList
#include "types.hpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::IdListResourceType::FixDown @ 0x828F75D8
//   CgsResource::IdListResourceType::FixUp   @ 0x828F75F8
//
// The serialised resource is a CgsResource::ResourceIdList header whose leading
// member (mpaIds) is a file-relative pointer. FixDown/FixUp rebase that one pointer
// by the load base, which the X360 reads from the first word of the rw::Resource
// argument (rw::Resource::GetBaseResource(0), DWARF resource.h:340). The pointer is only
// adjusted when non-zero (a null id-array stays null).
//
// DWARF (CgsResourceIdListResourceType.cpp:198 / :220) gives each body one local,
// `ResourceIdList* lpIdList` (:200 / :222), and its call lists name
// rw::RwPtrSubtractBasePtr<CgsResource::ID> / rw::RwPtrAddBasePtr<CgsResource::ID>
// (CgsSystemUnity.cpp:2351 / :2944, rw/core/base/rwptr/ptrnative.h).

namespace CgsResource
{
    // ⭐ BODIED 2026-08-10 (world-collision wave). This class was a PARTIAL HOLLOW SHELL:
    // its header declared four virtuals and this TU defined only FixDown/FixUp, so the
    // type could never be instantiated, was therefore never registered, and the loader
    // logged "[bundle] UNREGISTERED resource type id 37 in 'worldcol.bin'" and SKIPPED
    // FixUp for all 396 zone-collision id lists. mpaIds then stayed the on-disk value
    // 0x10 and the first GetId() dereferenced address 0x10 -- a measured AV, resolved
    // through Burnout_PC.map to DoAcquireResourceListRequest+0x1A0.
    //
    // Neither body survives as an X360 export (the name index over all 30,084 JSONs has
    // exactly FixDown @0x828F75D8 and FixUp @0x828F75F8 for this class): both are the
    // tiny constant-returning kind the ARTIST link ICF-folds. The DWARF still lists them
    // (CgsResourceIdListResourceType.cpp:47 / :66), so they exist and are private virtuals.

    // The type id. ATTESTED BY THE DATA, not chosen: every one of the 396 "TRK_CLIL<n>"
    // resources in the shipped WORLDCOL.BIN carries resource-type id 37, and those are
    // exactly the id lists WorldEntityModule::PrepareZoneCollision acquires. The world
    // support transcoder names the same pairing in its own header ("IdList (type 0x25 /
    // 37)"). @ CgsResourceIdListResourceType.cpp:47 (ICF-folded in ARTIST).
    static const uint32_t KU_ID_LIST_RESOURCE_TYPE_ID = 37;   // 0x25

    uint32_t IdListResourceType::GetTypeID() const
    {
        return KU_ID_LIST_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x828EE8D0 (vtable slot 0x820F9F04; DWARF .cpp:66, locals luSize :68 and
    // lResourceDescriptor :70): the 16-byte header and the ids. CalculateSizeOfResource is expanded in it.
    uint32_t IdListResourceType::CalculateSizeOfResource(const void* lpResource) const
    {
        return rw::BaseResourceDescriptor::SizeAlign(sizeof(ResourceIdList), 16) +
               static_cast<const ResourceIdList*>(lpResource)->GetNumIds() * sizeof(ID);
    }

    ResourceDescriptor IdListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        u32 luSize = CalculateSizeOfResource(lpResource);

        ResourceDescriptor lResourceDescriptor(luSize, 16);
        return lResourceDescriptor;
    }

    // FixDown: file-relative-ise the id-array pointer (subtract the load base), only if
    // non-zero. @ 0x828F75D8
    void IdListResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        ResourceIdList* lpIdList = static_cast<ResourceIdList*>(lpResource);
        lpIdList->FixDown(lBaseResource.GetBaseResource(0));
    }

    // FixUp: rebase the id-array pointer to the loaded address (add the load base), only
    // if non-zero. @ 0x828F75F8
    void IdListResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        ResourceIdList* lpIdList = static_cast<ResourceIdList*>(lpResource);
        lpIdList->FixUp(lBaseResource.GetBaseResource(0));
    }
}
