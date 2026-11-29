#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "GameShared/GameClasses/RenderWare/cross/CgsClusteredMeshResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource, rw::ResourceDescriptor, rw::IResourceAllocator

#include <xtl.h>

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x828A8278
//   (CgsResource::ClusteredMeshResourceType::ReBase)
//
// A pure delegate: the ReBase virtual override forwards to the shared base helper
// CgsResource::Type::ReBaseTechniqueFixDownAndCopy (an inline that fix-downs the
// source, copies the resource bytes, then fix-ups source and dest — per the
// reconstructed CgsResourceType.h shape). The Hex-Rays pseudocode elides the
// forwarded arguments (they pass through in registers); they are restored here
// from the header's declared signature. The class is declared in the shared
// CgsClusteredMeshResourceType.h (its other virtuals live in that TU).

namespace CgsResource
{
    void ClusteredMeshResourceType::ReBase(
        void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest,
        ResourceDescriptor& lrSize, s32 liMemType) const
    {
        ReBaseTechniqueFixDownAndCopy(lpResource, lrSource, lrDest, lrSize, liMemType);
    }

    // ------------------------------------------------------------------------
    // CgsResource::Type TU (X360 ARTIST).
    // ------------------------------------------------------------------------

    // ARTIST 0x828A81E8 reads the source main-memory pointer again after
    // FixDown and the XDK copy, before fixing up the source.
    void Type::ReBaseTechniqueFixDownAndCopy(
        void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest,
        ResourceDescriptor& lrSize, s32 liMemType) const
    {
        FixDown(lrSource.GetMemoryResource(), lrSource);
        XMemCpy(lrDest.GetBaseResource(liMemType),
                lrSource.GetBaseResource(liMemType),
                lrSize.m_baseResourceDescriptors[liMemType].m_size);
        FixUp(lrSource.GetMemoryResource(), lrSource);
        FixUp(lpResource, lrDest);
    }

    // Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x828EDFC0.
    //
    // Declared (but never defined) in CgsResourceType.h as the protected offset-rebase
    // helper. Computes the pointer delta between the destination and source base-resource
    // pointers for one memory type, stores that single delta into slot [liMemType] of an
    // otherwise-zeroed scratch buffer, and forwards it through the FixUp vtable slot
    // (index 4, byte offset +16) as a synthetic "resource" -- FixUp only reads the slot for
    // the memory type it's being asked to fix up, so the other (still-zero) slots are inert.
    // lrSize (a5) is not referenced by the X360 body.
    void Type::ReBaseTechniqueFixupWithOffset(
        void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest,
        ResourceDescriptor& lrSize, s32 liMemType) const
    {
        // The default ReBase virtual is this technique in ARTIST. Qualify the
        // call to avoid redispatching to an override that selected this helper.
        Type::ReBase(lpResource, lrSource, lrDest, lrSize, liMemType);
    }

    // ARTIST 0x82666180 requests main memory with four-byte alignment.
    void* Type::operator new(size_t luSize, rw::IResourceAllocator* lpAllocator)
    {
        return lpAllocator->AllocateMemoryResource(luSize, 4, 0);
    }
}
