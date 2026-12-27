#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/drvvertexiterator.h"   // VertexIteratorBaseClass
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

        // DWARF _compile/BrnGraphicsUnity.cpp:5960 / :5964. ARTIST 0x82404A08..0x82404A34: the cursor goes one word further before each of
        // the two floats and the colour.
        struct VertexIterator : public renderengine::VertexIteratorBaseClass
        {
            u32 GetStride() { return sizeof(Basic2dColouredVertex); }

            void Write(const Basic2dColouredVertex& lValue)
            {
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Pos.X();
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Pos.Y();
                m_dest = static_cast<u8*>(m_dest) + sizeof(RGBA8);
                *static_cast<RGBA8*>(m_dest) = lValue.mv4Colour;
            }
        };

        // DecFIGS CgsBasic2dColouredVertex.h and ARTIST 0x827F8E54-0x827F8EB8.
        static void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& lVertexDescriptorParameters)
        {
            lVertexDescriptorParameters.SetElementStream(0, 0);
            lVertexDescriptorParameters.SetElementOffset(0, 0);
            lVertexDescriptorParameters.SetElementFormat(0, renderengine::VERTEXFORMAT_FLOAT2);
            lVertexDescriptorParameters.SetElementType(0, renderengine::VertexDescriptor::ELEMENTTYPE_XYZ);
            lVertexDescriptorParameters.maElements[0].mu8Type  = D3DDECLMETHOD_DEFAULT;
            lVertexDescriptorParameters.maElements[0].mu8Pad1  = D3DDECLUSAGE_POSITION;
            lVertexDescriptorParameters.maElements[0].mu8Usage = 0;

            lVertexDescriptorParameters.SetElementStream(1, 0);
            lVertexDescriptorParameters.SetElementOffset(1, 8);
            // ARTIST 0x827F8EA0 / 0x827F8EA4: 0x14C86 is the SDK's RGBA swizzle,
            // also handled by VertexFormatGetStride at 0x82B61310.
            lVertexDescriptorParameters.SetElementFormat(1, static_cast<renderengine::VertexFormat>(
                MAKED3DDECLTYPE(GPUVERTEXFORMAT_8_8_8_8, GPUENDIAN_8IN32, GPUVERTEXSIGN_UNSIGNED,
                               GPUNUMFORMAT_FRACTION, GPUSWIZZLE_RGBA)));
            lVertexDescriptorParameters.SetElementType(1, renderengine::VertexDescriptor::ELEMENTTYPE_VERTEXCOLOR);
            lVertexDescriptorParameters.maElements[1].mu8Type  = D3DDECLMETHOD_DEFAULT;
            lVertexDescriptorParameters.maElements[1].mu8Pad1  = D3DDECLUSAGE_COLOR;
            lVertexDescriptorParameters.maElements[1].mu8Usage = 0;
        }
    };
}
