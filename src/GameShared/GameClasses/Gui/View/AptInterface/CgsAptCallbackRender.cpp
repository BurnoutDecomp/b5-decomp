#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCallbackRender.h"

#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"            // AptAuxPointer::mpAptAuxInst (the singleton)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // AptRenderHandler (Render + the transform/caches/pool)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiGeometryObjects.h"  // CgsResource::GuiGeometryFile / GuiGeometryMesh / GuiGeometryObject
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // ImRenderBuffer<V> (the mask/command writers)
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"              // CgsGraphics::TextRenderer::RenderString / TextObject
#include "GameShared/GameClasses/Gui/View/CgsGuiFontCollection.h"              // CgsGui::FontCollection (the empty-collection guard)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h"   // CgsGraphics::Im2dRenderBuffer (RenderString arg)

#include "SDKs/EATech/include/rw/math/vpu/constants.h"                                // GetVecFloat_Zero (DrawString's vspltisw zero register)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // CgsDev::Log::gpDebugPrint (DrawRenderingUnit)
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"   // gxMessageFilterFlags (the debug print gate)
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
// =============================================================================

namespace CgsGui
{
    // Shorthand for the 2D command buffer's vertex type.
    typedef CgsGraphics::Basic2dColouredTexturedVertex Im2dVertex;
    typedef CgsGraphics::ImRenderBuffer<Im2dVertex>     Im2dCommandBuffer;

    // -------------------------------------------------------------------------
    // AllocateString - ARTIST 0x82859198 (DWARF CgsAptRender.cpp:84). Free the previous string unless one of the
    // "keep" flag bits is set, hand out a pooled CgsAptString and lay the parametrised text out into its character
    // buffer. DWARF locals: lpRenderHandler :86, luAptDeallocatedBitMask :90, lbForceDeallocate :91, lpcString :97,
    // lpAptString :98 and the two streamed asserts (:84 / :87, both named AllocateString: ARTIST 0x828591DC /
    // 0x82859244). The handle handed back is the CgsAptString pointer itself (ARTIST returns r31 = the slot).
    // -------------------------------------------------------------------------
    AptAssetString AptCallbackRender::AllocateString(AptAllocateStringParameters* lpParameters)
    {
        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst != 0, "Invalid Apt Aux instance in AptCallbackRender::AllocateString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 84);
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();   // DWARF :86
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler instance in AptCallbackRender::AllocateString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 87);

        // ARTIST 0x8285929C: `lwz 0x48(params) ; andi. 0x406 ; bne` skips the DeallocateString call (0x82859 2B4).
        u32 luAptDeallocatedBitMask = 0x406;                                                  // DWARF :90
        bool lbForceDeallocate = (lpParameters->eFlags & luAptDeallocatedBitMask) == 0;       // DWARF :91
        if (lbForceDeallocate)
        {
            AptCallbackRender::DeallocateString(lpParameters->pCurrString, 0);
        }

        CgsUnicode::CgsUtf8* lpcString;                                                 // DWARF :97
        CgsAptString* lpAptString = lpRenderHandler->GetUnusedAptString(&lpcString, lpParameters->szString);   // DWARF :98
        lpAptString->Prepare(lpRenderHandler->mpFontCollection, lpParameters, lpcString,
                             static_cast<CgsAptString::ETextEffects>(lpRenderHandler->miTextEffect),
                             lpRenderHandler->mfFontSizeScale);
        return lpAptString;
    }

    // -------------------------------------------------------------------------
    // DeallocateString - ARTIST 0x82851B18 (DWARF CgsAptRender.cpp:120). Return a pooled CgsAptString to the render
    // handler's free pool: the handle is the CgsAptString pointer itself and AptRenderHandler::DestroyAptString
    // (DWARF :635) is inlined here (the pool loop at ARTIST 0x82851C84..0x82851CA8). DWARF locals lpRenderHandler :121,
    // lpAptString :124; the streamed asserts are at :120 / :122 (copied AllocateString text) / :125.
    // -------------------------------------------------------------------------
    void AptCallbackRender::DeallocateString(AptAssetString lpAssetString, u32 leFlags)
    {
        (void)leFlags;
        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst != 0, "Invalid Apt Aux instance in AptCallbackRender::AllocateString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 120);
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();   // DWARF :121
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler instance in AptCallbackRender::AllocateString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 122);
        CgsAptString* lpAptString = static_cast<CgsAptString*>(lpAssetString);                 // DWARF :124
        CGS_ASSERT_STREAM_AT(lpAptString != 0, "Invalid CgsAptString sent to AptCallbackRender::DeallocateString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 125);
        lpRenderHandler->DestroyAptString(lpAptString);
    }

    // -------------------------------------------------------------------------
    // DrawString - ARTIST 0x82854140 (DWARF CgsAptRender.cpp:144). Batch a laid-out text object's glyphs through the
    // render handler's TextRenderer, skipped when the batch colour-scale alpha (mVertexTransform.mColourScale.w,
    // DWARF operator!=<VectorAxisW>) is zero. DWARF locals lpRenderHandler :144, lpAptString :145, lpTextRenderer
    // :146, lpImRenderer :170; streamed asserts :148 / :150 / :159 / :162, plain "lpImRenderer" at :173
    // (ARTIST 0x82854348). The handle is the CgsAptString pointer itself.
    // -------------------------------------------------------------------------
    void AptCallbackRender::DrawString(AptAssetString lpAssetString,
                                       AptMaskRenderOperation leMaskOperation, s32 liLevel)
    {
        (void)leMaskOperation;
        (void)liLevel;
        CgsDev::PerfMonCpu::StartMonitor(AptRenderHandler::miCgsAptStringRender);
        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst != 0, "Invalid Apt Aux instance in AptCallbackRender::DrawString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 148);
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();   // DWARF :144
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler instance in AptCallbackRender::DrawString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 150);
        if (lpRenderHandler->GetVertexTransform().mColourScale.GetW() != rw::math::vpu::GetVecFloat_Zero())
        {
            CgsGraphics::TextRenderer* lpTextRenderer = lpRenderHandler->GetTextRenderer();    // DWARF :146
            CGS_ASSERT_STREAM_AT(lpTextRenderer != 0, "Invalid text renderer instance in AptCallbackRender::DrawString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 159);
            CgsAptString* lpAptString = static_cast<CgsAptString*>(lpAssetString);             // DWARF :145
            CGS_ASSERT_STREAM_AT(lpAptString != 0, "Invalid CgsAptString pointer in AptCallbackRender::DrawString", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 162);
            AptIm2dRenderBuffer* lpImRenderer = lpRenderHandler->GetIm2dRendererType();        // DWARF :170
            lpImRenderer->SetTransform(lpRenderHandler->GetVertexTransform());
            CGS_ASSERT_AT(lpImRenderer != 0, "lpImRenderer", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 173);
            lpTextRenderer->RenderString(lpImRenderer, lpAptString->mTextObject);
        }
        CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptStringRender);
    }

    // -------------------------------------------------------------------------
    // DrawRenderingUnit - ARTIST 0x8285D1E0 (DWARF CgsAptRender.cpp:449). The main shape-draw bridge, dispatching on
    // the mask operation: Normal draws the unit through AptRenderHandler::Render, Add pushes a stencil mask built from
    // each mesh's screen-space bounding quad, Subtract pops the current mask. DWARF locals lpGuiGeometry :451,
    // lpRenderHandler :454, liMeshIndex :467, lpGuiMesh :470, lpTex :471, lpImRenderer :489, lpVertices :490,
    // lVertices :491, lpMinVert :492, lpMaxVert :493, liIndex :503, liVertexCount :504, lpVert :507, lTransform :525,
    // and (Subtract) lpImRenderer :552; streamed asserts :449 / :452 / :455 / :473 / :483 / :495 / :496 / :497 /
    // :523 / :553, plain :561 (ARTIST 0x8285D374).
    // -------------------------------------------------------------------------
    void AptCallbackRender::DrawRenderingUnit(AptAssetRenderingUnit lpRenderingUnit,
                                              AptMaskRenderOperation leMaskOperation, s32 liLevel)
    {
        (void)liLevel;
        CgsDev::PerfMonCpu::StartMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst != 0, "Invalid pointer to AptAux in AptCallbackRender::DrawRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 449);
        CgsResource::GuiGeometryFile* lpGuiGeometry = static_cast<CgsResource::GuiGeometryFile*>(lpRenderingUnit);   // DWARF :451
        CGS_ASSERT_STREAM_AT(lpRenderingUnit != 0, "Invalid geometry in AptCallbackRender::DrawRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 452);
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();   // DWARF :454
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid pointer to AptRenderHandler in AptCallbackRender::DrawRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 455);
        switch (leMaskOperation)
        {
        case AptMaskRenderOperation_Add:
            for (s32 liMeshIndex = 0; liMeshIndex < static_cast<s32>(lpGuiGeometry->muNumberOfMeshes); ++liMeshIndex)
            {
                CgsResource::GuiGeometryMesh* lpGuiMesh = lpGuiGeometry->mppGeometryMeshes[liMeshIndex];   // DWARF :470
                CGS_ASSERT_STREAM_AT(lpGuiMesh != 0, "Invalid mesh", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 473);
                renderengine::Texture* lpTex = (lpGuiMesh->mMeshHeader.miTextureMode == 0)
                    ? lpRenderHandler->GetWhiteTexture()
                    : lpGuiMesh->mMeshHeader.mpTexture;                                                    // DWARF :471
                CGS_ASSERT_STREAM_AT(lpTex != 0, "Invalid texture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 483);
                AptRenderHandler::Im2dRendererType* lpImRenderer = lpRenderHandler->GetIm2dRendererType();   // DWARF :489
                Im2dVertex* lpVertices = lpGuiMesh->mppVerticies[0];                                        // DWARF :490
                Im2dVertex lVertices[2];                                                                    // DWARF :491
                Im2dVertex* lpMinVert = lpVertices;                                                         // DWARF :492
                Im2dVertex* lpMaxVert = lpVertices;                                                         // DWARF :493
                CGS_ASSERT_STREAM_AT(lpImRenderer != 0, "Invalid Renderer", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 495);
                CGS_ASSERT_STREAM_AT(lpVertices != 0, "No vertices to mask from", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 496);
                CGS_ASSERT_STREAM_AT(lpGuiMesh->muNumberOfVerticies == 6, "Expecting two triangles, making up one quad here!", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 497);
                if (lpGuiMesh->muNumberOfVerticies != 6)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "Expecting two triangles, making up one quad here!";
                    }
                }
                const s32 liVertexCount = static_cast<s32>(lpGuiMesh->muNumberOfVerticies);                 // DWARF :504
                for (s32 liIndex = 1; liIndex < liVertexCount; ++liIndex)                                    // DWARF :503
                {
                    Im2dVertex* lpVert = &lpVertices[liIndex];                                              // DWARF :507
                    if (lpVert->mv2Pos.x > lpMinVert->mv2Pos.x || lpVert->mv2Pos.y > lpMinVert->mv2Pos.y)
                    {
                        if (lpVert->mv2Pos.x >= lpMaxVert->mv2Pos.x && lpVert->mv2Pos.y >= lpMaxVert->mv2Pos.y)
                        {
                            lpMaxVert = lpVert;
                        }
                    }
                    else
                    {
                        lpMinVert = lpVert;
                    }
                }
                CGS_ASSERT_STREAM_AT(lpMaxVert != lpMinVert && lpMaxVert != 0 && lpMinVert != 0, "Unable to find adequate min and max verts", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 523);
                const CgsGraphics::Im2dTransform& lTransform = lpRenderHandler->GetVertexTransform();      // DWARF :525
                lVertices[0] = *lpMinVert;
                lVertices[1] = *lpMaxVert;
                lVertices[0].mv2Pos.Set(lTransform.mOriginXYZ.GetX() + lTransform.mRightUp.GetX() * lVertices[0].mv2Pos.x,
                                        lTransform.mOriginXYZ.GetY() + lTransform.mRightUp.GetW() * lVertices[0].mv2Pos.y);
                lVertices[1].mv2Pos.Set(lTransform.mOriginXYZ.GetX() + lTransform.mRightUp.GetX() * lVertices[1].mv2Pos.x,
                                        lTransform.mOriginXYZ.GetY() + lTransform.mRightUp.GetW() * lVertices[1].mv2Pos.y);
                lpImRenderer->PushMask(lpTex, lVertices);
            }
            break;
        case AptMaskRenderOperation_Normal:
            lpRenderHandler->Render(lpGuiGeometry, 0);
            break;
        case AptMaskRenderOperation_Subtract:
        {
            AptRenderHandler::Im2dRendererType* lpImRenderer = lpRenderHandler->GetIm2dRendererType();   // DWARF :552
            CGS_ASSERT_STREAM_AT(lpImRenderer != 0, "Invalid Renderer", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 553);
            lpImRenderer->PopMask();
            break;
        }
        default:
            CGS_FAIL_AT("Unknown mask operation in AptCallbackRender::DrawRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 561);
            break;
        }
        CgsDev::PerfMonCpu::StopMonitor(AptRenderHandler::miCgsAptDrawRenderingUnit);
    }

    // -------------------------------------------------------------------------
    // LoadTexture - ARTIST 0x8284B048 (DWARF CgsAptRender.cpp:192). Walk every mesh of every loaded gui-geometry
    // file and return the texture bound to the first mesh whose id matches lnID. DWARF locals lpAptDataHeader :192,
    // lpGeometryObject :195, lpGeomFile :198, lpMeshHeader :199, liFileIndex :200, liMeshIndex :201; the streamed
    // asserts sit at :193 / :196 / :210 / :215 / :224 / :225 and the geometry texts name BindTexture (ARTIST
    // 0x820E2448 / 0x820E23D8 / 0x820E2410). The last mesh header seen survives the loops: ARTIST tests it at
    // 0x8284B298 before the :224 assert.
    // -------------------------------------------------------------------------
    AptAssetTexture AptCallbackRender::LoadTexture(AptAnimationUserData lpUserData, s32 lnID)
    {
        AptDataHeader* lpAptDataHeader = static_cast<AptDataHeader*>(lpUserData);
        CGS_ASSERT_STREAM_AT(lpAptDataHeader != 0, "Bad user data passed from apt in AptCallbackRender::LoadTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 193);
        CgsResource::GuiGeometryObject* lpGeometryObject = lpAptDataHeader->mpGeomStruct;
        CGS_ASSERT_STREAM_AT(lpGeometryObject != 0, "Invalid geometry object in AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 196);
        CgsResource::GuiGeometryFile* lpGeomFile;
        CgsResource::GuiGeometryMeshHeader* lpMeshHeader = 0;
        for (u32 liFileIndex = 0; liFileIndex < lpGeometryObject->muNumberOfFiles; ++liFileIndex)
        {
            lpGeomFile = lpGeometryObject->mppGeometryFiles[liFileIndex];
            CGS_ASSERT_STREAM_AT(lpGeomFile != 0, "Invalid Geometry file in AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 210);
            for (u32 liMeshIndex = 0; liMeshIndex < lpGeomFile->muNumberOfMeshes; ++liMeshIndex)
            {
                lpMeshHeader = &lpGeomFile->mppGeometryMeshes[liMeshIndex]->mMeshHeader;
                CGS_ASSERT_STREAM_AT(lpMeshHeader != 0, "Invalid mesh header in AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 215);
                if (lpMeshHeader->miTextureId == lnID)
                {
                    return lpMeshHeader->mpTexture;
                }
            }
        }
        CGS_ASSERT_STREAM_AT(lpMeshHeader != 0, "Invalid Mesh Header in :" << lpAptDataHeader->mpacMovieName << "\n", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 224);
        CGS_FAIL_STREAM_AT("Could not find a valid texture in AptCallbackRender::LoadTexture : " << lpAptDataHeader->mpacMovieName << " ID:" << lnID << "\n", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 225);
        return 0;
    }

    // -------------------------------------------------------------------------
    // BindTexture - ARTIST 0x8284B450 (DWARF CgsAptRender.cpp:257). The same walk, stamping lpAssetTexture into
    // every mesh whose id matches lnID. DWARF locals lpAptDataHeader :257, lpGeometryObject :260, lpGeomFile :263,
    // lpMeshHeader :264, liFileIndex :265, liMeshIndex :266; streamed asserts :258 / :261 / :271 / :275.
    // -------------------------------------------------------------------------
    void AptCallbackRender::BindTexture(AptAnimationUserData lpUserData, s32 lnID,
                                        AptAssetTexture lpAssetTexture)
    {
        AptDataHeader* lpAptDataHeader = static_cast<AptDataHeader*>(lpUserData);
        CGS_ASSERT_STREAM_AT(lpAptDataHeader != 0, "Invalid geometry file passed to AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 258);
        CgsResource::GuiGeometryObject* lpGeometryObject = lpAptDataHeader->mpGeomStruct;
        CGS_ASSERT_STREAM_AT(lpGeometryObject != 0, "Invalid geometry object in AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 261);
        for (u32 liFileIndex = 0; liFileIndex < lpGeometryObject->muNumberOfFiles; ++liFileIndex)
        {
            CgsResource::GuiGeometryFile* lpGeomFile = lpGeometryObject->mppGeometryFiles[liFileIndex];
            CGS_ASSERT_STREAM_AT(lpGeomFile != 0, "Invalid Geometry file in AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 271);
            for (u32 liMeshIndex = 0; liMeshIndex < lpGeomFile->muNumberOfMeshes; ++liMeshIndex)
            {
                CGS_ASSERT_STREAM_AT(lpGeomFile->mppGeometryMeshes[liMeshIndex] != 0, "Invalid mesh in AptCallbackRender::BindTexture", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 275);
                CgsResource::GuiGeometryMeshHeader* lpMeshHeader = &lpGeomFile->mppGeometryMeshes[liMeshIndex]->mMeshHeader;
                if (lpMeshHeader->miTextureId == lnID)
                {
                    lpMeshHeader->mpTexture = static_cast<renderengine::Texture*>(lpAssetTexture);
                }
            }
        }
    }

    // ARTIST AptAux::ConstructApt @0x8285EE68 installs the shared empty
    // BaseCollisionGenerator::Destruct body @0x8284CB38 in pfnFreeTexture (+0x58).
    void AptCallbackRender::FreeTexture(AptAssetTexture /*lpAssetTexture*/)
    {
    }

    // The bsearch comparator (PS3 0x5BAE94, CgsGui::_FindGeometryFile): compare the two records'
    // leading id words (`**a - **b`). Both the search key and each table entry are a one-word
    // record whose first word is the file id.
    static int _FindGeometryFile(const void* lpA, const void* lpB)
    {
        const s32 liA = *static_cast<const s32*>(lpA);
        const s32 liB = *static_cast<const s32*>(lpB);
        return liA - liB;
    }

    // -------------------------------------------------------------------------
    // LoadRenderingUnit - ARTIST 0x8284B6A8 (DWARF CgsAptRender.cpp:320). bsearch the loaded gui-geometry object's
    // file table for the file whose id matches lnID and return it. DWARF locals lpAptDataHeader :320,
    // lpGeometryUnit :323, lpGeometryFileFound :326, lGeometryFileKey :327 (a GuiGeometryFile whose first word, the
    // id, is the key: ARTIST stores lnID at 0x50(r1) before the bsearch call); streamed asserts :321 / :324 / :340.
    // -------------------------------------------------------------------------
    AptAssetRenderingUnit AptCallbackRender::LoadRenderingUnit(AptAnimationUserData lpUserData,
                                                              s32 lnID)
    {
        AptDataHeader* lpAptDataHeader = static_cast<AptDataHeader*>(lpUserData);
        CGS_ASSERT_STREAM_AT(lpAptDataHeader != 0, "Bad user data passed from apt in AptCallbackRender::LoadRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 321);
        CgsResource::GuiGeometryObject* lpGeometryUnit = lpAptDataHeader->mpGeomStruct;
        CGS_ASSERT_STREAM_AT(lpGeometryUnit != 0, "Invalid geometry in AptCallbackRender::LoadRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 324);
        CgsResource::GuiGeometryFile lGeometryFileKey;
        lGeometryFileKey.muID = lnID;
        void* lpGeometryFileFound = bsearch(&lGeometryFileKey, lpGeometryUnit->mppGeometryFiles[0],
                                            static_cast<size_t>(lpGeometryUnit->muNumberOfFiles),
                                            sizeof(CgsResource::GuiGeometryFile), &_FindGeometryFile);
        CGS_ASSERT_STREAM_AT(lpGeometryFileFound != 0, "Did not find the specified geometry file in AptCallbackRender::LoadRenderingUnit", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 340);
        return lpGeometryFileFound;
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
        CGS_ASSERT_STREAM_AT(lpAptMatrix != 0, "Invalid pointer to AptMatrix in AptCallbackRender::SetVertexMatrix", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 368);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lpAptMatrix->a), "RwMath::IsValid(lpAptMatrix->a)", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 370);
        AptRenderHandler* lpAptRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();   // DWARF :377
        CGS_ASSERT_STREAM_AT(lpAptRenderHandler != 0, "Invalid pointer to apt render handler in AptCallbackRender::SetVertexMatrix", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 378);

        // DWARF :384 lPositionOffset, :391 lTransform (rw::math::vpu::Vector4); the call list is Vector4's
        // constructor, operator-, Mult. ARTIST 0x8284B974..0x8284B9EC multiplies each by the platform transform.
        rw::math::vpu::Vector4 lPositionOffset(lpAptMatrix->tx, lpAptMatrix->ty, 0.0f, 0.0f);
        lPositionOffset = lPositionOffset - lpAptRenderHandler->mOriginTransform;
        rw::math::vpu::Vector4 lTransform(lpAptMatrix->a, lpAptMatrix->b, lpAptMatrix->c, lpAptMatrix->d);
        lpAptRenderHandler->GetVertexTransform().mOriginXYZ = rw::math::vpu::Mult(lPositionOffset, lpAptRenderHandler->mPlatformTransform);
        lpAptRenderHandler->GetVertexTransform().mRightUp = rw::math::vpu::Mult(lTransform, lpAptRenderHandler->mPlatformTransform);
    }

    // -------------------------------------------------------------------------
    // SetColourTransform - ARTIST 0x82851CB8. Convert Apt's ARGB channel
    // order and 0..255 values into the batch's RGBA unit vectors.
    // -------------------------------------------------------------------------
    void AptCallbackRender::SetColourTransform(AptCXForm* lpAptColourTransform)
    {
        CGS_ASSERT_STREAM_AT(lpAptColourTransform != 0, "Invalid pointer to AptColourTransform in AptCallbackRender::SetColourTransform", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 411);
        AptRenderHandler* lpAptRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();   // DWARF :413
        CGS_ASSERT_STREAM_AT(lpAptRenderHandler != 0, "Invalid pointer to apt render handler in AptCallbackRender::SetColourTransform", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 414);

        // ARTIST 0x82851DB8..0x82851E44: the Im2dTransform colour rows are (R, G, B, A) -- alpha is .w --
        // while Apt's CXForm holds (A, R, G, B), so each row is set in rotated order and then scaled by
        // 1/255 (the float 0x82010C1C, DWARF CgsAptRender.cpp:429 `VecFloat KF_ONE_OVER_255`). DWARF's call
        // list is Vector4::Set x2 and operator*= x2.
        lpAptRenderHandler->GetVertexTransform().mColourShift.Set(
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Red),
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Green),
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Blue),
            lpAptColourTransform->translate.GetValuef(AptColorHelper::Alpha));
        lpAptRenderHandler->GetVertexTransform().mColourScale.Set(
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Red),
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Green),
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Blue),
            lpAptColourTransform->scale.GetValuef(AptColorHelper::Alpha));
        // 1/255 as ARTIST 0x82010C1C holds it (loaded at 0x82851DE8).
        rw::math::vpu::VecFloat KF_ONE_OVER_255(0.003921568859368563f);
        lpAptRenderHandler->GetVertexTransform().mColourShift *= KF_ONE_OVER_255;
        lpAptRenderHandler->GetVertexTransform().mColourScale *= KF_ONE_OVER_255;
    }

    // -------------------------------------------------------------------------
    // SetBackgroundColour - ARTIST 0x8284AF78. Set the stage clear colour from the apt ARGB word through
    // AptRenderHandler::RGBAFromAptColour. DWARF CgsAptRender.cpp:68 / :69 lpAptRenderHandler / lStrStream; the
    // handler is AptAux::GetRenderHandler() asserted streamed at line 69.
    // -------------------------------------------------------------------------
    void AptCallbackRender::SetBackgroundColour(u32 luAptColour)
    {
        AptRenderHandler* lpAptRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();
        CGS_ASSERT_STREAM_AT(lpAptRenderHandler != 0, "Invalid pointer to apt render handler in AptCallbackRender::SetBackgroundColour", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 69);
        lpAptRenderHandler->GetBackgroundColour() = lpAptRenderHandler->RGBAFromAptColour(luAptColour);
    }

    // -------------------------------------------------------------------------
    // GetStageWidth / GetStageHeight - PS3 0x5BE028 / 0x5BE010. The stage dimensions
    // (mAptResolution.y == width, mAptResolution.x == height).
    // -------------------------------------------------------------------------
    f32 AptCallbackRender::GetStageWidth()
    {
        // DWARF CgsAptRender.cpp:592 / :593 lpRenderHandler / lStrStream; ARTIST 0x82851E50 reads the handler
        // as AptAux::GetRenderHandler() (the instance + 0x420, before any test) and asserts it streamed.
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler in AptCallbackRender::GetStageWidth", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 593);
        return lpRenderHandler->GetStageWidth();
    }

    f32 AptCallbackRender::GetStageHeight()
    {
        // DWARF CgsAptRender.cpp:577 / :578 (ARTIST 0x82854388, assert line 578).
        AptRenderHandler* lpRenderHandler = AptAuxPointer::mpAptAuxInst->GetRenderHandler();
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler in AptCallbackRender::GetStageHeight", CGS_ARTIST_FILE_CGSAPTRENDER_CPP, 578);
        return lpRenderHandler->GetStageHeight();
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
