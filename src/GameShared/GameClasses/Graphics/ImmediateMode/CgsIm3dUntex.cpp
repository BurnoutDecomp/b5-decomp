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







// ImRenderer<V>::Render is header-inline (CgsImRenderer.h).
template void ImRenderer<BasicColouredVertex>::Render(renderengine::PrimitiveType, const BasicColouredVertex*, u32);

template void ImRenderer<BasicColouredVertex>::BeginRendering();
template void ImRenderer<BasicColouredVertex>::EndRendering();

} // namespace CgsGraphics
