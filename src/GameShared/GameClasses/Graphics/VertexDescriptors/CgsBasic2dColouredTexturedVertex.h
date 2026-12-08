#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredVertex.h"   // Basic2dColouredVertex::Vector2, RGBA8
#include "SDKs/RenderEngineClub/MAIN/components/src/drvvertexiterator.h"

// CgsGraphics::Basic2dColouredTexturedVertex - the screen-space vertex used by the
// immediate-mode 2D renderer: a position, a packed RGBA8 colour, and one UV set.
// Layout from the DecFIGS DWARF (CgsBasic2dColouredTexturedVertex.h).
namespace CgsGraphics
{
    struct Basic2dColouredTexturedVertex
    {
        // DWARF :46 / :48 `Basic2dColouredVertex::Vector2 mv2Pos` / `mv2Tex0UV`, :47 `RGBA8 mv4Colour`.
        Basic2dColouredVertex::Vector2 mv2Pos;
        RGBA8   mv4Colour;
        Basic2dColouredVertex::Vector2 mv2Tex0UV;

        // DecFIGS CgsBasic2dColouredTexturedVertex.h:111-152. ARTIST 0x823C7240-0x823C7284
        // advances the SDK iterator's prebiased cursor through four float lanes and one colour word.
        struct VertexIterator : public renderengine::VertexIteratorBaseClass
        {
            u32 GetStride() { return sizeof(Basic2dColouredTexturedVertex); }

            void Write(const Basic2dColouredTexturedVertex& lValue)
            {
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Pos.X();
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Pos.Y();
                m_dest = static_cast<u8*>(m_dest) + sizeof(RGBA8);
                *static_cast<RGBA8*>(m_dest) = lValue.mv4Colour;
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Tex0UV.X();
                m_dest = static_cast<u8*>(m_dest) + sizeof(f32);
                *static_cast<f32*>(m_dest) = lValue.mv2Tex0UV.Y();
            }
        };

        // DecFIGS CgsBasic2dColouredTexturedVertex.h and ARTIST 0x827F8BF4-0x827F8C80.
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
            // ARTIST 0x827F8C2C / 0x827F8C34: 0x14C86 is the SDK's RGBA swizzle,
            // also handled by VertexFormatGetStride at 0x82B61310.
            lVertexDescriptorParameters.SetElementFormat(1, static_cast<renderengine::VertexFormat>(
                MAKED3DDECLTYPE(GPUVERTEXFORMAT_8_8_8_8, GPUENDIAN_8IN32, GPUVERTEXSIGN_UNSIGNED,
                               GPUNUMFORMAT_FRACTION, GPUSWIZZLE_RGBA)));
            lVertexDescriptorParameters.SetElementType(1, renderengine::VertexDescriptor::ELEMENTTYPE_VERTEXCOLOR);
            lVertexDescriptorParameters.maElements[1].mu8Type  = D3DDECLMETHOD_DEFAULT;
            lVertexDescriptorParameters.maElements[1].mu8Pad1  = D3DDECLUSAGE_COLOR;
            lVertexDescriptorParameters.maElements[1].mu8Usage = 0;

            lVertexDescriptorParameters.SetElementStream(2, 0);
            lVertexDescriptorParameters.SetElementOffset(2, 12);
            lVertexDescriptorParameters.SetElementFormat(2, renderengine::VERTEXFORMAT_FLOAT2);
            lVertexDescriptorParameters.SetElementType(2, renderengine::VertexDescriptor::ELEMENTTYPE_TEX0);
            lVertexDescriptorParameters.maElements[2].mu8Type  = D3DDECLMETHOD_DEFAULT;
            lVertexDescriptorParameters.maElements[2].mu8Pad1  = D3DDECLUSAGE_TEXCOORD;
            lVertexDescriptorParameters.maElements[2].mu8Usage = 0;
        }
    };
}
