#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "CgsBillboardRenderer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/ParticleSystem2d/CgsBillboardRenderer.cpp"
#include <cmath>

#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsGuiBillboardInfo.h"                 // CgsGui::BillboardInfo
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // CgsGraphics::ImRenderBuffer<V> / Im2dTransform
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG] bring-up probes                                                // CGS_ASSERT

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The three in-scope bodies of the billboard batcher:
//   Construct  @ 0x82852C38
//   Render     @ 0x828577E0  (const)
//   SetUVTable @ 0x8284F478  (private)
//
// The static CGS_ASSERT supplies __FILE__/__LINE__; the X360-baked line numbers are noted next to
// each assert for the record (they are dropped from the reproduced message strings, which are the
// verbatim X360 rodata expressions).

namespace CgsGui
{
namespace
{
    // Repack a billboard's stored RGBA colour word into the vertex colour word. The X360 swaps the
    // outermost bytes and keeps the middle two -- verbatim the pseudocode expression
    //   ((((c << 8) | BYTE2(c)) << 8 | BYTE1(c)) << 8) | HIBYTE(c)   ==  new = [b0 b2 b1 b3].
    inline u32 PackVertexColour(u32 luColour)
    {
        return (((((luColour << 8) | ((luColour >> 16) & 0xFFu)) << 8)
                 | ((luColour >> 8) & 0xFFu)) << 8) | ((luColour >> 24) & 0xFFu);
    }
}

// The shared default UV set (ARTIST .rdata 0x820E08B8, 32 bytes read from the image): the four corners of the
// texture in the same [u,v, u,v2, u2,v, u2,v2] corner order SetUVTable's grid generator emits, inset by
// 1/128 of the texture on each side: 0x3C000000 = 0.0078125 and 0x3F7E0000 = 0.9921875.
const f32 BillboardRenderer::maUVDefault[8] =
{
    0.0078125f, 0.0078125f,
    0.0078125f, 0.9921875f,
    0.9921875f, 0.0078125f,
    0.9921875f, 0.9921875f
};

// -------------------------------------------------------------------------------------------------
// SetUVTable @ 0x8284F478
// -------------------------------------------------------------------------------------------------
void BillboardRenderer::SetUVTable(s32 liFramesX, s32 liFramesY, s32 liNumFrames)
{
    miNumFrames = 0;
    mpUVTable   = 0;

    // A non-positive explicit count means "one frame per grid cell".
    if (liNumFrames <= 0)
        liNumFrames = liFramesX * liFramesY;

    CGS_ASSERT_AT(liNumFrames <= KI_MAX_ANIMFRAMES, "liNumFrames<=KI_MAX_ANIMFRAMES", CGS_ARTIST_FILE, 83); // :83

    if (liNumFrames < 0)
        liNumFrames = 0;

    miNumFrames = liNumFrames;

    // DWARF CgsBillboardRenderer.cpp:89 ud, :90 vd, :93 liUVIndex, :94 i, :96 col, :97 row, :98 u, :99 v. The PS3
    // line table (0xB758AC..0xB75B4C) keeps the one-frame arm last: ARTIST's `ble` at 0x8284F4F4 jumps to it.
    if (miNumFrames > 1)
    {
        const f32 ud = 1.0f / static_cast<f32>(liFramesX);
        const f32 vd = 1.0f / static_cast<f32>(liFramesY);

        CGS_ASSERT_AT(miNumFrames < KI_MAX_ANIMFRAMES, "miNumFrames < KI_MAX_ANIMFRAMES", CGS_ARTIST_FILE, 92); // :92

        // Emit four corner UVs (8 floats) per frame, walking the framesX x framesY grid (ARTIST stores each
        // float through its own incremented index: 0x8284F5F8..0x8284F640).
        s32 liUVIndex = 0;
        for (s32 i = 0; i < miNumFrames; ++i)
        {
            const s32 col = i % liFramesX;
            const s32 row = i / liFramesX;
            const f32 u   = ud * static_cast<f32>(col);
            const f32 v   = vd * static_cast<f32>(row);

            mafUVTab[liUVIndex++] = u;        // top-left
            mafUVTab[liUVIndex++] = v;
            mafUVTab[liUVIndex++] = u;        // bottom-left
            mafUVTab[liUVIndex++] = v + vd;
            mafUVTab[liUVIndex++] = u + ud;   // top-right
            mafUVTab[liUVIndex++] = v;
            mafUVTab[liUVIndex++] = u + ud;   // bottom-right
            mafUVTab[liUVIndex++] = v + vd;
        }

        CGS_ASSERT_AT(liUVIndex == miNumFrames * 8, "liUVIndex == miNumFrames*8", CGS_ARTIST_FILE, 107); // :107

        mpUVTable = mafUVTab;
    }
    else
    {
        // One-frame (or degenerate) table: point at the shared full-texture default.
        miNumFrames = 1;
        mpUVTable   = maUVDefault;
    }
}

// -------------------------------------------------------------------------------------------------
// Construct @ 0x82852C38
// -------------------------------------------------------------------------------------------------
void BillboardRenderer::Construct(rw::IResourceAllocator* lpAllocator, s32 liMaxBillboards,
                                  const renderengine::TextureState* lpTextureState,
                                  const renderengine::BlendState* lpBlendState,
                                  s32 liFramesX, s32 liFramesY, s32 liNumFrames)
{
    mpUVTable       = 0;          // +8
    miVertexCount   = 0;               // +0x2014
    miMaxBillboards = liMaxBillboards; // +0x200C
    mpTextureState  = lpTextureState;  // +0x2030
    mpAllocator     = lpAllocator;     // +0x2018
    mpBlendState    = lpBlendState;    // +0x2048
    miNumFrames     = 1;               // +0     (SetUVTable resets it below)
    meAnimMode      = E_REPEAT;        // +4     default playback mode

    // Allocate the owned strip vertex buffer: 120 bytes (six 20-byte vertices) per billboard,
    // 32-byte aligned, named "BillboardRenderer". The X360 builds a serialised BaseResourceDescriptors<5>
    // whose leading pool is {120*max, 32} and whose remaining pools are the identity {0, 1}; on the
    // PC rwcore <4> form the leading pool is set and the rest keep the identity default ctor. The
    // resource's first base pointer is the vertex buffer.
    // DWARF's call list for Construct (CgsBillboardRenderer.cpp:45): ResourceDescriptor::ResourceDescriptor,
    // IResourceAllocator::Allocate, ~ResourceDescriptor.
    maVertexList = reinterpret_cast<CgsGraphics::Basic2dColouredTexturedVertex*>(
        lpAllocator->Allocate(rw::ResourceDescriptor(120 * liMaxBillboards, 32), "BillboardRenderer").m_baseResources[0]);

    SetUVTable(liFramesX, liFramesY, liNumFrames);
}

// -------------------------------------------------------------------------------------------------
// Render @ 0x828577E0  (const)
//
// DWARF signature: Render(CgsGraphics::Im2dRenderBuffer*, const BillboardInfo*, int) const. The X360
// passes an Im2dRenderBuffer base and reaches its command buffer at `base + 4` (an
// ImRenderBuffer<Basic2dColouredTexturedVertex>) for every command, stamping the transform on the
// base (Im2dRenderBuffer::SetTransform, which itself does +4). On the x64 gate that +4 offset is not
// load-bearing, so -- like AptRenderHandler::Render -- the parameter is reduced to the command buffer
// directly and every op (including the transform) goes through it (the committed ImRenderBuffer<V>).
// -------------------------------------------------------------------------------------------------
void BillboardRenderer::Render(
    CgsGraphics::ImRenderBuffer<CgsGraphics::Basic2dColouredTexturedVertex>* lpRenderBuffer,
    const BillboardInfo* laBillboards, s32 liNumBillboards) const
{
    // Nothing to draw, or no bound texture state -> skip entirely.
    if (liNumBillboards <= 0 || mpTextureState == 0)
        return;

    // [DIAG] NOT IN THE X360 BINARY -- boost-bar bring-up guard: a renderer whose vertex
    // carve failed (or that was never Constructed) must report, not fault on the fill below.
    if (maVertexList == 0)
    {
        static s32 siNullDiagLeft = 4;
        if (siNullDiagLeft > 0 && CgsDev::Log::gpDebugPrint != 0)
        {
            --siNullDiagLeft;
            *CgsDev::Log::gpDebugPrint << "[billboard] Render SKIPPED: null maVertexList (n="
                                       << liNumBillboards << ")\n";
        }
        return;
    }

    CGS_ASSERT_AT(liNumBillboards <= miMaxBillboards, "liNumBillboards<=miMaxBillboards", CGS_ARTIST_FILE, 173); // :173

    s32 liRenderedCount = 0;
    for (s32 liIndex = 0; liIndex < liNumBillboards; ++liIndex)
    {
        const BillboardInfo& lrBillboard = laBillboards[liIndex];
        s32 liTexFrame = lrBillboard.miTextureFrame;

        // Draw this billboard only when the frame index is valid: >= 0, and either the mode is not
        // E_BLANK (an animated mode remaps out-of-range frames) or the frame is already in range.
        if (liTexFrame < 0 || (meAnimMode == E_BLANK && liTexFrame >= miNumFrames))
            continue;

        // Remap an out-of-range frame per the playback mode.
        if (liTexFrame >= miNumFrames)
        {
            switch (meAnimMode)
            {
            case E_BLANK:
                CGS_ASSERT_AT(false, "false", CGS_ARTIST_FILE, 197); // :197 (a blank billboard should never reach here)
                break;
            case E_REPEAT:
                liTexFrame %= miNumFrames;
                break;
            case E_CLAMP:
                liTexFrame = miNumFrames - 1;
                break;
            case E_SHUTTLE:
            {
                const s32 liPeriod = 2 * miNumFrames - 2;
                liTexFrame %= liPeriod;
                if (liTexFrame >= miNumFrames)
                    liTexFrame = liPeriod - liTexFrame;
                break;
            }
            default:
                break;
            }
        }

        CGS_ASSERT_AT(liTexFrame >= 0 && liTexFrame < miNumFrames,
                   "TexFrame >= 0 && TexFrame < miNumFrames", CGS_ARTIST_FILE, 209); // :209

        const f32* lpUV = &mpUVTable[8 * liTexFrame];

        // The four real corners of this quad occupy the leading four vertices of this billboard's
        // six-vertex block (the trailing two are filled as degenerate strip bridges below / by the
        // next drawn billboard). Stride is six vertices per drawn billboard.
        CgsGraphics::Basic2dColouredTexturedVertex* lpQuad = &maVertexList[6 * liRenderedCount];

        const f32 lfPosX     = lrBillboard.mv2Pos.mV.v[0];
        const f32 lfPosY     = lrBillboard.mv2Pos.mV.v[1];
        const f32 lfSizeX    = lrBillboard.mv2Size.mV.v[0];
        const f32 lfSizeY    = lrBillboard.mv2Size.mV.v[1];
        const f32 lfRotation = lrBillboard.mfRotation;
        const u32 luColour   = PackVertexColour(lrBillboard.mcDiffuse.m_rgba);

        // Half-extents rotated into screen space. The unrotated case skips the trig (and uses exact
        // zeros for the cross terms). lfDx/lfDy are the along-axis half-extents, lfSx/lfSy the
        // cross-axis ones; the corner formulas below combine them (matching the X360 add/sub tree).
        f32 lfDx, lfDy, lfSx, lfSy;
        if (lfRotation == 0.0f)
        {
            lfDx = lfSizeX *  0.5f;
            lfDy = lfSizeY * -0.5f;
            lfSx = 0.0f;
            lfSy = 0.0f;
        }
        else
        {
            const f32 lfHalfCos = static_cast<f32>(std::cos(-static_cast<f64>(lfRotation))) * 0.5f;
            const f32 lfHalfSin = static_cast<f32>(std::sin(-static_cast<f64>(lfRotation))) * 0.5f;
            lfDx = lfSizeX * lfHalfCos;
            lfDy = -(lfSizeY * lfHalfCos);
            lfSx = -(lfSizeX * lfHalfSin);
            lfSy = -(lfSizeY * lfHalfSin);
        }

        // Corner 0 (top-left) .. corner 3 (bottom-right).
        lpQuad[0].mv2Pos.x = (lfPosX - lfDx) - lfSy;
        lpQuad[0].mv2Pos.y = (lfPosY + lfDy) + lfSx;
        lpQuad[1].mv2Pos.x = (lfPosX + lfSy) - lfDx;
        lpQuad[1].mv2Pos.y = (lfPosY - lfDy) + lfSx;
        lpQuad[2].mv2Pos.x = (lfPosX + lfDx) - lfSy;
        lpQuad[2].mv2Pos.y = (lfPosY - lfSx) + lfDy;
        lpQuad[3].mv2Pos.x = (lfPosX + lfSy) + lfDx;
        lpQuad[3].mv2Pos.y = (lfPosY - lfSx) - lfDy;

        // Colour (the packed word is stored straight into the vertex's RGBA8 slot) + corner UVs.
        for (s32 liCorner = 0; liCorner < 4; ++liCorner)
            reinterpret_cast<u32&>(lpQuad[liCorner].mv4Colour) = luColour;

        lpQuad[0].mv2Tex0UV.x = lpUV[0]; lpQuad[0].mv2Tex0UV.y = lpUV[1];
        lpQuad[1].mv2Tex0UV.x = lpUV[2]; lpQuad[1].mv2Tex0UV.y = lpUV[3];
        lpQuad[2].mv2Tex0UV.x = lpUV[4]; lpQuad[2].mv2Tex0UV.y = lpUV[5];
        lpQuad[3].mv2Tex0UV.x = lpUV[6]; lpQuad[3].mv2Tex0UV.y = lpUV[7];

        // Stitch this quad into the strip: fill the previous billboard's two trailing vertices with
        // degenerate bridge vertices (dup of the previous quad's last corner, then dup of this quad's
        // first corner). Only after the first drawn billboard.
        if (liRenderedCount > 0)
        {
            lpQuad[-2] = lpQuad[-3];  // prev block slot 4 = prev quad's last corner (corner 3)
            lpQuad[-1] = lpQuad[0];   // prev block slot 5 = this quad's first corner (corner 0)
        }

        ++liRenderedCount;
    }

    if (liRenderedCount <= 0)
        return;

    // Submit the assembled triangle strip. Open a rendering block only if the buffer was not already
    // inside one (and close it symmetrically). The strip has (6 * drawn - 2) vertices: six per drawn
    // billboard minus the last block's two unused bridge slots.
    const bool lbWasInRenderingBlock = lpRenderBuffer->IsInARenderingBlock();
    if (!lbWasInRenderingBlock)
        lpRenderBuffer->BeginRendering();

    lpRenderBuffer->SetState(mpTextureState);
    lpRenderBuffer->SetState(mpBlendState);
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
    lpRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());

    lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), // PRIMITIVETYPE_TRIANGLESTRIPS
                           maVertexList, static_cast<u32>(6 * liRenderedCount - 2));

    if (!lbWasInRenderingBlock)
        lpRenderBuffer->EndRendering();
}
}

#undef CGS_ARTIST_FILE
