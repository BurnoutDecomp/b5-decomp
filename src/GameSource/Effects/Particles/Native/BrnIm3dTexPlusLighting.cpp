#include "GameSource/Effects/Particles/Native/BrnParticlePrograms.h"
// ============================================================================
// GameSource/Effects/Particles/Native/BrnIm3dTexPlusLighting.cpp
//
// BrnGraphics::Im3dTexPlusLighting::Construct -- the only out-of-line body the
// class has. It is the exact shape of the sibling Im3dSkidsRenderer::Construct:
// build the ImRenderer<BrnGraphics::WorldTexturedVertex> base over ONE
// {vertex, pixel} program pair, then resolve the named shader constants --
// gaWorldTransforms / gViewProjection / gEyeLocation against the VERTEX program
// and gLightDirection / gLightColour / gShinyParams against the PIXEL one. The
// original re-asserts "mapVertexProgramBuffer[ li8Program ] != NULL" /
// "mapPixelProgramBuffer[ li8Program ] != NULL" (CgsImRenderer.h:570 / :554)
// before every one of the six lookups.
//

#include "GameSource/Effects/Particles/Native/BrnIm3dTexPlusLighting.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT


#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"

namespace BrnGraphics
{
    void Im3dTexPlusLighting::Construct(rw::IResourceAllocator* lpAllocator)
    {
        const void* lapVertexProgramBinary[CgsGraphics::KI8_MAX_PROGRAMS];
        u32 lauVertexProgramSize[CgsGraphics::KI8_MAX_PROGRAMS];
        const void* lapPixelProgramBinary[CgsGraphics::KI8_MAX_PROGRAMS];
        u32 lauPixelProgramSize[CgsGraphics::KI8_MAX_PROGRAMS];
        lapVertexProgramBinary[0] = BrnParticlePrograms::gaWorldTexturedVertex;
        lauVertexProgramSize[0] = sizeof(BrnParticlePrograms::gaWorldTexturedVertex);
        lapPixelProgramBinary[0] = BrnParticlePrograms::gaWorldTexturedPixel;
        lauPixelProgramSize[0] = sizeof(BrnParticlePrograms::gaWorldTexturedPixel);
        CgsGraphics::ImRenderer<WorldTexturedVertex>::Construct(
            lpAllocator,
            lapVertexProgramBinary, lauVertexProgramSize,
            lapPixelProgramBinary, lauPixelProgramSize,
            1);

        // ARTIST 0x82295020 passes the checked program and byte string to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
            reinterpret_cast<const u8*>("gaWorldTransforms"), &mTransformArrayStateHandle);
        // ARTIST 0x82295058 passes the checked program and byte string to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
            reinterpret_cast<const u8*>("gViewProjection"), &mViewProjectionMatrixStateHandle);
        // ARTIST 0x82295090 passes the checked program and byte string to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
            reinterpret_cast<const u8*>("gEyeLocation"), &mEyeStateHandle);
        // ARTIST 0x822950D0 passes the checked program and byte string to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetPixelProgram(0)),
            reinterpret_cast<const u8*>("gLightDirection"), &mWorldLightDirectionStateHandle);
        // ARTIST 0x82295108 passes the checked program and byte string to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetPixelProgram(0)),
            reinterpret_cast<const u8*>("gLightColour"), &mLightColourStateHandle);
        // ARTIST 0x82295140 passes the checked program and byte string to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetPixelProgram(0)),
            reinterpret_cast<const u8*>("gShinyParams"), &mShinyParamsStateHandle);
    }

    // SetTransformArray is header-inline in DWARF (BrnIm3dTexPlusLighting.h:118) like its five siblings, which now live
    // in the header; ARTIST expands it in RenderDebrisArray (0x8228B078: BeginShaderStates, then a 0x800-byte _blkmov
    // at 0x8228BB74..0x8228BB7C). Its body stays here until RenderDebrisArray is rewritten around it.
    void Im3dTexPlusLighting::SetTransformArray(const Matrix44* lpTransforms)
    {
        renderengine::FloatShaderStateIterator lIterator;
        renderengine::Device::BeginShaderStates(mTransformArrayStateHandle, lIterator);
        if (lpTransforms == 0)
        {
            return;
        }

        // The console copies the whole 32-matrix batch in one block move (0x800 bytes).
        const u8* const lpSrc = reinterpret_cast<const u8*>(lpTransforms);
        u8* const       lpDst = reinterpret_cast<u8*>(lIterator.m_dest);
        for (u32 luByte = 0; luByte < KU_NUM_TRANSFORMS * 64u; ++luByte)
        {
            lpDst[luByte] = lpSrc[luByte];
        }
    }
}
