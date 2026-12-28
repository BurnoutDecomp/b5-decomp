#include "GameSource/Gui/CustomRenderer/Renderers/BrnNetworkPlayerImageRenderer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnNetworkPlayerImageRenderer.cpp"
#include "GameSource/Gui/BrnGuiCache.h"                                       // BrnGui::GuiCache
#include "GameSource/Gui/Flapt/BrnFlaptRenderer.h"                            // BrnFlapt::FlaptRenderer
#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"                             // BrnFlapt::FlaptFile::SetSpecialTexture
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::sResourceTuple
#include "GameShared/GameClasses/Network/Texture/CgsNetworkTexture.h"         // CgsNetwork::NetworkTexture::GetFormat
#include "GameShared/GameClasses/Network/Utilities/CgsNetworkImageConverter.h" // CgsNetwork::NetworkImageConverter
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                           // CGS_ASSERT
#include <cstring>   // memset
#include "rw/rwcore_structs.h"

// ============================================================================
// BrnGui::NetworkPlayerImageRenderer -- reconstructed from BURNOUT_X360_ARTIST.XEX.
// Behaviour + calling convention are authoritative from the X360 ARTIST asm; the
// DecFIGS DWARF supplies declaration shape (member names/types, enum values). See
// the header for the full attested member layout. Triple-buffered network mugshot
// images are unpacked (per pixel format: A1R5G5B5 -> normal, G8B8 -> YUY2, DXT1 ->
// compressed) and surfaced to the Flapt GUI as a named special texture.
// ============================================================================

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnNetworkPlayerImageRenderer.cpp".

namespace BrnGui
{

    namespace
    {
        // The resource the GuiCache must have loaded before the renderer reports ready
        // (DWARF: maResourcesToLoad / muNumResourcesToLoad, file-static).
        //
        // ⚠️ CORRECTED 2026-08-16 -- both fields were WRONG. They were `{ 0u,
        // E_GUI_RESOURCETYPE_FSM }`, FLAG'd "the recovered .rdata values", and that left the
        // renderer WAITING ON resource 0 while FETCHING resource 236 two stages later, i.e.
        // a tuple that could never make PrepareDefaultTexture correct. The real values were
        // read out of the unpacked image at the exact addresses the asm loads
        // (Prepare @0x82451560: `addi r4, r11, unk_82F2571C` / `lwz r5, dword_82F25724`):
        //     0x82F2571C = 0x000000EC = 236     <- muId   (== KU_DEFAULT_TEXTURE_RESOURCE_ID)
        //     0x82F25720 = 0x0000000B = 11      <- meType (E_GUI_RESOURCETYPE_TEXTURE)
        //     0x82F25724 = 0x00000001 = 1       <- muNumResourcesToLoad
        // Type 11 is the GUITEXTURES.BIN family ("%s" verbatim), which is exactly where the
        // asset lives: gGuiResourceIdentifier[236] == "Headtif", and
        // CgsResource::ID::HashString("headtif") == 0x2E0CA9B3 is resource [04] of the
        // shipped, already-ported (bnd2 platform 4) GUITEXTURES.BIN.
        // ⚠️⚠️ [licence-icon] TYPE VALUE CORRECTED AGAIN 2026-08-24 -- the 2026-08-16 pass READ
        // 11 from the image (three lines up!) and then spelled it with the committed enumerator
        // E_GUI_RESOURCETYPE_TEXTURE, whose value in CgsGuiResourceModuleIO.h is 10 -- the PS3
        // enum, one BELOW the ARTIST value (the +1 apt-family drift the KAAC_RESOURCE_TEMPLATES
        // banner documents). Value 10 is ARTIST's FLAPT-PERSISTENT: the request routed to the
        // flapt template ("%s.BUNDLE", apt persistent bank) and the boot died trying to load a
        // bundle named 'Headtif.BUNDLE' and registering an empty-named FLApt file (measured:
        // three-assert cascade @BrnFlaptManager.cpp:176). The ARTIST literal-with-cast is the
        // same idiom the working font tuples use (BrnGuiModule.cpp kaFontResources, type 16).

        renderengine::Texture2D* AllocateTexture(rw::IResourceAllocator* allocator,
            const renderengine::Texture2D::ResourceDescriptor& descriptor,
            const renderengine::Texture2D::Parameters& parameters)
        {
            const rw::Resource resource = allocator->DoAllocate(descriptor, 0);
            return renderengine::Texture2D::Initialize(resource, parameters);
        }

        // The id the default texture is fetched from the GuiCache under (X360 GetLoadedResource
        // arg 0xEC = 236). FLAG: recovered constant.
        const u32 KU_DEFAULT_TEXTURE_RESOURCE_ID = 236u;

        // The Flapt special-texture name the GUI mesh samples for this component.

        // The renderer's component CgsID (GetID @0x82445CA8 returns this 64-bit constant).
        const CgsID KID_NETWORK_PLAYER_IMAGE = 0xA6864CCE2CE23B68ULL;
    }
    CgsGui::sResourceTuple NetworkPlayerImageRenderer::maResourcesToLoad[1] = {
            { 236u, static_cast<CgsGui::ResourceRequestTypes>(11) },   // ARTIST type 11 == texture
        };

    u32 NetworkPlayerImageRenderer::muNumResourcesToLoad = 1u;
}

namespace BrnGui
{

    // ---- Construct @ 0x82445A50 --------------------------------------------------
    // Chain the base construct, then clear the whole buffer/locked/flag set and seed the
    // staging + buffer-index + frame-count state.
    void NetworkPlayerImageRenderer::Construct()
    {
        // DWARF declares liTextureIndex / liIndex at function scope (cpp:67 / :68); the statements
        // follow the reference line table (cpp:73-109) and the loops clear the lock records'
        // pixel pointers too (ARTIST 0x82445A98-0x82445AAC / 0x82445AD0-0x82445AD4).
        s32 liTextureIndex;
        s32 liIndex;

        CustomRenderComponentInterface::Construct();

        mePrepareStage     = E_PREPARESTAGE_START;
        meReleaseStage     = E_RELEASESTAGE_START;
        mpHeapAllocator    = 0;
        mpTextureAllocator = 0;

        for (liTextureIndex = 0; liTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY; ++liTextureIndex)
        {
            for (liIndex = 0; liIndex < KI_NUM_TEXTURES_TO_BUFFER; ++liIndex)
            {
                maapTextureBuffer[liTextureIndex][liIndex] = 0;
                maaLockedTextures[liTextureIndex][liIndex].mpPixelData = 0;
                maapYUY2TextureBuffer[liTextureIndex][liIndex] = 0;
                maaLockedYUY2Textures[liTextureIndex][liIndex].mpPixelData = 0;
                maabRenderTexture[liTextureIndex][liIndex]           = false;
                maabRenderCompressedTexture[liTextureIndex][liIndex] = false;
                maabRenderYUY2Texture[liTextureIndex][liIndex]       = false;
            }
            mapCompressedTextureBuffer[liTextureIndex] = 0;
            maLockedCompressedTextures[liTextureIndex].mpPixelData = 0;
        }

        miCurrentRenderTexture    = KI_INITIAL_RENDER_FROM_TEXTURE;   // 1
        miCurrentCopyToTexture    = KI_INITIAL_COPY_TO_TEXTURE;       // 2
        mbRenderTexture           = false;
        miClearTexturesFrameCount = KI_CLEAR_TEXTURES_NOT_SET;        // -1
        mpFlaptRenderer           = 0;
        mpGuiCache                = 0;
        mpDefaultTexture          = 0;
        mbUseDefaultTexture       = false;
    }

    // ---- SetFlaptRenderer (DWARF cpp:121) ---------------------------------------
    void NetworkPlayerImageRenderer::SetFlaptRenderer(BrnFlapt::FlaptRenderer* lpFlaptRenderer)
    {
        mpFlaptRenderer = lpFlaptRenderer;
    }

    // ---- Prepare @ 0x82451560 ----------------------------------------------------
    // The staged async prepare. Each call advances the state machine by one step and
    // returns true only once E_PREPARESTAGE_DONE is reached.
    bool NetworkPlayerImageRenderer::Prepare(CgsGui::GuiEventQueueSmall* lpOutputEventQueue,
                                             rw::IResourceAllocator* lpHeapAllocator,
                                             rw::IResourceAllocator* lpTextureAllocator)
    {
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mePrepareStage     = E_PREPARESTAGE_START;
            mpHeapAllocator    = lpHeapAllocator;
            mpTextureAllocator = lpTextureAllocator;
            // fall through into E_PREPARESTAGE_TEXTURES

        case E_PREPARESTAGE_TEXTURES:
        {
            mePrepareStage = E_PREPARESTAGE_TEXTURES;

            // DWARF's function-scope locals, cpp:160..:166 (the PS3 build compiles the stream
            // block at cpp:280 and these, nothing else).
            renderengine::Texture2D::Parameters lTextureParams;
            renderengine::Texture2D::Parameters lCompressedTextureParams;
            renderengine::Texture2D::ResourceDescriptor lTextureDesc;
            renderengine::Texture2D::ResourceDescriptor lCompressedTextureDesc;
            rw::Resource lResource;
            s32 liIndex;
            s32 liTextureIndex;
            // The X360 build has a third, YUY2 texture (maapYUY2TextureBuffer, the 0x82057268 assert
            // string, the assert on line 217) that the PS3 build lacks, so DWARF lists no locals for
            // it. ARTIST builds its parameters and descriptor like the two above: a third
            // Texture2D::GetResourceDescriptor call (0x824516C4, the first of three) whose result is
            // copied into a descriptor of its own (0x82451630 / 0x82451754 stores).
            // PROVISIONAL NAME: no DWARF/PS3/SDK name found for the pair; ARTIST 0x824516C4.
            renderengine::Texture2D::Parameters lYUY2TextureParams;
            renderengine::Texture2D::ResourceDescriptor lYUY2TextureDesc;
            // The flags of the two DWARF pairs come first (DWARF lists SetFlags twice before the first
            // GetResourceDescriptor; ARTIST 0x824516A8 / 0x824516AC). The YUY2 pair keeps the
            // constructor's 0: ARTIST stores it once, 0x82451684, between the descriptors' stores.
            lTextureParams.SetFlags(0u);
            lCompressedTextureParams.SetFlags(0u);

            lYUY2TextureParams.SetFormat(renderengine::PIXELFORMAT_G8B8);
            lYUY2TextureParams.SetHeight(KU_TEXTURE_HEIGHT);
            lYUY2TextureParams.SetWidth(KU_TEXTURE_WIDTH);
            lYUY2TextureParams.SetMipLevels(1u);
            lYUY2TextureDesc = renderengine::Texture2D::GetResourceDescriptor(lYUY2TextureParams);

            lTextureParams.SetFormat(renderengine::PIXELFORMAT_A1R5G5B5);
            lTextureParams.SetHeight(KU_TEXTURE_HEIGHT);
            lTextureParams.SetWidth(KU_TEXTURE_WIDTH);
            lTextureParams.SetMipLevels(1u);
            lTextureDesc = renderengine::Texture2D::GetResourceDescriptor(lTextureParams);

            lCompressedTextureParams.SetFormat(renderengine::PIXELFORMAT_DXT1);
            lCompressedTextureParams.SetHeight(KU_TEXTURE_HEIGHT);
            lCompressedTextureParams.SetWidth(KU_TEXTURE_WIDTH);
            lCompressedTextureParams.SetMipLevels(1u);
            lCompressedTextureDesc = renderengine::Texture2D::GetResourceDescriptor(lCompressedTextureParams);

            for (liTextureIndex = 0; liTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY; ++liTextureIndex)
            {
                for (liIndex = 0; liIndex < KI_NUM_TEXTURES_TO_BUFFER; ++liIndex)
                {
                    lResource = mpTextureAllocator->Allocate(lTextureDesc, 0);
                    maapTextureBuffer[liTextureIndex][liIndex] =
                        renderengine::Texture2D::Initialize(lResource, lTextureParams);
                    CGS_ASSERT_AT(maapTextureBuffer[liTextureIndex][liIndex],
                                  "maapTextureBuffer[ liTextureIndex ][ liIndex ]", CGS_ARTIST_FILE, 207);
                    maapTextureBuffer[liTextureIndex][liIndex]->Lock(0, 0, 0, maaLockedTextures[liTextureIndex][liIndex]);
                    memset(maaLockedTextures[liTextureIndex][liIndex].mpPixelData, 0,
                           maaLockedTextures[liTextureIndex][liIndex].muStride *
                               maaLockedTextures[liTextureIndex][liIndex].muHeight);

                    lResource = mpTextureAllocator->Allocate(lYUY2TextureDesc, 0);
                    maapYUY2TextureBuffer[liTextureIndex][liIndex] =
                        renderengine::Texture2D::Initialize(lResource, lYUY2TextureParams);
                    CGS_ASSERT_AT(maapYUY2TextureBuffer[liTextureIndex][liIndex],
                                  "maapYUY2TextureBuffer[ liTextureIndex ][ liIndex ]", CGS_ARTIST_FILE, 217);
                    maapYUY2TextureBuffer[liTextureIndex][liIndex]->Lock(0, 0, 0, maaLockedYUY2Textures[liTextureIndex][liIndex]);
                    memset(maaLockedYUY2Textures[liTextureIndex][liIndex].mpPixelData, 0,
                           maaLockedYUY2Textures[liTextureIndex][liIndex].muHeight *
                               maaLockedYUY2Textures[liTextureIndex][liIndex].muStride);

                    maabRenderTexture[liTextureIndex][liIndex]           = false;
                    maabRenderCompressedTexture[liTextureIndex][liIndex] = false;
                    maabRenderYUY2Texture[liTextureIndex][liIndex]       = false;
                }

                lResource = mpTextureAllocator->Allocate(lCompressedTextureDesc, 0);
                mapCompressedTextureBuffer[liTextureIndex] =
                    renderengine::Texture2D::Initialize(lResource, lCompressedTextureParams);
                CGS_ASSERT_AT(mapCompressedTextureBuffer[liTextureIndex],
                              "mapCompressedTextureBuffer[ liTextureIndex ]", CGS_ARTIST_FILE, 232);
                mapCompressedTextureBuffer[liTextureIndex]->Lock(0, 0, 0, maLockedCompressedTextures[liTextureIndex]);
                memset(maLockedCompressedTextures[liTextureIndex].mpPixelData, 0,
                       ((maLockedCompressedTextures[liTextureIndex].muHeight + 3) / 4) *
                           maLockedCompressedTextures[liTextureIndex].muStride);
            }

            miCurrentRenderTexture = KI_INITIAL_RENDER_FROM_TEXTURE;   // 1
            miCurrentCopyToTexture = KI_INITIAL_COPY_TO_TEXTURE;       // 2
            mbRenderTexture        = false;
            // DWARF liShaderProgram (cpp:246): the stack slot GetRenderOutput fills; ARTIST
            // stores 2 to it (0x824519F8 `stw r17,0x50(r1)`) and passes r1+0x50.
            s32 liShaderProgram = 2;
            BrnFlapt::FlaptFile::SetSpecialTexture(GetRenderOutput(0, &liShaderProgram, 0),
                                                   "CustomComponentTexture.tif");
            miClearTexturesFrameCount = KI_CLEAR_TEXTURES_NOT_SET;     // -1
            // fall through into E_PREPARESTAGE_LOAD_DEFAULT_TEXTURE (the PS3 line table stores the
            // stage once, at cpp:256, which is the next case's own store; ARTIST 0x82451A3C)
        }

        case E_PREPARESTAGE_LOAD_DEFAULT_TEXTURE:
            mePrepareStage = E_PREPARESTAGE_LOAD_DEFAULT_TEXTURE;
            // The result is compared with true: ARTIST 0x82451A5C `clrlwi r11,r3,24 ; cmplwi cr6,r11,1`,
            // the PS3 line table `cmpwi cr7,r3,1` at cpp:257.
            if (mpGuiCache != 0 &&
                mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad) == true)
            {
                mePrepareStage = E_PREPARESTAGE_INIT_DEFAULT_TEXTURE;
            }
            return false;

        case E_PREPARESTAGE_INIT_DEFAULT_TEXTURE:
            PrepareDefaultTexture();
            mePrepareStage = E_PREPARESTAGE_DONE;
            return false;

        case E_PREPARESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_DONE;
            return true;

        default:
            CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in NetworkPlayerImageRenderer component ", CGS_ARTIST_FILE, 280);
            return false;

        }

        return false;
    }

    // ---- Release @ 0x82445B28 ----------------------------------------------------
    // Staged teardown: destruct every buffered texture, reset buffer/frame state.
    bool NetworkPlayerImageRenderer::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
            meReleaseStage = E_RELEASESTAGE_START;
            // fall through into E_RELEASESTAGE_TEXTURES

        case E_RELEASESTAGE_TEXTURES:
            meReleaseStage = E_RELEASESTAGE_TEXTURES;

            for (s32 liTextureIndex = 0; liTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY; ++liTextureIndex)
            {
                for (s32 liIndex = 0; liIndex < KI_NUM_TEXTURES_TO_BUFFER; ++liIndex)
                {
                    if (maapTextureBuffer[liTextureIndex][liIndex])
                        renderengine::Texture::Destruct(maapTextureBuffer[liTextureIndex][liIndex]);
                    maapTextureBuffer[liTextureIndex][liIndex] = 0;
                    if (maapYUY2TextureBuffer[liTextureIndex][liIndex])
                        renderengine::Texture::Destruct(maapYUY2TextureBuffer[liTextureIndex][liIndex]);
                    maapYUY2TextureBuffer[liTextureIndex][liIndex] = 0;

                    maabRenderTexture[liTextureIndex][liIndex]           = false;
                    maabRenderCompressedTexture[liTextureIndex][liIndex] = false;
                    maabRenderYUY2Texture[liTextureIndex][liIndex]       = false;
                }

                if (mapCompressedTextureBuffer[liTextureIndex])
                    renderengine::Texture::Destruct(mapCompressedTextureBuffer[liTextureIndex]);
                mapCompressedTextureBuffer[liTextureIndex] = 0;
            }

            miCurrentRenderTexture    = KI_INITIAL_RENDER_FROM_TEXTURE;   // 1
            miCurrentCopyToTexture    = KI_INITIAL_COPY_TO_TEXTURE;       // 2
            mbRenderTexture           = false;
            miClearTexturesFrameCount = KI_CLEAR_TEXTURES_NOT_SET;        // -1
            // fall through into E_RELEASESTAGE_DONE (ARTIST 0x82445C48 is the one shared
            // "stage = DONE; return true" tail both the loop end and stage 2 reach)

        case E_RELEASESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_DONE;
            return true;

        default:
            // ARTIST 0x82445B58: the StrStream constructor and operator<< are called out of
            // line (conditional streamed assert form), the text is the console's own.
            CGS_ASSERT_STREAM_AT(false, " unknown release stage in SatNavRender component ", CGS_ARTIST_FILE, 368);
            return false;
        }
    }

    // ---- Destruct @ 0x82445C58 ---------------------------------------------------
    void NetworkPlayerImageRenderer::Destruct()
    {
        CustomRenderComponentInterface::Destruct();

        miCurrentRenderTexture    = KI_INITIAL_RENDER_FROM_TEXTURE;   // 1
        miCurrentCopyToTexture    = KI_INITIAL_COPY_TO_TEXTURE;       // 2
        mbRenderTexture           = false;
        miClearTexturesFrameCount = KI_CLEAR_TEXTURES_NOT_SET;        // -1
    }

    // ---- Update @ 0x82449C80 -----------------------------------------------------
    // Count the arm-to-clear timer down; clear the surfaces when it underflows.
    void NetworkPlayerImageRenderer::Update()
    {
        if (miClearTexturesFrameCount >= 0)
        {
            --miClearTexturesFrameCount;
            if (miClearTexturesFrameCount < 0)
                ClearTextures();
        }
    }

    // ---- RecvEvent @ 0x82449CA0 --------------------------------------------------
    // Dispatch a GUI module event.
    void NetworkPlayerImageRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
    {
        CGS_ASSERT_STREAM_AT(lpEvent, " null event passed ", CGS_ARTIST_FILE, 434);

        switch (lEventType)
        {
        case 64:   // E_GUI_CACHE: latch the GuiCache pointer (event's leading field).
        {
            // DWARF lpGuiCacheEvent (cpp:480): the payload is a GuiEventCache. The payload
            // pointer is the event record itself (ARTIST reads word 0 directly).
            const GuiEventCache* lpGuiCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
            CGS_ASSERT_AT(NULL != lpGuiCacheEvent, "NULL != lpGuiCacheEvent", CGS_ARTIST_FILE, 483);
            mpGuiCache = lpGuiCacheEvent->mpCachePointer;
            break;
        }

        case 258:  // E_NETWORK_PLAYER_IMAGE: copy a new image, or arm a clear.
        {
            // DWARF lpNetworkPlayerImageEvent (cpp:440), same payload-pointer view.
            const GuiEventNetworkPlayerImage* lpNetworkPlayerImageEvent =
                reinterpret_cast<const GuiEventNetworkPlayerImage*>(lpEvent);

            // Render is on while either a texture is supplied or the index is a real slot.
            mbRenderTexture = (lpNetworkPlayerImageEvent->mpTexture != 0) ||
                              (lpNetworkPlayerImageEvent->miTextureIndex != -1);

            if (mbRenderTexture)
            {
                CGS_ASSERT_AT((lpNetworkPlayerImageEvent->miTextureIndex >= 0) &&
                               (lpNetworkPlayerImageEvent->miTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY),
                           "(lpNetworkPlayerImageEvent->miTextureIndex >= 0) && "
                           "(lpNetworkPlayerImageEvent->miTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY)", CGS_ARTIST_FILE, 446);
                miClearTexturesFrameCount = KI_CLEAR_TEXTURES_NOT_SET;   // -1

                if (lpNetworkPlayerImageEvent->mpTexture)
                {
                    CopyTexture(lpNetworkPlayerImageEvent, miCurrentCopyToTexture);
                    mbUseDefaultTexture = false;
                }
                else
                {
                    // No image for this index: disarm all three render flags for this slot
                    // (the index and the copy-to slot are re-read for each store, ARTIST
                    // 0x82449DF4 / 0x82449E10 / 0x82449E2C).
                    maabRenderTexture[lpNetworkPlayerImageEvent->miTextureIndex][miCurrentCopyToTexture]           = false;
                    maabRenderCompressedTexture[lpNetworkPlayerImageEvent->miTextureIndex][miCurrentCopyToTexture] = false;
                    maabRenderYUY2Texture[lpNetworkPlayerImageEvent->miTextureIndex][miCurrentCopyToTexture]       = false;
                }
            }
            else
            {
                miClearTexturesFrameCount = KI_NUM_TEXTURES_TO_BUFFER;   // 3: arm the clear countdown
            }
            break;
        }

        case 571:  // E_USE_DEFAULT: force the baked default texture.
            mbUseDefaultTexture = true;
            break;

        default:
            break;
        }
    }

    // ---- RenderComponent (DWARF cpp:507) ----------------------------------------
    void NetworkPlayerImageRenderer::RenderComponent(CgsGui::ImRendererSet* /*lpRendererSet*/)
    {
        // The Flapt movie consumes this component through its special texture; the renderer
        // has no direct per-component draw work.
    }

    // ---- GetID @ 0x82445CA8 ------------------------------------------------------
    CgsID NetworkPlayerImageRenderer::GetID() const
    {
        return KID_NETWORK_PLAYER_IMAGE;
    }

    // ---- GetRenderOutput @ 0x82445CC0 -------------------------------------------
    // Choose which texture to display for liTextureIndex; *lpiShaderProgram selects the
    // sampling path (1 => YUY2). Returns the default texture when forced, else the live
    // normal/compressed/YUY2 buffer entry for the current render slot, else NULL.
    renderengine::Texture* NetworkPlayerImageRenderer::GetRenderOutput(
        s32 liTextureIndex, s32* lpiShaderProgram, CgsGui::ImRendererSet* /*lpRendererSet*/)
    {
        // ARTIST 0x82445CE0 branches to the default-texture block placed after the main path
        // (the `bne` at the head), so the default texture is the else arm; the render slot is read
        // from the member each time (DWARF lists no local for it).
        if (!mbUseDefaultTexture)
        {
            CGS_ASSERT_AT((liTextureIndex >= 0) && (liTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY),
                       "(liTextureIndex >= 0) && (liTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY)", CGS_ARTIST_FILE, 547);
            CGS_ASSERT_AT(lpiShaderProgram != 0, "lpiShaderProgram != NULL", CGS_ARTIST_FILE, 548);

            *lpiShaderProgram = 0;

            // ARTIST 0x82445D4C: the `return 0` right after the mbRenderTexture test is the block the
            // last failed test (0x82445DE4) branches back to.
            if (!mbRenderTexture)
            {
                return 0;
            }
            if (maabRenderTexture[liTextureIndex][miCurrentRenderTexture])
            {
                return maapTextureBuffer[liTextureIndex][miCurrentRenderTexture];
            }
            if (maabRenderCompressedTexture[liTextureIndex][miCurrentRenderTexture])
            {
                return mapCompressedTextureBuffer[liTextureIndex];
            }
            if (maabRenderYUY2Texture[liTextureIndex][miCurrentRenderTexture])
            {
                *lpiShaderProgram = 1;
                return maapYUY2TextureBuffer[liTextureIndex][miCurrentRenderTexture];
            }
            return 0;
        }
        else
        {
            CGS_ASSERT_AT(NULL != mpDefaultTexture, "NULL != mpDefaultTexture", CGS_ARTIST_FILE, 582);
            *lpiShaderProgram = 0;
            return mpDefaultTexture;
        }
    }

    // ---- SwapBuffers @ 0x82445E58 ------------------------------------------------
    // Advance render / copy-to slots (mod 3), re-bind the now-current frame as the Flapt
    // special texture and push its shader program to the Flapt renderer.
    void NetworkPlayerImageRenderer::SwapBuffers()
    {
        miCurrentRenderTexture = (miCurrentRenderTexture + 1) % 3;
        miCurrentCopyToTexture = (miCurrentCopyToTexture + 1) % 3;

        // ARTIST 0x82445E58 has no store to liShaderProgram (GetRenderOutput fills it through the
        // pointer) and no local for the returned texture: DWARF lists liShaderProgram only.
        s32 liShaderProgram;
        BrnFlapt::FlaptFile::SetSpecialTexture(GetRenderOutput(0, &liShaderProgram, 0),
                                               "CustomComponentTexture.tif");

        CGS_ASSERT_AT(mpFlaptRenderer, "mpFlaptRenderer", CGS_ARTIST_FILE, 607);
        mpFlaptRenderer->SetSpecialTextureShaderProgram(liShaderProgram);
    }

    // ---- CopyTexture @ 0x82445F30 ------------------------------------------------
    // Unpack lpEvent's NetworkTexture into the liCopyToTexture buffer slot, routing by the
    // source pixel format and arming the matching render flag.
    void NetworkPlayerImageRenderer::CopyTexture(const GuiEventNetworkPlayerImage* lpEvent,
                                                 s32 liDestTexture)
    {
        CGS_ASSERT_AT((lpEvent->miTextureIndex >= 0) &&
                       (lpEvent->miTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY),
                   "(lpEvent->miTextureIndex >= 0) && (lpEvent->miTextureIndex < KI_MAX_NUM_TEXTURES_TO_DISPLAY)", CGS_ARTIST_FILE, 627);
        CGS_ASSERT_AT(lpEvent->mpTexture, "lpEvent->mpTexture", CGS_ARTIST_FILE, 628);

        // DWARF lists lpEvent and liDestTexture only: the event's texture index is re-read at
        // each use (ARTIST 0x82445FA8 / 0x82445FCC / 0x82445FE4 reload it), the format is read
        // through the texture's virtual GetFormat in the comparisons, and the converter's
        // UnpackFromNetworkTexture is the static member DWARF declares (no object, r3 is the
        // texture pointer).
        // Start with all three flags for this slot disarmed.
        maabRenderTexture[lpEvent->miTextureIndex][liDestTexture]           = false;
        maabRenderCompressedTexture[lpEvent->miTextureIndex][liDestTexture] = false;
        maabRenderYUY2Texture[lpEvent->miTextureIndex][liDestTexture]       = false;

        if (lpEvent->mpTexture->GetFormat() == renderengine::PIXELFORMAT_DXT1)
        {
            // Block-compressed: unpack into the single-buffered compressed surface.
            maabRenderCompressedTexture[lpEvent->miTextureIndex][liDestTexture] = true;
            CgsNetwork::NetworkImageConverter::UnpackFromNetworkTexture(lpEvent->mpTexture,
                &maLockedCompressedTextures[lpEvent->miTextureIndex]);
        }
        else if (lpEvent->mpTexture->GetFormat() == renderengine::PIXELFORMAT_G8B8)
        {
            // YUY2 path.
            maabRenderYUY2Texture[lpEvent->miTextureIndex][liDestTexture] = true;
            CgsNetwork::NetworkImageConverter::UnpackFromNetworkTexture(lpEvent->mpTexture,
                &maaLockedYUY2Textures[lpEvent->miTextureIndex][liDestTexture]);
        }
        else
        {
            // Normal (A1R5G5B5) path.
            maabRenderTexture[lpEvent->miTextureIndex][liDestTexture] = true;
            CgsNetwork::NetworkImageConverter::UnpackFromNetworkTexture(lpEvent->mpTexture,
                &maaLockedTextures[lpEvent->miTextureIndex][liDestTexture]);
        }
    }

    // ---- ClearTextures @ 0x824460E0 ----------------------------------------------
    // Zero every locked surface (normal + YUY2 + compressed) of the whole buffer set.
    void NetworkPlayerImageRenderer::ClearTextures()
    {
        for (s32 liDisplay = 0; liDisplay < KI_MAX_NUM_TEXTURES_TO_DISPLAY; ++liDisplay)
        {
            for (s32 liBuffer = 0; liBuffer < KI_NUM_TEXTURES_TO_BUFFER; ++liBuffer)
            {
                if (maaLockedTextures[liDisplay][liBuffer].mpPixelData)
                    memset(maaLockedTextures[liDisplay][liBuffer].mpPixelData, 0,
                           maaLockedTextures[liDisplay][liBuffer].muStride *
                               maaLockedTextures[liDisplay][liBuffer].muHeight);

                void* lpYUY2Data = maaLockedYUY2Textures[liDisplay][liBuffer].mpPixelData;
                if (lpYUY2Data)
                    memset(lpYUY2Data, 0,
                           maaLockedYUY2Textures[liDisplay][liBuffer].muStride *
                               maaLockedYUY2Textures[liDisplay][liBuffer].muHeight);
            }

            // The compressed surface (DXT1): clear (height -> 4-row blocks) * stride.
            if (maLockedCompressedTextures[liDisplay].mpPixelData)
                memset(maLockedCompressedTextures[liDisplay].mpPixelData, 0,
                       ((maLockedCompressedTextures[liDisplay].muHeight + 3) / 4) *
                           maLockedCompressedTextures[liDisplay].muStride);
        }
    }

    // ---- GetNumTextures (DWARF cpp:725) -----------------------------------------
    s32 NetworkPlayerImageRenderer::GetNumTextures() const
    {
        return KI_MAX_NUM_TEXTURES_TO_DISPLAY;
    }

    // ---- SetClearTextures (DWARF cpp:738) ---------------------------------------
    // Arm the clear countdown (cleared after KI_NUM_TEXTURES_TO_BUFFER frames).
    void NetworkPlayerImageRenderer::SetClearTextures()
    {
        miClearTexturesFrameCount = KI_NUM_TEXTURES_TO_BUFFER;
    }

    // ---- PrepareDefaultTexture @ 0x824461A0 -------------------------------------
    // Fetch the baked default texture from the GuiCache into mpDefaultTexture.
    void NetworkPlayerImageRenderer::PrepareDefaultTexture()
    {
        CGS_ASSERT_AT(NULL != mpGuiCache,
            "NULL != mpGuiCache", CGS_ARTIST_FILE, 758 /* ARTIST 0x824461D4 */);
        mpDefaultTexture = const_cast<renderengine::Texture2D*>(
            static_cast<const renderengine::Texture2D*>(
                mpGuiCache->GetLoadedResource(KU_DEFAULT_TEXTURE_RESOURCE_ID)));
        CGS_ASSERT_AT(NULL != mpDefaultTexture,
            "NULL != mpDefaultTexture", CGS_ARTIST_FILE, 763 /* ARTIST 0x82446208 */);

    }
}
