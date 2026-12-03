#pragma once

#include "BrnCommonTypes.h"  // Matrix44 (rw::math::vpu::Matrix44)
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"  // rw::math::vpu::operator*(Matrix44, Matrix44)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"            // CgsGraphics::ImRenderer<V>
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredVertex.h"  // CgsGraphics::BasicColouredVertex
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"  // CgsGraphics::BasicColouredTexturedVertex (Im3d)
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsPositionOnlyVertex.h" // CgsGraphics::PositionOnlyVertex
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"  // renderengine::ProgramVariableHandle
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"

// ARTIST bakes this header's path into the asserts of the inline mask functions below
// (Im3d::PushMask :374, PopMask :407), e.g. CgsGraphics::Im3d::PushMask 0x827DCF78 (string 0x820CE5A8).
#define CGS_ARTIST_CGSIM3D_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsIm3d.h"

namespace CgsGraphics
{
    // DWARF CgsIm3d.h:56. The three transform members are header-inline (definitions :293 / :318 below);
    // the PS3 DWARF names the parameters lViewProjectionMatrix / lModelToWorldMatrix and types them
    // `const rw::math::vpu::Matrix44 &` (the PS3 compile-unit dumps), the same reference ARTIST's call
    // sites pass (Im3d::PushMask 0x827DCFEC `addi r4,r31,0x80` hands &mCurrentTransform over without a copy).
    template <typename V>
    struct Im3dBase : public ImRenderer<V>
    {
        void SetTransform(Matrix44::InParam lViewProjectionMatrix);
        void SetTransform(Matrix44::InParam lModelToWorldMatrix, Matrix44::InParam lViewProjectionMatrix);

        renderengine::ProgramVariableHandle maWorldViewProjStateHandle[KI8_MAX_PROGRAMS];
        Matrix44 mCurrentTransform;
    };

    struct Im3dUntex : public Im3dBase<BasicColouredVertex>
    {
        void Construct(rw::IResourceAllocator* lpAllocator);
    };

    struct Im3dZOnly : public Im3dBase<PositionOnlyVertex>
    {
        void Construct(rw::IResourceAllocator* lpAllocator);
    };

    struct Im3d : public Im3dBase<BasicColouredTexturedVertex>
    {
        static const u32 KU_MAX_MASK_COUNT = 2;

        // DWARF CgsIm3d.h:135.
        enum EShaders
        {
            E_SHADERS_DEFAULT = 0,
            E_SHADERS_DEFAULT_MASK = 1,
            E_SHADERS_COUNT = 2
        };

        void Construct(rw::IResourceAllocator* lpAllocator);

        struct Im3dMask
        {
            struct Im3dMaskLayer
            {
                renderengine::ProgramVariableHandle mPixelMaskPositionMinMax;
                renderengine::ProgramVariableHandle mPixelMaskUVStartEnd;
                renderengine::ProgramVariableHandle mPixelMaskUVDifference;
                Vector4 mvPixelMaskPositionMinMax;
                Vector4 mvPixelMaskUVStartEnd;
                Vector4 mvPixelMaskUVDifference;
                renderengine::TextureState* mpMaskTextureState;
                renderengine::Texture* mpMaskTexture;
            };
            Im3dMaskLayer maPixelMaskHandles[2];
            renderengine::ProgramVariableHandle mPixelMaskUseHandle;
            Vector4 mvPixelMask;
        };
        Im3dMask maMask[1];
        virtual bool SetProgram(s8 li8Program);

        // DWARF CgsIm3d.h:336 / :354 (public) and :372 (protected, `Im3dVertex` = BasicColouredTexturedVertex).
        void PushMask(renderengine::TextureState* lpTextureState, const BasicColouredTexturedVertex* lpVertices);
        void PushMask(renderengine::Texture* lpTexture, const BasicColouredTexturedVertex* lpVertices);
        void PushMask(renderengine::TextureState* lpTextureState, renderengine::Texture* lpTexture,
                      const BasicColouredTexturedVertex* lpVertices);
        // DWARF CgsIm3d.h:402.
        void PopMask();

        void SaveMaskShaderConstants(const BasicColouredTexturedVertex* lpVertices,
                                     renderengine::TextureState* lpTextureState, renderengine::Texture* lpTexture);
        void SetMaskPixelShaderState();

        u32 mu32NumMasks;
    };

    // DWARF CgsIm3d.h:293 (the PS3 compile-unit dump puts the iterator local at :295). ARTIST
    // 0x8227B8A0: mCurrentTransform takes the matrix, then Write(Matrix44) stores it through the shader
    // state iterator.
    template <typename V>
    inline void Im3dBase<V>::SetTransform(Matrix44::InParam lViewProjectionMatrix)
    {
        renderengine::FloatShaderStateIterator lShaderStateIterator;
        mCurrentTransform = lViewProjectionMatrix;
        renderengine::Device::BeginShaderStates(maWorldViewProjStateHandle[this->mi8CurrentProgram], lShaderStateIterator);
        lShaderStateIterator.Write(lViewProjectionMatrix);
    }

    // DWARF CgsIm3d.h:318 (local `Matrix44 lWVPMatrix` at :320, built through operator*). ARTIST
    // 0x827DC478 keeps the product in a local and passes its address on.
    template <typename V>
    inline void Im3dBase<V>::SetTransform(Matrix44::InParam lModelToWorldMatrix, Matrix44::InParam lViewProjectionMatrix)
    {
        Matrix44 lWVPMatrix = lModelToWorldMatrix * lViewProjectionMatrix;
        SetTransform(lWVPMatrix);
    }

    // DWARF CgsIm3d.h:336 / :354: the two-argument forms forward to the protected three-argument one.
    inline void Im3d::PushMask(renderengine::TextureState* lpTextureState, const BasicColouredTexturedVertex* lpVertices)
    {
        PushMask(lpTextureState, 0, lpVertices);
    }

    inline void Im3d::PushMask(renderengine::Texture* lpTexture, const BasicColouredTexturedVertex* lpVertices)
    {
        PushMask(0, lpTexture, lpVertices);
    }

    // DWARF CgsIm3d.h:372. ARTIST Im3d::PushMask 0x827DCF78 (176 B, called twice from
    // Im3dRenderBuffer::HandleCommand 0x827E1D78): tripwire at :374, then the masked program and its
    // transform when this is the first mask, the layer constants, the count, the pixel state.
    inline void Im3d::PushMask(renderengine::TextureState* lpTextureState, renderengine::Texture* lpTexture,
                               const BasicColouredTexturedVertex* lpVertices)
    {
        CGS_ASSERT_AT(mu32NumMasks < KU_MAX_MASK_COUNT, "mu32NumMasks < V_IM3D_MAX_MASK_COUNT",
                      CGS_ARTIST_CGSIM3D_H_FILE, 374);
        if (mu32NumMasks == 0)
        {
            if (ImRenderer<BasicColouredTexturedVertex>::SetProgram(static_cast<s8>(mi8CurrentProgram + 1)))
            {
                Im3dBase<BasicColouredTexturedVertex>::SetTransform(mCurrentTransform);
            }
        }
        SaveMaskShaderConstants(lpVertices, lpTextureState, lpTexture);
        ++mu32NumMasks;
        SetMaskPixelShaderState();
    }

    // DWARF CgsIm3d.h:402 (locals li8Shader :404 and lShaderStateIterator :405; the tripwire reads
    // ARTIST line 407). ARTIST Im3d::PopMask 0x827DD028: the popped lane is cleared in every mask
    // block's flag vector, the flags are uploaded for the current shader, and the unmasked program
    // and transform come back once the last layer ends.
    inline void Im3d::PopMask()
    {
        s8 li8Shader;
        renderengine::FloatShaderStateIterator lShaderStateIterator;
        CGS_ASSERT_AT(mu32NumMasks, "mu32NumMasks", CGS_ARTIST_CGSIM3D_H_FILE, 407);
        --mu32NumMasks;
        for (li8Shader = 0; li8Shader < E_SHADERS_COUNT / 2; ++li8Shader)
        {
            maMask[li8Shader].mvPixelMask.SetComponent(mu32NumMasks, 0.0f);
        }
        li8Shader = static_cast<s8>((mi8CurrentProgram - 1) / 2);
        renderengine::Device::BeginShaderStates(maMask[li8Shader].mPixelMaskUseHandle, lShaderStateIterator);
        lShaderStateIterator.Write(maMask[li8Shader].mvPixelMask);
        if (mu32NumMasks == 0)
        {
            if (ImRenderer<BasicColouredTexturedVertex>::SetProgram(static_cast<s8>(mi8CurrentProgram - 1)))
            {
                Im3dBase<BasicColouredTexturedVertex>::SetTransform(mCurrentTransform);
            }
        }
    }

}
