#include "GameSource/Graphics/BrnSunCorona.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/CgsRenderTarget.h"
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsDepthStencilStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsRasterizerStateFactory.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/EATech/include/cmn/renderengine/vertexiterator.h"   // VertexIterator2
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "rw/math/vpu/vector2_operation.h"
#include <vectorintrinsics.h>
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_One
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"     // Mult(Vector4, Matrix44)

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form (gszSourceFile, which a second
// member of BrnGraphicsUnity also defined) changes the order in which the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnSunCorona.cpp"

namespace
{

// ARTIST 8203E118, 204 bytes.
const u32 gaOcclusionVertexProgram[] =
{
    0x102A1101u, 0x00000084u, 0x00000048u, 0x00000000u, 0x00000024u, 0x00000000u,
    0x00000058u, 0x00000000u, 0x00000000u, 0x00000030u, 0x0000001Cu, 0x00000023u,
    0xFFFE0300u, 0x00000000u, 0x00000000u, 0x00000008u, 0x0000001Cu, 0x76735F33u,
    0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu, 0x00000000u, 0x00000048u,
    0x00010000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000001u, 0x00000001u,
    0x00000000u, 0x00000290u, 0x00000003u, 0x10011003u, 0x00001200u, 0xC2000000u,
    0x00001004u, 0x00001200u, 0xC4000000u, 0x00000003u, 0x00002200u, 0x00000000u,
    0x05F80000u, 0x00000A88u, 0x00000000u, 0xC80F803Eu, 0x00000000u, 0xE2000000u,
    0x00000000u, 0x00000000u, 0x00000000u,
};

// ARTIST 8203E208, 524 bytes.
const u32 gaOcclusionPixelProgram[] =
{
    0x102A1100u, 0x00000118u, 0x000000F4u, 0x00000000u, 0x00000024u, 0x000000C4u,
    0x000000F8u, 0x00000000u, 0x00000000u, 0x0000009Cu, 0x0000001Cu, 0x0000008Fu,
    0xFFFF0300u, 0x00000002u, 0x0000001Cu, 0x00000008u, 0x00000088u, 0x00000044u,
    0x00030000u, 0x00010000u, 0x00000054u, 0x00000000u, 0x00000064u, 0x00020000u,
    0x00010000u, 0x00000078u, 0x00000000u, 0x53616D70u, 0x6C657253u, 0x6F757263u,
    0x6500ABABu, 0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u, 0x6B557653u,
    0x74617274u, 0x416E644Fu, 0x66667365u, 0x7400ABABu, 0x00010003u, 0x00010004u,
    0x00010000u, 0x00000000u, 0x70735F33u, 0x5F300032u, 0x2E302E36u, 0x3533342Eu,
    0x3100ABABu, 0x00000000u, 0x00000001u, 0x00000003u, 0x00000000u, 0x00000020u,
    0x01FC0010u, 0x00000000u, 0x00000000u, 0x23980002u, 0x00000007u, 0x00000007u,
    0x00000000u, 0x00000000u, 0x00000040u, 0x000000B4u, 0x10000100u, 0x00000000u,
    0x00000001u, 0x00000000u, 0x00000000u, 0x00000001u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x3F800000u, 0x3CA72F05u, 0x00000000u, 0x00000000u, 0x377F0001u, 0x3F7F0001u,
    0x3B7F0001u, 0x40400000u, 0x00002005u, 0x00081200u, 0x7000001Fu, 0x00001007u,
    0x00061200u, 0x7000001Eu, 0x00094008u, 0x00041200u, 0x8400001Eu, 0x0000100Cu,
    0x00021200u, 0x8400001Fu, 0x00000000u, 0x100DC400u, 0x22000000u, 0x20400000u,
    0x0100006Cu, 0xE2000080u, 0xC8020000u, 0x041B1BB1u, 0x0B00FF00u, 0x14100000u,
    0x0000006Cu, 0xC2000000u, 0x10081001u, 0x1F1FFEC8u, 0x00004000u, 0xC8080000u,
    0x0065C000u, 0xB001FF00u, 0xC8080000u, 0x001B6C00u, 0xA600FE00u, 0xB0140000u,
    0x001BC6C0u, 0xC0000000u, 0xB0200000u, 0x00000001u, 0xC2000000u, 0xC88FC000u,
    0x00C6B100u, 0xA100FE00u, 0x00000000u, 0x00000000u, 0x00000000u,
};

// ARTIST 8203E438, 240 bytes.
const u32 gaFlareVertexProgram[] =
{
    0x102A1101u, 0x00000090u, 0x00000060u, 0x00000000u, 0x00000024u, 0x00000000u,
    0x00000058u, 0x00000000u, 0x00000000u, 0x00000030u, 0x0000001Cu, 0x00000023u,
    0xFFFE0300u, 0x00000000u, 0x00000000u, 0x00000008u, 0x0000001Cu, 0x76735F33u,
    0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu, 0x00000000u, 0x00000060u,
    0x00010001u, 0x00000000u, 0x00000000u, 0x00000821u, 0x00000001u, 0x00000002u,
    0x00000001u, 0x00000290u, 0x00000003u, 0x00005005u, 0x00003050u, 0x00001006u,
    0x10011003u, 0x00001200u, 0xC2000000u, 0x00001004u, 0x00001200u, 0xC4000000u,
    0x10092005u, 0x00002200u, 0x00000000u, 0x05F81000u, 0x00000A88u, 0x00000000u,
    0xC80F803Eu, 0x00000000u, 0xE2010100u, 0x05F80000u, 0x00000FC8u, 0x00000000u,
    0xC8038000u, 0x00B0B000u, 0xE2000000u, 0x00000000u, 0x00000000u, 0x00000000u,
};

// ARTIST 8203E528, 464 bytes.
const u32 gaFlarePixelProgram[] =
{
    0x102A1100u, 0x0000010Cu, 0x000000C4u, 0x00000000u, 0x00000024u, 0x000000C0u,
    0x000000E8u, 0x00000000u, 0x00000000u, 0x00000098u, 0x0000001Cu, 0x0000008Bu,
    0xFFFF0300u, 0x00000002u, 0x0000001Cu, 0x00000008u, 0x00000084u, 0x00000044u,
    0x00030000u, 0x00010000u, 0x00000054u, 0x00000000u, 0x00000064u, 0x00020000u,
    0x00010000u, 0x00000074u, 0x00000000u, 0x4F63636Cu, 0x7573696Fu, 0x6E536F75u,
    0x72636500u, 0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u, 0x6B436F6Cu,
    0x6F757241u, 0x6E64506Fu, 0x77657200u, 0x00010003u, 0x00010004u, 0x00010000u,
    0x00000000u, 0x70735F33u, 0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu,
    0x00000000u, 0x00000001u, 0x00000000u, 0x00000000u, 0x00000014u, 0x01FC0010u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000040u, 0x00000084u,
    0x10000100u, 0x00000004u, 0x00000000u, 0x00000821u, 0x00010001u, 0x00000001u,
    0x00003050u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x3F800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x6002C400u, 0x12000024u, 0x00002008u, 0x00002200u, 0x00000000u, 0x20400000u,
    0x0100006Cu, 0xE2000080u, 0xA8081001u, 0x1F1FF1FFu, 0x00004000u, 0xC8020000u,
    0x00B0B0B1u, 0xD10000FFu, 0xBA200000u, 0x00000041u, 0xC20000FFu, 0xA8100000u,
    0x00000041u, 0xC2000000u, 0x08110001u, 0x006CB1B1u, 0xE1000000u, 0xC8060001u,
    0x006CC100u, 0xA1000000u, 0xC80F8000u, 0x00000000u, 0xE2010100u, 0x00000000u,
    0x00000000u, 0x00000000u,
};
}

// DWARF BrnSunCorona.cpp: the quad vertex of both passes, a position and a texture coordinate.
typedef renderengine::VertexIterator2<renderengine::VertexTypeFloat3, renderengine::VertexTypeFloat2>
    BrnSunCoronaVertexIterator;

// ARTIST824009B0.
void BrnSunCorona::Construct(rw::IResourceAllocator* lpAllocator)
{
    mfXPos = 0.0f;
    mfYPos = 0.0f;
    mpAllocator = lpAllocator;
    mbVisible = false;
    mbRenderSunCorona = true;
    mfSunVectorYMultiplier = 0.5f;
    mfOcclusionSize = 2.0f;
    mfSunFlarePow = 2.0f;
    mfSunBrightness = 0.30000001192092896f;
    mfSunSize = 0.30000001192092896f;

    {
        renderengine::VertexDescriptor::Parameters lVertexDescriptorParams;                 // DWARF :70
        lVertexDescriptorParams.maElements[0].mu16Stream = 0;
        lVertexDescriptorParams.maElements[0].miOffset = 0x002A23B9;
        lVertexDescriptorParams.maElements[0].mu8UsageIndex = 1;
        lVertexDescriptorParams.maElements[1].mu16Stream = 0;
        lVertexDescriptorParams.maElements[1].miOffset = 0x002C23A5;
        lVertexDescriptorParams.maElements[1].mu8UsageIndex = 6;
        rw::ResourceDescriptor lVertexDescriptorResDesc =                                   // DWARF :81
            renderengine::VertexDescriptor::GetResourceDescriptor(lVertexDescriptorParams);
        mVertexDescriptorResource = lpAllocator->Allocate(lVertexDescriptorResDesc, 0);
        mpVertexDescriptor =
            renderengine::VertexDescriptor::Initialize(&mVertexDescriptorResource, &lVertexDescriptorParams);
    }

    {
        renderengine::ProgramBufferParameters lVsParameters;   // DWARF :90
        lVsParameters.SetType(0);
        lVsParameters.SetBuffer(gaOcclusionVertexProgram);
        lVsParameters.SetSize(sizeof(gaOcclusionVertexProgram));
        rw::ResourceDescriptor lVsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVsParameters);
        rw::Resource lVsResource = lpAllocator->Allocate(lVsResDesc, 0);
        mpOcclusionVertexProgram = renderengine::ProgramBuffer::Initialize(&lVsResource, &lVsParameters);
    }
    CGS_ASSERT_AT(NULL != mpOcclusionVertexProgram, "NULL != mpOcclusionVertexProgram", CGS_ARTIST_FILE, 97);
    {
        renderengine::ProgramBufferParameters lPsParameters;   // DWARF :102
        lPsParameters.SetType(1);
        lPsParameters.SetBuffer(gaOcclusionPixelProgram);
        lPsParameters.SetSize(sizeof(gaOcclusionPixelProgram));
        rw::ResourceDescriptor lPsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPsParameters);
        rw::Resource lPsResource = lpAllocator->Allocate(lPsResDesc, 0);
        mpOcclusionPixelProgram = renderengine::ProgramBuffer::Initialize(&lPsResource, &lPsParameters);
    }
    CGS_ASSERT_AT(NULL != mpOcclusionPixelProgram, "NULL != mpOcclusionPixelProgram", CGS_ARTIST_FILE, 109);
    renderengine::ProgramBuffer::GetVariableHandleByName(mpOcclusionPixelProgram,
        reinterpret_cast<const u8*>("kUvStartAndOffset"), &mOcclusionPixelVariableHandleUvStartOffset);

    {
        renderengine::ProgramBufferParameters lVsParameters;   // DWARF :125
        lVsParameters.SetType(0);
        lVsParameters.SetBuffer(gaFlareVertexProgram);
        lVsParameters.SetSize(sizeof(gaFlareVertexProgram));
        rw::ResourceDescriptor lVsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVsParameters);
        rw::Resource lVsResource = lpAllocator->Allocate(lVsResDesc, 0);
        mpFlareVertexProgram = renderengine::ProgramBuffer::Initialize(&lVsResource, &lVsParameters);
    }
    CGS_ASSERT_AT(NULL != mpFlareVertexProgram, "NULL != mpFlareVertexProgram", CGS_ARTIST_FILE, 132);
    {
        renderengine::ProgramBufferParameters lPsParameters;   // DWARF :137
        lPsParameters.SetType(1);
        lPsParameters.SetBuffer(gaFlarePixelProgram);
        lPsParameters.SetSize(sizeof(gaFlarePixelProgram));
        rw::ResourceDescriptor lPsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPsParameters);
        rw::Resource lPsResource = lpAllocator->Allocate(lPsResDesc, 0);
        mpFlarePixelProgram = renderengine::ProgramBuffer::Initialize(&lPsResource, &lPsParameters);
    }
    CGS_ASSERT_AT(NULL != mpFlarePixelProgram, "NULL != mpFlarePixelProgram", CGS_ARTIST_FILE, 144);
    renderengine::ProgramBuffer::GetVariableHandleByName(mpFlarePixelProgram,
        reinterpret_cast<const u8*>("kColourAndPower"), &mFlarePixelVariableHandleColourAndPower);
}

// ARTIST823F8298. Only the descriptor resource is released here.
void BrnSunCorona::Destruct()
{
    CGS_ASSERT_AT(mpAllocator != 0, "mpAllocator", CGS_ARTIST_FILE, 170);
    renderengine::VertexDescriptor::Release(mpVertexDescriptor);
    mpAllocator->Free(mVertexDescriptorResource);
}

/// ARTIST823FD798. DWARF BrnSunCorona.cpp:191 (the unity's compile unit lists the matrix as `const Matrix44 &`, the
// vectors by value); locals :193..:199.
void BrnSunCorona::ComputeSunPositionOnScreen(const Matrix44& lViewProjectionMatrix,
    const Vector3 lViewPosition, const Vector3 lSunDir)
{
    Vector4 lWorldSpacePosition;
    Vector4 lProjectedPosition;
    Vector3 lSunPos;
    Vector3 lLocalSunDir;
    f32 lfX;
    f32 lfY;
    f32 lfZNonProjected;

    lLocalSunDir = lSunDir;
    lLocalSunDir.SetY(lLocalSunDir.GetY() * mfSunVectorYMultiplier);
    lLocalSunDir = Normalize(lLocalSunDir);
    lSunPos = lViewPosition + lLocalSunDir * -10000.0f;   // 0x82006C48
    lWorldSpacePosition.Set(lSunPos.GetX(), lSunPos.GetY(), lSunPos.GetZ(), rw::math::vpu::GetVecFloat_One());
    lProjectedPosition = lWorldSpacePosition * lViewProjectionMatrix;
    lfX = lProjectedPosition.GetX() / lProjectedPosition.GetW();
    lfY = lProjectedPosition.GetY() / lProjectedPosition.GetW();
    lfZNonProjected = lProjectedPosition.GetZ();
    mfXPos = (lfX * 0.5f) + 0.5f;
    mfYPos = (lfY * -0.5f) + 0.5f;
    mbVisible = lfZNonProjected > 0.0f;
}

// ARTIST82400CF8.
void BrnSunCorona::GenerateOcclusionBuffer(CgsRenderTarget* lpOcclusionRt,
    CgsRenderTarget* lpSourceDepthRt)
{
    CGS_ASSERT_AT(lpOcclusionRt != 0, "lpOcclusionRt != NULL", CGS_ARTIST_FILE, 250);
    CGS_ASSERT_AT(lpSourceDepthRt != 0, "lpSourceDepthRt != NULL", CGS_ARTIST_FILE, 251);
    if (mbRenderSunCorona)
    {
        rw::graphics::postfx::RenderTarget* lpDepthRenderTarget = lpSourceDepthRt->GetRenderTarget();   // DWARF :259
        CGS_ASSERT_AT(lpDepthRenderTarget, "lpDepthRenderTarget", CGS_ARTIST_FILE, 260);
        lpOcclusionRt->Begin();
        shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
        shadow::Device::SetState(CgsRasterizerStateFactory::GetState(E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));
        shadow::Device::SetState(CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
        shadow::Device::SetVertexProgram(mpOcclusionVertexProgram);
        shadow::Device::SetPixelProgram(mpOcclusionPixelProgram);
        {
            renderengine::FloatShaderStateIterator lIterator;                                           // DWARF :276..:281
            rw::math::fpu::Vector4Template<f32> lUVStartAndOffset;
            f32 lfStartU = mfXPos;
            f32 lfStartV = mfYPos;
            f32 lFullInvWidth = 1.0f / static_cast<f32>(lpSourceDepthRt->GetWidth());
            f32 lFullInvHeight = 1.0f / static_cast<f32>(lpSourceDepthRt->GetHeight());
            lUVStartAndOffset.Set(lfStartU, lfStartV, lFullInvWidth * mfOcclusionSize, lFullInvHeight * mfOcclusionSize);
            renderengine::Device::BeginShaderStates(mOcclusionPixelVariableHandleUvStartOffset, lIterator);
            lIterator.Write(lUVStartAndOffset);
        }
        {
            BrnSunCoronaVertexIterator lVertexIterator;                                                 // DWARF :324
            renderengine::TextureState* const lpDepthStencilTexture =
                lpDepthRenderTarget->GetDepthStencilTextureState();                                     // DWARF :326
            shadow::Device::SetState(lpDepthStencilTexture, 0);
            shadow::Device::SetVertexDescriptor(mpVertexDescriptor);
            shadow::Device::FlushVertexProgramState();
            renderengine::Device::DirectDraw::Parameters lDirectDrawParams;
            lDirectDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));
            renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
            renderengine::Device::BeginDirectDraw(lDirectDrawParams, lDirectDrawBatchIterator);
            if (lDirectDrawBatchIterator.BeginBatch(4, lVertexIterator))
            {
                lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, -1.0f, 0.0f), rw::math::vpu::Vector2(0.0f, 0.0f));
                lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, -1.0f, 0.0f), rw::math::vpu::Vector2(0.0f, 0.0f));
                lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, 1.0f, 0.0f), rw::math::vpu::Vector2(0.0f, 0.0f));
                lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, 1.0f, 0.0f), rw::math::vpu::Vector2(0.0f, 0.0f));
                lDirectDrawBatchIterator.EndBatch(lVertexIterator);
            }
            renderengine::Device::EndDirectDraw(lDirectDrawBatchIterator);
        }
        lpOcclusionRt->End();
    }
}

// ARTIST824010A8. The current target has already been opened by the caller.
void BrnSunCorona::RenderOccludedFlare(CgsRenderTarget* lpOcclusionRt,
    const Vector3 lSunColour, const f32 lfWhiteLevel, const f32 lfDebugOverrideBrightness,
    const bool lbDebugOverrideBrightness)
{
    CGS_ASSERT_AT(lpOcclusionRt != 0, "lpOcclusionRt != NULL", CGS_ARTIST_FILE, 369);
    if (mbVisible && mbRenderSunCorona)
    {
        rw::graphics::postfx::RenderTarget* lpOcclusionRenderTarget = lpOcclusionRt->GetRenderTarget();  // DWARF :377
        CGS_ASSERT_AT(lpOcclusionRenderTarget, "lpOcclusionRenderTarget", CGS_ARTIST_FILE, 378);
        shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
        shadow::Device::SetState(CgsRasterizerStateFactory::GetState(E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));
        shadow::Device::SetState(CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_TRANSPARENT_ADDITIVE_RGB_NO_ALPHA_TEST_DEST_RGB));
        shadow::Device::SetVertexProgram(mpFlareVertexProgram);
        shadow::Device::SetPixelProgram(mpFlarePixelProgram);
        {
            renderengine::FloatShaderStateIterator lIterator;                                           // DWARF :390..:392
            rw::math::fpu::Vector4Template<f32> lColourAndPower;
            f32 lfBrightness = mfSunBrightness;
            if (lbDebugOverrideBrightness)
            {
                lfBrightness = lfDebugOverrideBrightness;
            }
            lColourAndPower.Set(lSunColour.X() * lfWhiteLevel * lfBrightness,
                lSunColour.Y() * lfWhiteLevel * lfBrightness,
                lSunColour.Z() * lfWhiteLevel * lfBrightness, mfSunFlarePow);
            renderengine::Device::BeginShaderStates(mFlarePixelVariableHandleColourAndPower, lIterator);
            lIterator.Write(lColourAndPower);
        }
        {
            BrnSunCoronaVertexIterator lVertexIterator;                                                 // DWARF :414
            renderengine::TextureState* const lpColourTexture =
                lpOcclusionRenderTarget->maColourTargets[0].GetTextureState();                          // DWARF :417
            shadow::Device::SetState(lpColourTexture, 0);
            shadow::Device::SetVertexDescriptor(mpVertexDescriptor);
            shadow::Device::FlushVertexProgramState();
            renderengine::Device::DirectDraw::Parameters lDirectDrawParams;
            lDirectDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));
            renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
            renderengine::Device::BeginDirectDraw(lDirectDrawParams, lDirectDrawBatchIterator);
            f32 lfXSize = mfSunSize;                              // DWARF :428..:436
            f32 lfYSize = mfSunSize * 1.7777778f;   // 16 / 9, ARTIST 0x82009A78
            f32 lfYPos = 1.0f - mfYPos;
            f32 lfXStart = (mfXPos - lfXSize) * 2.0f - 1.0f;
            f32 lfYStart = (lfYPos + lfYSize) * 2.0f - 1.0f;
            f32 lfXEnd = (mfXPos + lfXSize) * 2.0f - 1.0f;
            f32 lfYEnd = (lfYPos - lfYSize) * 2.0f - 1.0f;
            if (lDirectDrawBatchIterator.BeginBatch(4, lVertexIterator))
            {
                lVertexIterator.Write(rw::math::vpu::Vector3(lfXStart, lfYStart, 0.0f), rw::math::vpu::Vector2(-1.0f, 1.0f));
                lVertexIterator.Write(rw::math::vpu::Vector3(lfXEnd, lfYStart, 0.0f), rw::math::vpu::Vector2(1.0f, 1.0f));
                lVertexIterator.Write(rw::math::vpu::Vector3(lfXStart, lfYEnd, 0.0f), rw::math::vpu::Vector2(-1.0f, -1.0f));
                lVertexIterator.Write(rw::math::vpu::Vector3(lfXEnd, lfYEnd, 0.0f), rw::math::vpu::Vector2(1.0f, -1.0f));
                lDirectDrawBatchIterator.EndBatch(lVertexIterator);
            }
            renderengine::Device::EndDirectDraw(lDirectDrawBatchIterator);
        }
        lpOcclusionRt->End();
    }
}

#undef CGS_ARTIST_FILE
