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
    };
}
