#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "CgsBillboardRenderer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/ParticleSystem2d/CgsBillboardRenderer.cpp"
#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsGuiBillboardInfo.h"                 // CgsGui::BillboardInfo
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // CgsGraphics::ImRenderBuffer<V> / Im2dTransform
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h"       // Im2dRenderBuffer
#include "rw/math/fpu/scalar_operation.h"                                                           // rw::math::fpu::Cos / Sin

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
    // PS3 line table: :52 allocator, :53 maximum, :55 texture, :56 blend, :58..:61 the four defaults.
    mpAllocator     = lpAllocator;     // +0x2018
    miMaxBillboards = liMaxBillboards; // +0x200C

    mpTextureState  = lpTextureState;  // +0x2030
    mpBlendState    = lpBlendState;    // +0x2048

    miNumFrames     = 1;               // +0     (SetUVTable resets it below)
    meAnimMode      = E_REPEAT;        // +4     default playback mode
    mpUVTable       = 0;               // +8
    miVertexCount   = 0;               // +0x2014

    // Allocate the owned strip vertex buffer: 120 bytes (six 20-byte vertices) per billboard,
    // 32-byte aligned, named "BillboardRenderer". The X360 builds a serialised BaseResourceDescriptors<5>
    // whose leading pool is {120*max, 32} and whose remaining pools are the identity {0, 1}; on the
    // PC rwcore <4> form the leading pool is set and the rest keep the identity default ctor. The
    // resource's first base pointer is the vertex buffer.
    // DWARF's call list for Construct (CgsBillboardRenderer.cpp:45): ResourceDescriptor::ResourceDescriptor,
    // IResourceAllocator::Allocate, ~ResourceDescriptor.
    maVertexList = reinterpret_cast<CgsGraphics::Basic2dColouredTexturedVertex*>(
        mpAllocator->Allocate(rw::ResourceDescriptor(120 * liMaxBillboards, 32), "BillboardRenderer").m_baseResources[0]);

    SetUVTable(liFramesX, liFramesY, liNumFrames);
}

// -------------------------------------------------------------------------------------------------
// Render @ 0x828577E0  (const)
//
// DWARF CgsBillboardRenderer.cpp:163 (locals :178..:286); the statements follow the PS3 line table. Six vertices per drawn
// billboard: the quad's four corners, then the two degenerate vertices that bridge to the next quad of the strip.
// -------------------------------------------------------------------------------------------------
void BillboardRenderer::Render(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer,
                               const BillboardInfo* laBillboards, s32 liNumBillboards) const
{
    if (liNumBillboards <= 0 || mpTextureState == 0)
        return;

    CGS_ASSERT_AT(liNumBillboards <= miMaxBillboards, "liNumBillboards<=miMaxBillboards", CGS_ARTIST_FILE, 173); // :173

    s32 liRenderedParticleIndex = 0;

    for (s32 i = 0; i < liNumBillboards; ++i)
    {
        const BillboardInfo& Billboard = laBillboards[i];
        const CgsGraphics::Basic2dColouredVertex::Vector2 lv2BillboardPos(Billboard.mv2Pos.X(), Billboard.mv2Pos.Y());
        const CgsGraphics::Basic2dColouredVertex::Vector2 lv2BillboardSize(Billboard.mv2Size.X(), Billboard.mv2Size.Y());

        s32 TexFrame = Billboard.miTextureFrame;
        bool bOutOfRange = TexFrame >= miNumFrames;
        bool bBlank = (TexFrame < 0) || (meAnimMode == E_BLANK && bOutOfRange);

        if (!bBlank)
        {
            if (bOutOfRange)
            {
                switch (meAnimMode)
                {
                case E_BLANK:
                    CGS_FAIL_AT("false", CGS_ARTIST_FILE, 197); // :197 (a blank billboard never reaches this)
                    break;
                case E_REPEAT:
                    TexFrame = TexFrame % miNumFrames;
                    break;
                case E_CLAMP:
                    TexFrame = miNumFrames - 1;
                    break;
                case E_SHUTTLE:
                {
                    const int RepeatEvery = miNumFrames * 2 - 2;
                    TexFrame = TexFrame % RepeatEvery;
                    if (TexFrame >= miNumFrames)
                        TexFrame = RepeatEvery - TexFrame;
                    break;
                }
                }
            }

            CGS_ASSERT_AT(TexFrame >= 0 && TexFrame < miNumFrames,
                       "TexFrame >= 0 && TexFrame < miNumFrames", CGS_ARTIST_FILE, 209); // :209

            const f32* uv = &mpUVTable[TexFrame * 8];

            CgsGraphics::Basic2dColouredTexturedVertex* QuadVert = &maVertexList[liRenderedParticleIndex * 6];

            // The two half-axes of the quad: (lfX1, lfY1) along its width, (lfX2, lfY2) along its height.
            f32 lfX1;
            f32 lfX2;
            f32 lfY1;
            f32 lfY2;

            if (Billboard.mfRotation == 0.0f)
            {
                lfX1 = lv2BillboardSize.X() * 0.5f;
                lfY1 = 0.0f;
                lfX2 = 0.0f;
                lfY2 = lv2BillboardSize.Y() * -0.5f;
            }
            else
            {
                f32 dx = rw::math::fpu::Cos(-Billboard.mfRotation) * 0.5f;
                f32 dy = rw::math::fpu::Sin(-Billboard.mfRotation) * 0.5f;

                lfX1 = lv2BillboardSize.X() * dx;
                lfY1 = lv2BillboardSize.X() * -dy;
                lfX2 = lv2BillboardSize.Y() * -dy;
                lfY2 = lv2BillboardSize.Y() * -dx;
            }

            QuadVert[0].mv2Pos.x = lv2BillboardPos.X() - lfX1 - lfX2;
            QuadVert[0].mv2Pos.y = lv2BillboardPos.Y() + lfY2 + lfY1;
            QuadVert[0].mv4Colour = renderengine::RGBA8(Billboard.mcDiffuse);
            QuadVert[0].mv2Tex0UV.x = uv[0];
            QuadVert[0].mv2Tex0UV.y = uv[1];

            QuadVert[1].mv2Pos.x = lv2BillboardPos.X() + lfX2 - lfX1;
            QuadVert[1].mv2Pos.y = lv2BillboardPos.Y() - lfY2 + lfY1;
            QuadVert[1].mv4Colour = renderengine::RGBA8(Billboard.mcDiffuse);
            QuadVert[1].mv2Tex0UV.x = uv[2];
            QuadVert[1].mv2Tex0UV.y = uv[3];

            QuadVert[2].mv2Pos.x = lv2BillboardPos.X() + lfX1 - lfX2;
            QuadVert[2].mv2Pos.y = lv2BillboardPos.Y() - lfY1 + lfY2;
            QuadVert[2].mv4Colour = renderengine::RGBA8(Billboard.mcDiffuse);
            QuadVert[2].mv2Tex0UV.x = uv[4];
            QuadVert[2].mv2Tex0UV.y = uv[5];

            QuadVert[3].mv2Pos.x = lv2BillboardPos.X() + lfX2 + lfX1;
            QuadVert[3].mv2Pos.y = lv2BillboardPos.Y() - lfY1 - lfY2;
            QuadVert[3].mv4Colour = renderengine::RGBA8(Billboard.mcDiffuse);
            QuadVert[3].mv2Tex0UV.x = uv[6];
            QuadVert[3].mv2Tex0UV.y = uv[7];

            // Bridge from the previous quad: its last corner again, then this quad's first corner.
            if (liRenderedParticleIndex > 0)
            {
                QuadVert[-2] = QuadVert[-3];
                QuadVert[-1] = QuadVert[0];
            }

            ++liRenderedParticleIndex;
        }
    }

    if (liRenderedParticleIndex > 0)
    {
        bool lbIsInARenderingBlock = lpIm2dRenderBuffer->IsInARenderingBlock();
        if (!lbIsInARenderingBlock)
        {
            lpIm2dRenderBuffer->BeginRendering();
        }

        lpIm2dRenderBuffer->SetState(mpTextureState);
        lpIm2dRenderBuffer->SetState(mpBlendState);
        lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
        lpIm2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());

        s32 liNumVerts = liRenderedParticleIndex * 6 - 2;
        lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), maVertexList, liNumVerts);

        if (!lbIsInARenderingBlock)
        {
            lpIm2dRenderBuffer->EndRendering();
        }
    }
}
}

#undef CGS_ARTIST_FILE
