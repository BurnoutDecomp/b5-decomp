// FOLDED FROM CgsIm2d_wBT_01.cpp
// CgsIm2d_wBT_01.cpp -- the console Im2d's shader-driven pixel mask and boost-bar colour
// constants (CgsGraphics::Im2d), plus the two stage-indexed ImRendererBase binders the mask
// upload reaches. CgsIm2d.cpp holds the PC 2D fold of the shared Im2dBase / ImRenderer API.
//
// Layout of the mask state (CgsIm2d.h): maMask[4] holds one Im2dMask per program pair -- the
// masked variant of pair k is program 2k+1 and reads maMask[k]. Each Im2dMask carries two layers
// (V_IM2D_MAX_MASK_COUNT nesting), each with its rectangle {minX, minY, maxX, maxY}, its UV
// rectangle {u0, v0, u1, v1}, its reciprocal extents {1/(maxX-minX), 1/(maxY-minY), 0, 0} and
// the texture / texture state that holds the mask shape. mvPixelMask has lane i set to 1 while
// layer i is live; mPixelMaskUseHandle uploads it.

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"   // shadow::Device::SetState / SetResource
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"                                           // Vector3 / Vector4

#include <cstring>
#define CGS_ARTIST_FILE_CGSIMRENDERER_H "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h"
#define CGS_ARTIST_FILE_CGSIM2D_H "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsIm2d.h"

// renderengine::Device::BeginShaderStates (pc/gcm/renderengine/ImmediateMode.cpp): open the
// constant row a program-variable handle names and return the write cursor.

namespace CgsGraphics
{
// -------------------------------------------------------------------------------------------------
// ImRendererBase::SetState(const TextureState*, u32) / SetTexture(Texture*, u32)
// The stage-indexed binders: assert this renderer is the active one, then bind through the
// shadow device at the given sampler unit.
// -------------------------------------------------------------------------------------------------
void ImRendererBase::SetState(const renderengine::TextureState* lpTextureState, u32 luStage)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 881);
    shadow::Device::SetState(lpTextureState, luStage);
}

void ImRendererBase::SetTexture(renderengine::Texture* lpTexture, u32 luStage)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_FILE_CGSIMRENDERER_H, 900);
    shadow::Device::SetResource(lpTexture, luStage);
}

// -------------------------------------------------------------------------------------------------
// Im2d::SaveMaskShaderConstants
// Record the new layer (index mu32NumMasks) into every program pair's mask block and mark lanes
// 0..mu32NumMasks of each block's mvPixelMask live. lpaMaskVertices is the {min, max} corner pair.
// -------------------------------------------------------------------------------------------------
void Im2d::SaveMaskShaderConstants(const Basic2dColouredTexturedVertex* lpaMaskVertices,
                                   renderengine::TextureState* lpMaskTextureState,
                                   renderengine::Texture* lpMaskTexture)
{
    const Basic2dColouredTexturedVertex& lrMin = lpaMaskVertices[0];
    const Basic2dColouredTexturedVertex& lrMax = lpaMaskVertices[1];

    const Vector4 lvMinPosition(lrMin.mv2Pos.x, lrMin.mv2Pos.y, 0.0f, 0.0f);
    const Vector4 lvMaxPosition(lrMax.mv2Pos.x, lrMax.mv2Pos.y, 0.0f, 0.0f);

    CGS_ASSERT_AT(mu32NumMasks < KU_IM2D_MAX_MASK_COUNT, "mu32NumMasks < V_IM2D_MAX_MASK_COUNT", CGS_ARTIST_FILE_CGSIM2D_H, 385);

    const Vector4 lvExtent(lvMaxPosition.GetX().GetFloat() - lvMinPosition.GetX().GetFloat(),
                           lvMaxPosition.GetY().GetFloat() - lvMinPosition.GetY().GetFloat(),
                           lvMaxPosition.GetZ().GetFloat() - lvMinPosition.GetZ().GetFloat(),
                           lvMaxPosition.GetW().GetFloat() - lvMinPosition.GetW().GetFloat());
    const Vector4 lvReciprocalExtent(1.0f / lvExtent.GetX().GetFloat(),
                                     1.0f / lvExtent.GetY().GetFloat(), 0.0f, 0.0f);

    for (u32 luMask = 0; luMask < KU_IM2D_NUM_MASK_PROGRAMS; ++luMask)
    {
        Im2dMask& lrMask = maMask[luMask];
        Im2dMask::Im2dMaskLayer& lrLayer = lrMask.maPixelMaskHandles[mu32NumMasks];

        const Vector4 lvPositionMinMax(lvMinPosition.GetX().GetFloat(), lvMinPosition.GetY().GetFloat(),
                                       lvMaxPosition.GetX().GetFloat(), lvMaxPosition.GetY().GetFloat());
        const Vector4 lvUVStartEnd(lrMin.mv2Tex0UV.x, lrMin.mv2Tex0UV.y,
                                   lrMax.mv2Tex0UV.x, lrMax.mv2Tex0UV.y);

        lrLayer.mvPixelMaskPositionMinMax = lvPositionMinMax;
        lrLayer.mvPixelMaskUVStartEnd     = lvUVStartEnd;
        lrLayer.mvPixelMaskUVDifference   = lvReciprocalExtent;
        lrLayer.mpMaskTextureState        = lpMaskTextureState;
        lrLayer.mpMaskTexture             = lpMaskTexture;

        for (u32 luLane = 0; luLane < mu32NumMasks + 1; ++luLane)
        {
            lrMask.mvPixelMask.SetComponent(luLane, 1.0f);
        }
    }
}

// -------------------------------------------------------------------------------------------------
// Im2d::SetMaskPixelShaderState
// Upload the top layer of the current program pair's mask block (rectangle, UVs, reciprocal
// extents, live-lane mask) and bind its mask texture state -- or, without one, its bare texture --
// at sampler unit mu32NumMasks.
// -------------------------------------------------------------------------------------------------
void Im2d::SetMaskPixelShaderState()
{
    // DWARF CgsIm2d.h:419 / :420; ARTIST 0x827EC388 indexes the layer through mu32NumMasks afresh for every constant
    // (the Im3d twin, CgsIm3d.cpp, is the same body), writes through the iterator with FloatShaderStateIterator::Write and
    // steps m_dest itself between the writes.
    renderengine::FloatShaderStateIterator lShaderStateIterator;
    s8 li8Shader;

    CGS_ASSERT_AT(mu32NumMasks > 0, "mu32NumMasks > 0", CGS_ARTIST_FILE_CGSIM2D_H, 422);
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

// -------------------------------------------------------------------------------------------------
// Im2d::PushMask
// The first layer switches to the masked variant of the current program (slot + 1) and, when that
// bind took, re-uploads the current transform to it. Then record and upload the new layer.
// -------------------------------------------------------------------------------------------------
void Im2d::PushMask(renderengine::TextureState* lpMaskTextureState,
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

// -------------------------------------------------------------------------------------------------
// Im2d::PopMask
// Drop the top layer: clear its live lane in every mask block, re-upload the current pair's lane
// mask, and on the last pop return to the unmasked variant (slot - 1) and re-upload the transform.
// -------------------------------------------------------------------------------------------------
void Im2d::PopMask()
{
    // DWARF CgsIm2d.h:532 / :533, the same body as Im3d::PopMask (CgsIm3d.h): an s8 loop over the mask blocks clears the
    // popped lane through Vector4::SetComponent, then the current shader's flags go out through the iterator.
    s8 li8Shader;
    renderengine::FloatShaderStateIterator lShaderStateIterator;

    CGS_ASSERT_AT(mu32NumMasks, "mu32NumMasks", CGS_ARTIST_FILE_CGSIM2D_H, 535);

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

// -------------------------------------------------------------------------------------------------
// Im2d::PushBoostBarColours
// Upload the outer then the inner colour to each of the two program slots' boost-bar constants.
// -------------------------------------------------------------------------------------------------
void Im2d::PushBoostBarColours(Vector3 lOuterColour, Vector3 lInnerColour)
{
    // DWARF CgsIm2d.h:572 / :573; ARTIST 0x827E6980 holds both colours in registers (v1 / v2) and writes each through
    // the iterator, stepping m_dest after the write.
    u32 luShaderIndex;
    renderengine::FloatShaderStateIterator lShaderStateIterator;

    for (luShaderIndex = 0; luShaderIndex < 2; ++luShaderIndex)
    {
        renderengine::Device::BeginShaderStates(maBoostBarOuterColours[luShaderIndex], lShaderStateIterator);
        lShaderStateIterator.Write(Vector4(lOuterColour));
        ++lShaderStateIterator.m_dest;
        renderengine::Device::BeginShaderStates(maBoostBarInnerColours[luShaderIndex], lShaderStateIterator);
        lShaderStateIterator.Write(Vector4(lInnerColour));
        ++lShaderStateIterator.m_dest;
    }
}

} // namespace CgsGraphics

namespace CgsGraphics
{
    bool Im2d::SetProgram(s8 li8Program)
    {
        bool lbMasked = false;
        s32 liSlot = 2 * li8Program;
        if (li8Program < 4 && mu32NumMasks > 0)
        {
            ++liSlot;
            lbMasked = true;
        }
        const bool lbChanged = ImRenderer<Basic2dColouredTexturedVertex>::SetProgram(static_cast<s8>(liSlot));
        if (lbChanged)
        {
            SetTransform(mCurrentTransform);
            if (lbMasked) SetMaskPixelShaderState();
        }
        return lbChanged;
    }
}

#undef CGS_ARTIST_FILE_CGSIMRENDERER_H
#undef CGS_ARTIST_FILE_CGSIM2D_H
