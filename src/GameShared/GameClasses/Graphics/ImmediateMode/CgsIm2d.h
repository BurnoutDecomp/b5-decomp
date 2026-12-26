#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredVertex.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"   // renderengine::ProgramVariableHandle
#include "rw/math/vpu/types.h"                                                 // rw::math::vpu::Vector3 / Vector4

namespace CgsGraphics
{
    extern s32 gLastIm2dMaskRect[4];

    template <typename V>
    struct Im2dBase : public ImRenderer<V>
    {
        void Construct(rw::IResourceAllocator* lpAllocator,
                       const void* const* lapVertexProgramBinary, const u32* lauVertexProgramSize,
                       const void* const* lapPixelProgramBinary, const u32* lauPixelProgramSize,
                       s8 li8NumberPrograms);
        void SetTransform(const Im2dTransform& lTransform);
        // DWARF CgsIm2d.h (Vector2, Vector2, Vector2, float), ARTIST 0x827EF668.
        void SetTransform(rw::math::vpu::Vector2 lOrigin, rw::math::vpu::Vector2 lRight, rw::math::vpu::Vector2 lUp, float lrZ);

    protected:
        renderengine::ProgramVariableHandle maHandleOffsetXYZ[KI8_MAX_PROGRAMS];
        renderengine::ProgramVariableHandle maHandleRightUp[KI8_MAX_PROGRAMS];
        renderengine::ProgramVariableHandle maHandleColourShift[KI8_MAX_PROGRAMS];
        renderengine::ProgramVariableHandle maHandleColourScale[KI8_MAX_PROGRAMS];
        Im2dTransform mCurrentTransform;
    };

    // Both bodies are template bodies of this header (DWARF CgsIm2d.h:289): the loading screen's locals share their stack
    // slots only when its unit sees them, and ARTIST keeps that unit's copy at 0x823AC048.
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dSetTransform.inl"

    struct Im2dUntex : public Im2dBase<Basic2dColouredVertex>
    {
        void Construct(rw::IResourceAllocator* lpAllocator);
    };

    struct Im2d : public Im2dBase<Basic2dColouredTexturedVertex>
    {
        void Construct(rw::IResourceAllocator* lpAllocator);
        virtual bool SetProgram(s8 li8Program);

        // DWARF CgsIm2d.h:148. Each program pair is (shader, masked shader); SaveMaskShaderConstants walks
        // E_SHADERS_COUNT / 2 pairs through a signed index (ARTIST 0x827F07AC `cmpwi cr6, r11, 0x300`).
        enum EShaders
        {
            E_SHADERS_DEFAULT = 0,
            E_SHADERS_DEFAULT_MASK = 1,
            E_SHADERS_YUY2 = 2,
            E_SHADERS_YUY2_MASK = 3,
            E_SHADERS_YCBCR = 4,
            E_SHADERS_YCBCR_MASK = 5,
            E_SHADERS_BOOSTBAR = 6,
            E_SHADERS_BOOSTBAR_MASK = 7,
            E_SHADERS_COUNT = 8
        };

        static const u32 KU_IM2D_MAX_MASK_COUNT = 2;
        static const u32 KU_IM2D_NUM_MASK_PROGRAMS = 4;

        struct Im2dMask
        {
            struct Im2dMaskLayer
            {
                renderengine::ProgramVariableHandle mPixelMaskPositionMinMax;
                renderengine::ProgramVariableHandle mPixelMaskUVStartEnd;
                renderengine::ProgramVariableHandle mPixelMaskUVDifference;
                rw::math::vpu::Vector4                             mvPixelMaskPositionMinMax;
                rw::math::vpu::Vector4                             mvPixelMaskUVStartEnd;
                rw::math::vpu::Vector4                             mvPixelMaskUVDifference;
                renderengine::TextureState*         mpMaskTextureState;
                renderengine::Texture*              mpMaskTexture;
            };

            Im2dMaskLayer                       maPixelMaskHandles[KU_IM2D_MAX_MASK_COUNT];
            rw::math::vpu::Vector4                             mvPixelMask;
            renderengine::ProgramVariableHandle mPixelMaskUseHandle;
        };

        void PushMask(renderengine::TextureState* lpMaskTextureState,
                      renderengine::Texture* lpMaskTexture,
                      const Basic2dColouredTexturedVertex* lpaMaskVertices);
        void PopMask();
        void PushBoostBarColours(rw::math::vpu::Vector3 lvOuterColour, rw::math::vpu::Vector3 lvInnerColour);

    protected:
        void SaveMaskShaderConstants(const Basic2dColouredTexturedVertex* lpaMaskVertices,
                                     renderengine::TextureState* lpMaskTextureState,
                                     renderengine::Texture* lpMaskTexture);
        void SetMaskPixelShaderState();

        Im2dMask                            maMask[KU_IM2D_NUM_MASK_PROGRAMS];
        u32                                 mu32NumMasks;
        renderengine::ProgramVariableHandle maBoostBarOuterColours[2];
        renderengine::ProgramVariableHandle maBoostBarInnerColours[2];
    };
}

#ifndef CGS_ARTIST_CGSIM2D_H_FILE
#define CGS_ARTIST_CGSIM2D_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsIm2d.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGraphics {
inline void Im2d::SetMaskPixelShaderState()
{
    // DWARF CgsIm2d.h:419 / :420; ARTIST 0x827EC388 indexes the layer through mu32NumMasks afresh for every constant
    // (the Im3d twin, CgsIm3d.cpp, is the same body), writes through the iterator with FloatShaderStateIterator::Write and
    // steps m_dest itself between the writes.
    renderengine::FloatShaderStateIterator lShaderStateIterator;
    s8 li8Shader;

    CGS_ASSERT_AT(mu32NumMasks > 0, "mu32NumMasks > 0", CGS_ARTIST_CGSIM2D_H_FILE, 422);
    li8Shader = static_cast<s8>((mi8CurrentProgram - 1) / 2);
    renderengine::Device::BeginShaderStates(
        maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mPixelMaskPositionMinMax, lShaderStateIterator);
    lShaderStateIterator.Write(maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mvPixelMaskPositionMinMax);
    ++lShaderStateIterator.m_dest;
    renderengine::Device::BeginShaderStates(
        maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mPixelMaskUVStartEnd, lShaderStateIterator);
    lShaderStateIterator.Write(maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mvPixelMaskUVStartEnd);
    ++lShaderStateIterator.m_dest;
    renderengine::Device::BeginShaderStates(
        maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mPixelMaskUVDifference, lShaderStateIterator);
    lShaderStateIterator.Write(maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mvPixelMaskUVDifference);
    ++lShaderStateIterator.m_dest;
    renderengine::Device::BeginShaderStates(maMask[li8Shader].mPixelMaskUseHandle, lShaderStateIterator);
    lShaderStateIterator.Write(maMask[li8Shader].mvPixelMask);
    if (maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mpMaskTextureState)
    {
        SetState(maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mpMaskTextureState, mu32NumMasks);
    }
    else if (maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mpMaskTexture)
    {
        SetTexture(maMask[li8Shader].maPixelMaskHandles[mu32NumMasks - 1].mpMaskTexture, mu32NumMasks);
    }
}

inline void Im2d::PushMask(renderengine::TextureState* lpMaskTextureState,
                    renderengine::Texture* lpMaskTexture,
                    const Basic2dColouredTexturedVertex* lpaMaskVertices)
{
    // ARTIST 0x827F07EC loads the original inline assertion location.
    CGS_ASSERT_AT(mu32NumMasks < KU_IM2D_MAX_MASK_COUNT,
        "mu32NumMasks < V_IM2D_MAX_MASK_COUNT",
        "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsIm2d.h", 502);

    if (mu32NumMasks == 0
        && ImRenderer<Basic2dColouredTexturedVertex>::SetProgram(static_cast<s8>(mi8CurrentProgram + 1)))
    {
        Im2dBase<Basic2dColouredTexturedVertex>::SetTransform(mCurrentTransform);
    }

    SaveMaskShaderConstants(lpaMaskVertices, lpMaskTextureState, lpMaskTexture);
    ++mu32NumMasks;
    SetMaskPixelShaderState();
}

inline void Im2d::PopMask()
{
    // DWARF CgsIm2d.h:532 / :533, the same body as Im3d::PopMask (CgsIm3d.h): an s8 loop over the mask blocks clears the
    // popped lane through Vector4::SetComponent, then the current shader's flags go out through the iterator.
    s8 li8Shader;
    renderengine::FloatShaderStateIterator lShaderStateIterator;

    CGS_ASSERT_AT(mu32NumMasks, "mu32NumMasks", CGS_ARTIST_CGSIM2D_H_FILE, 535);

    --mu32NumMasks;
    for (li8Shader = 0; li8Shader < static_cast<s8>(KU_IM2D_NUM_MASK_PROGRAMS); ++li8Shader)
    {
        maMask[li8Shader].mvPixelMask.SetComponent(mu32NumMasks, 0.0f);
    }

    li8Shader = static_cast<s8>((mi8CurrentProgram - 1) / 2);
    renderengine::Device::BeginShaderStates(maMask[li8Shader].mPixelMaskUseHandle, lShaderStateIterator);
    lShaderStateIterator.Write(maMask[li8Shader].mvPixelMask);

    if (mu32NumMasks == 0
        && ImRenderer<Basic2dColouredTexturedVertex>::SetProgram(static_cast<s8>(mi8CurrentProgram - 1)))
    {
        Im2dBase<Basic2dColouredTexturedVertex>::SetTransform(mCurrentTransform);
    }
}
}
