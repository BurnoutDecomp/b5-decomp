#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredVertex.h"   // Basic2dColouredVertex::Vector2, RGBA8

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

        // DecFIGS CgsBasic2dColouredTexturedVertex.h and ARTIST 0x827F8BF4-0x827F8C80.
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
            lVertexDescriptorParameters.maElements[1].mu8Pad1       = 10;
            lVertexDescriptorParameters.maElements[1].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[1].mu8UsageIndex = 4;

            lVertexDescriptorParameters.maElements[2].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[2].mu16Pad0      = 12;
            lVertexDescriptorParameters.maElements[2].miOffset      = 0x2C23A5;
            lVertexDescriptorParameters.maElements[2].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[2].mu8Pad1       = 5;
            lVertexDescriptorParameters.maElements[2].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[2].mu8UsageIndex = 6;
        }
    };
}
