#include "GameShared/GameClasses/Graphics/Instances/CgsInstanceListResourceType.h"

#include <cstddef>               // offsetof
#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/Instances/CgsInstance.h"   // the on-disc InstanceList/Instance layout
#include "GameShared/GameClasses/Graphics/CgsModel.h"                // Model::GetNumLods / GetLodDistance
#define CGS_ARTIST_CGSINSTANCELISTRESOURCETYPE_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/Instances/CgsInstanceListResourceType.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsGraphics::InstanceListResourceType::GetTypeID  @ 0x827E6EE8  (EXECUTED in goal trace)
//   CgsGraphics::InstanceListResourceType::FixDown    @ 0x827F94C8
//   CgsGraphics::InstanceListResourceType::PostFixUp  @ 0x827E6EF0
//
// GetTypeID returns the resource registry id 35 (0x23). FixDown delegates to the
// committed CgsGraphics::InstanceList::FixDown member (the relocation rebase).
// PostFixUp walks the instance array and pre-computes each instance's squared
// LOD radius from its model's coarsest LOD.
//
// The instance array is an ON-DISK resource (relocated by FixUp/FixDown), so it has
// the X360 32-bit layout: 80-byte stride, 4-byte pointer slots (CgsInstance.h's Ptr32).

namespace CgsGraphics
{
    static const u32 KU_INSTANCE_STRIDE = 80;   // bytes per Instance (X360 v4 += 80)

    CGS_STATIC_ASSERT((sizeof(Instance) == KU_INSTANCE_STRIDE), "Instance must be 80 bytes (X360 stride)");
    CGS_STATIC_ASSERT((offsetof(Instance, mfMaxDrawDistanceSq) == 12), "mfMaxDrawDistanceSq must be at +12 (v5[3])");

    // GetTypeID @ 0x827E6EE8 (EXECUTED): return 35.
    static const uint32_t KU_INSTANCE_LIST_RESOURCE_TYPE_ID = 35;   // 0x23

    uint32_t InstanceListResourceType::GetTypeID() const
    {
        return KU_INSTANCE_LIST_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x827F09B0 (store-for-store). Builds the
    // five-entry serialised descriptor (rw::BaseResourceDescriptors<5>):
    //   entry0 = { size = 80*muArraySize + 16, align = 16 }
    //   entry1..4 = { size = 0, align = 1 }
    // muArraySize is *(resource + 4) (the InstanceList's total entry count); the block
    // is the 16-byte InstanceList header plus muArraySize * 80-byte Instance records.
    // The asm writes all five alignments (four 1's via stw, entry0's 16 via the 64-bit
    // store) and the four trailing zero sizes, then the single std of {size, 16} sets
    // entry0. (Hex-Rays renders the 8-byte {size,align} entry stride as a spurious
    // 12-byte stride via the HIDWORD/LODWORD qword-half misread; the asm offsets prove
    // a flat 8-byte stride: +0/+4, +8/+12, +16/+20, +24/+28, +32/+36.)
    CgsResource::ResourceDescriptor
    InstanceListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const InstanceList* lpList = static_cast<const InstanceList*>(lpResource);

        const u32 luCount = lpList->muArraySize;
        CgsResource::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0] = rw::BaseResourceDescriptor(KU_INSTANCE_STRIDE * luCount + 16u, 16u);
        return lDescriptor;
    }

    // FixDown @ 0x827F94C8. The X360 is `return CgsGraphics::InstanceList::FixDown(a2, *a3)`
    // — a member call on the InstanceList (a2) with the load-base delta (*a3). The
    // ResourceType::FixDown contract is void, so the member's InstanceList* return is
    // discarded.
    void InstanceListResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<InstanceList*>(lpResource)->FixDown(static_cast<int>(CgsResource::GetLoadBase(lrResource)));
    }

    // PostFixUp @ 0x827E6EF0. lrResource is unused. For each of the muArraySize
    // (a2[1]) instances (stride 80), validate the model and pre-compute the squared
    // LOD radius from the coarsest LOD: mfLodRadiusSquared = radius*radius where
    // radius = mpaLodRadii[numLods - 1].
    //
    // The X360 fires three asserts (lpModel, GetNumLods() > 0, Invalid LOD index).
    // The third is the inlined CgsModel LOD-accessor's own bounds check (its baked
    // path points at CgsModel.h:367, but it is a plain CGS_ASSERT here — no baked
    // line numbers). The X360 `result` is the EndAssert() artifact; void by contract.
    //
    // Locals and calls follow DWARF CgsInstanceListResourceType.cpp:239..:243 (lpInstanceList, luI, lpInstance, lpModel; calls
    // InstanceList::GetInstance, Instance::GetModel, Model::GetLodDistance): the real Model and Instance types, no local view of
    // the model. ARTIST inlines GetInstance (its CgsInstance.h:268 bounds assert, 0x827E6F54) and Model::GetLodDistance
    // (CgsModel.h:367 `luLodIndex < GetNumLods()`, 0x827E6FCC) around the two asserts :245 / :246.
    void InstanceListResourceType::PostFixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        InstanceList* lpInstanceList = static_cast<InstanceList*>(lpResource);

        for (u32 luI = 0; luI < lpInstanceList->muArraySize; ++luI)
        {
            Instance* lpInstance = lpInstanceList->GetInstance(luI);
            Model* lpModel = lpInstance->GetModel();

            CGS_ASSERT_AT(lpModel != 0, "lpModel", CGS_ARTIST_CGSINSTANCELISTRESOURCETYPE_FILE, 245);                          // :245
            CGS_ASSERT_AT(lpModel->GetNumLods() > 0, "lpModel->GetNumLods() > 0", CGS_ARTIST_CGSINSTANCELISTRESOURCETYPE_FILE, 246); // :246

            lpInstance->mfMaxDrawDistanceSq = lpModel->GetLodDistance(lpModel->GetNumLods() - 1);
            lpInstance->mfMaxDrawDistanceSq *= lpInstance->mfMaxDrawDistanceSq;
        }
    }

    // FixUp @ CgsInstanceListResourceType.cpp:203 (the X360 override; no ARTIST export
    // address in the name index, but the member it forwards to IS exported).
    // The X360 body is the mirror of FixDown: `CgsGraphics::InstanceList::FixUp(a2, *a3)`
    // -- rebase the instance-buffer slot by the load base and tripwire the data version.
    // Without it the streamed list keeps its file-relative buffer offset and PostFixUp
    // walks from address 0x10.
    void InstanceListResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<InstanceList*>(lpResource)->FixUp(static_cast<int>(CgsResource::GetLoadBase(lrResource)));
    }
}

