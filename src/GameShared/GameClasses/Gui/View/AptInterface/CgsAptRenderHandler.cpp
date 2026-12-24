#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"
#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsCustomRenderer.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/Gui/BrnGuiPerfmons.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptRender.h"
#define CGS_ARTIST_FILE_CGSAPTRENDER_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptRender.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // ImRenderBuffer<V> (SetTransform/SetProgram/SetTextureState/SetTexture/RenderFromStaticVertexBuffer)
#include "rw/rwcore_structs.h"                        // rw::ResourceAllocatorRegistry::GetDefaultAllocator + rw::Resource

#include "rw/math/fpu/scalar_operation.h"             // rw::math::fpu::Abs
#include <vectorintrinsics.h>

// CgsGui::AptRenderHandler member functions.
//   AptRenderHandler()    X360 0x827DFBD8
//   SetWhiteTexture(tex)  X360 0x828466E0
//   GetIm2dRendererType() X360 0x82846780
//   Render(geom, shader)  PS3  0x5CB230
//   GetUnusedAptString()  PS3  0x5BAC6C
//   DestroyAptString(str) PS3  0x5BACF8
//
// Render is the heart of the Apt rasteriser: it submits a GUI shape geometry (one Apt movie
// shape's mesh list) as a sequence of textured 2D primitive batches through the Im2d render
// buffer. The texture state per mesh is memoised in one of two HashTable<textureId,TextureState*,25>
// caches (a CLAMP-addressed one for mesh texture-mode 1, a WRAP-addressed one for mode 2; mode 0
// uses the white fallback texture). On a cache miss it builds the sampler Parameters, sizes +
// allocates the state through the RenderWare default resource allocator, Initializes it, and
// sorted-inserts it into the cache. Every command append (the batch transform, the program id,
// the texture-state bind, the static vertex draw) goes through the committed ImRenderBuffer<V>
// command API (CgsImRenderBufferTemplate.{h,cpp}); the GPU draw-flush that ultimately consumes
// those commands is the platform leaf documented (and FLAG'd) in that buffer's Dispatch path.

namespace CgsGui
{
    s32 AptRenderHandler::miCgsAptFlashRender;
    s32 AptRenderHandler::miCgsAptStringRender;
    s32 AptRenderHandler::miCgsAptDrawRenderingUnit;

    // -------------------------------------------------------------------------
    // AptRenderHandler() - X360 0x827DFBD8.
    // -------------------------------------------------------------------------
    // ARTIST827DFBD8: resource, hash-table and array members perform all stores.
    AptRenderHandler::AptRenderHandler()
        : mBackgroundColour(rw::RGBA::NoInitTag())
    {
    }

    // ARTIST82854430; native VMX reciprocal refinement and transforms.
    void AptRenderHandler::Construct(ImRendererSet* lpImRenderers,
        CgsGraphics::TextRenderer* lpTextRenderer, CgsLanguage::LanguageManager* lpLanguageManager,
        const FontCollection* lpFonts, f32 lfAspectRatio,
        const ::RGBA* lpAlternateTextColours, s32 liNumAlternateColours)
    {
        CGS_ASSERT_STREAM_AT(lpImRenderers != 0, "Invalid renderer sent to AptRenderHandler::Construct", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 859);
        mpImRenderers = lpImRenderers;

        // ARTIST reports a missing text renderer with the same text as the renderer set (0x820E3A14).
        CGS_ASSERT_STREAM_AT(lpTextRenderer != 0, "Invalid renderer sent to AptRenderHandler::Construct", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 863);
        mpTextRenderer = lpTextRenderer;

        CGS_ASSERT_AT(lpFonts != 0, "lpFonts", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 866);
        mpFontCollection = lpFonts;

        CGS_ASSERT_STREAM_AT(lpLanguageManager != 0, "Invalid language manager sent to AptRenderHandler::Construct", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 869);
        mpLanguageManager = lpLanguageManager;

        // Apt works on a 1280 x 720 stage (0x8201A7A8 / 0x8201A7A4); the vertical scale corrects it for the display.
        mAptResolution = rw::math::vpu::Vector2(1280.0f, 720.0f);
        f32 lAptAspectRadio = mAptResolution.GetX() / mAptResolution.GetY();
        f32 lYScale = lfAspectRatio / lAptAspectRadio;

        mPlatformTransform = rw::math::vpu::Vector4(rw::math::vpu::VecFloat(1.0f / mAptResolution.GetX()), -1.0f / mAptResolution.GetY() * lYScale,
                                                    rw::math::vpu::VecFloat(1.0f / mAptResolution.GetX()), -1.0f / mAptResolution.GetY() * lYScale) * 2.0f;
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mPlatformTransform), "IsValid(mPlatformTransform)", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 882);

        mOriginTransform.SetZero();
        mOriginTransform.SetX(mAptResolution.GetX() / 2.0f);
        mOriginTransform.SetY(mAptResolution.GetY() / 2.0f);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mOriginTransform), "IsValid(mOriginTransform)", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 888);

        for (s32 liAptStringIndex = 0; liAptStringIndex < static_cast<s32>(KU_NUM_APT_STRINGS); ++liAptStringIndex)
        {
            mabUnusedAptStrings[liAptStringIndex] = true;
            maAptStrings[liAptStringIndex].Construct(lpAlternateTextColours, liNumAlternateColours);
        }

        maWrapTextureStateTableElements.Construct();
        mWrapTextureStateTable.Init();
        maClampTextureStateTableElements.Construct();
        mClampTextureStateTable.Init();

        miTextEffect = 0;
        mfFontSizeScale = 1.0f;

        SetWhiteTexture(CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White);
    }

    // -------------------------------------------------------------------------
    // SetWhiteTexture - X360 0x828466E0.
    // -------------------------------------------------------------------------
    void AptRenderHandler::SetWhiteTexture(renderengine::Texture* lpWhiteTexture)
    {
        CGS_ASSERT_STREAM_AT(lpWhiteTexture != 0, "Invalid texture pointer sent to AptRenderHandler::SetWhiteTexture", CGS_ARTIST_FILE, 314);

        mpWhiteTexture = lpWhiteTexture;
    }

    // -------------------------------------------------------------------------
    // GetIm2dRendererType - X360 0x82846780. Asserts the renderer-set pointer (guest +108588) is
    // non-null, then returns **(this+108588) -- the set's leading slot, i.e. the active 2D renderer
    // (Im2dRenderBuffer) BASE POINTER (NOT a type word; the name is the verbatim EA symbol). The
    // asm: `lwz r11, 0(this+108588)` (set ptr) then `lwz r3, 0(r11)` (renderer base ptr); returns r3.
    // -------------------------------------------------------------------------
    AptIm2dRenderBuffer* AptRenderHandler::GetIm2dRendererType() const
    {
        CGS_ASSERT_AT(mpImRenderers != 0,
            "mpImRenderers",
                CGS_ARTIST_FILE, 424 /* ARTIST 0x828467AC */);

        return mpImRenderers->mpIm2dRenderBuffer;
    }

    // -------------------------------------------------------------------------
    // GetIm3dRendererType - DWARF CgsAptRender.h:234. ARTIST expands it once, in Render (assert line 443 at 0x82859468,
    // then the set's fifth slot at 0x82859484).
    // -------------------------------------------------------------------------
    AptRenderHandler::Im3dRendererType* AptRenderHandler::GetIm3dRendererType() const
    {
        CGS_ASSERT_AT(mpImRenderers != 0, "mpImRenderers", CGS_ARTIST_FILE, 443 /* ARTIST 0x8285946C */);

        return mpImRenderers->mpIm3dRenderBufferMenusAndHud;
    }

    // -------------------------------------------------------------------------
    // Render - ARTIST 0x82859300 (DWARF CgsAptRender.cpp:658, locals :662..:800; the statements follow the PS3 line table).
    // Draws a shape's meshes. The texture state of each mesh is kept in one of two tables keyed by the texture's address:
    // texture mode 1 clamps, mode 2 wraps, mode 0 draws with the white texture.
    // -------------------------------------------------------------------------
    void AptRenderHandler::Render(CgsResource::GuiGeometryFile* lpGeometry, int liShaderIndex)
    {
        CgsDev::PerfMonCpu::StartMonitor(miCgsAptFlashRender);

        CgsResource::GuiGeometryMesh* lpGuiMesh;

        CGS_ASSERT_STREAM_AT(mpImRenderers != 0, "Invalid renderer set in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 664);
        CGS_ASSERT_STREAM_AT(GetIm2dRendererType() != 0, "Invalid 2D renderer in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 665);
        CGS_ASSERT_STREAM_AT(GetIm3dRendererType() != 0, "Invalid 3D renderer in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 666);

        // Nothing to draw when the batch is transparent: the fourth lane of the colour scale is alpha (0x828594E8..0x8285950C).
        if (rw::math::fpu::Abs<f32>(mVertexTransform.mColourScale.GetComponent(3)) < rw::math::fpu::EPSILON)
        {
            CgsDev::PerfMonCpu::StopMonitor(miCgsAptFlashRender);
            return;
        }

        Im2dRendererType* lpImRenderer = GetIm2dRendererType();
        lpImRenderer->SetTransform(mVertexTransform);
        lpImRenderer->SetProgram(static_cast<s8>(liShaderIndex));

        renderengine::PrimitiveType lePrimitiveType = static_cast<renderengine::PrimitiveType>(4);

        for (u32 liMeshIndex = 0; liMeshIndex < lpGeometry->muNumberOfMeshes; ++liMeshIndex)
        {
            lpGuiMesh = lpGeometry->mppGeometryMeshes[liMeshIndex];
            CGS_ASSERT_STREAM_AT(lpGuiMesh != 0, "Invalid Mesh in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 692);

            // A type past 2 asserts and keeps the previous mesh's primitive type (0x8285965C branches past the store).
            switch (static_cast<u32>(lpGuiMesh->mMeshHeader.miMeshType))
            {
                case 0:
                    lePrimitiveType = static_cast<renderengine::PrimitiveType>(4);
                    break;
                case 1:
                    lePrimitiveType = static_cast<renderengine::PrimitiveType>(6);
                    break;
                case 2:
                    lePrimitiveType = static_cast<renderengine::PrimitiveType>(2);
                    break;
                default:
                    CGS_FAIL_AT("Unexpected meshtype in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 714);
                    break;
            }

            switch (static_cast<u32>(lpGuiMesh->mMeshHeader.miTextureMode))
            {
                case 0:
                    lpImRenderer->SetTexture(mpWhiteTexture);
                    break;

                case 2:
                {
                    CGS_ASSERT_AT(lpGuiMesh->mMeshHeader.mpTexture != 0, "lpGuiMesh->mMeshHeader.mpTexture!=NULL", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 729);

                    renderengine::Texture* lpTexture = lpGuiMesh->mMeshHeader.mpTexture;
                    TexturePointerAddress lTexturePointerAddress;
                    lTexturePointerAddress.mpTexture = lpTexture;

                    renderengine::TextureState* const* lppTextureState = mWrapTextureStateTable.Get(lTexturePointerAddress.muTexturePointerAddress);
                    renderengine::TextureState* lpTextureState;

                    if (lppTextureState)
                    {
                        lpTextureState = *lppTextureState;
                    }
                    else
                    {
                        renderengine::TextureState::Parameters lTextureStateParams;
                        lTextureStateParams.SetTexture(lpTexture);
                        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
                        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
                        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_WRAP);
                        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_WRAP);

                        rw::Resource lTextureStateResource = rw::GetDefaultAllocator().Allocate(
                            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
                        lpTextureState = renderengine::TextureState::Initialize(lTextureStateResource, lTextureStateParams);

                        TextureStateElement lElement;
                        maWrapTextureStateTableElements.Append(lElement);
                        TextureStateElement* lpElement = &maWrapTextureStateTableElements[maWrapTextureStateTableElements.GetLength() - 1];
                        lpElement->Set(lTexturePointerAddress.muTexturePointerAddress, lpTextureState);
                        mWrapTextureStateTable.Insert(lpElement);
                    }

                    lpImRenderer->SetState(lpTextureState);
                    break;
                }

                case 1:
                {
                    CGS_ASSERT_AT(lpGuiMesh->mMeshHeader.mpTexture != 0, "lpGuiMesh->mMeshHeader.mpTexture!=NULL", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 770);

                    renderengine::Texture* lpTexture = lpGuiMesh->mMeshHeader.mpTexture;
                    TexturePointerAddress lTexturePointerAddress;
                    lTexturePointerAddress.mpTexture = lpTexture;

                    renderengine::TextureState* const* lppTextureState = mClampTextureStateTable.Get(lTexturePointerAddress.muTexturePointerAddress);
                    renderengine::TextureState* lpTextureState;

                    if (lppTextureState)
                    {
                        lpTextureState = *lppTextureState;
                    }
                    else
                    {
                        renderengine::TextureState::Parameters lTextureStateParams;
                        lTextureStateParams.SetTexture(lpTexture);
                        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
                        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
                        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
                        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);

                        rw::Resource lTextureStateResource = rw::GetDefaultAllocator().Allocate(
                            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
                        lpTextureState = renderengine::TextureState::Initialize(lTextureStateResource, lTextureStateParams);

                        TextureStateElement lElement;
                        maClampTextureStateTableElements.Append(lElement);
                        TextureStateElement* lpElement = &maClampTextureStateTableElements[maClampTextureStateTableElements.GetLength() - 1];
                        lpElement->Set(lTexturePointerAddress.muTexturePointerAddress, lpTextureState);
                        mClampTextureStateTable.Insert(lpElement);
                    }

                    lpImRenderer->SetState(lpTextureState);
                    break;
                }

                default:
                    CGS_FAIL_AT("Unexpected texture mode in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 811);
                    break;
            }

            lpImRenderer->RenderFromStaticVertexBuffer(lePrimitiveType, lpGuiMesh->mppVerticies[0], lpGuiMesh->muNumberOfVerticies);
        }

        lpImRenderer->SetProgram(0);

        CgsDev::PerfMonCpu::StopMonitor(miCgsAptFlashRender);
    }

    // -------------------------------------------------------------------------
    // GetUnusedAptString - ARTIST 0x8284B9F8 (DWARF CgsAptRender.cpp:609). Scan the 256-slot pool for the
    // first FREE slot (flag != 0), mark it in-use (flag = 0), stamp its preallocated char pointer through
    // lpcStringPointer and return the slot; when the pool is exhausted the streamed assert at line 623
    // names the string asked for and the result is null. DWARF: liAptStringIndex (:612, signed: ARTIST
    // compares it with cmpwi 0x100 at 0x8284BA2C) and lStrStream (:623).
    // -------------------------------------------------------------------------
    CgsAptString* AptRenderHandler::GetUnusedAptString(CgsUnicode::CgsUtf8** lpcStringPointer,
                                                       const char* lpcStringToAllocate)
    {
        for (s32 liAptStringIndex = 0; liAptStringIndex < static_cast<s32>(KU_NUM_APT_STRINGS); ++liAptStringIndex)
        {
            if (mabUnusedAptStrings[liAptStringIndex])
            {
                // Hand back this slot's preallocated char storage + the slot itself, and claim it.
                // (x64: the storage is the slot's inline 256-byte buffer -- see the header note.)
                mabUnusedAptStrings[liAptStringIndex] = 0;
                // Evidence for the cast: the slot's 256-byte character buffer (ARTIST 0x8284BAB8..0x8284BAC8:
                // this + index * 0x100 + 0x84B8 as the stored address) is viewed through DWARF's out-parameter type
                // UnicodeBuffer::CgsUtf8 (CgsAptRender.h:129); the tree keeps the buffer as a char array.
                *lpcStringPointer = reinterpret_cast<CgsUnicode::CgsUtf8*>(maacAptStringChars[liAptStringIndex]);
                return &maAptStrings[liAptStringIndex];
            }
        }
        CGS_FAIL_STREAM_AT("ran out of Apt Strings in AptRenderHandler::GetUnusedAptString. String=" << lpcStringToAllocate,
                           CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 623);
        return 0;
    }

    // -------------------------------------------------------------------------
    // DestroyAptString - DWARF CgsAptRender.cpp:635 (local liAptStringIndex :638). Find which slot lpAptString is and
    // mark it free (flag = 1). ARTIST inlines it into AptCallbackRender::DeallocateString (0x82851C84..0x82851CA8) and
    // the loop has no early exit: it compares every slot of the 256-slot pool.
    // -------------------------------------------------------------------------
    void AptRenderHandler::DestroyAptString(CgsAptString* lpAptString)
    {
        for (s32 liAptStringIndex = 0; liAptStringIndex < static_cast<s32>(KU_NUM_APT_STRINGS); ++liAptStringIndex)
        {
            if (&maAptStrings[liAptStringIndex] == lpAptString)
            {
                mabUnusedAptStrings[liAptStringIndex] = 1;
            }
        }
    }

    // -------------------------------------------------------------------------
    // DebugRotateToNextFontEffect - DWARF CgsAptRender.cpp:939. PS3 line table (0xB71F40): the test at :942, the wrap to
    // zero at :944 and the increment at :948. The body wraps at E_EFFECT_ALL (4), the same constant ARTIST compares at
    // 0x8285FEFC.
    // -------------------------------------------------------------------------
    void AptRenderHandler::DebugRotateToNextFontEffect()
    {
        if (miTextEffect == 4)
            miTextEffect = 0;
        else
            miTextEffect = static_cast<s32>(static_cast<u32>(miTextEffect) + 1u);
    }

    // -------------------------------------------------------------------------
    // DebugChangeFontSpacing - DWARF CgsAptRender.cpp:960. PS3 line table (0xB71F68): one store of the argument at :962.
    // -------------------------------------------------------------------------
    void AptRenderHandler::DebugChangeFontSpacing(f32 lfSpacing)
    {
        mfFontSizeScale = lfSpacing;
    }

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_CGSAPTRENDER_CPP
