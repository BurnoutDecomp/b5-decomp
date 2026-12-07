#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImNativePrograms.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsPositionOnlyVertex.h"
#define CGS_ARTIST_FILE_CGSIMRENDERER_H "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"

static const char KAC_IM_RENDERER_ASSERT_FILE[] =
    "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h";

namespace CgsGraphics
{
namespace
{

    const u32 KU_POSITION_ELEMENT_WORD = 0x2A23B9u;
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

#undef CGS_ARTIST_FILE_CGSIMRENDERER_H
