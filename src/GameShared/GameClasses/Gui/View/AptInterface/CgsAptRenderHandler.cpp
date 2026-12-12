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

#include <cmath>   // std::fabs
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

namespace CgsContainers
{
    template<> void HashTable<u32, renderengine::TextureState*, 25>::Insert(
        HashTable<u32, renderengine::TextureState*, 25>::Element* lpElement);
}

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
        CGS_ASSERT(lpImRenderers != 0, "Invalid renderer sent to AptRenderHandler::Construct");
        mpImRenderers = lpImRenderers;
        CGS_ASSERT(lpTextRenderer != 0, "Invalid text renderer sent to AptRenderHandler::Construct");
        mpTextRenderer = lpTextRenderer;
        CGS_ASSERT_AT(lpFonts != 0, "lpFonts", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 866);
        mpFontCollection = lpFonts;
        CGS_ASSERT(lpLanguageManager != 0, "Invalid language manager sent to AptRenderHandler::Construct");
        mpLanguageManager = lpLanguageManager;

        CGS_ALIGN(16) const f32 laResolution[4] = {1280.0f, 720.0f, 0.0f, 0.0f};
        const __vector4 lvResolution = __lvx(laResolution, 0);
        __stvx(lvResolution, &mAptResolution, 0);
        const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lvWidth = __vspltw(lvResolution, 0);
        const __vector4 lvHeight = __vspltw(lvResolution, 1);
        __vector4 lvInverseHeight = __vrefp(lvHeight);
        for (int i = 0; i < 2; ++i)
            lvInverseHeight = __vmaddfp(lvInverseHeight,
                __vnmsubfp(lvInverseHeight, lvHeight, lvOne), lvInverseHeight);
        CGS_ALIGN(16) f32 laRatio[4];
        __stvx(__vmulfp(lvInverseHeight, lvWidth), laRatio, 0);
        const f32 lfScale = lfAspectRatio / laRatio[0];
        CGS_ALIGN(16) const f32 laInputs[4] = {1.0f / 1280.0f, -1.0f / 720.0f, lfScale, 2.0f};
        const __vector4 lvInputs = __lvx(laInputs, 0);
        const __vector4 lvInvWidth = __vspltw(lvInputs, 0);
        const __vector4 lvNegHeight = __vmulfp(__vspltw(lvInputs, 1), __vspltw(lvInputs, 2));
        static const CGS_ALIGN(16) u32 kauMaskA[4] = {0x08090A0B, 0x1C1D1E1F, 0x00010203, 0x00010203};
        static const CGS_ALIGN(16) u32 kauMaskB[4] = {0x00010203, 0x00010203, 0x00010203, 0x14151617};
        const __vector4 lvA = __vperm(lvInvWidth, lvNegHeight, __lvx(kauMaskA, 0));
        const __vector4 lvB = __vperm(lvInvWidth, lvNegHeight, __lvx(kauMaskB, 0));
        __stvx(__vmulfp(__vsldoi(lvB, lvA, 8), __vspltw(lvInputs, 3)), &mPlatformTransform, 0);
        CGS_ASSERT_AT(mPlatformTransform.mV.x == mPlatformTransform.mV.x && mPlatformTransform.mV.y == mPlatformTransform.mV.y &&
                   mPlatformTransform.mV.z == mPlatformTransform.mV.z && mPlatformTransform.mV.w == mPlatformTransform.mV.w,
                   "IsValid(mPlatformTransform)", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 882);
        const __vector4 lvHalf = __vcfsx(__vspltisw(1), 1);
        __stvx(__vmulfp(lvResolution, lvHalf), &mOriginTransform, 0);
        CGS_ASSERT_AT(mOriginTransform.mV.x == mOriginTransform.mV.x && mOriginTransform.mV.y == mOriginTransform.mV.y &&
                   mOriginTransform.mV.z == mOriginTransform.mV.z && mOriginTransform.mV.w == mOriginTransform.mV.w,
                   "IsValid(mOriginTransform)", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 888);
        for (u32 i = 0; i < KU_NUM_APT_STRINGS; ++i)
        {
            mabUnusedAptStrings[i] = 1;
            maAptStrings[i].Construct(lpAlternateTextColours, liNumAlternateColours);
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

    // ARTIST82859704..798 / 82859844..8D0: key is the native texture pointer.
    static renderengine::TextureState* ResolveTextureState(
        AptRenderHandler::TextureStateTable& lrTable,
        CgsContainers::Array<AptRenderHandler::TextureStateElement, 256>& lrElements,
        renderengine::Texture* lpTexture, bool lbClamp)
    {
        const u32 luKey = static_cast<u32>(reinterpret_cast<uintptr_t>(lpTexture));
        renderengine::TextureState** lppState = lrTable.Get(luKey);
        if (lppState)
            return *lppState;
        renderengine::TextureState::Parameters lParams;
        lParams.muAddressU = lbClamp ? 2 : 0;
        lParams.muAddressV = lbClamp ? 2 : 0;
        lParams.muMagFilter = 1;
        lParams.muMinFilter = 1;
        lParams.mpTexture = lpTexture;
        rw::IResourceAllocator* lpAllocator = rw::ResourceAllocatorRegistry::GetDefaultAllocator();
        rw::ResourceDescriptor lDescriptor = renderengine::TextureState::GetResourceDescriptor(lParams);
        rw::Resource lResource = lpAllocator->DoAllocate(lDescriptor, 0);
        renderengine::TextureState* lpState = renderengine::TextureState::Initialize(lResource, lParams);
        AptRenderHandler::TextureStateElement lElement;
        lrElements.Append(lElement);
        AptRenderHandler::TextureStateElement* lpElement = &lrElements[lrElements.GetLength() - 1];
        lpElement->Set(luKey, lpState);
        lrTable.Insert(lpElement);
        return lpState;
    }

    // -------------------------------------------------------------------------
    // Render - PS3 0x5CB230.
    // -------------------------------------------------------------------------
    void AptRenderHandler::Render(CgsResource::GuiGeometryFile* lpGeometry, int liShaderIndex)
    {
        CgsDev::PerfMonCpu::StartMonitor(AptRenderHandler::miCgsAptFlashRender);
        // Validate the render set up front (the X360 fires these five debug asserts BEFORE the
        // alpha early-out): the set pointer (this+108588), the 2D renderer (*set), and the 3D
        // renderer (*(set+16)) must all be non-null. (The duplicate "mpImRenderers" asserts are the
        // inlined GetIm2dRendererType null-checks the guest emits at CgsAptRender.h:424/443.)
        CGS_ASSERT(mpImRenderers != 0, "Invalid renderer set in AptRenderHandler::Render");
        CGS_ASSERT(mpImRenderers != 0, "mpImRenderers");
        CGS_ASSERT(mpImRenderers->mpIm2dRenderBuffer != 0, "Invalid 2D renderer in AptRenderHandler::Render");
        CGS_ASSERT(mpImRenderers != 0, "mpImRenderers");
        CGS_ASSERT(mpImRenderers->mpIm3dRenderBufferMenusAndHud != 0, "Invalid 3D renderer in AptRenderHandler::Render");

        // Skip a fully-transparent batch: the colour-scale ALPHA below the epsilon means nothing
        // this batch draws is visible. Channel order is (Red, Green, Blue, Alpha) in
        // (x, y, z, w) -- alpha is .w. CORRECTED 2026-07-30: this read .x, so the test was
        // gating on RED, and any batch that merely had no red was skipped as if it were
        // fully transparent. AptCallbackRender::SetColourTransform does NOT copy the CXForm
        // through unchanged -- the CXForm's mfVal[0..3] are (A,R,G,B) and it explicitly
        // ROTATES them into (R,G,B,A). The X360 original reads +0xC here, i.e. the fourth
        // lane, which is the direct attestation. Full evidence: CgsIm2d.cpp's
        // FoldIm2dColourChannel note.
        if (!(std::fabs(mVertexTransform.mColourScale.mV.w) >= 0.00000011920929f))
        {
            CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptFlashRender);
            return;
        }

        // Fetch the active 2D renderer base (GetIm2dRendererType == **(this+108588)) and reach its
        // command buffer at `base + 4` (the ImRenderBuffer<V> base). The guest stamps the transform on the base
        // (Im2dRenderBuffer::SetTransform, which itself does +4) and the per-mesh ops on base+4
        // (v18 = ret + 4); the committed ImRenderBuffer<V> template is that base+4 command object, so
        // every command here goes through it. REUSE: the committed ImRenderBuffer<V> command API.
        AptIm2dRenderBuffer* lpRenderer = GetIm2dRendererType();
        CgsGraphics::ImRenderBuffer<CgsGraphics::Basic2dColouredTexturedVertex>* lpBuffer =
            lpRenderer;

        // Stamp the per-batch transform (the inlined 80-byte SET_TRANSFORM command writer).
        lpRenderer->SetTransform(mVertexTransform);

        // Bind the shader program for this batch (sub_4F6DB4 == ImRenderBuffer<V>::SetProgram).
        lpBuffer->SetProgram(static_cast<s8>(liShaderIndex));

        // The per-mesh primitive topology (X360 v37 @ [sp+50h]). The guest initialises it to 4
        // (0x82859548: `li r10, 4; stw r10, var_250`) BEFORE the loop and carries it across
        // iterations, only restoring it where the meshtype dispatch stores -- so a meshtype that
        // hits the assert leaves it at its prior value (the init 4, or the previous mesh's value).
        renderengine::PrimitiveType lePrimitiveType = static_cast<renderengine::PrimitiveType>(4);

        for (u32 luMesh = 0; luMesh < lpGeometry->muNumberOfMeshes; ++luMesh)
        {
            CgsResource::GuiGeometryMesh* lpMesh =
                lpGeometry->mppGeometryMeshes[luMesh];
            CGS_ASSERT(lpMesh != 0, "Invalid Mesh in AptRenderHandler::Render");

            // Pick the primitive topology from the mesh type (miMeshType == mesh+0). The X360
            // (0x82859300 @0x8285962C) dispatch stores: type 0 -> 4, type 1 -> 6 (TRIANGLESTRIPS),
            // type 2 -> 2 (LINES). A type >= 3 fires the "Unexpected meshtype" assert and stores
            // NOTHING -- the asm branches past the store (0x8285965C `b loc_82859678`), so the
            // primitive type is LEFT UNCHANGED (it keeps whatever the prior iteration / the init 4
            // left in v37). Faithfully reproduced: assert, then leave lePrimitiveType alone.
            const s32 liMeshType = lpMesh->mMeshHeader.miMeshType;
            if (liMeshType == 0)
            {
                lePrimitiveType = static_cast<renderengine::PrimitiveType>(4);
            }
            else if (liMeshType == 1)
            {
                lePrimitiveType = static_cast<renderengine::PrimitiveType>(6); // PRIMITIVETYPE_TRIANGLESTRIPS
            }
            else if (static_cast<u32>(liMeshType) < 3u)
            {
                lePrimitiveType = static_cast<renderengine::PrimitiveType>(2); // PRIMITIVETYPE_LINES (type 2)
            }
            else
            {
                // meshType >= 3: assert and leave lePrimitiveType at its prior value (the asm
                // skips the v37 store on this path).
                CGS_ASSERT_AT(static_cast<u32>(liMeshType) < 3u, "Unexpected meshtype in AptRenderHandler::Render", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 714);
            }

            // Resolve the bound texture/state from the mesh's texture mode (miTextureMode == mesh+4):
            //   1 -> CLAMP-addressed cache, 2 -> WRAP-addressed cache, 0 -> white fallback texture,
            //   >= 3 -> invalid. (X360 routes mode 1/2 through SetState(TextureState*), mode 0
            //   through SetTexture(white).)
            const s32 liTextureMode = lpMesh->mMeshHeader.miTextureMode;

            if (liTextureMode == 1 || liTextureMode == 2)
            {
                renderengine::Texture* lpTexture = lpMesh->mMeshHeader.mpTexture;
                CGS_ASSERT_AT(lpTexture != 0, "lpGuiMesh->mMeshHeader.mpTexture!=NULL", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 729);
                renderengine::TextureState* lpState = liTextureMode == 1
                    ? ResolveTextureState(mClampTextureStateTable, maClampTextureStateTableElements, lpTexture, true)
                    : ResolveTextureState(mWrapTextureStateTable, maWrapTextureStateTableElements, lpTexture, false);
                lpBuffer->SetState(lpState);
            }
            else if (liTextureMode == 0)
            {
                // SetTexture: bind the white fallback (guest +128).
                lpBuffer->SetTexture(mpWhiteTexture);
            }
            else
            {
                CGS_ASSERT(static_cast<u32>(liTextureMode) < 3u, "Unexpected texturemode in AptRenderHandler::Render");
            }

            const CgsGraphics::Basic2dColouredTexturedVertex* lpVertices =
                lpMesh->mppVerticies[0];
            lpBuffer->RenderFromStaticVertexBuffer(lePrimitiveType, lpVertices,
                                                   lpMesh->muNumberOfVerticies);
        }

        // Reset the program to 0 at the end of the batch (sub_4F6DB4 with 0).
        lpBuffer->SetProgram(static_cast<s8>(0));
        CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptFlashRender);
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
