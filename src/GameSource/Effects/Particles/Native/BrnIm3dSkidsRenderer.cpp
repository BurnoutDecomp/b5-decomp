#include "GameSource/Effects/Particles/Native/BrnParticlePrograms.h"
// ============================================================================
// GameSource/Effects/Particles/Native/BrnIm3dSkidsRenderer.cpp
//
// BrnGraphics::Im3dSkidsRenderer -- the skid-decal immediate-mode renderer.
//
//   Construct @0x82295150 (X360 ARTIST; the ImRenderer<SkidVertex> base bodies
//   it drives live in BrnSkidVertex.cpp: Construct @0x8228E1D8, AddProgram
//   @0x822870B8, BeginRendering @0x8227C1E8, Render @0x8228E068).
//   SetTransform / SetBlendStartColour / SetBlendEndColour -- the inlined
//   BeginShaderStates + copy sequences in TrailRenderer::BeginRender
//   @0x82284468 and TrailRenderer::Render @0x82295930.
//
// THE PROGRAM PAIR. The X360 Construct hands ImRenderer<SkidVertex>::Construct
// two executable-embedded Xenos programs (unk_8200E9D0, 456 bytes vertex;
// unk_8200EB98, 228 bytes pixel -- `v5[0] = 456; v7 = 228` in the asm). They
// were disassembled with tools/assets/shaders/xenos.py:
//
//   vertex:  vfetch r2.xyz (position), r1.xyzw (uv, time, alpha)
//            oPos   = pos.x * c0 + pos.y * c1 + pos.z * c2 + c3     (gWorldViewProj, row-major)
//            colour = (c5 - c4) * r1.z + c4                          (lerp gStart->gEnd by TIME)
//            oCol   = { colour.xyz, colour.w * r1.w }                 (alpha * STRENGTH)
//            oTex0  = r1.xy
//   pixel:   oColour = tfetch(tf0, uv) * interpolated colour
//

#include "GameSource/Effects/Particles/Native/BrnIm3dSkidsRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include <cstring>   // memcpy (the raw shader-constant row copies)

#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"

namespace BrnGraphics
{
    // =========================================================================================
    // Im3dSkidsRenderer::Construct  @0x82295150
    //   Build the base renderer with the one skid program pair, then resolve gWorldViewProj /
    //   gStartColour / gEndColour against the VERTEX program (`lwz r3, 0x14(this)` before each
    //   lookup == mapVertexProgramBuffer[0]). The X360 re-asserts "mapVertexProgramBuffer[
    //   li8Program ] != NULL" (CgsImRenderer.h:570) before every lookup.
    // =========================================================================================
    void Im3dSkidsRenderer::Construct(rw::IResourceAllocator* lpAllocator)
    {
        // The native ARTIST shader packages and byte lengths.
        const void* lapVertexProgramBinary[CgsGraphics::KI8_MAX_PROGRAMS];
        u32 lauVertexProgramSize[CgsGraphics::KI8_MAX_PROGRAMS];
        const void* lapPixelProgramBinary[CgsGraphics::KI8_MAX_PROGRAMS];
        u32 lauPixelProgramSize[CgsGraphics::KI8_MAX_PROGRAMS];
        lapVertexProgramBinary[0] = BrnParticlePrograms::gaSkidVertex;
        lauVertexProgramSize[0] = sizeof(BrnParticlePrograms::gaSkidVertex);
        lapPixelProgramBinary[0] = BrnParticlePrograms::gaSkidPixel;
        lauPixelProgramSize[0] = sizeof(BrnParticlePrograms::gaSkidPixel);
        CgsGraphics::ImRenderer<SkidVertex>::Construct(
            lpAllocator,
            lapVertexProgramBinary, lauVertexProgramSize,
            lapPixelProgramBinary,  lauPixelProgramSize,
            1);

        // ARTIST 0x822951D4, 0x8229520C and 0x82295244 pass each checked program
        // pointer directly to the lookup. The static SDK wrapper takes ProgramBufferData.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
            reinterpret_cast<const u8*>("gWorldViewProj"), &mWorldViewProjStateHandle);
        // ARTIST 0x82295218 passes the checked program and name directly to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
            reinterpret_cast<const u8*>("gStartColour"), &mStartColourStateHandle);
        // ARTIST 0x82295250 passes the checked program and name directly to the SDK lookup.
        renderengine::ProgramBuffer::GetVariableHandleByName(
            reinterpret_cast<const renderengine::ProgramBufferData*>(GetVertexProgram(0)),
            reinterpret_cast<const u8*>("gEndColour"), &mEndColourStateHandle);
    }
}
