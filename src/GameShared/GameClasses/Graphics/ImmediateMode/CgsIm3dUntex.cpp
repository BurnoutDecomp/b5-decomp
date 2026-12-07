#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImNativePrograms.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredVertex.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"


namespace CgsGraphics
{

} // namespace CgsGraphics

namespace shadow
{
    void DeviceSetVertexProgramInternal(void* lpVertexProgram);
    void DeviceSetPixelProgram(void* lpPixelProgram);
}

namespace CgsGraphics
{

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererAddProgram.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererConstruct.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererBindPrograms.inl"

template void ImRenderer<BasicColouredVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<BasicColouredVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template bool ImRenderer<BasicColouredVertex>::SetProgram(s8);

// ImRenderer<V>::EndRendering is header-inline (CgsImRenderer.h, DWARF :645 assert).







template <>
void ImRenderer<BasicColouredVertex>::Render(renderengine::PrimitiveType lePrimitiveType, const BasicColouredVertex* lpVertices, u32 luCount)
{
    CGS_ASSERT(mgpActiveRenderer == static_cast<ImRendererBase*>(this), "mgpActiveRenderer == this");
    mDirectDrawParameters.SetPrimitiveType(lePrimitiveType);
    shadow::Device::FlushVertexProgramState();
    const D3DPRIMITIVETYPE leType = static_cast<D3DPRIMITIVETYPE>(mDirectDrawParameters.GetPrimitiveType());
    D3DDevice* const lpDevice = gpD3DDevice;
    CGS_ASSERT(lpVertices != 0, "lpVertices");
    if (16u * luCount > 0x80000u)
        D3DDevice_InsertFence(lpDevice);
    struct PackedVertex { Vector3F mPosition; RGBA8 mColour; };
    CGS_STATIC_ASSERT((sizeof(PackedVertex) == 16), "ARTIST untextured GPU vertex stride");
    PackedVertex* const lpOutput = static_cast<PackedVertex*>(
        D3DDevice_BeginVertices(lpDevice, leType, luCount, sizeof(PackedVertex)));
        for (u32 luVertex = 0; luVertex < luCount; ++luVertex)
            {
                lpOutput[luVertex].mPosition.x = lpVertices[luVertex].mv3Pos.GetX().GetFloat();
                lpOutput[luVertex].mPosition.y = lpVertices[luVertex].mv3Pos.GetY().GetFloat();
                lpOutput[luVertex].mPosition.z = lpVertices[luVertex].mv3Pos.GetZ().GetFloat();
                lpOutput[luVertex].mColour = lpVertices[luVertex].mv4Colour;
            }
    D3DDevice_EndVertices(lpDevice);
}

template void ImRenderer<BasicColouredVertex>::BeginRendering();
template void ImRenderer<BasicColouredVertex>::EndRendering();

} // namespace CgsGraphics
