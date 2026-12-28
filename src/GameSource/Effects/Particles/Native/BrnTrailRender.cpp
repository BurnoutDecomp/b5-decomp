// ============================================================================
// GameSource/Effects/Particles/Native/BrnTrailRender.cpp
//
// BrnParticle::Native::TrailRenderer -- draws the active skid TrailEmitters of
// one trail type as one immediate-mode triangle strip of BrnGraphics::SkidVertex.
// Reconstructed store-for-store from the X360 ARTIST asm:
//
//   TrailRenderer::BeginRender @0x82284468
//   TrailRenderer::Render      @0x82295930
//   Construct / Update / EndRender -- inlined into ParticleModule::Prepare
//     @0x8229BEA0, ParticleModule::BuildLionVertexBuffers @0x8228AC20 and
//     TrailSystem::Render @0x82295C58 respectively.
//
// HOW A MARK IS DRAWN, as the asm has it:
//   * each segment becomes TWO SkidVertex: pos + tangent * half and
//     pos - tangent * half (kvHalfTrailSize == 0.125 m, so marks are 0.25 m
//     wide), uv = (segment index, 0) and (segment index, 1) -- the texture
//     repeats once per segment along the strip;
//   * the vertex TIME lane is the segment's age fraction
//     min((now - timeLaid) * kvOneOverTrailBaseLife, 1) with the base life
//     10 s (the same 10 s TrailSystem::EndOfFrame releases at) -- the skid
//     vertex program lerps gStartColour -> gEndColour by it;
//   * the vertex ALPHA lane is the segment's skid strength -- the program
//     multiplies the lerped alpha by it;
//   * emitters are batched into one strip of up to 256 vertices: the first
//     vertex of every emitter is written TWICE and its last vertex is
//     repeated after the loop, so consecutive emitters join through
//     degenerate triangles (the 2 * (segments + 1) vertex budget check);
//   * gStartColour / gEndColour are the type's TrailParams with RGB scaled by
//     the frame's white level (alpha untouched).
// ============================================================================

#include "GameSource/Effects/Particles/Native/BrnTrailRender.h"
#include "GameSource/Effects/Particles/Native/BrnTrailSystem.h"        // TrailEmitter / TrailParams
#include "GameSource/Effects/Particles/Native/BrnIm3dSkidsRenderer.h"  // BrnGraphics::Im3dSkidsRenderer
#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                             // rw::math::vpu::{operator+,operator*}
#define CGS_ARTIST_FILE_CGSIMRENDERER_H "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h"

namespace BrnParticle
{
namespace Native
{
    // ---- BrnTrailRender.cpp:31-34 (DWARF) -----------------------------------------------
    // kvHalfTrailSize / kvMinusHalfTrailSize / krTrailBaseLife / kvOneOverTrailBaseLife.
    //
    // ⭐ THE FLAG THAT STOOD HERE IS DISCHARGED (2026-09-15, issue #21). The three vectors
    // are dynamically-initialised .data objects that read 0.0 straight out of the image, and
    // this banner used to carry the DecFIGS values plus an INFERRED +/- assignment ("the
    // .data order is the DWARF declaration order REVERSED ... FLAG: the +/- assignment rests
    // on that inference"). The CRT-init thunks are now HOMED in the X360 image
    // (tools/re/findinit.py + ppcdis.py) and they settle it -- the inference was BACKWARDS:
    //
    //   0x82C4AEA8  lfs f0,[0x82004014] (== 0.1)   ; vspltw ; stvx -> unk_82FAB920
    //   0x82C4AE48  lfs f0,[0x82004010] (== 0.125) ; x/y/z lanes, w = 0 ; stvx -> unk_82FAB930
    //   0x82C4AE80  vspltisw v0,-1 ; vslw v0,v0,v0 (== 0x80000000 splat) ;
    //               lvx v13,[unk_82FAB930] ; vxor v0,v13,v0 ; stvx -> unk_82FAB940
    //
    // so unk_82FAB920 == 0.1 (1/life), unk_82FAB930 == +0.125 and unk_82FAB940 == -0.125
    // (the sign-flipped COPY of 930, which is why it is the one the DWARF calls
    // kvMinusHalfTrailSize). Render @0x82295930 loads v123 <- 920, v122 <- 940, v121 <- 930
    // (0x82295A30/0x82295A3C/0x82295A48), and BOTH extrude blocks pair the MINUS edge with
    // uv.y == 0:
    //   segment 0   @0x82295B38  vmr128 v10,v122 ; vmaddcfp128 v10 = tangent*v10 + pos   (-half)
    //               @0x82295B40  vmaddfp128 v12 = tangent*v121 + pos                     (+half)
    //               @0x82295B4C  stvx v10 -> vertex[i].pos with uv v0   (uv.y == 0)
    //               @0x82295B68  stvx v12 -> vertex[i+2].pos with uv v0 + {0,1,0,0}
    //   segments 1+ @0x82295BC4/0x82295BC8 the same two products, then
    //               @0x82295BD8 stvx v10 (-half) with uv.y == 0 and
    //               @0x82295BE8 stvx v12 (+half) with uv.y == 1.
    // The tree had the two swapped, which mirrors the tread texture's V across the strip and
    // reverses the winding. Cull is none for this pass so the silhouette was unaffected --
    // which is exactly why only the image could settle it.
    //
    // DWARF declares them in BrnParticle::Native itself (not in an anonymous namespace). _cinit slots 0x82CD032C / 0x82CD0330 / 0x82CD0334:
    //   kvHalfTrailSize         thunk 0x82C4AE48 -> unk_82FAB930, (0.125, 0.125, 0.125, 0), 0.125 = 0x82004010
    //   kvMinusHalfTrailSize    thunk 0x82C4AE80 -> unk_82FAB940, the sign-flipped copy of kvHalfTrailSize
    //   kvOneOverTrailBaseLife  thunk 0x82C4AEA8 -> unk_82FAB920, splat(0.1 = 0x82004014) = 1 / krTrailBaseLife
    const ::Vector3  kvHalfTrailSize(0.125f, 0.125f, 0.125f);
    const ::Vector3  kvMinusHalfTrailSize = -kvHalfTrailSize;
    const VecFloat   kvOneOverTrailBaseLife(1.0f / krTrailBaseLife);

    namespace
    {
        // The strip scratch the X360 fills on the stack (var_20F0, 0x2000 bytes == 256 vertices)
        // and the flush threshold (`cmpwi 0x100` @0x82295A94).

        // renderengine::PrimitiveType 6 -- the triangle strip both Render calls submit
        // (`li r4, 6` @0x82295AA4 / @0x82295C3C). The enum is external (CgsImRenderer.h:18).
        const s32 KI_PRIMITIVE_TRIANGLE_STRIP = 6;


    }

    // =========================================================================================
    void TrailRenderer::Construct(CgsMemory::HeapMalloc* lpHeapMalloc, BrnGraphics::Im3dSkidsRenderer* lpRenderer)
    {
        (void)lpHeapMalloc;   // not read by the X360 body
        mpRenderer = lpRenderer;
    }

    // =========================================================================================
    void TrailRenderer::Update(f32 lfCurrentTime, Matrix44::InParam lViewProjMatrix)
    {
        mfCurrentTime         = lfCurrentTime;
        mViewProjectionMatrix = lViewProjMatrix;
    }

    // =========================================================================================
    // TrailRenderer::BeginRender  @0x82284468
    // =========================================================================================
    void TrailRenderer::BeginRender(renderengine::Texture* lpTexture)
    {
        mpRenderer->BeginRendering();                        // ImRenderer<SkidVertex>::BeginRendering @0x8227C1E8
        mpRenderer->SetTransform(mViewProjectionMatrix);     // BeginShaderStates(this+88) + 4 x stvx128

        // sub_82276DA8(base, dword_83010F4C) / SetState(base, dword_83010F20) / sub_82276E48(base, dword_83010F3C)
        mpRenderer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOnWriteOff);
        mpRenderer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        mpRenderer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);

        mpRenderer->SetTexture(lpTexture);                   // ImRendererBase::SetTexture @0x82276EE8
    }

    // =========================================================================================
    // TrailRenderer::EndRender -- the ImRenderer<V>::EndRendering fold at the tail of
    // TrailSystem::Render @0x82295C58 (`mgpActiveRenderer == this` at CgsImRenderer.h:645).
    // =========================================================================================
    void TrailRenderer::EndRender()
    {
        CgsGraphics::ImRendererBase* const lpBase =
            (mpRenderer != 0) ? static_cast<CgsGraphics::ImRendererBase*>(mpRenderer) : 0;
        CGS_ASSERT_AT(CgsGraphics::ImRendererBase::mgpActiveRenderer == lpBase, "mgpActiveRenderer == this", CGS_ARTIST_FILE_CGSIMRENDERER_H, 645);
        CgsGraphics::ImRendererBase::mgpActiveRenderer = 0;
    }

    // =========================================================================================
    // TrailRenderer::Render  @0x82295930
    //   r3 = this, r4 = lppEmitter, r5 = lnEmitterCount, r6 = lpParams, r7 = lu8TrailTypeID
    //   (not read), f1 = lfWhiteLevel.
    // =========================================================================================
    void TrailRenderer::Render(TrailEmitter** lppEmitter, s32 lnEmitterCount, TrailParams* lpParams,
                               s8 lu8TrailTypeID, const f32 lfWhiteLevel)
    {
        s32           lnBufferSize;     // DWARF :100
        s32           lnEmitterIndex;   // DWARF :101
        TrailEmitter* lpEmitter;        // DWARF :102

        VecFloat lvfCurrentTime(mfCurrentTime);   // DWARF :104

        const ::Vector4 lColourScale(lfWhiteLevel, lfWhiteLevel, lfWhiteLevel, 1.0f);   // DWARF :106
        const ::Vector4 lStartColour(lpParams->mStartColour.red, lpParams->mStartColour.green, lpParams->mStartColour.blue, lpParams->mStartColour.alpha);
        const ::Vector4 lEndColour(lpParams->mEndColour.red, lpParams->mEndColour.green, lpParams->mEndColour.blue, lpParams->mEndColour.alpha);

        mpRenderer->SetBlendStartColour(lStartColour * lColourScale);
        mpRenderer->SetBlendEndColour(lEndColour * lColourScale);

        const int               liMaxNumVerts  = 256;   // DWARF :115
        int                     liNumVertsUsed = 0;     // DWARF :116
        BrnGraphics::SkidVertex lVerts[liMaxNumVerts];

        const VecFloat  lvZero               = rw::math::vpu::GetVecFloat_Zero();   // DWARF :120
        const VecFloat  lvOne                = rw::math::vpu::GetVecFloat_One();
        const ::Vector4 lv0100               = rw::math::vpu::GetVector4_YAxis();
        const VecFloat  lvfOneOverBaseLife   = kvOneOverTrailBaseLife;   // 0x82FAB920
        const ::Vector3 lvMinusHalfTrailSize = kvMinusHalfTrailSize;     // 0x82FAB940
        const ::Vector3 lvHalfTrailSize      = kvHalfTrailSize;          // 0x82FAB930

        for (lnEmitterIndex = 0; lnEmitterIndex < lnEmitterCount; ++lnEmitterIndex, ++lppEmitter)   // PS3 :127; the pointer walks (0x82295C20)
        {
            lpEmitter    = *lppEmitter;
            lnBufferSize = lpEmitter->mn8NumSegments;

            if (lnBufferSize >= 2)   // PS3 :133
            {
                if (liNumVertsUsed + (lnBufferSize + 1) * 2 > liMaxNumVerts)   // PS3 :136
                {
                    mpRenderer->Render(static_cast<renderengine::PrimitiveType>(KI_PRIMITIVE_TRIANGLE_STRIP), lVerts, liNumVertsUsed);
                    liNumVertsUsed = 0;
                }

                ::Vector3 lPosition         = lpEmitter->mpCurrentSegments->ReadSegmentPosition(0);   // DWARF :143
                ::Vector3 lTangent          = lpEmitter->mpCurrentSegments->ReadSegmentTangent(0);
                VecFloat  lvfTimeStamp      = lpEmitter->mpCurrentSegments->ReadSegmentTime(0);
                VecFloat  lvfTimeProportion = rw::math::vpu::Min<VecFloat>((lvfCurrentTime - lvfTimeStamp) * lvfOneOverBaseLife, lvOne);
                VecFloat  lvfStrength       = lpEmitter->mpCurrentSegments->ReadSegmentStrength(0);

                const ::Vector3 lPos = rw::math::vpu::MultAdd(lTangent, lvMinusHalfTrailSize, lPosition);   // DWARF :153
                const ::Vector4 lUvTimeAlpha0(lvZero, lvZero, lvfTimeProportion, lvfStrength);

                lVerts[liNumVertsUsed].mv3Pos         = lPos;
                lVerts[liNumVertsUsed].mv4UvTimeAlpha = lUvTimeAlpha0;
                ++liNumVertsUsed;

                lVerts[liNumVertsUsed].mv3Pos         = lPos;
                lVerts[liNumVertsUsed].mv4UvTimeAlpha = lUvTimeAlpha0;
                ++liNumVertsUsed;

                lVerts[liNumVertsUsed].mv3Pos         = rw::math::vpu::MultAdd(lTangent, lvHalfTrailSize, lPosition);
                lVerts[liNumVertsUsed].mv4UvTimeAlpha = lUvTimeAlpha0 + lv0100;
                ++liNumVertsUsed;

                s32      lnIndex  = 1;       // DWARF :169
                VecFloat lvfIndex = lvOne;   // DWARF :170

                do   // PS3 :172
                {
                    ::Vector3 lPosition         = lpEmitter->mpCurrentSegments->ReadSegmentPosition(lnIndex);   // DWARF :175
                    ::Vector3 lTangent          = lpEmitter->mpCurrentSegments->ReadSegmentTangent(lnIndex);
                    VecFloat  lvfTimeStamp      = lpEmitter->mpCurrentSegments->ReadSegmentTime(lnIndex);
                    VecFloat  lvfTimeProportion = rw::math::vpu::Min<VecFloat>((lvfCurrentTime - lvfTimeStamp) * lvfOneOverBaseLife, lvOne);
                    VecFloat  lvfStrength       = lpEmitter->mpCurrentSegments->ReadSegmentStrength(lnIndex);

                    const ::Vector4 lUvTimeAlpha(lvfIndex, lvZero, lvfTimeProportion, lvfStrength);   // DWARF :184

                    lVerts[liNumVertsUsed].mv3Pos         = rw::math::vpu::MultAdd(lTangent, lvMinusHalfTrailSize, lPosition);   // PS3 :187
                    lVerts[liNumVertsUsed].mv4UvTimeAlpha = lUvTimeAlpha;
                    ++liNumVertsUsed;

                    lVerts[liNumVertsUsed].mv3Pos         = rw::math::vpu::MultAdd(lTangent, lvHalfTrailSize, lPosition);        // PS3 :192
                    lVerts[liNumVertsUsed].mv4UvTimeAlpha = lUvTimeAlpha + lv0100;
                    ++liNumVertsUsed;

                    ++lnIndex;           // PS3 :196
                    lvfIndex += lvOne;
                } while (lnIndex < lnBufferSize);

                lVerts[liNumVertsUsed].mv3Pos         = lVerts[liNumVertsUsed - 1].mv3Pos;   // PS3 :202
                lVerts[liNumVertsUsed].mv4UvTimeAlpha = lVerts[liNumVertsUsed - 1].mv4UvTimeAlpha;
                ++liNumVertsUsed;
            }
        }

        if (liNumVertsUsed > 0)   // PS3 :210
        {
            mpRenderer->Render(static_cast<renderengine::PrimitiveType>(KI_PRIMITIVE_TRIANGLE_STRIP), lVerts, liNumVertsUsed);
        }
    }

}
}

#undef CGS_ARTIST_FILE_CGSIMRENDERER_H
