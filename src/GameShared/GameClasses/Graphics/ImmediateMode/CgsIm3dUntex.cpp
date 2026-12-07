#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImNativePrograms.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredVertex.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"

static const char KAC_IM_RENDERER_ASSERT_FILE[] =
    "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h";

namespace CgsGraphics
{
namespace
{

    const u32 KU_POSITION_ELEMENT_WORD = 0x2A23B9u;
    const u32 KU_COLOUR_ELEMENT_WORD   = 0x14C86u;
}

} // namespace CgsGraphics

namespace shadow
{
    void DeviceSetVertexProgramInternal(void* lpVertexProgram);
    void DeviceSetPixelProgram(void* lpPixelProgram);
}

namespace CgsGraphics
{

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererAddProgram.inl"
#define CGS_ARTIST_FILE_CGSIMRENDERER_H "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h"

template <typename V>
void ImRenderer<V>::Construct(rw::IResourceAllocator* lpAllocator,
                              const void* const* lapVertexProgramBinary,
                              const u32* lauVertexProgramSize,
                              const void* const* lapPixelProgramBinary,
                              const u32* lauPixelProgramSize,
                              s8 li8NumberPrograms)
{
    if (!mgbStateLibraryConstructed)
    {
        ConstructOnceOnly(lpAllocator);
        mgbStateLibraryConstructed = true;
    }

    renderengine::VertexDescriptor::Parameters lParameters;

    lParameters.maElements[0].mu16Stream    = 0;
    lParameters.maElements[0].mu16Pad0      = 0;
    lParameters.maElements[0].miOffset      = static_cast<s32>(KU_POSITION_ELEMENT_WORD);
    lParameters.maElements[0].mu8Type       = 0;
    lParameters.maElements[0].mu8Pad1       = 0;
    lParameters.maElements[0].mu8Usage      = 0;
    lParameters.maElements[0].mu8UsageIndex = 1;

    lParameters.maElements[1].mu16Stream    = 0;
    lParameters.maElements[1].mu16Pad0      = 12;
    lParameters.maElements[1].miOffset      = static_cast<s32>(KU_COLOUR_ELEMENT_WORD);
    lParameters.maElements[1].mu8Type       = 0;
    lParameters.maElements[1].mu8UsageIndex = 4;
    lParameters.maElements[1].mu8Pad1       = 10;
    lParameters.maElements[1].mu8Usage      = 0;

    // DWARF CgsImRenderer.h:431 / :432: the descriptor and the resource the allocator's Allocate returns.
    const rw::ResourceDescriptor lVertexDescriptorResourceDescriptor =
        renderengine::VertexDescriptor::GetResourceDescriptor(lParameters);
    rw::Resource lVertexDescriptorResource = lpAllocator->Allocate(lVertexDescriptorResourceDescriptor, 0);
    mpVertexDescriptor =
        reinterpret_cast<renderengine::VertexDescriptor*>(
            renderengine::VertexDescriptor::Initialize(&lVertexDescriptorResource, &lParameters));

    CGS_ASSERT_AT(li8NumberPrograms <= KI8_MAX_PROGRAMS, "li8NumberPrograms<=KI8_MAX_PROGRAMS", CGS_ARTIST_FILE_CGSIMRENDERER_H, 439);

    mi8CurrentProgram = 0;
    for (s32 liSlot = 0; liSlot < KI8_MAX_PROGRAMS; ++liSlot)
    {
        mapVertexProgramBuffer[liSlot] = 0;
        mapPixelProgramBuffer[liSlot]  = 0;
    }

    for (s32 liProgram = 0; liProgram < li8NumberPrograms; ++liProgram)
    {
        CGS_ASSERT_AT(lapVertexProgramBinary[liProgram] != 0,
                   "lapVertexProgramBinary[ li8ProgramIndex ] != NULL", CGS_ARTIST_FILE_CGSIMRENDERER_H, 451);
        CGS_ASSERT_AT(lapPixelProgramBinary[liProgram] != 0,
                   "lapPixelProgramBinary[ li8ProgramIndex ] != NULL", CGS_ARTIST_FILE_CGSIMRENDERER_H, 452);
        CGS_ASSERT_AT(lauVertexProgramSize[liProgram] > 0,
                   "lauVertexProgramSize[ li8ProgramIndex ] > 0", CGS_ARTIST_FILE_CGSIMRENDERER_H, 453);
        // ARTIST 0x8228D924 re-tests the same vertex-program size here (line 454, the same message text).
        CGS_ASSERT_AT(lauVertexProgramSize[liProgram] > 0,
                   "lauVertexProgramSize[ li8ProgramIndex ] > 0", CGS_ARTIST_FILE_CGSIMRENDERER_H, 454);

        AddProgram(lpAllocator,
                   lapVertexProgramBinary[liProgram], lauVertexProgramSize[liProgram],
                   lapPixelProgramBinary[liProgram], lauPixelProgramSize[liProgram]);
    }
}

template <typename V>
bool ImRenderer<V>::SetProgram(s8 li8Program)
{
    CGS_ASSERT_AT(mapVertexProgramBuffer[li8Program] != 0,
        "mapVertexProgramBuffer[ li8Program ] != NULL", KAC_IM_RENDERER_ASSERT_FILE, 526);
    CGS_ASSERT_AT(mapPixelProgramBuffer[li8Program] != 0,
        "mapPixelProgramBuffer[ li8Program ] != NULL", KAC_IM_RENDERER_ASSERT_FILE, 527);
    if (shadow::Device::SetVertexProgram(
        reinterpret_cast<const renderengine::ProgramBufferData*>(mapVertexProgramBuffer[li8Program])))
    {
        mi8CurrentProgram = li8Program;
        shadow::Device::SetPixelProgram(
            reinterpret_cast<const renderengine::ProgramBufferData*>(mapPixelProgramBuffer[li8Program]));
        return true;
    }
    return false;
}

template void ImRenderer<BasicColouredVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<BasicColouredVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template bool ImRenderer<BasicColouredVertex>::SetProgram(s8);

template <typename V>
void ImRenderer<V>::BeginRendering()
{
    CGS_ASSERT_AT(mapVertexProgramBuffer[0] != 0,
        "mapVertexProgramBuffer[ 0 ] != NULL", KAC_IM_RENDERER_ASSERT_FILE, 588);
    CGS_ASSERT_AT(mapPixelProgramBuffer[0] != 0,
        "mapPixelProgramBuffer[ 0 ] != NULL", KAC_IM_RENDERER_ASSERT_FILE, 589);
    CGS_ASSERT_AT(mgpActiveRenderer == 0,
        "mgpActiveRenderer == NULL", KAC_IM_RENDERER_ASSERT_FILE, 590);
    mgpActiveRenderer = this;
    shadow::Device::ResetShadowing();
    const renderengine::ProgramBufferData* const lpVertex =
        reinterpret_cast<const renderengine::ProgramBufferData*>(mapVertexProgramBuffer[0]);
    const renderengine::ProgramBufferData* const lpPixel =
        reinterpret_cast<const renderengine::ProgramBufferData*>(mapPixelProgramBuffer[0]);
    mi8CurrentProgram = 0;
    shadow::Device::SetVertexProgram(lpVertex);
    shadow::Device::SetPixelProgram(lpPixel);
    shadow::Device::SetVertexDescriptor(
        reinterpret_cast<const renderengine::VertexDescriptorData*>(mpVertexDescriptor));
}

// ImRenderer<V>::EndRendering is header-inline (CgsImRenderer.h, DWARF :645 assert).







template <typename V>
void ImRenderer<V>::Render(renderengine::PrimitiveType lePrimitiveType, const V* lpVertices, u32 luCount)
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
template void ImRenderer<BasicColouredVertex>::Render(renderengine::PrimitiveType, const BasicColouredVertex*, u32);

} // namespace CgsGraphics

#undef CGS_ARTIST_FILE_CGSIMRENDERER_H
