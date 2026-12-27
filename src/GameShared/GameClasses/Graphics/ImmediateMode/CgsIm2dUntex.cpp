
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredVertex.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"


namespace shadow
{
    void DeviceSetVertexProgramInternal(void* lpVertexProgram);
    void DeviceSetPixelProgram(void* lpPixelProgram);
    void DeviceSetVertexDescriptor(void* lpVertexDescriptor);
}

namespace CgsGraphics
{

namespace
{
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dUntexPrograms.inl"
}

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererAddProgram.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererConstruct.inl"

// ARTIST827FC5C0: one recovered vertex/pixel package, then the four
// shader handles used by the 2D transform.
void Im2dUntex::Construct(rw::IResourceAllocator* lpAllocator)
{
    // DecFIGS CgsIm2d.cpp:315-318 declares four eight-entry program arrays.
    // ARTIST 0x827FC5E8-0x827FC624 writes only entry zero of each array.
    const void* lapVertexProgramBinary[KI8_MAX_PROGRAMS];
    u32 lauVertexProgramSize[KI8_MAX_PROGRAMS];
    const void* lapPixelProgramBinary[KI8_MAX_PROGRAMS];
    u32 lauPixelProgramSize[KI8_MAX_PROGRAMS];
    lapVertexProgramBinary[0] = kaIm2dUntexVertex;
    lauVertexProgramSize[0] = sizeof(kaIm2dUntexVertex);
    lapPixelProgramBinary[0] = kaIm2dUntexPixel;
    lauPixelProgramSize[0] = sizeof(kaIm2dUntexPixel);
    mCurrentTransform = Im2dTransform::GetDefault();
    ImRenderer<Basic2dColouredVertex>::Construct(
        lpAllocator, lapVertexProgramBinary, lauVertexProgramSize,
        lapPixelProgramBinary, lauPixelProgramSize, 1);

    // ARTIST 0x827FC688-0x827FC73C passes each GetVertexProgram result directly
    // as program data, along with the name bytes and the destination handle.
    renderengine::ProgramBuffer::GetVariableHandleByName(
        reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
        reinterpret_cast<const u8*>("gOffsetXYZ"), &maHandleOffsetXYZ[0]);
    // ARTIST 0x827FC6C0-0x827FC6CC passes the program-data pointer and name bytes.
    renderengine::ProgramBuffer::GetVariableHandleByName(
        reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
        reinterpret_cast<const u8*>("gRightUp"), &maHandleRightUp[0]);
    // ARTIST 0x827FC6F8-0x827FC704 passes the program-data pointer and name bytes.
    renderengine::ProgramBuffer::GetVariableHandleByName(
        reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
        reinterpret_cast<const u8*>("gColourShift"), &maHandleColourShift[0]);
    // ARTIST 0x827FC730-0x827FC73C passes the program-data pointer and name bytes.
    renderengine::ProgramBuffer::GetVariableHandleByName(
        reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
        reinterpret_cast<const u8*>("gColourScale"), &maHandleColourScale[0]);
}

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererBindPrograms.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dSetTransform.inl"

// ImRenderer<V>::Render is header-inline (CgsImRenderer.h).
template void ImRenderer<Basic2dColouredVertex>::Render(renderengine::PrimitiveType, const Basic2dColouredVertex*, u32);

template void ImRenderer<Basic2dColouredVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<Basic2dColouredVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template void ImRenderer<Basic2dColouredVertex>::BeginRendering();
template bool ImRenderer<Basic2dColouredVertex>::SetProgram(s8);
template void Im2dBase<Basic2dColouredVertex>::SetTransform(const Im2dTransform&);

} // namespace CgsGraphics
