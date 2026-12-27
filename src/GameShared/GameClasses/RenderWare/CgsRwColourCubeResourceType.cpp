#include "GameShared/GameClasses/RenderWare/CgsRwColourCubeResourceType.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxcolourcube.h"  // rw::graphics::postfx::ColourCube
#include "rw/rwcore_structs.h"   // rw::BaseResourceDescriptors<5>
#include "types.hpp"

// CgsResource::RwColourCubeResourceType -- the post-fx colour-cube resource-type handler.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::RwColourCubeResourceType::GetSerialisedResourceDescriptor @ 0x828A8678
//
// Faithful to the X360 body: the handler reads the cube edge length (the first u32 of the
// serialised colour-cube resource), copies it into a local ColourCube::Parameters block, then
// forwards to rw::graphics::postfx::ColourCube::GetResourceDescriptor, which writes the five-entry
// descriptor (slot0 = {3*N^3 + 16, align 16}, the packed RGB volume + 16-byte header). The result
// descriptor is returned by value (X360 sret). See rwgpfxcolourcube.cpp for the sizing maths.

namespace CgsResource
{
    // The registry id -- see the header for the three independent attestations (bundle entry word,
    // debug string table, boot log). BrnResource::GameDataModule::RegisterResourceTypes @0x82667EA8
    // registers this handler between ModelResourceType and WorldPainter2DResourceType
    // ("RwColourCubeResourceType", vtable 0x820A1460). RegisterAllResourceTypes now mirrors that
    // slot.
    static const uint32_t KU_COLOUR_CUBE_RESOURCE_TYPE_ID = 43u;   // 0x2B

    uint32_t RwColourCubeResourceType::GetTypeID() const
    {
        return KU_COLOUR_CUBE_RESOURCE_TYPE_ID;
    }

    ResourceDescriptor RwColourCubeResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // X360 0x828A8678: v5[0] = *a3 (the edge length); ColourCube::GetResourceDescriptor(out, v5).
        // The member is `size` because that is what the DWARF calls it (rwgpfxcolourcube.h:18).
        rw::graphics::postfx::ColourCube::Parameters lParameters;
        lParameters.size = *reinterpret_cast<const u32*>(lpResource);

        return rw::graphics::postfx::ColourCube::GetResourceDescriptor(lParameters);
    }

    // DecFIGS CgsRwColourCubeResourceType.h declares the overrides at cpp lines
    // 137..221. ARTIST folds each of these short methods with other resource types.
    bool RwColourCubeResourceType::DeSerialise(void*) const
    {
        return true; // 0x820A1468 -> 0x82C296C8
    }

    // ARTIST 0x820A146C -> 0x8267DF70. The offset is relative to the cube
    // itself (r4), independent of the enclosing allocation (r5).
    void RwColourCubeResourceType::FixDown(void* lpResource, const rw::Resource& /*lBaseResource*/) const
    {
        rw::graphics::postfx::ColourCube* lpColourCube = static_cast<rw::graphics::postfx::ColourCube*>(lpResource);
        lpColourCube->m_pixels = FixDownPointer(lpColourCube->m_pixels, lpColourCube);
    }

    // ARTIST 0x820A1470 -> 0x8267DF60. BeginTintBlend reads the fixed-up
    // pointer at +4 directly (0x823F83F8).
    void RwColourCubeResourceType::FixUp(void* lpResource, const rw::Resource& /*lBaseResource*/) const
    {
        rw::graphics::postfx::ColourCube* lpColourCube = static_cast<rw::graphics::postfx::ColourCube*>(lpResource);
        lpColourCube->m_pixels = FixUpPointer(lpColourCube->m_pixels, lpColourCube);
    }

    uint32_t RwColourCubeResourceType::GetImportCount(const void*) const
    {
        return 0; // 0x820A147C -> 0x827E2F38
    }

    void RwColourCubeResourceType::GetImportPointer(const void*, uint32_t, uint32_t*, const void**) const
    {
        // ARTIST 0x820A1480 -> 0x8284CB38 is a bare return. The cube has no imports.
    }
}
