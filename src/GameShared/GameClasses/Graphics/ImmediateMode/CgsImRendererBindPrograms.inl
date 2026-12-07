#ifndef CGS_IM_RENDERER_BINDPROGRAMS_INL
#define CGS_IM_RENDERER_BINDPROGRAMS_INL

// ImRenderer<V> uses the same native program bindings for each vertex format.
// The opaque handles retain their declared types (DecFIGS CgsImRenderer.h:304-306).
// The native Initialize functions return the underlying data pointers passed to
// shadow::Device at ARTIST 8227B7F8, 8227B804 and the descriptor comparison at 8227B808.

template <typename V>
bool ImRenderer<V>::SetProgram(s8 li8Program)
{
    CGS_ASSERT_AT(mapVertexProgramBuffer[li8Program] != 0,
        "mapVertexProgramBuffer[ li8Program ] != NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 526);
    CGS_ASSERT_AT(mapPixelProgramBuffer[li8Program] != 0,
        "mapPixelProgramBuffer[ li8Program ] != NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 527);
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

template <typename V>
void ImRenderer<V>::BeginRendering()
{
    CGS_ASSERT_AT(mapVertexProgramBuffer[0] != 0,
        "mapVertexProgramBuffer[ 0 ] != NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 588);
    CGS_ASSERT_AT(mapPixelProgramBuffer[0] != 0,
        "mapPixelProgramBuffer[ 0 ] != NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 589);
    CGS_ASSERT_AT(mgpActiveRenderer == 0,
        "mgpActiveRenderer == NULL", CGS_ARTIST_CGSIMRENDERER_H_FILE, 590);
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

#endif
