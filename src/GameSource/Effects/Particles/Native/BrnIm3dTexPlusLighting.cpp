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
// before every one of the six lookups; hoisted to one check per program.
//

#include "GameSource/Effects/Particles/Native/BrnIm3dTexPlusLighting.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT


#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"

namespace BrnGraphics
{
    void Im3dTexPlusLighting::Construct(rw::IResourceAllocator* lpAllocator)
    {
        const void* const lapVertexProgramBinary[1] = { BrnParticlePrograms::gaWorldTexturedVertex };
        const void* const lapPixelProgramBinary[1] = { BrnParticlePrograms::gaWorldTexturedPixel };
        const u32   lauVertexProgramSize[1]   = { sizeof(BrnParticlePrograms::gaWorldTexturedVertex) };
        const u32   lauPixelProgramSize[1]    = { sizeof(BrnParticlePrograms::gaWorldTexturedPixel) };
        CgsGraphics::ImRenderer<WorldTexturedVertex>::Construct(
            lpAllocator,
            lapVertexProgramBinary, lauVertexProgramSize,
            lapPixelProgramBinary,  lauPixelProgramSize,
            1);

        renderengine::ProgramBufferData* const lpVertexProgram =
            reinterpret_cast<renderengine::ProgramBufferData*>(mapVertexProgramBuffer[0]);
        CGS_ASSERT(lpVertexProgram != 0, "mapVertexProgramBuffer[ li8Program ] != NULL");
        if (lpVertexProgram != 0)
        {
            renderengine::ProgramBuffer::GetVariableHandleByName(
                lpVertexProgram, reinterpret_cast<const u8*>("gaWorldTransforms"),
                &mTransformArrayStateHandle);
            renderengine::ProgramBuffer::GetVariableHandleByName(
                lpVertexProgram, reinterpret_cast<const u8*>("gViewProjection"),
                &mViewProjectionMatrixStateHandle);
            renderengine::ProgramBuffer::GetVariableHandleByName(
                lpVertexProgram, reinterpret_cast<const u8*>("gEyeLocation"),
                &mEyeStateHandle);
        }

        renderengine::ProgramBufferData* const lpPixelProgram =
            reinterpret_cast<renderengine::ProgramBufferData*>(mapPixelProgramBuffer[0]);
        CGS_ASSERT(lpPixelProgram != 0, "mapPixelProgramBuffer[ li8Program ] != NULL");
        if (lpPixelProgram != 0)
        {
            renderengine::ProgramBuffer::GetVariableHandleByName(
                lpPixelProgram, reinterpret_cast<const u8*>("gLightDirection"),
                &mWorldLightDirectionStateHandle);
            renderengine::ProgramBuffer::GetVariableHandleByName(
                lpPixelProgram, reinterpret_cast<const u8*>("gLightColour"),
                &mLightColourStateHandle);
            renderengine::ProgramBuffer::GetVariableHandleByName(
                lpPixelProgram, reinterpret_cast<const u8*>("gShinyParams"),
                &mShinyParamsStateHandle);
        }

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
