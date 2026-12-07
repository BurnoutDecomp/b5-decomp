#include "SharedClasses/AI/AISectionsResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"            // CGS_ASSERT + Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (GetMiddle miss message)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnAI::AISectionsResourceType::FixDown                       @ 0x8267F4A0
//   BrnAI::AISectionsResourceType::FixUp                         @ 0x8267DB28
//   BrnAI::AISectionsResourceType::GetSerialisedResourceDescriptor @ 0x8267AE88
//   BrnAI::AISectionsResourceType::GetTypeID                     @ 0x82674D50
//
// FixUp/FixDown forward to BrnAI::AISectionsData (own TU), passing the delta (the
// rw::Resource's load base). GetSerialisedResourceDescriptor returns a five-entry
// descriptor: entry 0 = {16, count}, entries 1..4 = {count, 1}, count == AISectionsData::GetSizeInBytes() (member +60).

namespace BrnAI
{
    static const uint32_t KU_AI_SECTIONS_RESOURCE_TYPE_ID = 65537;

    uint32_t AISectionsResourceType::GetTypeID() const
    {
        return KU_AI_SECTIONS_RESOURCE_TYPE_ID;
    }

    // @0x8267F4A0 / @0x8267DB28. Both thunks hand AISectionsData the resource's segment-0
    // base -- FixDown dereferences the rw::Resource in the thunk itself, FixUp forwards the
    // reference and lets the body do the `lwz r29, 0(r4)`. Same value either way.
    //
    // ⚠️ WIDENED: these used to narrow the base through `static_cast<int>(GetLoadBase(...))`,
    // which truncates a 64-bit host allocation to its low 32 bits (bug class (a)) -- and the
    // lane data now carries 64-bit slots. GetLoadBase64 is the full-width read.
    void AISectionsResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<AISectionsData*>(lpResource)->FixDown(
            reinterpret_cast<const void*>(CgsResource::GetLoadBase64(lrResource)));
    }

    void AISectionsResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<AISectionsData*>(lpResource)->FixUp(
            reinterpret_cast<const void*>(CgsResource::GetLoadBase64(lrResource)));
    }

    // @0x8267AE88. Byte-for-byte the same shape as
    // TrafficDataResourceType::GetSerialisedResourceDescriptor @0x82760660: ONE block whose
    // size is the payload's own muSizeInBytes word (read at the console's +0x3C) with a
    // 16-byte alignment, and four unused {0, 1} blocks.
    //
    // ⚠️ FIXED: the previous transcription had size and alignment SWAPPED on entry 0 (it
    // asked for a 16-BYTE block aligned to muSizeInBytes) and filled entries 1..4 with
    // {muSizeInBytes, 1} instead of {0, 1} -- which would have made the pool allocate a
    // 16-byte block for a 3 MB resource and then four more copies of it.
    CgsResource::ResourceDescriptor AISectionsResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const u32 luSizeInBytes = static_cast<const AISectionsData*>(lpResource)->GetSizeInBytes();

        CgsResource::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0] = rw::BaseResourceDescriptor(luSizeInBytes, 0x10u);
        return lDescriptor;
    }

    // GetAISection (X360 0x8230F6D0) is header-inline: its body is in AISectionsResourceType.h.

    // GetMiddle (X360 0x82764370) is header-inline as well: its body is in AISectionsResourceType.h.
}
