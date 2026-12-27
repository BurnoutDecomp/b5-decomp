#pragma once
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"

#include "types.hpp"
#include "BrnCommonTypes.h"
// RGBA8 already lives in the 2D coloured+textured vertex home; reuse it rather than fork (so this
// header can coexist with CgsBasicColouredVertex.h, which reuses the same RGBA8 -- e.g. when both
// the untextured and textured 3D vertices are visible via CgsIm3d.h).
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"  // CgsGraphics::RGBA8

namespace renderengine
{
    class VertexDescriptor;
}

// CgsGraphics::BasicColouredTexturedVertex - the 3D world-space vertex used by the textured
// immediate-mode 3D renderer (the ImRenderer<BasicColouredTexturedVertex> instantiation behind
// CgsGraphics::Im3d, the smoke / spark / blobby-shadow / above-car / debug-3D paths). Layout from
// the DecFIGS DWARF and ARTIST Render824041B8: the CPU record has a 16-byte
// Vector3, colour at16 and UV at20/24, and advances32bytes. Its iterator packs
// position.xyz, colour and UV into the separate24-byte GPU stream.
namespace CgsGraphics
{
    struct Vector3F { f32 x, y, z; };

    struct BasicColouredTexturedVertex
    {
        Vector3  mv3Pos;     // +0x00 (DWARF CgsBasicColouredTexturedVertex.h:46)
        RGBA8    mv4Colour;  // +0x10 (DWARF :47)
        // DWARF vector2.h:129 (printed inside this struct): the UV pair is the SDK's rw::math::fpu::Vector2Template<float>
        // (the tree had a `struct Vector2F { f32 x, y; }` fork).
        typedef rw::math::fpu::Vector2Template<float> Vector2U_32;
        Vector2U_32 mv2Tex0UV;  // +0x14 (DWARF :48)

        // DecFIGS _compile/BrnGraphicsUnity.cpp:6617-6622. The GPU stride
        // at ARTIST 0x82404270 omits the CPU vector's fourth lane and padding.
        struct VertexIterator : public renderengine::VertexIteratorBaseClass
        {
            u32 GetStride() { return 3 * sizeof(f32) + sizeof(RGBA8) + sizeof(Vector2U_32); }

            void Write(const BasicColouredTexturedVertex& lValue)
            {
                // ARTIST 0x824042A4-0x824042EC: the vector writes address
                // the prebiased cursor at +4, +8 and +12, then colour and UV follow.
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
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Tex0UV.X();
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Tex0UV.Y();
            }
        };

        // DecFIGS CgsBasicColouredTexturedVertex.h and ARTIST 0x8228D764-0x8228D7F8.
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

            lVertexDescriptorParameters.maElements[2].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[2].mu16Pad0      = 16;
            lVertexDescriptorParameters.maElements[2].miOffset      = 0x2C23A5;
            lVertexDescriptorParameters.maElements[2].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[2].mu8UsageIndex = 6;
            lVertexDescriptorParameters.maElements[2].mu8Pad1       = 5;
            lVertexDescriptorParameters.maElements[2].mu8Usage      = 0;
        }
    };
    CGS_STATIC_ASSERT((sizeof(BasicColouredTexturedVertex) == 32), "ARTIST CPU vertex stride");
}
