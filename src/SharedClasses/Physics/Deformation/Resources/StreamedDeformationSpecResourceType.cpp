#include "SharedClasses/Physics/Deformation/Resources/StreamedDeformationSpecResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"  // StreamedDeformationSpec
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::StreamedDeformationSpecResourceType::GetSerialisedResourceDescriptor @ 0x8267B020
//   BrnResource::StreamedDeformationSpecResourceType::Serialise @ 0x82677680
//   BrnResource::StreamedDeformationSpecResourceType::FixUp     @ 0x826776F0
//   BrnResource::StreamedDeformationSpecResourceType::GetTypeID @ 0x82675608
//
// FixUp forwards to the spec's own relocation (base = the rw::Resource's load base).
// Serialise un-relocates the source, copies the computed resource span to the
// destination buffer, then re-relocates both. The spec's own FixDown/FixUp take the
// object's base address.

namespace BrnResource
{
    using BrnPhysics::Deformation::StreamedDeformationSpec;

    static const uint32_t KU_STREAMED_DEFORMATION_SPEC_RESOURCE_TYPE_ID = 65564;

    // DWARF StreamedDeformationSpecResourceType.cpp:140-147: the byte span from the spec to the end of the last
    // (mLightTags) locator array.
    uint32_t StreamedDeformationSpecResourceType::CalculateSizeOfResource(const void* lpResource) const
    {
        const StreamedDeformationSpec* lpStreamedDeformationSpec = static_cast<const StreamedDeformationSpec*>(lpResource);

        void* lpEndOfLightsArray = lpStreamedDeformationSpec->GetLightLocators().GetEndOfArray();

        uint32_t luSize = static_cast<uint32_t>(static_cast<u8*>(lpEndOfLightsArray) -
                                                reinterpret_cast<const u8*>(lpStreamedDeformationSpec));
        return luSize;
    }

    uint32_t StreamedDeformationSpecResourceType::GetTypeID() const
    {
        return KU_STREAMED_DEFORMATION_SPEC_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267B020: DWARF's locals luSize (:70) and lResourceDescriptor (:72, the
    // returned slot): entry 0 is { the byte span from the spec to the end of the last (mLightTags) locator array, 16 },
    // the others the seeded identity { 0, 1 }.
    CgsResource::ResourceDescriptor
    StreamedDeformationSpecResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        u32 luSize = CalculateSizeOfResource(lpResource);

        CgsResource::ResourceDescriptor lResourceDescriptor(luSize, 16);
        return lResourceDescriptor;
    }

    // FixDown @ 0x82677700 (vtable slot 0x820A1AB8; DWARF .cpp:122).
    void StreamedDeformationSpecResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        StreamedDeformationSpec* lpStreamedDeformationSpec = static_cast<StreamedDeformationSpec*>(lpResource);
        lpStreamedDeformationSpec->FixDown(lrResource.m_baseResources[0]);
    }

    void StreamedDeformationSpecResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        void* lpBaseAddress = lrResource.m_baseResources[0];
        static_cast<StreamedDeformationSpec*>(lpResource)->FixUp(lpBaseAddress);
    }

    // DWARF StreamedDeformationSpecResourceType.cpp:41-46: the trailing ResourceDescriptor argument is declared and
    // never read (ARTIST 0x82677680 keeps the Resource reference in r30 and reads its lane 0 afresh for the copy
    // target, the destination's FixUp base and the result).
    void* StreamedDeformationSpecResourceType::Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                                         const rw::ResourceDescriptor& /*lSerialisedResourceDescriptor*/) const
    {
        StreamedDeformationSpec* lpStreamedDeformationSpecIn = const_cast<StreamedDeformationSpec*>(
            static_cast<const StreamedDeformationSpec*>(lpResource));
        StreamedDeformationSpec* lpStreamedDeformationSpecOut =
            static_cast<StreamedDeformationSpec*>(lSerialisedResource.GetMemoryResource());
        uint32_t luSize = CalculateSizeOfResource(lpResource);

        lpStreamedDeformationSpecIn->FixDown(lpStreamedDeformationSpecIn);
        std::memcpy(lpStreamedDeformationSpecOut, lpStreamedDeformationSpecIn, luSize);

        lpStreamedDeformationSpecOut->FixUp(lSerialisedResource.GetMemoryResource());
        lpStreamedDeformationSpecIn->FixUp(lpStreamedDeformationSpecIn);

        return lSerialisedResource.GetMemoryResource();
    }
}
