#include "GameShared/GameClasses/Gui/Model/Resources/CgsAptDataHeaderType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"     // CgsGui::AptDataHeader (named layout + relocation)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiGeometryObjects.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::AptDataHeaderType::FixDown          @ 0x8285D980
//   CgsResource::AptDataHeaderType::FixUp            @ 0x828559D8
//   CgsResource::AptDataHeaderType::GetImportCount   @ 0x8284BB18
//   CgsResource::AptDataHeaderType::GetImportPointer @ 0x8284BB80
//   CgsResource::AptDataHeaderType::GetTypeID        @ 0x8284BB10
//
// FixUp/FixDown (un)relocate the resource's CgsGui::AptDataHeader -- the X360 inlined the
// header's own FixUp/FixDown here, so these forward to the named struct method.
// GetImportCount / GetImportPointer walk the movie -> character -> import table hierarchy
// (raw-offset walk over the serialised blob). Widths/offsets/strides are pinned by the XB1
// x64 twins sub_1400CD140 / sub_1400CD1A0 -- the vtable siblings of the return-30 GetTypeID
// stub sub_1400CD0D0 and the five-widened-field FixUp/FixDown pair sub_1400CD0E0 /
// sub_1400CD110 (ARTIST 0x8284BB18 / 0x8284BB80 are the behavioural twins).

namespace CgsResource
{
    static const uint32_t KU_APT_DATA_HEADER_RESOURCE_TYPE_ID = 30;

    uint32_t AptDataHeaderType::GetTypeID() const
    {
        return KU_APT_DATA_HEADER_RESOURCE_TYPE_ID;
    }

    // DWARF CgsAptDataHeaderType.cpp:143 luBaseValue, :145 lpAptDataHeader. AptDataHeader::FixDown (DWARF
    // CgsAptDataHeader.cpp:33) is inlined: ARTIST 0x8285D980 calls only GuiGeometryObject::FixDown (0x8285B828).
    void AptDataHeaderType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        uint32_t luBaseValue = CgsResource::GetLoadBase(lBaseResource);
        CgsGui::AptDataHeader* lpAptDataHeader = static_cast<CgsGui::AptDataHeader*>(lpResource);
        lpAptDataHeader->FixDown(luBaseValue, true);
    }

    // DWARF :120 luBaseValue, :122 lpAptDataHeader. AptDataHeader::FixUp (DWARF CgsAptDataHeader.cpp:66) is inlined:
    // ARTIST 0x828559D8 relocates the four pointers and tail-calls GuiGeometryObject::FixUp (0x82852FC8).
    void AptDataHeaderType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        uint32_t luBaseValue = CgsResource::GetLoadBase(lBaseResource);
        CgsGui::AptDataHeader* lpAptDataHeader = static_cast<CgsGui::AptDataHeader*>(lpResource);
        lpAptDataHeader->FixUp(luBaseValue);
    }


    // ARTIST 0x8284BB18: count only meshes with a texture mode.
    uint32_t AptDataHeaderType::GetImportCount(const void* lpResource) const
    {
        const CgsGui::AptDataHeader* lpHeader = static_cast<const CgsGui::AptDataHeader*>(lpResource);
        const GuiGeometryObject* lpGeometry = lpHeader->mpGeomStruct;
        uint32_t luCount = 0;
        for (u32 luFile = 0; luFile < lpGeometry->muNumberOfFiles; ++luFile)
        {
            const GuiGeometryFile* lpFile = lpGeometry->mppGeometryFiles[luFile];
            for (u32 luMesh = 0; luMesh < lpFile->muNumberOfMeshes; ++luMesh)
                if (lpFile->mppGeometryMeshes[luMesh]->mMeshHeader.miTextureMode != 0)
                    ++luCount;
        }
        return luCount;
    }

    // ARTIST 0x8284BB80: enumerate the same subset in file/mesh order.
    void AptDataHeaderType::GetImportPointer(const void* lpResource, uint32_t luImportIndex,
                                              uint32_t* lpuOutOffset, const void** lppOutResource) const
    {
        // DWARF CgsAptDataHeaderType.cpp:205 lpAptDataHeader, :210 luIndexIter, :211 luFileIter, :213 lpFile, :214
        // luMeshIter: no mesh local, the mesh is indexed again at each use (ARTIST 0x8284BC08..0x8284BC24 reloads the
        // mesh array, stores the texture pointer first and then the offset).
        *lppOutResource = 0;
        *lpuOutOffset = 0;
        const CgsGui::AptDataHeader* lpAptDataHeader = static_cast<const CgsGui::AptDataHeader*>(lpResource);
        uint32_t luIndexIter = 0;
        for (uint32_t luFileIter = 0; luFileIter < lpAptDataHeader->mpGeomStruct->muNumberOfFiles; ++luFileIter)
        {
            GuiGeometryFile* lpFile = lpAptDataHeader->mpGeomStruct->mppGeometryFiles[luFileIter];
            for (uint32_t luMeshIter = 0; luMeshIter < lpFile->muNumberOfMeshes; ++luMeshIter)
            {
                if (lpFile->mppGeometryMeshes[luMeshIter]->mMeshHeader.miTextureMode != 0)
                {
                    if (luIndexIter == luImportIndex)
                    {
                        *lppOutResource = lpFile->mppGeometryMeshes[luMeshIter]->mMeshHeader.mpTexture;
                        *lpuOutOffset = static_cast<uint32_t>(
                            reinterpret_cast<const char*>(&lpFile->mppGeometryMeshes[luMeshIter]->mMeshHeader.mpTexture)
                            - reinterpret_cast<const char*>(lpResource));
                        return;
                    }
                    ++luIndexIter;
                }
            }
        }
    }

}
