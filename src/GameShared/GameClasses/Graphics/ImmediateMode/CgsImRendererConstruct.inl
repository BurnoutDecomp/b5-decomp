#ifndef CGS_IM_RENDERER_CONSTRUCT_INL
#define CGS_IM_RENDERER_CONSTRUCT_INL

// DecFIGS CgsImRenderer.h:418-454 and CgsGraphicsUnity.cpp:5154-5688.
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

    renderengine::VertexDescriptor::Parameters lVertexDescriptorParameters;

    V::FillVertexDescriptorParameters(lVertexDescriptorParameters);

    // DWARF CgsImRenderer.h:431 / :432: the descriptor and the resource the allocator's Allocate returns.
    const rw::ResourceDescriptor lVertexDescriptorResourceDescriptor =
        renderengine::VertexDescriptor::GetResourceDescriptor(lVertexDescriptorParameters);
    rw::Resource lVertexDescriptorResource = lpAllocator->Allocate(lVertexDescriptorResourceDescriptor, 0);
    mpVertexDescriptor =
        reinterpret_cast<renderengine::VertexDescriptor*>(
            renderengine::VertexDescriptor::Initialize(&lVertexDescriptorResource, &lVertexDescriptorParameters));

    CGS_ASSERT_AT(li8NumberPrograms <= KI8_MAX_PROGRAMS, "li8NumberPrograms<=KI8_MAX_PROGRAMS", CGS_ARTIST_CGSIMRENDERER_H_FILE, 439);

    mi8CurrentProgram = 0;
    for (s32 liSlot = 0; liSlot < KI8_MAX_PROGRAMS; ++liSlot)
    {
        mapVertexProgramBuffer[liSlot] = 0;
        mapPixelProgramBuffer[liSlot]  = 0;
    }

    for (s32 liProgram = 0; liProgram < li8NumberPrograms; ++liProgram)
    {
        CGS_ASSERT_AT(lapVertexProgramBinary[liProgram] != 0,
                   "lapVertexProgramBinary[ li8ProgramIndex ] != NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 451);
        CGS_ASSERT_AT(lapPixelProgramBinary[liProgram] != 0,
                   "lapPixelProgramBinary[ li8ProgramIndex ] != NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 452);
        CGS_ASSERT_AT(lauVertexProgramSize[liProgram] > 0,
                   "lauVertexProgramSize[ li8ProgramIndex ] > 0", CGS_ARTIST_CGSIMRENDERER_H_FILE, 453);
        // ARTIST 0x8228D924 re-tests the same vertex-program size here (line 454, the same message text).
        CGS_ASSERT_AT(lauVertexProgramSize[liProgram] > 0,
                   "lauVertexProgramSize[ li8ProgramIndex ] > 0", CGS_ARTIST_CGSIMRENDERER_H_FILE, 454);

        AddProgram(lpAllocator,
                   lapVertexProgramBinary[liProgram], lauVertexProgramSize[liProgram],
                   lapPixelProgramBinary[liProgram], lauPixelProgramSize[liProgram]);
    }
}

#endif
