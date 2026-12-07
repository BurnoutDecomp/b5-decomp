#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImNativePrograms.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsPositionOnlyVertex.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"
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


// ImRenderer<V>::EndRendering is header-inline (CgsImRenderer.h, DWARF :645 assert).







template void ImRenderer<PositionOnlyVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<PositionOnlyVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template bool ImRenderer<PositionOnlyVertex>::SetProgram(s8);
template void ImRenderer<PositionOnlyVertex>::BeginRendering();
template void ImRenderer<PositionOnlyVertex>::EndRendering();

} // namespace CgsGraphics
