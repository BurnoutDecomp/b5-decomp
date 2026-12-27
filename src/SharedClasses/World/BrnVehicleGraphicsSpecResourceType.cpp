#include "SharedClasses/World/BrnVehicleGraphicsSpecResourceType.h"
#include "SharedClasses/World/BrnVehicleGraphicsSpec.h"   // BrnVehicle::GraphicsSpec (the real, DWARF-named home)

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "rw/core/base/rwptr/ptrnative.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_VEHICLE_GRAPHICS_SPEC_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/World/BrnVehicleGraphicsSpecResourceType.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnVehicle::GraphicsSpecResourceType::GetTypeID @ 0x82676480
//   BrnVehicle::GraphicsSpecResourceType::FixDown   @ 0x8267E338
//   BrnVehicle::GraphicsSpecResourceType::FixUp     @ 0x8267E3E8
//
// FixUp/FixDown rebase the vehicle graphics-spec's pointer fields and its
// miCount-entry pointer array by the rw::Resource's load base (the relocation
// delta). FixUp validates the on-disk version first.

namespace BrnVehicle
{
    // The GraphicsSpec layout is no longer TU-local: it is the DWARF-named home
    // SharedClasses/World/BrnVehicleGraphicsSpec.h, whose member NAMES this file's
    // rebase arithmetic independently confirms three ways --
    //   +12 muShatteredGlassPartsCount : NOT rebased, and the descriptor charges
    //       12 bytes per entry == sizeof(ShatteredGlassPart)
    //   +20 mpPartLocators             : muPartsCount << 6 == 64 B per part (Matrix44Affine)
    //   +24 mpPartVolumeIDs / +28 mpNumRigidBodiesForPart : 1 byte per part each
    //   +28 mpNumRigidBodiesForPart    : each entry drives (count << 6) bytes of
    //       rigid-body -> skin matrices, which is what +32 points at
    //   +32 mppRigidBodyToSkinMatrixTransforms : 4 bytes per entry, and it is the
    //       one table FixUp rebases ELEMENT-WISE
    // (and the whole layout is runtime-probe-verified -- see that header's banner).

    // (KU_VEHICLE_GRAPHICS_SPEC_VERSION -- the X360 `*a2 != 3` gate -- now lives with the
    //  type in BrnVehicleGraphicsSpec.h, where the runtime probe confirmed the shipped
    //  VEH_PUSMC01_GR.bin really does carry 3.)

    // Resource registry type id for the vehicle graphics-spec resource (0x10006).
    // Recovered verbatim from GetTypeID @ 0x82676480.
    static const uint32_t KU_VEHICLE_GRAPHICS_SPEC_RESOURCE_TYPE_ID = 65542;

    uint32_t GraphicsSpecResourceType::GetTypeID() const
    {
        return KU_VEHICLE_GRAPHICS_SPEC_RESOURCE_TYPE_ID;
    }

    // Round a running size up to a 16-byte boundary after adding the next sub-block's
    // requirement: the X360 emits `addi N,0xF ; clrrwi N,4` for each step
    // (== (size + 15) & ~0xF).
    static u32 AlignUp16(u32 luSize)
    {
        return (luSize + 0xFu) & ~0xFu;
    }

    // GetSerialisedResourceDescriptor @ 0x8267D380 (store-for-store). The vehicle
    // graphics-spec serialises into one 16-byte-aligned block whose size accumulates
    // several sub-allocations, each rounded up to 16 bytes. The X360 reads:
    //   v3 = miCount (a3[1], +4) ; muField3 (a3[3], +12) ; mpField7 (a3[7], +0x1C, a byte array).
    // Running size (each `& ~0xF` is a 16-byte align-up of the accumulated total):
    //   s  = (4*miCount + 0x3F) & ~0xF             ; pointer table + slack
    //   s  = (s + 12*muField3 + 0xF) & ~0xF
    //   s  = (s + (miCount << 6) + 0xF) & ~0xF
    //   s  = (s + miCount + 0xF) & ~0xF
    //   s  = (s + miCount + 0xF) & ~0xF
    //   s  = (s + 4*miCount + 0xF) & ~0xF
    //   for (i = 0; i < miCount; ++i)            // skipped entirely when miCount == 0
    //       if (mpField7 && mpField7[i]) s += mpField7[i] << 6;
    //   size = (s + 0xF) & ~0xF
    // entry0 = {size, align = 0x10}; entries 1..4 = {0,1}.
    CgsResource::ResourceDescriptor
    GraphicsSpecResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const GraphicsSpec* lpData = static_cast<const GraphicsSpec*>(lpResource);
        u32 luSize = AlignUp16(AlignUp16(sizeof(GraphicsSpec)) + sizeof(u32) * lpData->muPartsCount);
        luSize = AlignUp16(luSize + sizeof(ShatteredGlassPart) * lpData->muShatteredGlassPartsCount);
        luSize = AlignUp16(luSize + sizeof(rw::math::vpu::Matrix44Affine) * lpData->muPartsCount);
        luSize = AlignUp16(luSize + sizeof(u8) * lpData->muPartsCount);
        luSize = AlignUp16(luSize + sizeof(u8) * lpData->muPartsCount);
        luSize = AlignUp16(luSize + sizeof(u32) * lpData->muPartsCount);

        for (u32 lBodypartIndex = 0; lBodypartIndex < lpData->muPartsCount; ++lBodypartIndex)
        {
            if (lpData->mpNumRigidBodiesForPart != 0 && lpData->GetNumRigidBodiesForPart()[lBodypartIndex] != 0)
            {
                luSize += sizeof(rw::math::vpu::Matrix44Affine)
                    * lpData->GetNumRigidBodiesForPart()[lBodypartIndex];
            }
        }

        luSize = AlignUp16(luSize);
        return CgsResource::ResourceDescriptor(luSize, 16);
    }

    // FixUp @ 0x8267E3E8. Validate version, then add the load-base delta to each
    // load-relative pointer field and to every entry of the +32 array.
    // The X360 `result` is the EndAssert() artifact (return value of the assert
    // path); the function is void by contract.
    void GraphicsSpecResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        GraphicsSpec* lpData = static_cast<GraphicsSpec*>(lpResource);
        uint32_t luPartIdx;
        uint32_t luShatteredGlassPartIdx;
        uint32_t luRigidBodyIdx;

        CGS_ASSERT_STREAM_AT(lpData->muVersion == KU_VEHICLE_GRAPHICS_SPEC_VERSION,
            "Incorrect version for Vehicle Graphics Spec; get latest code/tools and rebuild data \n",
            CGS_VEHICLE_GRAPHICS_SPEC_ARTIST_FILE, 374);

        // ARTIST 0x8267E480-0x8267E4D8 and 0x8267E510-0x8267E51C read the base for each field.
        lpData->mppPartModels = rw::RwPtrAddBasePtr(lpData->mppPartModels, lBaseResource.GetMemoryResource());
        lpData->mpShatteredGlassParts = rw::RwPtrAddBasePtr(lpData->mpShatteredGlassParts, lBaseResource.GetMemoryResource());
        lpData->mpPartLocators = rw::RwPtrAddBasePtr(lpData->mpPartLocators, lBaseResource.GetMemoryResource());
        lpData->mpNumRigidBodiesForPart = rw::RwPtrAddBasePtr(lpData->mpNumRigidBodiesForPart, lBaseResource.GetMemoryResource());
        lpData->mppRigidBodyToSkinMatrixTransforms = rw::RwPtrAddBasePtr(lpData->mppRigidBodyToSkinMatrixTransforms, lBaseResource.GetMemoryResource());

        // ARTIST 0x8267E4E4 and 0x8267E4EC reload the table and base per part.
        for (luPartIdx = 0; luPartIdx < lpData->muPartsCount; ++luPartIdx)
        {
            lpData->mppRigidBodyToSkinMatrixTransforms[luPartIdx] = rw::RwPtrAddBasePtr(
                lpData->mppRigidBodyToSkinMatrixTransforms[luPartIdx], lBaseResource.GetMemoryResource());

            // The matrix and glass-part swaps below are empty on the console (PS3 :408-:410 and :417 still count them).
            if (lpData->mpNumRigidBodiesForPart && lpData->mpNumRigidBodiesForPart[luPartIdx])
            {
                for (luRigidBodyIdx = 0; luRigidBodyIdx < lpData->mpNumRigidBodiesForPart[luPartIdx]; ++luRigidBodyIdx)
                {
                }
            }
        }

        for (luShatteredGlassPartIdx = 0; luShatteredGlassPartIdx < lpData->muShatteredGlassPartsCount; ++luShatteredGlassPartIdx)
        {
        }

        lpData->mpPartVolumeIDs = rw::RwPtrAddBasePtr(lpData->mpPartVolumeIDs, lBaseResource.GetMemoryResource());
    }

    // FixDown @ 0x8267E338. The inverse of FixUp: subtract the load-base delta
    // from the array entries (guarded as in the asm) then from each pointer field.
    // void by contract.
    void GraphicsSpecResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        GraphicsSpec* lpData = static_cast<GraphicsSpec*>(lpResource);
        lpData->mpPartVolumeIDs = rw::RwPtrSubtractBasePtr(lpData->mpPartVolumeIDs, lBaseResource.GetMemoryResource());

        // ARTIST 0x8267E35C-0x8267E38C checks the rigid-body count pointer,
        // reloads the transform table and reads the load base per part.
        for (u32 luPartIdx = 0; luPartIdx < lpData->muPartsCount; ++luPartIdx)
        {
            if (lpData->mpNumRigidBodiesForPart)
                lpData->mppRigidBodyToSkinMatrixTransforms[luPartIdx] = rw::RwPtrSubtractBasePtr(
                    lpData->mppRigidBodyToSkinMatrixTransforms[luPartIdx], lBaseResource.GetMemoryResource());
        }

        // ARTIST 0x8267E390-0x8267E3DC reads the resource base for each field.
        lpData->mppRigidBodyToSkinMatrixTransforms = rw::RwPtrSubtractBasePtr(lpData->mppRigidBodyToSkinMatrixTransforms, lBaseResource.GetMemoryResource());
        lpData->mpNumRigidBodiesForPart = rw::RwPtrSubtractBasePtr(lpData->mpNumRigidBodiesForPart, lBaseResource.GetMemoryResource());
        lpData->mpPartLocators = rw::RwPtrSubtractBasePtr(lpData->mpPartLocators, lBaseResource.GetMemoryResource());
        lpData->mppPartModels = rw::RwPtrSubtractBasePtr(lpData->mppPartModels, lBaseResource.GetMemoryResource());
        lpData->mpShatteredGlassParts = rw::RwPtrSubtractBasePtr(lpData->mpShatteredGlassParts, lBaseResource.GetMemoryResource());
    }
}
