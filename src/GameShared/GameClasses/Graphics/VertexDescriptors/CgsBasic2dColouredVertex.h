#pragma once

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/EATech/include/cmn/renderengine/types.h"   // renderengine::RGBA8
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector2Template

// CgsGraphics::Basic2dColouredVertex - the screen-space vertex used by the untextured
// immediate-mode 2D renderer (CgsGraphics::Im2dUntex). Position + packed RGBA8 colour, no UV.
//
// The X360 ImRenderer<Basic2dColouredVertex>::Render submits this vertex with a 12-byte stride
// (li r6, 0xC -> D3DDevice_BeginVertices VertexStreamZeroStride == 12), copying three dwords per
// vertex: the two position floats followed by the packed colour word. That fixes the layout as a
// 2-float position + one packed 4x8-bit colour:
//   Vector2 mv2Pos;     // +0x00 (x,y floats)
//   RGBA8   mv4Colour;  // +0x08 packed 8-bit-per-channel colour
// => 12-byte vertex (the textured sibling is 20 bytes: it carries one extra UV pair).
namespace CgsGraphics
{
    // DWARF CgsBasic2dColouredTexturedVertex.h:47 / CgsBasic2dColouredVertex.h:47 `RGBA8 mv4Colour` is the word-sized
    // renderengine::RGBA8 ARTIST fills with RGBA8(const RGBA &) and stores as one word (RenderBackground 0x827FE5A0 /
    // RenderBorder 0x827FE730 / RenderDropShadow); the tree had a fork `struct { u8 r, g, b, a; }`.
    typedef renderengine::RGBA8 RGBA8;

    struct Basic2dColouredVertex
    {
        // DWARF vector2.h:123 (printed inside this struct): the vertex's position and the textured vertex's UV pair
        // are the SDK's rw::math::fpu::Vector2Template<float>. The tree had a `struct Vector2 { f32 x, y; }` fork
        // (CgsGraphics::Vector2); every user names the SDK type through this typedef now.
        typedef rw::math::fpu::Vector2Template<float> Vector2;

        Vector2 mv2Pos;     // +0x00 (DWARF CgsBasic2dColouredVertex.h:46)
        RGBA8   mv4Colour;  // +0x08 (DWARF :47)

        // DecFIGS CgsBasic2dColouredVertex.h and ARTIST 0x827F8E54-0x827F8EB8.
        static void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& lVertexDescriptorParameters)
        {
            lVertexDescriptorParameters.maElements[0].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[0].mu16Pad0      = 0;
            lVertexDescriptorParameters.maElements[0].miOffset      = 0x2C23A5;
            lVertexDescriptorParameters.maElements[0].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Pad1       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[0].mu8UsageIndex = 1;
            lVertexDescriptorParameters.maElements[1].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[1].mu16Pad0      = 8;
            lVertexDescriptorParameters.maElements[1].miOffset      = 0x14C86;
            lVertexDescriptorParameters.maElements[1].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[1].mu8Pad1       = 0xA;
            lVertexDescriptorParameters.maElements[1].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[1].mu8UsageIndex = 4;
        }
    };
}
