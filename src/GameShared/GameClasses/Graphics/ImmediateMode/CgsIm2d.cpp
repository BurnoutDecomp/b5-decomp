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
#include "rw/math/vpu/vector2_operation.h"                             // vpu::operator- (SaveMaskShaderConstants)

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

// -------------------------------------------------------------------------------------------------
// Im2d::SaveMaskShaderConstants
// Record the new layer (index mu32NumMasks) into every program pair's mask block and mark lanes
// 0..mu32NumMasks of each block's mvPixelMask live. lpVertices is the {min, max} corner pair.
// -------------------------------------------------------------------------------------------------
void Im2d::SaveMaskShaderConstants(const Basic2dColouredTexturedVertex* lpVertices,
                                   renderengine::TextureState* lpTextureState,
                                   renderengine::Texture* lpTexture)
{
    // DWARF CgsIm2d.h:378..:383 name liShader, luMaskIndex and the three Vector2 locals (the twin of Im3d's
    // CgsIm3d.cpp:318..:323 with a vpu::Vector2 pair). ARTIST 0x827F0530 builds the two corners from their float
    // pairs, asserts (CgsIm2d.h:385), takes the reciprocal extent once, then fills the four program pairs.
    s32 liShader;
    u32 luMaskIndex;
    const rw::math::vpu::Vector2 lStartPos(lpVertices[0].mv2Pos.x, lpVertices[0].mv2Pos.y);
    const rw::math::vpu::Vector2 lEndPos(lpVertices[1].mv2Pos.x, lpVertices[1].mv2Pos.y);

    CGS_ASSERT_AT(mu32NumMasks < KU_IM2D_MAX_MASK_COUNT, "mu32NumMasks < V_IM2D_MAX_MASK_COUNT", CGS_ARTIST_FILE_CGSIM2D_H, 385);

    rw::math::vpu::Vector2 lDifference = lEndPos - lStartPos;
    lDifference.GetX() = 1.0f / lDifference.GetX();
    lDifference.GetY() = 1.0f / lDifference.GetY();

    for (liShader = 0; liShader < E_SHADERS_COUNT / 2; ++liShader)
    {
        maMask[liShader].maPixelMaskHandles[mu32NumMasks].mvPixelMaskPositionMinMax.Set(
            lStartPos.GetX(), lStartPos.GetY(), lEndPos.GetX(), lEndPos.GetY());
        maMask[liShader].maPixelMaskHandles[mu32NumMasks].mvPixelMaskUVStartEnd.Set(
            lpVertices[0].mv2Tex0UV.x, lpVertices[0].mv2Tex0UV.y, lpVertices[1].mv2Tex0UV.x, lpVertices[1].mv2Tex0UV.y);
        maMask[liShader].maPixelMaskHandles[mu32NumMasks].mvPixelMaskUVDifference.Set(
            lDifference.GetX(), lDifference.GetY(), 0.0f, 0.0f);
        maMask[liShader].maPixelMaskHandles[mu32NumMasks].mpMaskTextureState = lpTextureState;
        maMask[liShader].maPixelMaskHandles[mu32NumMasks].mpMaskTexture = lpTexture;
        for (luMaskIndex = 0; luMaskIndex < mu32NumMasks + 1; ++luMaskIndex)
        {
            maMask[liShader].mvPixelMask.SetComponent(luMaskIndex, 1.0f);
        }
    }
}

// -------------------------------------------------------------------------------------------------
// Im2d::SetMaskPixelShaderState
// Upload the top layer of the current program pair's mask block (rectangle, UVs, reciprocal
// extents, live-lane mask) and bind its mask texture state -- or, without one, its bare texture --
// at sampler unit mu32NumMasks.
// -------------------------------------------------------------------------------------------------
// Im2d::PushMask
// The first layer switches to the masked variant of the current program (slot + 1) and, when that
// bind took, re-uploads the current transform to it. Then record and upload the new layer.
// -------------------------------------------------------------------------------------------------
// Im2d::PopMask
// Drop the top layer: clear its live lane in every mask block, re-upload the current pair's lane
// mask, and on the last pop return to the unmasked variant (slot - 1) and re-upload the transform.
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
