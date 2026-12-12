#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiGeometryObjects.h"

namespace CgsResource
{
    // Native file relocation adds/subtracts a byte delta to each serialized
    // pointer, including zero. ARTIST828500E0/82858308 supplies the order.
    template<class T> static T* Relocate(T* lpPointer, u32 luDelta)
    {
        return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lpPointer) + luDelta);
    }
    // DWARF CgsGuiGeometryObjects.cpp:176 (luVertexIter). ARTIST inlines it into File::FixUp (0x82850120..0x8285015C):
    // the vertex-pointer table moves first, then each vertex pointer through the moved table.
    void GuiGeometryMesh::FixUp(u32 luBaseAddress)
    {
        mppVerticies = Relocate(mppVerticies, luBaseAddress);
        for (u32 luVertexIter = 0; luVertexIter < muNumberOfVerticies; ++luVertexIter)
            mppVerticies[luVertexIter] = Relocate(mppVerticies[luVertexIter], luBaseAddress);
    }
    // DWARF CgsGuiGeometryObjects.cpp:80 (luVertexIter): the vertices through the table, then the table itself.
    // lbEndianSwap belongs to DWARF's GuiGeometryMeshHeader::FixDown (cpp:131), which has no work on the big-endian target.
    void GuiGeometryMesh::FixDown(u32 luBaseAddress, bool lbEndianSwap)
    {
        (void)lbEndianSwap;
        for (u32 luVertexIter = 0; luVertexIter < muNumberOfVerticies; ++luVertexIter)
            mppVerticies[luVertexIter] = Relocate(mppVerticies[luVertexIter], 0u - luBaseAddress);
        mppVerticies = Relocate(mppVerticies, 0u - luBaseAddress);
    }
    // DWARF CgsGuiGeometryObjects.cpp:161 (luMeshIter).
    void GuiGeometryFile::FixUp(u32 luBaseAddress)
    {
        mppGeometryMeshes = Relocate(mppGeometryMeshes, luBaseAddress);
        for (u32 luMeshIter = 0; luMeshIter < muNumberOfMeshes; ++luMeshIter)
        {
            mppGeometryMeshes[luMeshIter] = Relocate(mppGeometryMeshes[luMeshIter], luBaseAddress);
            mppGeometryMeshes[luMeshIter]->FixUp(luBaseAddress);
        }
    }
    // DWARF CgsGuiGeometryObjects.cpp:57 (luMeshIter); ARTIST 0x82858308 forwards the endian flag (r5) to the mesh.
    void GuiGeometryFile::FixDown(u32 luBaseAddress, bool lbEndianSwap)
    {
        for (u32 luMeshIter = 0; luMeshIter < muNumberOfMeshes; ++luMeshIter)
        {
            mppGeometryMeshes[luMeshIter]->FixDown(luBaseAddress, lbEndianSwap);
            mppGeometryMeshes[luMeshIter] = Relocate(mppGeometryMeshes[luMeshIter], 0u - luBaseAddress);
        }
        mppGeometryMeshes = Relocate(mppGeometryMeshes, 0u - luBaseAddress);
    }
    // DWARF CgsGuiGeometryObjects.cpp:146 (luFileIter).
    void GuiGeometryObject::FixUp(u32 luBaseAddress)
    {
        mppGeometryFiles = Relocate(mppGeometryFiles, luBaseAddress);
        for (u32 luFileIter = 0; luFileIter < muNumberOfFiles; ++luFileIter)
        {
            mppGeometryFiles[luFileIter] = Relocate(mppGeometryFiles[luFileIter], luBaseAddress);
            mppGeometryFiles[luFileIter]->FixUp(luBaseAddress);
        }
    }
    // DWARF CgsGuiGeometryObjects.cpp:33 (luFileIter).
    void GuiGeometryObject::FixDown(u32 luBaseAddress, bool lbEndianSwap)
    {
        for (u32 luFileIter = 0; luFileIter < muNumberOfFiles; ++luFileIter)
        {
            mppGeometryFiles[luFileIter]->FixDown(luBaseAddress, lbEndianSwap);
            mppGeometryFiles[luFileIter] = Relocate(mppGeometryFiles[luFileIter], 0u - luBaseAddress);
        }
        mppGeometryFiles = Relocate(mppGeometryFiles, 0u - luBaseAddress);
    }
}
