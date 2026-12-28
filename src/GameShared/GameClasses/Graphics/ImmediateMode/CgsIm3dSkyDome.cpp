
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsIm3dSkyDomeVertex.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"

namespace CgsGraphics
{

} // namespace CgsGraphics

namespace shadow
{
    void DeviceSetVertexProgramInternal(void* lpVertexProgram);
    void DeviceSetPixelProgram(void* lpPixelProgram);
    void DeviceSetVertexDescriptor(void* lpVertexDescriptor);
}

namespace CgsGraphics
{

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererAddProgram.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererConstruct.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererBindPrograms.inl"

// ImRenderer<V>::EndRendering is header-inline (CgsImRenderer.h, DWARF :645 assert).







template void ImRenderer<BrnGraphics::Im3dSkyDomeVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<BrnGraphics::Im3dSkyDomeVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template void ImRenderer<BrnGraphics::Im3dSkyDomeVertex>::BeginRendering();
template bool ImRenderer<BrnGraphics::Im3dSkyDomeVertex>::SetProgram(s8);
template void ImRenderer<BrnGraphics::Im3dSkyDomeVertex>::EndRendering();

} // namespace CgsGraphics
