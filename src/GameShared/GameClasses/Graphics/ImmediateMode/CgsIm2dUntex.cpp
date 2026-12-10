
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredVertex.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"


namespace CgsGraphics
{
namespace
{


    const u32 KU_VERTEX_STRIDE      = 12u;
    const u32 KU_FENCE_BYTE_THRESHOLD = 0x80000u;
}
} // namespace CgsGraphics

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
static const u32 kaIm2dUntexVertex[102] = {
    0x102A1101u, 0x00000120u, 0x00000078u, 0x00000000u, 0x00000024u, 0x00000000u, 0x000000E8u, 0x00000000u,
    0x00000000u, 0x000000C0u, 0x0000001Cu, 0x000000B4u, 0xFFFE0300u, 0x00000004u, 0x0000001Cu, 0x00000008u,
    0x000000ADu, 0x0000006Cu, 0x00020003u, 0x00010000u, 0x0000007Cu, 0x00000000u, 0x0000008Cu, 0x00020002u,
    0x00010000u, 0x0000007Cu, 0x00000000u, 0x00000099u, 0x00020000u, 0x00010000u, 0x0000007Cu, 0x00000000u,
    0x000000A4u, 0x00020001u, 0x00010000u, 0x0000007Cu, 0x00000000u, 0x67436F6Cu, 0x6F757253u, 0x63616C65u,
    0x00ABABABu, 0x00010003u, 0x00010004u, 0x00010000u, 0x00000000u, 0x67436F6Cu, 0x6F757253u, 0x68696674u,
    0x00674F66u, 0x66736574u, 0x58595A00u, 0x67526967u, 0x68745570u, 0x0076735Fu, 0x335F3000u, 0x322E302Eu,
    0x36353334u, 0x2E3100ABu, 0x00000000u, 0x00000078u, 0x00010000u, 0x00000000u, 0x00000000u, 0x00001021u,
    0x00000001u, 0x00000002u, 0x00000001u, 0x00000290u, 0x00000003u, 0x0000A007u, 0x0000F0A0u, 0x00001008u,
    0x10011003u, 0x00001200u, 0xC2000000u, 0x00003004u, 0x00001200u, 0xC4000000u, 0x10092007u, 0x00002200u,
    0x00000000u, 0x05F80000u, 0x00000E47u, 0x00000000u, 0x14C8C03Eu, 0x000000C6u, 0xC2000000u, 0xC801803Eu,
    0x00B26E6Cu, 0x91000100u, 0xC802803Eu, 0x00B2B3B1u, 0x91000100u, 0x05F80000u, 0x00000688u, 0x00000000u,
    0xC80F8000u, 0x00000000u, 0x8B000302u, 0x00000000u, 0x00000000u, 0x00000000u,
};
static const u32 kaIm2dUntexPixel[40] = {
    0x102A1100u, 0x0000007Cu, 0x00000024u, 0x00000000u, 0x00000024u, 0x00000000u, 0x00000058u, 0x00000000u,
    0x00000000u, 0x00000030u, 0x0000001Cu, 0x00000023u, 0xFFFF0300u, 0x00000000u, 0x00000000u, 0x00000008u,
    0x0000001Cu, 0x70735F33u, 0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu, 0x00000000u, 0x00000024u,
    0x10000000u, 0x00000000u, 0x00000000u, 0x00001021u, 0x00000001u, 0x00000001u, 0x0000F0A0u, 0x00000000u,
    0x1001C400u, 0x22000000u, 0xC80F8000u, 0x00000000u, 0xE2000000u, 0x00000000u, 0x00000000u, 0x00000000u,
};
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

template <>
void ImRenderer<Basic2dColouredVertex>::Render(renderengine::PrimitiveType lePrimitiveType, const Basic2dColouredVertex* lpVertices, u32 luCount)
{
    CGS_ASSERT_AT(mgpActiveRenderer == static_cast<ImRendererBase*>(this), "mgpActiveRenderer == this",
                  CGS_ARTIST_CGSIMRENDERER_H_FILE, 667);

    mDirectDrawParameters.SetPrimitiveType(lePrimitiveType);

    shadow::Device::FlushVertexProgramState();

    const D3DPRIMITIVETYPE leType = static_cast<D3DPRIMITIVETYPE>(mDirectDrawParameters.GetPrimitiveType());
    D3DDevice* const lpDevice = gpD3DDevice;

    CGS_ASSERT_AT(lpVertices != 0, "lpVertices", CGS_ARTIST_CGSIMRENDERER_H_FILE, 676);

    if ((KU_VERTEX_STRIDE * luCount) > KU_FENCE_BYTE_THRESHOLD)
    {
        D3DDevice_InsertFence(lpDevice);
    }

    void* lpRing = D3DDevice_BeginVertices(lpDevice, leType, luCount, KU_VERTEX_STRIDE);

    u32* lpDst = reinterpret_cast<u32*>(lpRing);
    {
        const u8* lpSrc = reinterpret_cast<const u8*>(lpVertices);
        for (u32 luVertex = 0; luVertex < luCount; ++luVertex)
        {
            const u32* lpVertexWords = reinterpret_cast<const u32*>(lpSrc + luVertex * KU_VERTEX_STRIDE);
            lpDst[0] = lpVertexWords[0];   // mv2Pos.x (float bits)
            lpDst[1] = lpVertexWords[1];   // mv2Pos.y (float bits)
            lpDst[2] = lpVertexWords[2];   // mv4Colour (packed dword)
            lpDst += 3;
        }
    }

    D3DDevice_EndVertices(lpDevice);
}

template void ImRenderer<Basic2dColouredVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<Basic2dColouredVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template void ImRenderer<Basic2dColouredVertex>::BeginRendering();
template bool ImRenderer<Basic2dColouredVertex>::SetProgram(s8);
template void Im2dBase<Basic2dColouredVertex>::SetTransform(const Im2dTransform&);

} // namespace CgsGraphics
