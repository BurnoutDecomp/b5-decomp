#include "GameSource/Game/BrnLoadingScreenRenderer.h"
#include "GameShared/GameClasses/System/CgsHardwareSku.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [diag] bring-up traces
#include "GameSource/Resource/BrnResourceAllocator.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"
#include <cstring>
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "rw/math/fpu/vector2_operation.h"
#include "rw/math/fpu/trig.h"
#include "rw/core/base/detail/hosttype.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"
#include <ppcintrinsics.h>

// DWARF BrnLoadingScreenRenderer.cpp:28..:38: the four embedded tiled DXT5 pictures. ARTIST keeps them in this unit's .data
// (0x82CDC078, 0x82CE0078, 0x82EE0078, 0x82F20078), directly before the texture sizes below. The include is extracted from
// ARTIST by tools/extract_x360_loading_textures.py; the car array becomes the reusable scratch allocator after its upload.
namespace BrnGame
{
#include "../../../build/x360/generated/BrnLoadingScreenTextures.generated.inc"
}

// DWARF BrnLoadingScreenRenderer.cpp:80..87 and :89..:96: the texture sizes and the part of each texture the picture fills are plain
// file-scope floats (the dump prints no extern: internal linkage, non-const). ARTIST keeps the sixteen in .data, the filled parts
// first (0x82F24078..0x82F24094, then 0x82F24098..0x82F240B4), so they are defined in that order here; values read from the image.
static f32 KF_ARROW_TEXTURE_WIDTH    = 53.5f;    // 0x82F24078
static f32 KF_ARROW_TEXTURE_HEIGHT   = 53.5f;    // 0x82F2407C
static f32 KF_CAR_TEXTURE_WIDTH      = 1280.0f;  // 0x82F24080
static f32 KF_CAR_TEXTURE_HEIGHT     = 720.0f;   // 0x82F24084
static f32 KF_TEXT_TEXTURE_WIDTH     = 427.0f;   // 0x82F24088
static f32 KF_TEXT_TEXTURE_HEIGHT    = 57.0f;    // 0x82F2408C
static f32 KF_BOX_TEXTURE_WIDTH      = 51.0f;    // 0x82F24090
static f32 KF_BOX_TEXTURE_HEIGHT     = 51.0f;    // 0x82F24094
static f32 KF_ARROW_PADDED_WIDTH  = 64.0f;     // 0x82F24098
static f32 KF_ARROW_PADDED_HEIGHT = 64.0f;     // 0x82F2409C
static f32 KF_CAR_PADDED_WIDTH    = 2048.0f;   // 0x82F240A0
static f32 KF_CAR_PADDED_HEIGHT   = 1024.0f;   // 0x82F240A4
static f32 KF_TEXT_PADDED_WIDTH   = 512.0f;    // 0x82F240A8
static f32 KF_TEXT_PADDED_HEIGHT  = 512.0f;    // 0x82F240AC
static f32 KF_BOX_PADDED_WIDTH    = 64.0f;     // 0x82F240B0
static f32 KF_BOX_PADDED_HEIGHT   = 64.0f;     // 0x82F240B4

// DWARF :98..:105, the share of the whole: start-up initialisers 0x82C4E320..0x82C4E400 (table slots 0x82CD078C..0x82CD07A8), one load
// of each pair and an fdivs.
static f32 KF_ARROW_MAX_U = KF_ARROW_TEXTURE_WIDTH / KF_ARROW_PADDED_WIDTH;
static f32 KF_ARROW_MAX_V = KF_ARROW_TEXTURE_HEIGHT / KF_ARROW_PADDED_HEIGHT;
static f32 KF_CAR_MAX_U   = KF_CAR_TEXTURE_WIDTH / KF_CAR_PADDED_WIDTH;
static f32 KF_CAR_MAX_V   = KF_CAR_TEXTURE_HEIGHT / KF_CAR_PADDED_HEIGHT;
static f32 KF_TEXT_MAX_U  = KF_TEXT_TEXTURE_WIDTH / KF_TEXT_PADDED_WIDTH;
static f32 KF_TEXT_MAX_V  = KF_TEXT_TEXTURE_HEIGHT / KF_TEXT_PADDED_HEIGHT;
static f32 KF_BOX_MAX_U   = KF_BOX_TEXTURE_WIDTH / KF_BOX_PADDED_WIDTH;
static f32 KF_BOX_MAX_V   = KF_BOX_TEXTURE_HEIGHT / KF_BOX_PADDED_HEIGHT;
// DWARF :107, indexed by E_LOADINGLANGUAGE (the Japanese entry uses the English strip). Initialiser 0x82C4E420: one reciprocal of the
// texture height, then a product each.
static f32 KAF_TEXT_MIN_V[BrnGame::LoadingScreenRenderer::E_LOADINGLANGUAGE_COUNT] =
{
    28.0f  / KF_TEXT_PADDED_HEIGHT,   // 0x82038B1C
    28.0f  / KF_TEXT_PADDED_HEIGHT,   // 0x82038B1C
    428.0f / KF_TEXT_PADDED_HEIGHT,   // 0x8203B5E4
    128.0f / KF_TEXT_PADDED_HEIGHT,   // 0x820080E4
    328.0f / KF_TEXT_PADDED_HEIGHT,   // 0x8203B5E0
    228.0f / KF_TEXT_PADDED_HEIGHT   // 0x8203B5DC
};

// DWARF :117..:148: the screen's tunables, plain file-scope floats in .data (0x82F240B8..0x82F24118) in this order.
static f32 KF_ROTATE_MIN_SPEED        = 550.0f;   // 0x82F240B8
static f32 KF_ROTATE_MAX_SPEED        = 550.0f;   // 0x82F240BC
static f32 KF_ROTATE_ACCELERATION     = 0.5f;     // 0x82F240C0
static f32 KF_ROTATION_CENTRE_X       = 700.0f;   // 0x82F240C4
static f32 KF_ROTATION_CENTRE_Y       = 625.0f;   // 0x82F240C8
static f32 KF_ROTATION_SCALE          = 1.0f;     // 0x82F240CC
static f32 KF_ROTATION_RED            = 1.0f;     // 0x82F240D0
static f32 KF_ROTATION_GREEN          = 1.0f;     // 0x82F240D4
static f32 KF_ROTATION_BLUE           = 1.0f;     // 0x82F240D8

static f32 KF_BOX_CENTRE_X            = 700.0f;   // 0x82F240DC
static f32 KF_BOX_CENTRE_Y            = 625.0f;   // 0x82F240E0
static f32 KF_BOX_SCALE               = 1.0f;     // 0x82F240E4

static f32 KF_ARROW_BOX_OFFSET_X      = 0.0f;     // 0x82FAE4B4 (.bss)
static f32 KF_ARROW_BOX_OFFSET_Y      = 5.0f;     // 0x82F240E8
static f32 KF_ARROW_SCALE             = 1.0f;     // 0x82F240EC
static f32 KF_ARROW_MAX_TRANSLATION   = 10.0f;    // 0x82F240F0
static f32 KF_ARROW_SPEED             = 30.0f;    // 0x82F240F4

static f32 KF_ARROW_AND_BOX_ROTATION  = -8.0f;    // 0x82F240F8

static f32 KF_TEXT_OFFSET_FROM_ARROW_X = 220.0f;  // 0x82F240FC
static f32 KF_TEXT_OFFSET_FROM_ARROW_Y = -32.0f;  // 0x82F24100
static f32 KF_TEXT_SCALE              = 0.9f;     // 0x82F24104
static f32 KF_TEXT_ROTATION           = -8.0f;    // 0x82F24108

static f32 KF_FADE_IN_SPEED           = 1.0f;     // 0x82F2410C
static f32 KF_FADE_OUT_SPEED          = 2.0f;     // 0x82F24110
static f32 KF_BLACK_FADE_POINT        = 0.5f;     // 0x82F24114
static f32 KF_ALPHA_FADE_POINT        = 0.5f;     // 0x82F24118

namespace BrnGame
{
    // @ 0x823C6B08 - create a 2D texture sized W x H and upload the supplied pixel data.
    renderengine::Texture2D* LoadingScreenRenderer::SetupLoadingScreenTexture(
        f32 lfWidth, f32 lfHeight, void* lpcData, s32 liDataSize)
    {
        BrnResource::LinearResourceAllocator* lpAllocator = BrnResource::GetEmbeddedTextureAllocator();

        renderengine::Texture2D::Parameters lTextureParams;
        lTextureParams.SetFlags(0);
        lTextureParams.SetHeight(static_cast<u32>(static_cast<s32>(lfHeight + 0.5f)));
        lTextureParams.SetWidth(static_cast<u32>(static_cast<s32>(lfWidth + 0.5f)));
        lTextureParams.SetFormat(renderengine::PIXELFORMAT_DXT5);
        lTextureParams.SetMipLevels(1);

        rw::ResourceDescriptor lTextureDesc;
        lTextureDesc = renderengine::Texture2D::GetResourceDescriptor(lTextureParams);

        rw::Resource lResource;
        lResource = lpAllocator->Allocate(lTextureDesc, 0);

        renderengine::Texture2D* lpTexture;
        lpTexture = renderengine::Texture2D::Initialize(lResource, lTextureParams);

        renderengine::Texture::Locked lLockedTexture;
        lpTexture->Lock(0, 0, 0, lLockedTexture);
        CgsCore::MemCpy(lLockedTexture.mpPixelData, lpcData, static_cast<u32>(liDataSize));
        lpTexture->Unlock(lLockedTexture);

        return lpTexture;
    }

    // ARTIST 823CE208. Preserve the exact initialization stores: this object is
    // statically zeroed before Construct; the function does not reset every field.
    void LoadingScreenRenderer::Construct()
    {
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "Sizes: Arrow=" << 0x4000
                << ", Car=" << 0x200000 << ", Text=" << 0x40000 << ", Box=" << 0x4000 << "\n";
        mpArrowTexture = SetupLoadingScreenTexture(KF_ARROW_PADDED_WIDTH, KF_ARROW_PADDED_HEIGHT, gpLoadingScreenTextureArrow, 0x4000);
        mpCarTexture = SetupLoadingScreenTexture(KF_CAR_PADDED_WIDTH, KF_CAR_PADDED_HEIGHT, gpLoadingScreenTextureCar, 0x200000);
        mpTextTexture = SetupLoadingScreenTexture(KF_TEXT_PADDED_WIDTH, KF_TEXT_PADDED_HEIGHT, gpLoadingScreenTextureText, 0x40000);
        mpBoxTexture = SetupLoadingScreenTexture(KF_BOX_PADDED_WIDTH, KF_BOX_PADDED_HEIGHT, gpLoadingScreenTextureBox, 0x4000);
        mReusableDataBuffer.Construct();
        mReusableDataBuffer.Create(gpLoadingScreenTextureCar, 0x200000);
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "Created re-usable data buffer of " << 0x200000 << " bytes\n";
        mbVisible = false;
        switch (CgsSystem::HardwareSku::FindLanguage())
        {
        case 7: case 8: meLanguage = E_LOADINGLANGUAGE_ENGLISH; break;
        case 10: meLanguage = E_LOADINGLANGUAGE_FRENCH; break;
        case 15: meLanguage = E_LOADINGLANGUAGE_ITALIAN; break;
        case 11: meLanguage = E_LOADINGLANGUAGE_GERMAN; break;
        case 22: meLanguage = E_LOADINGLANGUAGE_SPANISH; break;
        case 16: meLanguage = E_LOADINGLANGUAGE_JAPANESE; break;
        default:
            CgsDev::Assert::BeginAssert();
            {
                CgsDev::StrStream message(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
                message << "Language does not match SKU\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/BrnLoadingScreenRenderer.cpp", 245));
            }
            CgsDev::Assert::EndAssert();
            break;
        }
        mbRenderInBackground = false;
        mbBlackOverlayHiding = false;
        mbBlackOverlayVisible = false;
        mbKillBlackOverlayWhenDone = false;
        mfBlackOverlayFade = 0.0f;
        mfArrowTranslation = 0.0f;
        mfRotateSpeedInterp = 0.0f;
        mfArrowDirection = 1.0f;
    }

    // @ 0x823AAD48 - map a command onto the visibility / black-overlay state.
    void LoadingScreenRenderer::AddCommand(ELoadingScreenCommand leCommand)
    {
        switch (leCommand)
        {
        case E_LSC_HIDE:
            mbHiding = true;
            return;
        case E_LSC_SHOW:
            mbVisible = true;
            mbHiding = false;
            mbRenderInBackground = false;
            mbKillBlackOverlayWhenDone = true;
            return;
        case E_LSC_SHOWSAVELOADBG:
            mbRenderInBackground = true;
            mbVisible = true;
            mbHiding = false;
            mbKillBlackOverlayWhenDone = true;
            return;
        case E_LSC_BLACKFADEOUT:
            mfBlackOverlayFade = 0.0f;
            mbBlackOverlayVisible = true;
            mbBlackOverlayHiding = false;
            mbKillBlackOverlayWhenDone = false;
            return;
        case E_LSC_BLACKFADEIN:
            mfBlackOverlayFade = 1.2f;
            mbBlackOverlayVisible = true;
            mbBlackOverlayHiding = true;
            mbKillBlackOverlayWhenDone = false;
            return;
        default:
            break;
        }
    }

    // @ 0x823E79C8 - draw the background, the box/text panels and the spinning arrow.
    void LoadingScreenRenderer::Render(CgsGraphics::Im2d* lpIm2dRenderBuffer)
    {
        using namespace CgsGraphics;

        // DWARF :422..:429. ARTIST 0x823E79EC..0x823E7B14: eight function statics behind one guard word (0x82FAEBC0), each a size times
        // the 0.5 at 0x82001DA0; the arrow pair halves the same two sizes as the rotation pair.
        static f32 KF_HALF_ROTATION_WIDTH  = KF_ARROW_TEXTURE_WIDTH * 0.5f;
        static f32 KF_HALF_ROTATION_HEIGHT = KF_ARROW_TEXTURE_HEIGHT * 0.5f;
        static f32 KF_HALF_TEXT_WIDTH      = KF_TEXT_TEXTURE_WIDTH * 0.5f;
        static f32 KF_HALF_TEXT_HEIGHT     = KF_TEXT_TEXTURE_HEIGHT * 0.5f;
        static f32 KF_HALF_BOX_WIDTH       = KF_BOX_TEXTURE_WIDTH * 0.5f;
        static f32 KF_HALF_BOX_HEIGHT      = KF_BOX_TEXTURE_HEIGHT * 0.5f;
        static f32 KF_HALF_ARROW_WIDTH     = KF_ARROW_TEXTURE_WIDTH * 0.5f;
        static f32 KF_HALF_ARROW_HEIGHT    = KF_ARROW_TEXTURE_HEIGHT * 0.5f;

        // ARTIST 0x823E7B1C..0x823E7B3C works the arrow's share out again on every call, before the visibility test.
        KF_ARROW_MAX_U = KF_ARROW_TEXTURE_WIDTH / KF_ARROW_PADDED_WIDTH;
        KF_ARROW_MAX_V = KF_ARROW_TEXTURE_HEIGHT / KF_ARROW_PADDED_HEIGHT;

        if (mbVisible)
        {
            CgsGraphics::Basic2dColouredTexturedVertex lWVertexList[4];

            lpIm2dRenderBuffer->BeginRendering();

            CgsGraphics::Im2dTransform lScreenXForm;
            lScreenXForm.Construct(rw::math::vpu::Vector2(-1.0f, 1.0f),
                                   rw::math::vpu::GetVector2_XAxis() * (2.0f / 1280.0f),
                                   rw::math::vpu::GetVector2_YAxis() * (-2.0f / 720.0f),
                                   0.0f,
                                   rw::math::vpu::GetVector4_Zero(),
                                   rw::math::vpu::GetVector4_One());
            lScreenXForm.TransformByAspectRatio();
            lpIm2dRenderBuffer->SetTransform(lScreenXForm);

            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpRasterizerState_CullNone);
            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpBlendState_Standard);
            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpDepthStencilState_ZBufferOff);
            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpSamplerState_Linear_MipNearest_ClampUV);

            // Behind the save / load prompt the picture stops at 35% brightness and nothing else is drawn.
            f32 lfFadeMax = 1.0f;
            if (mbRenderInBackground)
            {
                lfFadeMax = KF_BLACK_FADE_POINT * 0.35f;   // 0x8203A470
            }

            if (mbHiding)
            {
                mfFade -= mfTimeStep * KF_FADE_OUT_SPEED;
                if (mfFade < 0.0f)
                {
                    mfFade = 0.0f;
                    mbVisible = false;
                    mbHiding = false;
                }
            }
            else
            {
                mfFade += mfTimeStep * KF_FADE_IN_SPEED;
                if (mfFade >= lfFadeMax)
                {
                    mfFade = lfFadeMax;
                }
            }

            // One fade drives two stages: the picture comes up from black first, then the arrow and the text fade in over it.
            f32 lfBlackFade, lfFGAlphaFade;
            lfBlackFade = (mfFade < KF_BLACK_FADE_POINT) ? (mfFade / KF_BLACK_FADE_POINT) : 1.0f;
            lfFGAlphaFade = (mfFade < KF_ALPHA_FADE_POINT) ? 0.0f : ((mfFade - KF_ALPHA_FADE_POINT) / (1.0f - KF_ALPHA_FADE_POINT));

            const s32 liColour = static_cast<s32>(lfBlackFade * 255.0f + 0.5f);
            const s32 liAlpha = static_cast<s32>(lfFGAlphaFade * 255.0f + 0.5f);

            {
                lpIm2dRenderBuffer->SetTexture(mpCarTexture);

                const f32 lfCarTextureHeight = (KF_CAR_TEXTURE_WIDTH * 720.0f) / 1280.0f;
                const f32 lfCarTextureOffset = (720.0f - lfCarTextureHeight) * 0.5f;

                lWVertexList[0].mv2Pos.Set(0.0f, lfCarTextureOffset);
                lWVertexList[1].mv2Pos.Set(0.0f, lfCarTextureHeight + lfCarTextureOffset);
                lWVertexList[2].mv2Pos.Set(1280.0f, lfCarTextureOffset);
                lWVertexList[3].mv2Pos.Set(1280.0f, lfCarTextureHeight + lfCarTextureOffset);

                lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, KF_CAR_MAX_V);
                lWVertexList[2].mv2Tex0UV.Set(KF_CAR_MAX_U, 0.0f);
                lWVertexList[3].mv2Tex0UV.Set(KF_CAR_MAX_U, KF_CAR_MAX_V);

                lWVertexList[0].mv4Colour = rw::RGBA(static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liColour), 255);
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);

                // The strips above and below the picture, both submitted even when they have no height.
                lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[2].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[3].mv2Tex0UV.Set(0.0f, 0.0f);

                lWVertexList[0].mv4Colour = rw::RGBA(0, 0, 0, 255);
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lWVertexList[0].mv2Pos.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Pos.Set(0.0f, lfCarTextureOffset);
                lWVertexList[2].mv2Pos.Set(1280.0f, 0.0f);
                lWVertexList[3].mv2Pos.Set(1280.0f, lfCarTextureOffset);

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);

                lWVertexList[0].mv2Pos.Set(0.0f, lfCarTextureHeight + lfCarTextureOffset);
                lWVertexList[1].mv2Pos.Set(0.0f, 720.0f);
                lWVertexList[2].mv2Pos.Set(1280.0f, lfCarTextureHeight + lfCarTextureOffset);
                lWVertexList[3].mv2Pos.Set(1280.0f, 720.0f);
                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);
            }

            // DWARF :569; ARTIST 0x82F241FC, read again before each of the three blocks.
            static bool _lbRotationAnimation = true;

            if (!mbRenderInBackground && _lbRotationAnimation)
            {
                lpIm2dRenderBuffer->SetTexture(mpArrowTexture);

                mfRotateSpeedInterp += KF_ROTATE_ACCELERATION * mfTimeStep;
                if (mfRotateSpeedInterp > 2.0f * rw::math::fpu::PI)
                {
                    mfRotateSpeedInterp -= 2.0f * rw::math::fpu::PI;
                }

                const f32 mfSpeed = (KF_ROTATE_MAX_SPEED - KF_ROTATE_MIN_SPEED) * (rw::math::fpu::Sin(mfRotateSpeedInterp) + 1.0f) * 0.5f
                                    + KF_ROTATE_MIN_SPEED;
                mfArrowRotation += mfSpeed * mfTimeStep;
                if (mfArrowRotation > 180.0f)
                {
                    mfArrowRotation -= 360.0f;
                }

                f32 lfSin, lfCos;
                rw::math::fpu::SinCos(mfArrowRotation * rw::math::fpu::DEGREES_TO_RADIANS, lfSin, lfCos);

                Basic2dColouredVertex::Vector2 lXMinYMin(-KF_HALF_ROTATION_WIDTH, -KF_HALF_ROTATION_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMin(KF_HALF_ROTATION_WIDTH, -KF_HALF_ROTATION_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMinYMax(-KF_HALF_ROTATION_WIDTH, KF_HALF_ROTATION_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMax(KF_HALF_ROTATION_WIDTH, KF_HALF_ROTATION_HEIGHT);
                Basic2dColouredVertex::Vector2 lOffset(KF_ROTATION_CENTRE_X, KF_ROTATION_CENTRE_Y);

                lXMinYMin = RotatePointAroundAngle(lXMinYMin, lfSin, lfCos) * KF_ROTATION_SCALE;
                lXMaxYMin = RotatePointAroundAngle(lXMaxYMin, lfSin, lfCos) * KF_ROTATION_SCALE;
                lXMinYMax = RotatePointAroundAngle(lXMinYMax, lfSin, lfCos) * KF_ROTATION_SCALE;
                lXMaxYMax = RotatePointAroundAngle(lXMaxYMax, lfSin, lfCos) * KF_ROTATION_SCALE;

                lWVertexList[0].mv2Pos.Set(lXMinYMin.X() + lOffset.X(), lXMinYMin.Y() + lOffset.Y());
                lWVertexList[1].mv2Pos.Set(lXMinYMax.X() + lOffset.X(), lXMinYMax.Y() + lOffset.Y());
                lWVertexList[2].mv2Pos.Set(lXMaxYMin.X() + lOffset.X(), lXMaxYMin.Y() + lOffset.Y());
                lWVertexList[3].mv2Pos.Set(lXMaxYMax.X() + lOffset.X(), lXMaxYMax.Y() + lOffset.Y());

                lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, KF_ARROW_MAX_V);
                lWVertexList[2].mv2Tex0UV.Set(KF_ARROW_MAX_U, 0.0f);
                lWVertexList[3].mv2Tex0UV.Set(KF_ARROW_MAX_U, KF_ARROW_MAX_V);

                const s32 liRotationRed = static_cast<s32>(static_cast<f32>(liColour) * KF_ROTATION_RED + 0.5f);
                const s32 liRotationGreen = static_cast<s32>(static_cast<f32>(liColour) * KF_ROTATION_GREEN + 0.5f);
                const s32 liRotationBlue = static_cast<s32>(static_cast<f32>(liColour) * KF_ROTATION_BLUE + 0.5f);

                lWVertexList[0].mv4Colour = rw::RGBA(static_cast<u8>(liRotationRed), static_cast<u8>(liRotationGreen), static_cast<u8>(liRotationBlue), static_cast<u8>(liAlpha));
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);
            }

            if (!mbRenderInBackground && !_lbRotationAnimation)
            {
                lpIm2dRenderBuffer->SetTexture(mpBoxTexture);

                f32 lfSin, lfCos;
                rw::math::fpu::SinCos(KF_ARROW_AND_BOX_ROTATION * rw::math::fpu::DEGREES_TO_RADIANS, lfSin, lfCos);

                Basic2dColouredVertex::Vector2 lXMinYMin(-KF_HALF_BOX_WIDTH, -KF_HALF_BOX_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMin(KF_HALF_BOX_WIDTH, -KF_HALF_BOX_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMinYMax(-KF_HALF_BOX_WIDTH, KF_HALF_BOX_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMax(KF_HALF_BOX_WIDTH, KF_HALF_BOX_HEIGHT);
                Basic2dColouredVertex::Vector2 lOffset(KF_BOX_CENTRE_X, KF_BOX_CENTRE_Y);

                lXMinYMin = RotatePointAroundAngle(lXMinYMin, lfSin, lfCos) * KF_BOX_SCALE;
                lXMaxYMin = RotatePointAroundAngle(lXMaxYMin, lfSin, lfCos) * KF_BOX_SCALE;
                lXMinYMax = RotatePointAroundAngle(lXMinYMax, lfSin, lfCos) * KF_BOX_SCALE;
                lXMaxYMax = RotatePointAroundAngle(lXMaxYMax, lfSin, lfCos) * KF_BOX_SCALE;

                lWVertexList[0].mv2Pos.Set(lXMinYMin.X() + lOffset.X(), lXMinYMin.Y() + lOffset.Y());
                lWVertexList[1].mv2Pos.Set(lXMinYMax.X() + lOffset.X(), lXMinYMax.Y() + lOffset.Y());
                lWVertexList[2].mv2Pos.Set(lXMaxYMin.X() + lOffset.X(), lXMaxYMin.Y() + lOffset.Y());
                lWVertexList[3].mv2Pos.Set(lXMaxYMax.X() + lOffset.X(), lXMaxYMax.Y() + lOffset.Y());

                lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, KF_BOX_MAX_V);
                lWVertexList[2].mv2Tex0UV.Set(KF_BOX_MAX_U, 0.0f);
                lWVertexList[3].mv2Tex0UV.Set(KF_BOX_MAX_U, KF_BOX_MAX_V);

                lWVertexList[0].mv4Colour = rw::RGBA(static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liAlpha));
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);
            }

            if (!mbRenderInBackground && !_lbRotationAnimation)
            {
                lpIm2dRenderBuffer->SetTexture(mpArrowTexture);

                mfArrowTranslation += mfArrowDirection * mfTimeStep * KF_ARROW_SPEED;
                if (mfArrowTranslation > KF_ARROW_MAX_TRANSLATION)
                {
                    mfArrowTranslation = KF_ARROW_MAX_TRANSLATION - (mfArrowTranslation - KF_ARROW_MAX_TRANSLATION);
                    mfArrowDirection = -mfArrowDirection;
                }
                if (mfArrowTranslation < 0.0f)
                {
                    mfArrowTranslation = -mfArrowTranslation;
                    mfArrowDirection = -mfArrowDirection;
                }

                f32 lfSin, lfCos;
                rw::math::fpu::SinCos(KF_ARROW_AND_BOX_ROTATION * rw::math::fpu::DEGREES_TO_RADIANS, lfSin, lfCos);

                Basic2dColouredVertex::Vector2 lXMinYMin(-KF_HALF_ARROW_WIDTH, -KF_HALF_ARROW_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMin(KF_HALF_ARROW_WIDTH, -KF_HALF_ARROW_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMinYMax(-KF_HALF_ARROW_WIDTH, KF_HALF_ARROW_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMax(KF_HALF_ARROW_WIDTH, KF_HALF_ARROW_HEIGHT);
                Basic2dColouredVertex::Vector2 lPreRotateOffset(KF_ARROW_BOX_OFFSET_X, KF_ARROW_BOX_OFFSET_Y - mfArrowTranslation);
                Basic2dColouredVertex::Vector2 lOffset(KF_BOX_CENTRE_X, KF_BOX_CENTRE_Y);

                lXMinYMin = RotatePointAroundAngle(lXMinYMin + lPreRotateOffset, lfSin, lfCos) * KF_ARROW_SCALE;
                lXMaxYMin = RotatePointAroundAngle(lXMaxYMin + lPreRotateOffset, lfSin, lfCos) * KF_ARROW_SCALE;
                lXMinYMax = RotatePointAroundAngle(lXMinYMax + lPreRotateOffset, lfSin, lfCos) * KF_ARROW_SCALE;
                lXMaxYMax = RotatePointAroundAngle(lXMaxYMax + lPreRotateOffset, lfSin, lfCos) * KF_ARROW_SCALE;

                lWVertexList[0].mv2Pos.Set(lXMinYMin.X() + lOffset.X(), lXMinYMin.Y() + lOffset.Y());
                lWVertexList[1].mv2Pos.Set(lXMinYMax.X() + lOffset.X(), lXMinYMax.Y() + lOffset.Y());
                lWVertexList[2].mv2Pos.Set(lXMaxYMin.X() + lOffset.X(), lXMaxYMin.Y() + lOffset.Y());
                lWVertexList[3].mv2Pos.Set(lXMaxYMax.X() + lOffset.X(), lXMaxYMax.Y() + lOffset.Y());

                // ARTIST 0x823E84D8 / 0x823E84E4 reads the box's share here, not the arrow's.
                lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, KF_BOX_MAX_V);
                lWVertexList[2].mv2Tex0UV.Set(KF_BOX_MAX_U, 0.0f);
                lWVertexList[3].mv2Tex0UV.Set(KF_BOX_MAX_U, KF_BOX_MAX_V);

                lWVertexList[0].mv4Colour = rw::RGBA(static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liAlpha));
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);
            }

            if (!mbRenderInBackground)
            {
                lpIm2dRenderBuffer->SetTexture(mpTextTexture);

                f32 lfSin, lfCos;
                rw::math::fpu::SinCos(KF_TEXT_ROTATION * rw::math::fpu::DEGREES_TO_RADIANS, lfSin, lfCos);

                Basic2dColouredVertex::Vector2 lXMinYMin(-KF_HALF_TEXT_WIDTH, -KF_HALF_TEXT_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMin(KF_HALF_TEXT_WIDTH, -KF_HALF_TEXT_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMinYMax(-KF_HALF_TEXT_WIDTH, KF_HALF_TEXT_HEIGHT);
                Basic2dColouredVertex::Vector2 lXMaxYMax(KF_HALF_TEXT_WIDTH, KF_HALF_TEXT_HEIGHT);
                Basic2dColouredVertex::Vector2 lOffset(KF_TEXT_OFFSET_FROM_ARROW_X + KF_BOX_CENTRE_X, KF_TEXT_OFFSET_FROM_ARROW_Y + KF_BOX_CENTRE_Y);

                lXMinYMin = RotatePointAroundAngle(lXMinYMin, lfSin, lfCos) * KF_TEXT_SCALE;
                lXMaxYMin = RotatePointAroundAngle(lXMaxYMin, lfSin, lfCos) * KF_TEXT_SCALE;
                lXMinYMax = RotatePointAroundAngle(lXMinYMax, lfSin, lfCos) * KF_TEXT_SCALE;
                lXMaxYMax = RotatePointAroundAngle(lXMaxYMax, lfSin, lfCos) * KF_TEXT_SCALE;

                lWVertexList[0].mv2Pos.Set(lXMinYMin.X() + lOffset.X(), lXMinYMin.Y() + lOffset.Y());
                lWVertexList[1].mv2Pos.Set(lXMinYMax.X() + lOffset.X(), lXMinYMax.Y() + lOffset.Y());
                lWVertexList[2].mv2Pos.Set(lXMaxYMin.X() + lOffset.X(), lXMaxYMin.Y() + lOffset.Y());
                lWVertexList[3].mv2Pos.Set(lXMaxYMax.X() + lOffset.X(), lXMaxYMax.Y() + lOffset.Y());

                lWVertexList[0].mv2Tex0UV.Set(0.0f, KAF_TEXT_MIN_V[meLanguage]);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, KAF_TEXT_MIN_V[meLanguage] + KF_TEXT_MAX_V);
                lWVertexList[2].mv2Tex0UV.Set(KF_TEXT_MAX_U, KAF_TEXT_MIN_V[meLanguage]);
                lWVertexList[3].mv2Tex0UV.Set(KF_TEXT_MAX_U, KAF_TEXT_MIN_V[meLanguage] + KF_TEXT_MAX_V);

                lWVertexList[0].mv4Colour = rw::RGBA(static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liColour), static_cast<u8>(liAlpha));
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);
            }

            lpIm2dRenderBuffer->EndRendering();
        }
        else
        {
            muLastTime = CgsSystem::GetSystemTimerBaseTime();
            mfArrowRotation = 0.0f;
            mbHiding = false;
            mfFade = 0.0f;
        }
    }

    // DWARF :774 / :775.
    static f32 KF_BLACK_FADE_IN_SPEED  = 2.0f;   // 0x82F2411C
    static f32 KF_BLACK_FADE_OUT_SPEED = 2.0f;   // 0x82F24120

    // @ 0x823E8750 - the fading full-screen black overlay.
    void LoadingScreenRenderer::RenderBlackOverlay(CgsGraphics::Im2d* lpIm2dRenderBuffer)
    {
        using namespace CgsGraphics;

        if (mbBlackOverlayVisible)
        {
            CgsGraphics::Basic2dColouredTexturedVertex lWVertexList[4];

            lpIm2dRenderBuffer->BeginRendering();

            CgsGraphics::Im2dTransform lScreenXForm;
            lScreenXForm.Construct(rw::math::vpu::Vector2(-1.0f, 1.0f),
                                   rw::math::vpu::GetVector2_XAxis() * (2.0f / 1280.0f),
                                   rw::math::vpu::GetVector2_YAxis() * (-2.0f / 720.0f),
                                   0.0f,
                                   rw::math::vpu::GetVector4_Zero(),
                                   rw::math::vpu::GetVector4_One());
            lScreenXForm.TransformByAspectRatio();
            lpIm2dRenderBuffer->SetTransform(lScreenXForm);

            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpRasterizerState_CullNone);
            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpBlendState_Standard);
            lpIm2dRenderBuffer->SetState(ImRendererBase::mgStateLibrary.mpDepthStencilState_ZBufferOff);

            if (mbBlackOverlayHiding)
            {
                mfBlackOverlayFade -= mfTimeStep * KF_BLACK_FADE_IN_SPEED;
                if (mfBlackOverlayFade < 0.0f)
                {
                    mfBlackOverlayFade = 0.0f;
                    mbBlackOverlayHiding = false;
                    mbBlackOverlayVisible = false;
                }
            }
            else
            {
                mfBlackOverlayFade += mfTimeStep * KF_BLACK_FADE_OUT_SPEED;
                if (mfBlackOverlayFade >= 3.0f && mbKillBlackOverlayWhenDone)
                {
                    mbBlackOverlayVisible = false;
                }
            }

            const s32 liAlpha = static_cast<s32>(rw::math::fpu::Min(mfBlackOverlayFade, 1.0f) * 255.0f + 0.5f);

            {
                lpIm2dRenderBuffer->SetTexture(mpCarTexture);

                const f32 lfCarTextureHeight = (KF_CAR_TEXTURE_WIDTH * 720.0f) / 1280.0f;
                const f32 lfCarTextureOffset = (720.0f - lfCarTextureHeight) * 0.5f;

                lWVertexList[0].mv2Pos.Set(0.0f, lfCarTextureOffset);
                lWVertexList[1].mv2Pos.Set(0.0f, lfCarTextureHeight + lfCarTextureOffset);
                lWVertexList[2].mv2Pos.Set(1280.0f, lfCarTextureOffset);
                lWVertexList[3].mv2Pos.Set(1280.0f, lfCarTextureHeight + lfCarTextureOffset);

                lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lWVertexList[1].mv2Tex0UV.Set(0.0f, KF_CAR_MAX_V);
                lWVertexList[2].mv2Tex0UV.Set(KF_CAR_MAX_U, 0.0f);
                lWVertexList[3].mv2Tex0UV.Set(KF_CAR_MAX_U, KF_CAR_MAX_V);

                lWVertexList[0].mv4Colour = rw::RGBA(0, 0, 0, static_cast<u8>(liAlpha));
                lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[2].mv4Colour = lWVertexList[0].mv4Colour;
                lWVertexList[3].mv4Colour = lWVertexList[0].mv4Colour;

                lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);
            }

            lpIm2dRenderBuffer->EndRendering();
        }
    }

    // @ 0x823EDE18 - foreground path: advance the frame timestep, draw the loading
    // visuals (if not backgrounded and no overlay), then update the black overlay.
    void LoadingScreenRenderer::RenderForeground(CgsGraphics::Im2d* lpIm2d)
    {
        const u64 luFirstTime = CgsSystem::GetSystemTimerBaseTime();
        const u64 luDelta = CgsSystem::GetSystemTimerBaseTime() - muLastTime;
        muLastTime = luFirstTime;
        const u64 luFrequency = CgsSystem::GetSystemTimerFrequency();
        f32 lfStep = static_cast<f32>((luDelta * 10000) / luFrequency) * 0.0001f;
        if (lfStep > 0.1f) lfStep = 0.1f;
        mfTimeStep = lfStep;

        if (!mbRenderInBackground && !mbBlackOverlayVisible)
        {
            Render(lpIm2d);
        }
        RenderBlackOverlay(lpIm2d);
    }

    // @ 0x823EDEB8 - background path: draw the loading visuals when running as a layer.
    void LoadingScreenRenderer::RenderBackground(CgsGraphics::Im2d* lpIm2d)
    {
        if (mbRenderInBackground && !mbBlackOverlayVisible)
        {
            Render(lpIm2d);
        }
    }

}
