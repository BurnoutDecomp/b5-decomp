#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/drvvertexiterator.h"   // VertexIteratorBaseClass
#include "BrnCommonTypes.h"  // Vector3 (rw::math::vpu::Vector3)
// RGBA8 already lives in the 2D coloured+textured vertex home; reuse it rather than fork.
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"  // CgsGraphics::RGBA8

// CgsGraphics::BasicColouredVertex - the position+colour vertex used by the untextured
// immediate-mode 3D renderer (CgsGraphics::Im3dUntex). Layout from the DecFIGS DWARF
// (CgsBasicColouredVertex.h):
//   Vector3 mv3Pos;      // +0x00 (12 bytes used; the 4th SIMD lane is unwritten padding)
//   RGBA8   mv4Colour;   // +0x0C packed 8-bit-per-channel colour
// => 16-byte vertex (the X360 RenderQuadUntex writes each quad corner as a 16-byte run:
//    a position vector whose trailing dword is overwritten by the packed colour word).
namespace CgsGraphics
{
    struct BasicColouredVertex
    {
        Vector3 mv3Pos;     // DWARF CgsBasicColouredVertex.h:46
        RGBA8   mv4Colour;  // DWARF CgsBasicColouredVertex.h:47

        // DWARF _compile/CgsGraphicsUnity.cpp:6704. ARTIST 0x827DFE84..0x827DFEB4: three float lanes, then the colour.
        struct VertexIterator : public renderengine::VertexIteratorBaseClass
        {
            u32 GetStride() { return 3 * sizeof(f32) + sizeof(RGBA8); }

            void Write(const BasicColouredVertex& lValue)
            {
                // Each lane is read out before the first store (ARTIST 0x824042A4..0x824042C4, 0x827DFE84..0x827DFEA4); DWARF has only
                // the PS3 body of this function, so the three names are ours.
                const __vector4 lX = __vspltw(lValue.mv3Pos.mV, 0);
                const __vector4 lY = __vspltw(lValue.mv3Pos.mV, 1);
                const __vector4 lZ = __vspltw(lValue.mv3Pos.mV, 2);
                __stvewx(lX, m_dest, sizeof(f32));
                __stvewx(lY, m_dest, 2 * sizeof(f32));
                __stvewx(lZ, m_dest, 3 * sizeof(f32));
                m_dest = static_cast<u8*>(m_dest) + 3 * sizeof(f32) + sizeof(RGBA8);
                *static_cast<RGBA8*>(m_dest) = lValue.mv4Colour;
            }
        };

        // DecFIGS CgsBasicColouredVertex.h and ARTIST 0x827F87BC-0x827F8820.
        static void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& lVertexDescriptorParameters)
        {
            lVertexDescriptorParameters.maElements[0].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[0].mu16Pad0      = 0;
            lVertexDescriptorParameters.maElements[0].miOffset      = 0x2A23B9;
            lVertexDescriptorParameters.maElements[0].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Pad1       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[0].mu8UsageIndex = 1;

            lVertexDescriptorParameters.maElements[1].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[1].mu16Pad0      = 12;
            lVertexDescriptorParameters.maElements[1].miOffset      = 0x14C86;
            lVertexDescriptorParameters.maElements[1].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[1].mu8UsageIndex = 4;
            lVertexDescriptorParameters.maElements[1].mu8Pad1       = 10;
            lVertexDescriptorParameters.maElements[1].mu8Usage      = 0;
        }
    };

    // DWARF CgsImRenderBuffer.h:336 -- the untextured immediate-mode vertex is the basic
    // coloured vertex.
    typedef BasicColouredVertex Im3dUntexVertex;
}
