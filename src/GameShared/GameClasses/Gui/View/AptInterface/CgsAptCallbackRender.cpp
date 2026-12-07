#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCallbackRender.h"

#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"            // AptAuxPointer::mpAptAuxInst (the singleton)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // AptRenderHandler (Render + the transform/caches/pool)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiGeometryObjects.h"  // CgsResource::GuiGeometryFile / GuiGeometryMesh / GuiGeometryObject
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // ImRenderBuffer<V> (the mask/command writers)
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"              // CgsGraphics::TextRenderer::RenderString / TextObject
#include "GameShared/GameClasses/Gui/View/CgsGuiFontCollection.h"              // CgsGui::FontCollection (the empty-collection guard)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h"   // CgsGraphics::Im2dRenderBuffer (RenderString arg)

#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Gui/BrnGuiPerfmons.h"
#include <vectorintrinsics.h>
#include <cstdlib>   // bsearch
#include <cmath>     // std::fabs
#define CGS_ARTIST_FILE_CGSAPTRENDER_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptRender.cpp"

// =============================================================================
// CgsGui::AptCallbackRender / AptCallbackRenderFlags -- the render host-callback family the
// Apt player drives. EVERY callback reaches the committed render handler through the AptAux
// singleton: CgsGui::AptAuxPointer::mpAptAuxInst->mRenderHandler. Decompiled from the PS3
// External ELF dossiers (address per method). The bodies REUSE the committed
// AptRenderHandler::Render / GetCommandBuffer / GetTextRenderer / DestroyAptString and the
// ImRenderBuffer<V> command API; this TU only bridges the engine's hook arguments to them.
//
// NOTE: this TU lives in the OPAQUE-CgsAptString world (AptRenderHandler.h models the pooled
// CgsAptString as a 128-byte slot). AllocateString -- the one callback that needs the REAL
// CgsGui::CgsAptString text object (to call CgsAptString::Prepare) -- is in its own TU
// (CgsAptCallbackRenderAllocateString.cpp), which cannot include this header. The two
// definitions of CgsGui::CgsAptString are mutually exclusive in a single TU, so they are
// kept apart by the file split (NOT forked -- they are the same guest type).
// =============================================================================

namespace CgsGui
{
    // Shorthand for the 2D command buffer's vertex type.
    typedef CgsGraphics::Basic2dColouredTexturedVertex Im2dVertex;
    typedef CgsGraphics::ImRenderBuffer<Im2dVertex>     Im2dCommandBuffer;

    // -------------------------------------------------------------------------
    // DrawRenderingUnit - PS3 0x5CBA30. The main shape-draw bridge.
    //
    // leMaskOperation dispatch (recovered from the compare-immediates):
    //   == 0  (Normal)   : draw the shape via AptRenderHandler::Render(unit, shader 0).
    //   == -1 (Subtract) : end/clear the current stencil mask (push a muType-19 command).
    //   >  0  (Add)      : begin a stencil mask -- per mesh, find the screen-space AABB, transform
    //                      its two corners through the batch transform, and push a muType-18
    //                      mask-geometry command carrying the bound texture id + the 2-corner run.
    // (Other negatives are a no-op, matching the asm's `bne exit`.)
    // -------------------------------------------------------------------------
    void AptCallbackRender::DrawRenderingUnit(AptAssetRenderingUnit lpRenderingUnit,
                                              AptMaskRenderOperation leMaskOperation, s32 liLevel)
    {
        (void)liLevel;
        CgsDev::PerfMonCpu::StartMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
        CGS_ASSERT(AptAuxPointer::mpAptAuxInst != 0, "Invalid pointer to AptAux in AptCallbackRender::DrawRenderingUnit");
        CGS_ASSERT(lpRenderingUnit != 0, "Invalid geometry in AptCallbackRender::DrawRenderingUnit");
        AptRenderHandler& lrHandler = AptAuxPointer::mpAptAuxInst->mRenderHandler;
        if (leMaskOperation == AptMaskRenderOperation_Normal)
        {
            lrHandler.Render(reinterpret_cast<CgsResource::GuiGeometryFile*>(lpRenderingUnit), 0);
            CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
            return;
        }
        if (leMaskOperation == AptMaskRenderOperation_Subtract)
        {
            lrHandler.GetIm2dRendererType()->PopMask();
            CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
            return;
        }
        if (leMaskOperation != AptMaskRenderOperation_Add)
        {
            CGS_FAIL_AT("Unknown mask operation in AptCallbackRender::DrawRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 561);
            CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
            return;
        }

        // ---- Add (op > 0): build a stencil mask from each mesh's screen-space AABB ----------
        CgsResource::GuiGeometryFile* lpFile =
            reinterpret_cast<CgsResource::GuiGeometryFile*>(lpRenderingUnit);
        const CgsGraphics::Im2dTransform& lrTransform = lrHandler.GetVertexTransform();

        for (u32 luMesh = 0; luMesh < lpFile->muNumberOfMeshes; ++luMesh)
        {
            CgsResource::GuiGeometryMesh* lpMesh =
                lpFile->mppGeometryMeshes[luMesh];

            CGS_ASSERT(lpMesh != 0, "Invalid mesh");
            renderengine::Texture* lpTexture = lpMesh->mMeshHeader.miTextureMode
                ? lpMesh->mMeshHeader.mpTexture
                : lrHandler.GetWhiteTexture();
            CGS_ASSERT(lpTexture != 0, "Invalid texture");
            CgsGraphics::Im2dRenderBuffer* lpRenderer = lrHandler.GetIm2dRendererType();
            const Im2dVertex* lpVertices = lpMesh->mppVerticies[0];
            CGS_ASSERT(lpRenderer != 0, "Invalid Renderer");
            CGS_ASSERT(lpVertices != 0, "No vertices to mask from");
            CGS_ASSERT(lpMesh->muNumberOfVerticies == 6, "Expecting two triangles, making up one quad here!");

            const s32 liVertexCount = static_cast<s32>(lpMesh->muNumberOfVerticies);

            // Find the screen-space AABB corners: lpMin = smallest (x, then y), lpMax = largest
            // (x, then y). Mirrors the guest's compare chain (v14 == min corner, v13 == max corner):
            //   not-a-new-min (vx > minX || vy > minY) AND vx >= maxX AND vy >= maxY -> new max
            //   else -> new min.
            const Im2dVertex* lpMin = lpVertices;
            const Im2dVertex* lpMax = lpVertices;
            f32 lfMinX = lpVertices->mv2Pos.x;
            f32 lfMinY = lpVertices->mv2Pos.y;
            for (s32 liVert = 1; liVert < liVertexCount; ++liVert)
            {
                const Im2dVertex& lrV = lpVertices[liVert];
                if (lrV.mv2Pos.x > lfMinX || lrV.mv2Pos.y > lfMinY)
                {
                    if (lrV.mv2Pos.x >= lpMax->mv2Pos.x && lrV.mv2Pos.y >= lpMax->mv2Pos.y)
                        lpMax = &lrV;
                }
                else
                {
                    lfMinX = lrV.mv2Pos.x;
                    lfMinY = lrV.mv2Pos.y;
                    lpMin  = &lrV;
                }
            }

            CGS_ASSERT(lpMin != lpMax && lpMin != 0 && lpMax != 0,
                       "Unable to find adequate min and max verts");
            // ARTIST8285D1E0: four VMX fused operations use the x/w
            // lanes of RightUp and x/y lanes of OriginXYZ respectively.
            const __vector4 lvBasis = __lvx(&lrTransform.mRightUp, 0);
            const __vector4 lvOrigin = __lvx(&lrTransform.mOriginXYZ, 0);
            CGS_ALIGN(16) f32 laXY[4] = {lpMin->mv2Pos.x, lpMin->mv2Pos.y,
                                          lpMax->mv2Pos.x, lpMax->mv2Pos.y};
            const __vector4 lvXY = __lvx(laXY, 0);
            const __vector4 lvXScale = __vspltw(lvBasis, 0);
            const __vector4 lvYScale = __vspltw(lvBasis, 3);
            const __vector4 lvXOrigin = __vspltw(lvOrigin, 0);
            const __vector4 lvYOrigin = __vspltw(lvOrigin, 1);
            CGS_ALIGN(16) f32 laResult[4];
            Im2dVertex laCorners[2] = {*lpMin, *lpMax};
            __stvx(__vmaddfp(lvXScale, __vspltw(lvXY, 0), lvXOrigin), laResult, 0);
            laCorners[0].mv2Pos.x = laResult[0];
            __stvx(__vmaddfp(lvYScale, __vspltw(lvXY, 1), lvYOrigin), laResult, 0);
            laCorners[0].mv2Pos.y = laResult[0];
            __stvx(__vmaddfp(lvXScale, __vspltw(lvXY, 2), lvXOrigin), laResult, 0);
            laCorners[1].mv2Pos.x = laResult[0];
            __stvx(__vmaddfp(lvYScale, __vspltw(lvXY, 3), lvYOrigin), laResult, 0);
            laCorners[1].mv2Pos.y = laResult[0];
            lpRenderer->PushMask(lpTexture, laCorners);
        }
        CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
    }

    // -------------------------------------------------------------------------
    // DrawString - PS3 0x5C9364. Batch a laid-out text object's glyphs through the render
    // handler's TextRenderer. Skipped when the batch colour-scale alpha (mVertexTransform.
    // mColourScale.w) is zero -- the guest's `vcmpeqfp mColourScale.w, 0` early-out.
    // -------------------------------------------------------------------------
    void AptCallbackRender::DrawString(AptAssetString lpAssetString,
                                       AptMaskRenderOperation leMaskOperation, s32 liLevel)
    {
        (void)leMaskOperation;
        (void)liLevel;

        AptRenderHandler& lrHandler = AptAuxPointer::mpAptAuxInst->mRenderHandler;

        // x64 render-data handle: the engine passes the ZID (slotIndex + 1, or the raw slot
        // pointer on the console). Map it back to the pooled CgsAptString (the TextObject is its
        // leading member). A 0 / out-of-range id (or a null TextRenderer on the shape-only bring-up)
        // -> nothing to draw. See AptRenderHandler::ZIDToAptString.
        const int liZID = static_cast<int>(reinterpret_cast<intptr_t>(lpAssetString));
        CgsAptString* lpSlot = lrHandler.ZIDToAptString(liZID);
        if (lpSlot == 0 || lrHandler.GetTextRenderer() == 0)
            return;

        // Fully-transparent batch -> nothing to draw. The guest's early-out is `vcmpeqfp` on the
        // colour-scale ALPHA lane, which is .w: SetColourTransform rotates the CXForm's
        // (A,R,G,B) into (R,G,B,A) on the way into the Im2dTransform, and
        // AptRenderHandler::Render @0x82859300 reads the same row at +0xC (the fourth float).
        // CORRECTED 2026-07-30 -- this read .x, so the text path skipped any batch that merely
        // had no RED as though it were invisible.
        if (lrHandler.GetVertexTransform().mColourScale.mV.w == 0.0f)
            return;

        AptIm2dRenderBuffer* lpBuffer = lrHandler.GetIm2dRendererBase();
        lpBuffer->SetTransform(lrHandler.GetVertexTransform());

        // The pooled CgsAptString's leading member IS the CgsGraphics::TextObject (same address).
        const CgsGraphics::TextObject* lpTextObject =
            reinterpret_cast<const CgsGraphics::TextObject*>(lpSlot);

        lrHandler.GetTextRenderer()->RenderString(lpBuffer, *lpTextObject);
    }

    // -------------------------------------------------------------------------
    // BindTexture - PS3 0x5BAE00. Across every loaded gui-geometry file, find each mesh whose id
    // (mesh+8 == miTextureId) matches liID and stamp lpAssetTexture into its mpTexture (mesh+12).
    // lpUserData+12 -> the GuiGeometryObject ([0]=file count, [8]=GuiGeometryFile* table).
    // -------------------------------------------------------------------------
    void AptCallbackRender::BindTexture(AptAnimationUserData lpUserData, s32 liID,
                                        AptAssetTexture lpAssetTexture)
    {
        CgsResource::GuiGeometryObject* lpObject =
            static_cast<AptDataHeader*>(lpUserData)->mpGeomStruct;

        const u32 luNumFiles = lpObject->muNumberOfFiles;
        if (luNumFiles == 0)
            return;


        for (u32 luFile = 0; luFile != luNumFiles; ++luFile)
        {
            CgsResource::GuiGeometryFile* lpFile =
                lpObject->mppGeometryFiles[luFile];
            if (lpFile->muNumberOfMeshes == 0)
                continue;

            for (u32 luMesh = 0; luMesh < lpFile->muNumberOfMeshes; ++luMesh)
            {
                CgsResource::GuiGeometryMesh* lpMesh =
                    lpFile->mppGeometryMeshes[luMesh];
                if (lpMesh->mMeshHeader.miTextureId == liID)
                    lpMesh->mMeshHeader.mpTexture = reinterpret_cast<renderengine::Texture*>(lpAssetTexture);
            }
        }
    }

    // -------------------------------------------------------------------------
    // LoadTexture - PS3 0x5BAD58. Same walk as BindTexture, but RETURN the bound texture handle
    // (mesh+12) for the first mesh whose id matches liID; null if none match.
    // -------------------------------------------------------------------------
    AptAssetTexture AptCallbackRender::LoadTexture(AptAnimationUserData lpUserData, s32 liID)
    {
        CgsResource::GuiGeometryObject* lpObject =
            static_cast<AptDataHeader*>(lpUserData)->mpGeomStruct;

        const u32 luNumFiles = lpObject->muNumberOfFiles;
        if (luNumFiles == 0)
            return 0;


        for (u32 luFile = 0; luFile != luNumFiles; ++luFile)
        {
            CgsResource::GuiGeometryFile* lpFile =
                lpObject->mppGeometryFiles[luFile];
            if (lpFile->muNumberOfMeshes == 0)
                continue;

            for (u32 luMesh = 0; luMesh < lpFile->muNumberOfMeshes; ++luMesh)
            {
                CgsResource::GuiGeometryMesh* lpMesh =
                    lpFile->mppGeometryMeshes[luMesh];
                if (lpMesh->mMeshHeader.miTextureId == liID)
                    return reinterpret_cast<AptAssetTexture>(lpMesh->mMeshHeader.mpTexture);
            }
        }
        return 0;
    }

    // ARTIST AptAux::ConstructApt @0x8285EE68 installs the shared empty
    // BaseCollisionGenerator::Destruct body @0x8284CB38 in pfnFreeTexture (+0x58).
    void AptCallbackRender::FreeTexture(AptAssetTexture /*lpAssetTexture*/)
    {
    }

    // The bsearch comparator (PS3 0x5BAE94, CgsGui::_FindGeometryFile): compare the two records'
    // leading id words (`**a - **b`). Both the search key and each table entry are a one-word
    // record whose first word is the file id.
    static int FindGeometryFileCompare(const void* lpA, const void* lpB)
    {
        const s32 liA = *static_cast<const s32*>(lpA);
        const s32 liB = *static_cast<const s32*>(lpB);
        return liA - liB;
    }

    // -------------------------------------------------------------------------
    // LoadRenderingUnit - PS3 0x5BAEA8. bsearch the loaded gui-geometry object's GuiGeometryFile*
    // table for the file whose id matches lnID; return the matching GuiGeometryFile* (or null).
    // lpUserData+12 -> the GuiGeometryObject; its [8] is the file pointer table, [0] the count.
    // -------------------------------------------------------------------------
    AptAssetRenderingUnit AptCallbackRender::LoadRenderingUnit(AptAnimationUserData lpUserData,
                                                              s32 liID)
    {
        CgsResource::GuiGeometryObject* lpObject =
            static_cast<AptDataHeader*>(lpUserData)->mpGeomStruct;

        // The key is a one-word record holding the requested id (the guest's `v3 = lnID; &v3`).
        s32 liKey = liID;

        // The file pointer table + count (object[8] table, object[0] count).
        const void* lpTable = lpObject->mppGeometryFiles[0];

        void* lpFound = bsearch(&liKey, lpTable,
                                static_cast<size_t>(lpObject->muNumberOfFiles),
                                12u, &FindGeometryFileCompare);
        return reinterpret_cast<AptAssetRenderingUnit>(lpFound);
    }

    // ARTIST AptAux::ConstructApt @0x8285EE68 installs the same empty
    // BaseCollisionGenerator::Destruct body @0x8284CB38 in pfnFreeRenderingUnit (+0x64).
    void AptCallbackRender::FreeRenderingUnit(AptAssetRenderingUnit /*lpRenderingUnit*/)
    {
    }

    // -------------------------------------------------------------------------
    // ARTIST 0x8284B974..0x8284B9EC: subtract the handler's origin from
    // (tx, ty, 0, 0), then multiply it and (a, b, c, d) by its platform transform.
    // -------------------------------------------------------------------------
    void AptCallbackRender::SetVertexMatrix(AptMatrix* lpAptMatrix)
    {
        const char* lpcFile = "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptRender.cpp";
        if (lpAptMatrix == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                       CgsDev::Assert::giMessageBufferSize);
            lMessage << "Invalid pointer to AptMatrix in AptCallbackRender::SetVertexMatrix";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(lpcFile, 368));
            CgsDev::Assert::EndAssert();
        }
        if (!(lpAptMatrix->a == lpAptMatrix->a))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("RwMath::IsValid(lpAptMatrix->a)", CGS_ASSERT_LOCATION(lpcFile, 370));
            CgsDev::Assert::EndAssert();
        }
        AptRenderHandler* lpHandler = &AptAuxPointer::mpAptAuxInst->mRenderHandler;
        if (lpHandler == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                       CgsDev::Assert::giMessageBufferSize);
            lMessage << "Invalid pointer to apt render handler in AptCallbackRender::SetVertexMatrix";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(lpcFile, 378));
            CgsDev::Assert::EndAssert();
        }
        AptRenderHandler& lrHandler = *lpHandler;
        CgsGraphics::Im2dTransform& lrTransform = lrHandler.GetVertexTransform();
        const __vector4 lvOrigin = XMVectorSet(lpAptMatrix->tx, lpAptMatrix->ty, 0.0f, 0.0f);
        const __vector4 lvBasis = XMVectorSet(lpAptMatrix->a, lpAptMatrix->b,
                                              lpAptMatrix->c, lpAptMatrix->d);
        lrTransform.mOriginXYZ.mV = __vmulfp(
            __vsubfp(lvOrigin, lrHandler.mOriginTransform.mV), lrHandler.mPlatformTransform.mV);
        lrTransform.mRightUp.mV = __vmulfp(lvBasis, lrHandler.mPlatformTransform.mV);
    }

    // -------------------------------------------------------------------------
    // SetColourTransform - ARTIST 0x82851CB8. Convert Apt's ARGB channel
    // order and 0..255 values into the batch's RGBA unit vectors.
    // -------------------------------------------------------------------------
    void AptCallbackRender::SetColourTransform(AptCXForm* lpAptColourTransform)
    {
        const char* lpcFile = "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptRender.cpp";
        if (lpAptColourTransform == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                       CgsDev::Assert::giMessageBufferSize);
            lMessage << "Invalid pointer to AptColourTransform in AptCallbackRender::SetColourTransform";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(lpcFile, 411));
            CgsDev::Assert::EndAssert();
        }
        AptRenderHandler* lpHandler = &AptAuxPointer::mpAptAuxInst->mRenderHandler;
        if (lpHandler == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                       CgsDev::Assert::giMessageBufferSize);
            lMessage << "Invalid pointer to apt render handler in AptCallbackRender::SetColourTransform";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(lpcFile, 414));
            CgsDev::Assert::EndAssert();
        }
        CgsGraphics::Im2dTransform& lrTransform = lpHandler->GetVertexTransform();

        // LANE ORDER (corrected 2026-07-30): the Im2dTransform colour rows are
        // (R, G, B, A) -- alpha is .w -- NOT the CXForm's own (A,R,G,B) order. The guest
        // ROTATES on the way in; that is what the "multiply-add against a splatted 1.0"
        // shuffle in the guest body is doing. Attestations: AptRenderHandler::Render
        // @0x82859300 takes its fully-transparent early-out on the row's +0xC, i.e. the
        // FOURTH float; and the sibling FLAPT path culls on `vspltw v0,v0,3`
        // (MovieClipInstance::Render @0x824718F0) -- both agree alpha is lane 3.
        // This TU previously wrote Alpha->.x, which made the PC Apt chain self-consistent
        // with a consumer that also read .x, so pixels came out right for the wrong
        // reason. Both ends are now on the real console convention.

        // ARTIST 0x82851DB8..0x82851E44 rotates ARGB to RGBA, then
        // multiplies both complete vectors by the image's float 1/255.
        const __vector4 lvTranslate = XMVectorSet(
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Red),
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Green),
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Blue),
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Alpha));
        const __vector4 lvScale = XMVectorSet(
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Red),
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Green),
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Blue),
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Alpha));
        const __vector4 lvToUnit = XMVectorReplicate(0.003921568859368563f);
        lrTransform.mColourShift.mV = __vmulfp(lvTranslate, lvToUnit);
        lrTransform.mColourScale.mV = __vmulfp(lvScale, lvToUnit);
    }

    // -------------------------------------------------------------------------
    // SetBackgroundColour - PS3 0x5C0E2C. Set the stage clear colour, rotating the apt ARGB word
    // to the render handler's RGBA byte order: result = (argb >> 24) | (argb << 8).
    // -------------------------------------------------------------------------
    void AptCallbackRender::SetBackgroundColour(u32 luAptColour)
    {
        AptAuxPointer::mpAptAuxInst->mRenderHandler.GetBackgroundColour().m_rgba =
            (luAptColour >> 24) | (luAptColour << 8);
    }

    // -------------------------------------------------------------------------
    // DeallocateString - PS3 0x5BDF3C. Return a pooled CgsAptString to the render handler's free
    // pool (a tail-call to AptRenderHandler::DestroyAptString). The opaque pool CgsAptString* is
    // exactly what DestroyAptString takes -- no text-object access here, so this stays in the
    // opaque-CgsAptString TU. leFlags is carried for signature parity (unused by DestroyAptString).
    // -------------------------------------------------------------------------
    void AptCallbackRender::DeallocateString(AptAssetString lpAssetString, u32 /*leFlags*/)
    {
        // x64 render-data handle: map the ZID (slotIndex + 1) back to the pool slot, then free it.
        // A 0 / out-of-range id is a no-op (an unresolved / already-freed handle).
        AptRenderHandler& lrHandler = AptAuxPointer::mpAptAuxInst->mRenderHandler;
        const int liZID = static_cast<int>(reinterpret_cast<intptr_t>(lpAssetString));
        CgsAptString* lpSlot = lrHandler.ZIDToAptString(liZID);
        if (lpSlot != 0)
            lrHandler.DestroyAptString(lpSlot);
    }

    // -------------------------------------------------------------------------
    // GetStageWidth / GetStageHeight - PS3 0x5BE028 / 0x5BE010. The stage dimensions
    // (mAptResolution.y == width, mAptResolution.x == height).
    // -------------------------------------------------------------------------
    f32 AptCallbackRender::GetStageWidth()
    {
        return AptAuxPointer::mpAptAuxInst->mRenderHandler.GetStageWidth();
    }

    f32 AptCallbackRender::GetStageHeight()
    {
        return AptAuxPointer::mpAptAuxInst->mRenderHandler.GetStageHeight();
    }

    // -------------------------------------------------------------------------
    // AptCallbackRender::AcquireStringSlot -- the opaque-world half of AllocateString @0x5C7260
    // (see the header). AllocateString lives in the REAL-CgsAptString TU (which cannot include
    // AptRenderHandler.h / the opaque pool CgsAptString), so this half runs here: (1) free the
    // previous string when the flags say so, (2) hand out a free pool slot + its preallocated char
    // buffer, (3) surface the text-layout inputs (font collection / effect / size scale) the caller
    // forwards to CgsAptString::Prepare. Returns the pool slot as a raw void* (the caller
    // reinterprets it as the REAL CgsAptString*).
    // -------------------------------------------------------------------------
    void* AptCallbackRender::AcquireStringSlot(AptAllocateStringParameters* lpParameters,
                                               CgsUnicode::CgsUtf8** lpcStringBufferOut,
                                               const void** lppFontsOut,
                                               s32* lpiEffectOut,
                                               f32* lpfSizeScaleOut,
                                               s32* lpiZIDOut)
    {
        AptRenderHandler& lrHandler = AptAuxPointer::mpAptAuxInst->mRenderHandler;

        // Free the previous string unless one of the "keep" flag bits (0x406) is set.
        if ((lpParameters->eFlags & 0x406u) == 0)
            AptCallbackRender::DeallocateString(lpParameters->pCurrString, 0);

        // Hand out the first free pool slot + its preallocated char storage.
        void* lpSlot = lrHandler.GetUnusedAptString(lpcStringBufferOut, lpParameters->szString);

        // Surface the text-layout inputs the guest reads from the render handler.
        // An EMPTY font collection (no typeface registered yet -- the bring-up's text system
        // not loaded) is surfaced as NULL so AllocateString returns the unresolved handle
        // instead of letting FindFont's degenerate empty-slot result AV inside Prepare.
        const FontCollection* lpFonts =
            reinterpret_cast<const FontCollection*>(lrHandler.GetFontCollection());
        if (lpFonts != 0 && lpFonts->maFonts[0].IsNull())
            lpFonts = 0;
        *lppFontsOut     = lpFonts;
        *lpiEffectOut    = lrHandler.GetTextEffect();
        *lpfSizeScaleOut = lrHandler.GetFontSizeScale();

        // The x64 render-data handle for this slot (slotIndex + 1); the AllocateString TU returns
        // it as the AptAssetString the engine stores in mZID (see the header note).
        *lpiZIDOut = lrHandler.AptStringToZID(reinterpret_cast<const CgsAptString*>(lpSlot));
        return lpSlot;
    }

    // -------------------------------------------------------------------------
    // AptCallbackRenderFlags::Push / Pop - PS3 0x5BA8A4 / 0x5BA8A8. Both are empty in this build
    // (the named render-flag stack is unused; the engine still calls them, so the slots exist).
    // -------------------------------------------------------------------------
    void AptCallbackRenderFlags::Push(const char* /*lpacRenderFlags*/)
    {
    }

    void AptCallbackRenderFlags::Pop(const char* /*lpacRenderFlags*/)
    {
    }
}

#undef CGS_ARTIST_FILE_CGSAPTRENDER_CPP
