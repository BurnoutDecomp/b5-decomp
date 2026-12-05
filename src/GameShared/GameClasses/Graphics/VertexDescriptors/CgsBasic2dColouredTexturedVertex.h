#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/cmn/renderengine/types.h"   // renderengine::RGBA8

// CgsGraphics::Basic2dColouredTexturedVertex - the screen-space vertex used by the
// immediate-mode 2D renderer: a position, a packed RGBA8 colour, and one UV set.
// Layout from the DecFIGS DWARF (CgsBasic2dColouredTexturedVertex.h).
namespace CgsGraphics
{
    struct Vector2 { f32 x, y; };
    // DWARF CgsBasic2dColouredTexturedVertex.h:47 `RGBA8 mv4Colour` is renderengine::RGBA8, the word-sized colour
    // ARTIST fills with RGBA8(const RGBA &) and stores as one word (RenderBackground 0x827FE5A0 / RenderBorder
    // 0x827FE730 / RenderDropShadow); the tree had a fork `struct { u8 r, g, b, a; }`.
    typedef renderengine::RGBA8 RGBA8;

    struct Basic2dColouredTexturedVertex
    {
        Vector2 mv2Pos;
        RGBA8   mv4Colour;
        Vector2 mv2Tex0UV;
    };
}
