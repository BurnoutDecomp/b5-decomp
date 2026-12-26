#define CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/PostFx/BrnPostFxBloom.cpp"
#include "GameSource/Graphics/PostFx/BrnPostFxBloom.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Graphics/CgsDepthStencilStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsRasterizerStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"
#include "SDKs/EATech/include/cmn/renderengine/vertexiterator.h"   // VertexIterator2
#include "SDKs/RenderEngineClub/MAIN/components/include/postfx/rwgpfxrendertarget.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxhelper.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Lerp
#include "rw/math/vpu/vector2_operation.h"
#include <cstddef>

namespace
{
    const f32 kafTapWeights[9] =            // DWARF :34, ARTIST 0x8203E1E4
    {
        0.0539412722f, 0.0968186483f, 0.1274453402f, 0.1458213627f, 0.1519467086f,
        0.1458213627f, 0.1274453402f, 0.0968186483f, 0.0539412722f
    };

    const f32 kafTapOffsets[9] =            // DWARF :44, ARTIST 0x8203E414
    {
        -4.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f, 4.0f
    };

    // Generated X360 shader packages recovered from the ARTIST executable.
    const u32 gacBloomDSVertexProgram[] =
    {
        0x102A1101u, 0x000000F0u, 0x0000006Cu, 0x00000000u, 0x00000024u, 0x00000000u,
        0x000000B0u, 0x00000000u, 0x00000000u, 0x00000088u, 0x0000001Cu, 0x0000007Bu,
        0xFFFE0300u, 0x00000002u, 0x0000001Cu, 0x00000008u, 0x00000074u, 0x00000044u,
        0x00020000u, 0x00010000u, 0x00000054u, 0x00000000u, 0x00000064u, 0x00020001u,
        0x00010000u, 0x00000054u, 0x00000000u, 0x6B55764Fu, 0x66667365u, 0x745F3030u,
        0x5F303100u, 0x00010003u, 0x00010004u, 0x00010000u, 0x00000000u, 0x6B55764Fu,
        0x66667365u, 0x745F3032u, 0x5F303300u, 0x76735F33u, 0x5F300032u, 0x2E302E36u,
        0x3533342Eu, 0x3100ABABu, 0x00000000u, 0x0000006Cu, 0x00110001u, 0x00000000u,
        0x00000000u, 0x00002042u, 0x00000001u, 0x00000002u, 0x00000002u, 0x00000290u,
        0x00000003u, 0x00005005u, 0x0000F050u, 0x0001F151u, 0x00001006u, 0x00001007u,
        0x10011003u, 0x00001200u, 0xC2000000u, 0x00001004u, 0x00001200u, 0xC4000000u,
        0x10093005u, 0x00002200u, 0x00000000u, 0x05F81000u, 0x00000A88u, 0x00000000u,
        0xC80F803Eu, 0x00000000u, 0xE2010100u, 0x05F80000u, 0x00000FC8u, 0x00000000u,
        0xC80F8000u, 0x00A00000u, 0xA0000000u, 0xC80F8001u, 0x00A00000u, 0xA0000100u,
        0x00000000u, 0x00000000u, 0x00000000u,
    };

    const u32 gacBloomDSPixelProgram[] =
    {
        0x102A1100u, 0x00000114u, 0x000000F0u, 0x00000000u, 0x00000024u, 0x00000000u,
        0x000000ECu, 0x00000000u, 0x00000000u, 0x000000C4u, 0x0000001Cu, 0x000000B6u,
        0xFFFF0300u, 0x00000003u, 0x0000001Cu, 0x00000008u, 0x000000AFu, 0x00000058u,
        0x00030000u, 0x00010000u, 0x00000068u, 0x00000000u, 0x00000078u, 0x00020000u,
        0x00010000u, 0x0000008Cu, 0x00000000u, 0x0000009Cu, 0x00020001u, 0x00010000u,
        0x0000008Cu, 0x00000000u, 0x53616D70u, 0x6C657253u, 0x6F757263u, 0x6500ABABu,
        0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u, 0x6B446F74u, 0x57697468u,
        0x57686974u, 0x654C6576u, 0x656C00ABu, 0x00010003u, 0x00010003u, 0x00010000u,
        0x00000000u, 0x6B546872u, 0x6573686Fu, 0x6C64416Eu, 0x64536361u, 0x6C650070u,
        0x735F335Fu, 0x3000322Eu, 0x302E3635u, 0x33342E31u, 0x00ABABABu, 0x00000000u,
        0x000000F0u, 0x10000500u, 0x00000004u, 0x00000000u, 0x00002042u, 0x00030003u,
        0x00000001u, 0x0000F050u, 0x0000F151u, 0x00000000u, 0x6002C400u, 0x12000255u,
        0x00006008u, 0x500E1200u, 0x22000000u, 0xB8082001u, 0x1F1FFE88u, 0x00004000u,
        0x10085021u, 0x1F1FFE88u, 0x00004000u, 0xB8081021u, 0x1F1FFE88u, 0x00004000u,
        0x10084001u, 0x1F1FFE88u, 0x00004000u, 0xC8010000u, 0x00BEBE00u, 0xB0040000u,
        0xC8020000u, 0x00BEBE00u, 0xB0010000u, 0xC8040000u, 0x00BEBE00u, 0xB0050000u,
        0xC8080000u, 0x00BEBE00u, 0xB0020000u, 0xC80F0003u, 0x02006C00u, 0xA0000100u,
        0xC9070000u, 0x00B1C000u, 0xE1030100u, 0xC9070001u, 0x00C6C000u, 0xE1030500u,
        0xC9070003u, 0x006CC000u, 0xE1030400u, 0xC9070002u, 0x001BC000u, 0xE1030200u,
        0xC8070002u, 0x00B4B400u, 0xE0030200u, 0xC8070001u, 0x00C0B400u, 0xE0020100u,
        0xC8070000u, 0x00C0B400u, 0xE0010000u, 0xC88FC000u, 0x00B4B100u, 0xA1000100u,
        0x00000000u, 0x00000000u, 0x00000000u,
    };

    const u32 gacBloomBlurVertexProgram[] =
    {
        0x102A1101u, 0x000000F8u, 0x00000078u, 0x00000000u, 0x00000024u, 0x00000000u,
        0x000000B0u, 0x00000000u, 0x00000000u, 0x00000088u, 0x0000001Cu, 0x0000007Bu,
        0xFFFE0300u, 0x00000002u, 0x0000001Cu, 0x00000008u, 0x00000074u, 0x00000044u,
        0x00020000u, 0x00010000u, 0x00000054u, 0x00000000u, 0x00000064u, 0x00020001u,
        0x00010000u, 0x00000054u, 0x00000000u, 0x6B55764Fu, 0x66667365u, 0x745F3030u,
        0x5F303100u, 0x00010003u, 0x00010004u, 0x00010000u, 0x00000000u, 0x6B55764Fu,
        0x66667365u, 0x745F3032u, 0x5F303300u, 0x76735F33u, 0x5F300032u, 0x2E302E36u,
        0x3533342Eu, 0x3100ABABu, 0x00000000u, 0x00000078u, 0x00210001u, 0x00000000u,
        0x00000000u, 0x00003063u, 0x00000001u, 0x00000002u, 0x00000003u, 0x00000290u,
        0x00000003u, 0x00005005u, 0x0000F050u, 0x0001F151u, 0x0002F252u, 0x00001007u,
        0x00001008u, 0x00001006u, 0x10011003u, 0x00001200u, 0xC2000000u, 0x00001004u,
        0x00001200u, 0xC4000000u, 0x10094005u, 0x00002200u, 0x00000000u, 0x05F81000u,
        0x00000A88u, 0x00000000u, 0xC80F803Eu, 0x00000000u, 0xE2010100u, 0x05F80000u,
        0x00000FC8u, 0x00000000u, 0xC80F8002u, 0x00A0A000u, 0xE2000000u, 0xC80F8000u,
        0x00A00000u, 0xA0000000u, 0xC80F8001u, 0x00A00000u, 0xA0000100u, 0x00000000u,
        0x00000000u, 0x00000000u,
    };

    const u32 gacBloomBlurPixelProgram[] =
    {
        0x102A1100u, 0x000000E0u, 0x000000C4u, 0x00000000u, 0x00000024u, 0x0000008Cu,
        0x000000B4u, 0x00000000u, 0x00000000u, 0x00000064u, 0x0000001Cu, 0x00000057u,
        0xFFFF0300u, 0x00000001u, 0x0000001Cu, 0x00000008u, 0x00000050u, 0x00000030u,
        0x00030000u, 0x00010000u, 0x00000040u, 0x00000000u, 0x53616D70u, 0x6C657253u,
        0x6F757263u, 0x6500ABABu, 0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u,
        0x70735F33u, 0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu, 0x00000000u,
        0x00000001u, 0x00000000u, 0x00000000u, 0x00000014u, 0x01FC0010u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x00000000u, 0x00000040u, 0x00000084u, 0x10000300u,
        0x00000004u, 0x00000000u, 0x00003063u, 0x00070007u, 0x00000001u, 0x0000F050u,
        0x0000F151u, 0x0000F252u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x3E800000u, 0x00000000u, 0x00000000u, 0x00000000u,
        0x00000000u, 0x6002C400u, 0x12000255u, 0x00002008u, 0x00002200u, 0x00000000u,
        0xB8082021u, 0x1F1FFE88u, 0x00004000u, 0x10081021u, 0x1F1FFE88u, 0x00004000u,
        0x10083001u, 0x1F1FFE88u, 0x00004000u, 0xB8080001u, 0x1F1FFE88u, 0x00004000u,
        0xC8070000u, 0x00C0C000u, 0xE0030000u, 0xC8070000u, 0x00C0C000u, 0xE0000100u,
        0xC8070000u, 0x00C0C000u, 0xE0000200u, 0xC88FC000u, 0x00C06C00u, 0xA100FF00u,
        0x00000000u, 0x00000000u, 0x00000000u,
    };

    const u32 gacBloomBlurOldVertexProgram[] =
    {
        0x102A1101u, 0x0000011Cu, 0x00000078u, 0x00000000u, 0x00000024u, 0x00000000u,
        0x000000D4u, 0x00000000u, 0x00000000u, 0x000000ACu, 0x0000001Cu, 0x0000009Fu,
        0xFFFE0300u, 0x00000003u, 0x0000001Cu, 0x00000008u, 0x00000098u, 0x00000058u,
        0x00020000u, 0x00010000u, 0x00000068u, 0x00000000u, 0x00000078u, 0x00020001u,
        0x00010000u, 0x00000068u, 0x00000000u, 0x00000088u, 0x00020002u, 0x00010000u,
        0x00000068u, 0x00000000u, 0x6B55764Fu, 0x66667365u, 0x745F3030u, 0x5F303100u,
        0x00010003u, 0x00010004u, 0x00010000u, 0x00000000u, 0x6B55764Fu, 0x66667365u,
        0x745F3032u, 0x5F303300u, 0x6B55764Fu, 0x66667365u, 0x745F3034u, 0x5F303500u,
        0x76735F33u, 0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu, 0x00000000u,
        0x00000078u, 0x00210001u, 0x00000000u, 0x00000000u, 0x00003063u, 0x00000001u,
        0x00000002u, 0x00000003u, 0x00000290u, 0x00000003u, 0x00005005u, 0x0000F050u,
        0x0001F151u, 0x0002F252u, 0x00001006u, 0x00001007u, 0x00001008u, 0x10011003u,
        0x00001200u, 0xC2000000u, 0x00001004u, 0x00001200u, 0xC4000000u, 0x10094005u,
        0x00002200u, 0x00000000u, 0x05F81000u, 0x00000A88u, 0x00000000u, 0xC80F803Eu,
        0x00000000u, 0xE2010100u, 0x05F80000u, 0x00000FC8u, 0x00000000u, 0xC80F8000u,
        0x00A00000u, 0xA0000000u, 0xC80F8001u, 0x00A00000u, 0xA0000100u, 0xC80F8002u,
        0x00A00000u, 0xA0000200u, 0x00000000u, 0x00000000u, 0x00000000u,
    };

    const u32 gacBloomBlurOldPixelProgram[] =
    {
        0x102A1100u, 0x0000010Cu, 0x0000009Cu, 0x00000000u, 0x00000024u, 0x00000000u,
        0x000000E0u, 0x00000000u, 0x00000000u, 0x000000B8u, 0x0000001Cu, 0x000000ACu,
        0xFFFF0300u, 0x00000003u, 0x0000001Cu, 0x00000008u, 0x000000A5u, 0x00000058u,
        0x00030000u, 0x00010000u, 0x00000068u, 0x00000000u, 0x00000078u, 0x00020000u,
        0x00010000u, 0x00000088u, 0x00000000u, 0x00000098u, 0x00020001u, 0x00010000u,
        0x00000088u, 0x00000000u, 0x53616D70u, 0x6C657253u, 0x6F757263u, 0x6500ABABu,
        0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u, 0x6B546170u, 0x57656967u,
        0x68747330u, 0x5F3300ABu, 0x00010003u, 0x00010004u, 0x00010000u, 0x00000000u,
        0x6B546170u, 0x57656967u, 0x68747334u, 0x0070735Fu, 0x335F3000u, 0x322E302Eu,
        0x36353334u, 0x2E3100ABu, 0x00000000u, 0x0000009Cu, 0x10000500u, 0x00000004u,
        0x00000000u, 0x00003063u, 0x00070007u, 0x00000001u, 0x0000F050u, 0x0000F151u,
        0x0000F252u, 0x00000000u, 0x6002C400u, 0x12000955u, 0x00004008u, 0x00002200u,
        0x00000000u, 0x10083001u, 0x1F1FFE88u, 0x00004000u, 0xB8084001u, 0x1F1FFE88u,
        0x00004000u, 0x10085021u, 0x1F1FFE88u, 0x00004000u, 0xB8081021u, 0x1F1FFE88u,
        0x00004000u, 0x10080041u, 0x1F1FFE88u, 0x00004000u, 0xC8070000u, 0x00B46C00u,
        0xA1000100u, 0xC8070000u, 0x00B41BC0u, 0xAB010000u, 0xC8070000u, 0x00C0C6B4u,
        0xAB050000u, 0xC8070000u, 0x00B4B1B4u, 0xAB040000u, 0xC88FC000u, 0x00C06CB4u,
        0xAB030000u, 0x00000000u, 0x00000000u, 0x00000000u,
    };

    CGS_STATIC_ASSERT((sizeof(gacBloomDSVertexProgram) == 348),
                  "Bloom downsample vertex shader size mismatch");
    CGS_STATIC_ASSERT((sizeof(gacBloomDSPixelProgram) == 516),
                  "Bloom downsample pixel shader size mismatch");
    CGS_STATIC_ASSERT((sizeof(gacBloomBlurVertexProgram) == 368),
                  "Bloom blur vertex shader size mismatch");
    CGS_STATIC_ASSERT((sizeof(gacBloomBlurPixelProgram) == 420),
                  "Bloom blur pixel shader size mismatch");
    CGS_STATIC_ASSERT((sizeof(gacBloomBlurOldVertexProgram) == 404),
                  "Bloom legacy blur vertex shader size mismatch");
    CGS_STATIC_ASSERT((sizeof(gacBloomBlurOldPixelProgram) == 424),
                  "Bloom legacy blur pixel shader size mismatch");
}

// DWARF BrnPostFxBloom.cpp: the quad vertex of the three passes, a position and a texture coordinate.
typedef renderengine::VertexIterator2<renderengine::VertexTypeFloat3, renderengine::VertexTypeFloat2>
    PostFxBloomVertexIterator;

void BrnPostFxBloom::Construct(rw::IResourceAllocator* lpAllocator)
{
    CGS_STATIC_ASSERT((sizeof(BrnPostFxBloom) == 0x78), "ARTIST bloom size");
    CGS_STATIC_ASSERT((offsetof(BrnPostFxBloom, mpBloomVertexDescriptor) == 0x18), "ARTIST bloom descriptor");
    CGS_STATIC_ASSERT((offsetof(BrnPostFxBloom, mbUseNewBloom) == 0x1c), "ARTIST bloom mode");
    CGS_STATIC_ASSERT((offsetof(BrnPostFxBloom, mpBloomDSVertexProgram) == 0x20), "ARTIST bloom DS programs");
    CGS_STATIC_ASSERT((offsetof(BrnPostFxBloom, mpBloomBlurVertexProgram) == 0x3c), "ARTIST bloom blur programs");
    CGS_STATIC_ASSERT((offsetof(BrnPostFxBloom, mpBloomBlurOldVertexProgram) == 0x50), "ARTIST bloom old programs");
    CGS_STATIC_ASSERT((offsetof(BrnPostFxBloom, mfThreshold) == 0x70), "ARTIST bloom threshold");
    mpAllocator = lpAllocator;
    mbUseNewBloom = false;
    mbUseHardwareGaussianInBloom = false;
    {
        renderengine::VertexDescriptor::Parameters lVertexDescriptorParams;                 // DWARF :85
        lVertexDescriptorParams.maElements[0].mu16Stream = 0;
        lVertexDescriptorParams.maElements[0].miOffset = 0x002A23B9;
        lVertexDescriptorParams.maElements[0].mu8UsageIndex = 1;
        lVertexDescriptorParams.maElements[1].mu16Stream = 0;
        lVertexDescriptorParams.maElements[1].miOffset = 0x002C23A5;
        lVertexDescriptorParams.maElements[1].mu8UsageIndex = 6;
        rw::ResourceDescriptor lVertexDescriptorResDesc =                                   // DWARF :96
            renderengine::VertexDescriptor::GetResourceDescriptor(lVertexDescriptorParams);
        mBloomVertexDescriptorResource = lpAllocator->Allocate(lVertexDescriptorResDesc, 0);
        mpBloomVertexDescriptor =
            renderengine::VertexDescriptor::Initialize(&mBloomVertexDescriptorResource, &lVertexDescriptorParams);
    }

    {
        renderengine::ProgramBufferParameters lVsParameters;   // DWARF :105
        lVsParameters.SetType(0);
        lVsParameters.SetBuffer(gacBloomDSVertexProgram);
        lVsParameters.SetSize(sizeof(gacBloomDSVertexProgram));
        rw::ResourceDescriptor lVsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVsParameters);
        rw::Resource lVsResource = lpAllocator->Allocate(lVsResDesc, 0);
        mpBloomDSVertexProgram = renderengine::ProgramBuffer::Initialize(&lVsResource, &lVsParameters);
    }
    CGS_ASSERT_AT(mpBloomDSVertexProgram, "NULL != mpBloomDSVertexProgram", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 112);
    {
        renderengine::ProgramBufferParameters lPsParameters;   // DWARF :117
        lPsParameters.SetType(1);
        lPsParameters.SetBuffer(gacBloomDSPixelProgram);
        lPsParameters.SetSize(sizeof(gacBloomDSPixelProgram));
        rw::ResourceDescriptor lPsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPsParameters);
        rw::Resource lPsResource = lpAllocator->Allocate(lPsResDesc, 0);
        mpBloomDSPixelProgram = renderengine::ProgramBuffer::Initialize(&lPsResource, &lPsParameters);
    }
    CGS_ASSERT_AT(mpBloomDSPixelProgram, "NULL != mpBloomDSPixelProgram", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 124);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomDSVertexProgram, reinterpret_cast<const u8*>("kUvOffset_00_01"),
        &mBloomDSVertexVariableHandleUvOffset_00_01);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomDSVertexProgram, reinterpret_cast<const u8*>("kUvOffset_02_03"),
        &mBloomDSVertexVariableHandleUvOffset_02_03);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomDSPixelProgram, reinterpret_cast<const u8*>("kDotWithWhiteLevel"),
        &mBloomDSPixelVariableHandleDot);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomDSPixelProgram, reinterpret_cast<const u8*>("kThresholdAndScale"),
        &mBloomDSPixelVariableHandleThresholdScale);
    {
        renderengine::ProgramBufferParameters lVsParameters;   // DWARF :160
        lVsParameters.SetType(0);
        lVsParameters.SetBuffer(gacBloomBlurVertexProgram);
        lVsParameters.SetSize(sizeof(gacBloomBlurVertexProgram));
        rw::ResourceDescriptor lVsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVsParameters);
        rw::Resource lVsResource = lpAllocator->Allocate(lVsResDesc, 0);
        mpBloomBlurVertexProgram = renderengine::ProgramBuffer::Initialize(&lVsResource, &lVsParameters);
    }
    CGS_ASSERT_AT(mpBloomBlurVertexProgram, "NULL != mpBloomBlurVertexProgram", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 167);
    {
        renderengine::ProgramBufferParameters lPsParameters;   // DWARF :172
        lPsParameters.SetType(1);
        lPsParameters.SetBuffer(gacBloomBlurPixelProgram);
        lPsParameters.SetSize(sizeof(gacBloomBlurPixelProgram));
        rw::ResourceDescriptor lPsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPsParameters);
        rw::Resource lPsResource = lpAllocator->Allocate(lPsResDesc, 0);
        mpBloomBlurPixelProgram = renderengine::ProgramBuffer::Initialize(&lPsResource, &lPsParameters);
    }
    CGS_ASSERT_AT(mpBloomBlurPixelProgram, "NULL != mpBloomBlurPixelProgram", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 179);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurVertexProgram, reinterpret_cast<const u8*>("kUvOffset_00_01"),
        &mBloomBlurVertexVariableHandleUvOffset_00_01);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurVertexProgram, reinterpret_cast<const u8*>("kUvOffset_02_03"),
        &mBloomBlurVertexVariableHandleUvOffset_02_03);
    {
        renderengine::ProgramBufferParameters lVsParameters;   // DWARF :206
        lVsParameters.SetType(0);
        lVsParameters.SetBuffer(gacBloomBlurOldVertexProgram);
        lVsParameters.SetSize(sizeof(gacBloomBlurOldVertexProgram));
        rw::ResourceDescriptor lVsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVsParameters);
        rw::Resource lVsResource = lpAllocator->Allocate(lVsResDesc, 0);
        mpBloomBlurOldVertexProgram = renderengine::ProgramBuffer::Initialize(&lVsResource, &lVsParameters);
    }
    CGS_ASSERT_AT(mpBloomBlurOldVertexProgram, "NULL != mpBloomBlurOldVertexProgram", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 213);
    {
        renderengine::ProgramBufferParameters lPsParameters;   // DWARF :218
        lPsParameters.SetType(1);
        lPsParameters.SetBuffer(gacBloomBlurOldPixelProgram);
        lPsParameters.SetSize(sizeof(gacBloomBlurOldPixelProgram));
        rw::ResourceDescriptor lPsResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPsParameters);
        rw::Resource lPsResource = lpAllocator->Allocate(lPsResDesc, 0);
        mpBloomBlurOldPixelProgram = renderengine::ProgramBuffer::Initialize(&lPsResource, &lPsParameters);
    }
    CGS_ASSERT_AT(mpBloomBlurOldPixelProgram, "NULL != mpBloomBlurOldPixelProgram", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 225);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurOldVertexProgram, reinterpret_cast<const u8*>("kUvOffset_00_01"),
        &mBloomBlurOldVertexVariableHandleUvOffset_00_01);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurOldVertexProgram, reinterpret_cast<const u8*>("kUvOffset_02_03"),
        &mBloomBlurOldVertexVariableHandleUvOffset_02_03);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurOldVertexProgram, reinterpret_cast<const u8*>("kUvOffset_04_05"),
        &mBloomBlurOldVertexVariableHandleUvOffset_04_05);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurOldPixelProgram, reinterpret_cast<const u8*>("kTapWeights0_3"),
        &mBloomBlurOldPixelVariableHandleTapWeights_0_to_3);
    renderengine::ProgramBuffer::GetVariableHandleByName(
        mpBloomBlurOldPixelProgram, reinterpret_cast<const u8*>("kTapWeights4"),
        &mBloomBlurOldPixelVariableHandleTapWeights_4);
}

void BrnPostFxBloom::Destruct()
{
    CGS_ASSERT_AT(mpAllocator != 0, "mpAllocator", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 265);

    renderengine::VertexDescriptor::Release(mpBloomVertexDescriptor);
    mpAllocator->Free(mBloomVertexDescriptorResource);
}

void BrnPostFxBloom::Render(
    rw::graphics::postfx::RenderTarget* lpBloomRenderTarget,
    rw::graphics::postfx::RenderTarget* lpIntermediateRenderTarget,
    rw::graphics::postfx::RenderTarget* lpSourceRenderTarget,
    f32 lfThreshold, f32 lfWhiteLevel)
{
    mfThreshold = lfThreshold;
    mfWhiteLevel = lfWhiteLevel;

    shadow::Device::SetState(
        CgsDepthStencilStateFactory::GetState(E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
    shadow::Device::SetState(
        CgsRasterizerStateFactory::GetState(E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));

    if (mbUseNewBloom)
    {
        PrepareDownSampleBuffer(lpIntermediateRenderTarget, lpSourceRenderTarget);
        Generate1PassBlurredBloomBuffer(lpBloomRenderTarget,
                                        lpIntermediateRenderTarget);
    }
    else
    {
        PrepareDownSampleBuffer(lpBloomRenderTarget, lpSourceRenderTarget);
        Generate2PassBlurredBloomBuffer(lpBloomRenderTarget,
                                        lpIntermediateRenderTarget);
    }
}

void BrnPostFxBloom::PrepareDownSampleBuffer(rw::graphics::postfx::RenderTarget* lpDestRt,
                                             rw::graphics::postfx::RenderTarget* lpSourceRt)
{
    lpDestRt->Begin(0);

    shadow::Device::SetState(CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
    shadow::Device::SetVertexProgram(mpBloomDSVertexProgram);
    shadow::Device::SetPixelProgram(mpBloomDSPixelProgram);
    {
        renderengine::FloatShaderStateIterator lIterator;                                   // DWARF :303
        rw::math::fpu::Vector4Template<f32> lVector;
        f32 lFullInvWidth = 1.0f / static_cast<f32>(lpSourceRt->muWidth);
        f32 lFullInvHeight = 1.0f / static_cast<f32>(lpSourceRt->muHeight);
        f32 lfNumTaps = 4.0f;                                                               // DWARF :311
        rw::math::fpu::Vector4Template<f32> lOffset_00_01;
        rw::math::fpu::Vector4Template<f32> lOffset_02_03;
        lOffset_00_01.Set(-lFullInvWidth, -lFullInvHeight, lFullInvWidth, -lFullInvHeight);
        lOffset_02_03.Set(-lFullInvWidth, lFullInvHeight, lFullInvWidth, lFullInvHeight);
        renderengine::Device::BeginShaderStates(mBloomDSVertexVariableHandleUvOffset_00_01, lIterator);
        lIterator.Write(lOffset_00_01);
        ++lIterator.m_dest;
        renderengine::Device::BeginShaderStates(mBloomDSVertexVariableHandleUvOffset_02_03, lIterator);
        lIterator.Write(lOffset_02_03);
        ++lIterator.m_dest;
        lVector.Set(0.333333f / mfWhiteLevel, 0.333333f / mfWhiteLevel, 0.333333f / mfWhiteLevel, 0.0f);
        renderengine::Device::BeginShaderStates(mBloomDSPixelVariableHandleDot, lIterator);
        lIterator.Write(lVector);
        ++lIterator.m_dest;
        lVector.Set(mfThreshold, (1.0f / lfNumTaps) / (1.0f - mfThreshold), 0.0f, 0.0f);
        renderengine::Device::BeginShaderStates(mBloomDSPixelVariableHandleThresholdScale, lIterator);
        lIterator.Write(lVector);
    }
    {
        PostFxBloomVertexIterator lVertexIterator;                                          // DWARF :405
        shadow::Device::SetState(lpSourceRt->maColourTargets[0].GetTextureState(), 0);
        shadow::Device::SetVertexDescriptor(mpBloomVertexDescriptor);
        shadow::Device::FlushVertexProgramState();
        renderengine::Device::DirectDraw::Parameters lDirectDrawParams;
        lDirectDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));
        renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
        renderengine::Device::BeginDirectDraw(lDirectDrawParams, lDirectDrawBatchIterator);
        const rw::math::vpu::Vector4 lHalfPixelOffset4 = lpSourceRt->GetHalfPixelOffset();
        const rw::math::vpu::Vector2 lHalfPixelOffset(lHalfPixelOffset4.GetX(), lHalfPixelOffset4.GetY());
        if (lDirectDrawBatchIterator.BeginBatch(4, lVertexIterator))
        {
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 0.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 0.0f));
            lDirectDrawBatchIterator.EndBatch(lVertexIterator);
        }
        renderengine::Device::EndDirectDraw(lDirectDrawBatchIterator);
    }

    lpDestRt->Resolve(true, true);
}

void BrnPostFxBloom::Generate1PassBlurredBloomBuffer(rw::graphics::postfx::RenderTarget* lpBloomRt,
                                                     rw::graphics::postfx::RenderTarget* lpWorkRt)
{
    lpBloomRt->Begin(0);

    shadow::Device::SetVertexProgram(mpBloomBlurVertexProgram);
    shadow::Device::SetPixelProgram(mpBloomBlurPixelProgram);
    {
        renderengine::FloatShaderStateIterator lIterator;                                   // DWARF :464
        rw::math::fpu::Vector4Template<f32> lVector;
        f32 lFullInvWidth = 1.0f / static_cast<f32>(lpWorkRt->muWidth);
        f32 lFullInvHeight = 1.0f / static_cast<f32>(lpWorkRt->muHeight);
        rw::math::fpu::Vector4Template<f32> lOffset_00_01;
        rw::math::fpu::Vector4Template<f32> lOffset_02_03;
        lOffset_00_01.Set(-lFullInvWidth, -lFullInvHeight, lFullInvWidth, -lFullInvHeight);
        lOffset_02_03.Set(-lFullInvWidth, lFullInvHeight, lFullInvWidth, lFullInvHeight);
        renderengine::Device::BeginShaderStates(mBloomDSVertexVariableHandleUvOffset_00_01, lIterator);
        lIterator.Write(lOffset_00_01);
        ++lIterator.m_dest;
        renderengine::Device::BeginShaderStates(mBloomDSVertexVariableHandleUvOffset_02_03, lIterator);
        lIterator.Write(lOffset_02_03);
    }
    {
        PostFxBloomVertexIterator lVertexIterator;                                          // DWARF :490
        shadow::Device::SetState(lpWorkRt->maColourTargets[0].GetTextureState(), 0);
        shadow::Device::SetVertexDescriptor(mpBloomVertexDescriptor);
        shadow::Device::FlushVertexProgramState();
        renderengine::Device::DirectDraw::Parameters lDirectDrawParams;
        lDirectDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));
        renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
        renderengine::Device::BeginDirectDraw(lDirectDrawParams, lDirectDrawBatchIterator);
        const rw::math::vpu::Vector4 lHalfPixelOffset4 = lpWorkRt->GetHalfPixelOffset();
        const rw::math::vpu::Vector2 lHalfPixelOffset(lHalfPixelOffset4.GetX(), lHalfPixelOffset4.GetY());
        if (lDirectDrawBatchIterator.BeginBatch(4, lVertexIterator))
        {
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 0.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 0.0f));
            lDirectDrawBatchIterator.EndBatch(lVertexIterator);
        }
        renderengine::Device::EndDirectDraw(lDirectDrawBatchIterator);
    }

    lpBloomRt->Resolve(true, true);
}

void BrnPostFxBloom::Generate2PassBlurredBloomBuffer(rw::graphics::postfx::RenderTarget* lpBloomRt,
                                                     rw::graphics::postfx::RenderTarget* lpWorkRt)
{
    CGS_ASSERT_AT(lpWorkRt->muWidth == lpBloomRt->muWidth,
        "lpWorkRt->GetWidth() == lpBloomRt->GetWidth()", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 551);
    CGS_ASSERT_AT(lpWorkRt->muHeight == lpBloomRt->muHeight,
        "lpWorkRt->GetHeight() == lpBloomRt->GetHeight()", CGS_ARTIST_UNITY_BRNPOSTFXBLOOM_CPP_FILE, 552);

    f32 lfFullInvWidth = 1.0f / static_cast<f32>(lpWorkRt->muWidth);                        // DWARF :553
    f32 lfFullInvHeight = 1.0f / static_cast<f32>(lpWorkRt->muHeight);                      // DWARF :554

    shadow::Device::SetVertexProgram(mpBloomBlurOldVertexProgram);
    shadow::Device::SetPixelProgram(mpBloomBlurOldPixelProgram);
    shadow::Device::SetVertexDescriptor(mpBloomVertexDescriptor);

    // Two neighbouring taps become one bilinear tap. ARTIST holds the folded results: the weights at
    // 0x82047620..0x82047610, the offsets at 0x8204760C..0x82047600 and 0x82004EF4.
    f32 lafFiveWeightsFromNine[5];                                                          // DWARF :570
    f32 lafFiveOffsetsFromNine[5];                                                          // DWARF :571
    f32 lfTotalWeight = kafTapWeights[0] + kafTapWeights[1] + kafTapWeights[2] + kafTapWeights[3]   // DWARF :572
        + kafTapWeights[4] + kafTapWeights[5] + kafTapWeights[6] + kafTapWeights[7] + kafTapWeights[8];

    lafFiveWeightsFromNine[0] = (kafTapWeights[0] + kafTapWeights[1]) / lfTotalWeight;      // PS3 :580..:584
    lafFiveWeightsFromNine[1] = (kafTapWeights[2] + kafTapWeights[3]) / lfTotalWeight;
    lafFiveWeightsFromNine[2] = (kafTapWeights[4] + kafTapWeights[5]) / lfTotalWeight;
    lafFiveWeightsFromNine[3] = (kafTapWeights[6] + kafTapWeights[7]) / lfTotalWeight;
    lafFiveWeightsFromNine[4] = kafTapWeights[8] / lfTotalWeight;

    // PS3 :587..:591 (one Lerp each, scalar.h:277): the pair's shared tap lies between its two offsets. The odd offsets fold away, but
    // their words stay with the table: BrnRendererModule::Construct reads its 3.0f from kafTapOffsets[7] (ARTIST 0x8240B484).
    lafFiveOffsetsFromNine[0] = rw::math::fpu::Lerp(kafTapOffsets[0], kafTapOffsets[1],
        0.5f + 0.5f * ((kafTapWeights[1] - kafTapWeights[0]) / (kafTapWeights[0] + kafTapWeights[1])));
    lafFiveOffsetsFromNine[1] = rw::math::fpu::Lerp(kafTapOffsets[2], kafTapOffsets[3],
        0.5f + 0.5f * ((kafTapWeights[3] - kafTapWeights[2]) / (kafTapWeights[2] + kafTapWeights[3])));
    lafFiveOffsetsFromNine[2] = rw::math::fpu::Lerp(kafTapOffsets[4], kafTapOffsets[5],
        0.5f + 0.5f * ((kafTapWeights[5] - kafTapWeights[4]) / (kafTapWeights[4] + kafTapWeights[5])));
    lafFiveOffsetsFromNine[3] = rw::math::fpu::Lerp(kafTapOffsets[6], kafTapOffsets[7],
        0.5f + 0.5f * ((kafTapWeights[7] - kafTapWeights[6]) / (kafTapWeights[6] + kafTapWeights[7])));
    lafFiveOffsetsFromNine[4] = kafTapOffsets[8];
    {
        renderengine::FloatShaderStateIterator lIterator;                                   // DWARF :595
        rw::math::fpu::Vector4Template<f32> lVector;
        lVector.Set(lafFiveWeightsFromNine[0], lafFiveWeightsFromNine[1], lafFiveWeightsFromNine[2],
            lafFiveWeightsFromNine[3]);
        renderengine::Device::BeginShaderStates(mBloomBlurOldPixelVariableHandleTapWeights_0_to_3, lIterator);
        lIterator.Write(lVector);
        ++lIterator.m_dest;
        lVector.Set(lafFiveWeightsFromNine[4], 0.0f, 0.0f, 0.0f);
        renderengine::Device::BeginShaderStates(mBloomBlurOldPixelVariableHandleTapWeights_4, lIterator);
        lIterator.Write(lVector);
    }

    lpWorkRt->Begin(0);
    {
        renderengine::FloatShaderStateIterator lIterator;                                   // DWARF :614
        rw::math::fpu::Vector4Template<f32> lVector;
        rw::math::fpu::Vector4Template<f32> lOffset_00_01;
        rw::math::fpu::Vector4Template<f32> lOffset_02_03;
        rw::math::fpu::Vector4Template<f32> lOffset_04_05;
        lOffset_00_01.Set(lfFullInvWidth * lafFiveOffsetsFromNine[0], 0.0f, lfFullInvWidth * lafFiveOffsetsFromNine[1], 0.0f);
        lOffset_02_03.Set(lfFullInvWidth * lafFiveOffsetsFromNine[2], 0.0f, lfFullInvWidth * lafFiveOffsetsFromNine[3], 0.0f);
        lOffset_04_05.Set(lfFullInvWidth * lafFiveOffsetsFromNine[4], 0.0f, 0.0f, 0.0f);
        renderengine::Device::BeginShaderStates(mBloomBlurOldVertexVariableHandleUvOffset_00_01, lIterator);
        lIterator.Write(lOffset_00_01);
        ++lIterator.m_dest;
        renderengine::Device::BeginShaderStates(mBloomBlurOldVertexVariableHandleUvOffset_02_03, lIterator);
        lIterator.Write(lOffset_02_03);
        ++lIterator.m_dest;
        renderengine::Device::BeginShaderStates(mBloomBlurOldVertexVariableHandleUvOffset_04_05, lIterator);
        lIterator.Write(lOffset_04_05);

        PostFxBloomVertexIterator lVertexIterator;                                          // DWARF :645
        shadow::Device::SetState(lpBloomRt->maColourTargets[0].GetTextureState(), 0);
        shadow::Device::FlushVertexProgramState();
        renderengine::Device::DirectDraw::Parameters lDirectDrawParams;
        lDirectDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));
        renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
        renderengine::Device::BeginDirectDraw(lDirectDrawParams, lDirectDrawBatchIterator);
        const rw::math::vpu::Vector4 lHalfPixelOffset4 = lpBloomRt->GetHalfPixelOffset();
        const rw::math::vpu::Vector2 lHalfPixelOffset(lHalfPixelOffset4.GetX(), lHalfPixelOffset4.GetY());
        if (lDirectDrawBatchIterator.BeginBatch(4, lVertexIterator))
        {
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 0.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 0.0f));
            lDirectDrawBatchIterator.EndBatch(lVertexIterator);
        }
        renderengine::Device::EndDirectDraw(lDirectDrawBatchIterator);
    }

    lpWorkRt->Resolve(true, true);

    lpBloomRt->Begin(0);
    {
        renderengine::FloatShaderStateIterator lIterator;                                   // DWARF :677
        rw::math::fpu::Vector4Template<f32> lVector;
        rw::math::fpu::Vector4Template<f32> lOffset_00_01;
        rw::math::fpu::Vector4Template<f32> lOffset_02_03;
        rw::math::fpu::Vector4Template<f32> lOffset_04_05;
        lOffset_00_01.Set(0.0f, lfFullInvHeight * lafFiveOffsetsFromNine[0], 0.0f, lfFullInvHeight * lafFiveOffsetsFromNine[1]);
        lOffset_02_03.Set(0.0f, lfFullInvHeight * lafFiveOffsetsFromNine[2], 0.0f, lfFullInvHeight * lafFiveOffsetsFromNine[3]);
        lOffset_04_05.Set(0.0f, lfFullInvHeight * lafFiveOffsetsFromNine[4], 0.0f, 0.0f);
        renderengine::Device::BeginShaderStates(mBloomBlurOldVertexVariableHandleUvOffset_00_01, lIterator);
        lIterator.Write(lOffset_00_01);
        ++lIterator.m_dest;
        renderengine::Device::BeginShaderStates(mBloomBlurOldVertexVariableHandleUvOffset_02_03, lIterator);
        lIterator.Write(lOffset_02_03);
        ++lIterator.m_dest;
        renderengine::Device::BeginShaderStates(mBloomBlurOldVertexVariableHandleUvOffset_04_05, lIterator);
        lIterator.Write(lOffset_04_05);

        PostFxBloomVertexIterator lVertexIterator;                                          // DWARF :708
        shadow::Device::SetState(lpWorkRt->maColourTargets[0].GetTextureState(), 0);
        shadow::Device::FlushVertexProgramState();
        renderengine::Device::DirectDraw::Parameters lDirectDrawParams;
        lDirectDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));
        renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
        renderengine::Device::BeginDirectDraw(lDirectDrawParams, lDirectDrawBatchIterator);
        const rw::math::vpu::Vector4 lHalfPixelOffset4 = lpWorkRt->GetHalfPixelOffset();
        const rw::math::vpu::Vector2 lHalfPixelOffset(lHalfPixelOffset4.GetX(), lHalfPixelOffset4.GetY());
        if (lDirectDrawBatchIterator.BeginBatch(4, lVertexIterator))
        {
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, -1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 1.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(-1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(0.0f, 0.0f));
            lVertexIterator.Write(rw::math::vpu::Vector3(1.0f, 1.0f, 0.0f), lHalfPixelOffset + rw::math::vpu::Vector2(1.0f, 0.0f));
            lDirectDrawBatchIterator.EndBatch(lVertexIterator);
        }
        renderengine::Device::EndDirectDraw(lDirectDrawBatchIterator);
    }

    lpBloomRt->Resolve(true, true);
}
