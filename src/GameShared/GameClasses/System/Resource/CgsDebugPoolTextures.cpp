#include "GameShared/GameClasses/System/Resource/CgsDebugPoolTextures.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"

#include <cstdlib>   // qsort (the per-frame entry sort)

#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CgsDev::Assert::Begin/Fire/EndAssert
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                           // CgsCore::SPrintf
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"               // CgsResource::Pool / Entry / Type / SmallResource
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"               // CgsResource::Type::GetCachedId
#include "GameShared/GameClasses/Graphics/CgsModel.h"                             // CgsGraphics::Model::UsesTexture
#include "GameShared/GameClasses/Graphics/Instances/CgsInstance.h"               // serialized InstanceList / Instance / Ptr32
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"      // CgsDev::DebugUI::Metrics
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // Debug2DImmediateRender, RGBA
#include "rw/rwcore_structs.h"                                                    // rw::IResourceAllocator / Resource / ResourceDescriptor
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Semantic parity, not byte-match. Source-of-truth is the
// X360 pseudocode/asm for behaviour + calling convention; the DecFIGS DWARF for declaration shape.
//
// The selected file/line strings in the assert sites are the ones the X360 .rdata carries (the
// original d:\p4\b5_main\... source path); CGSDPT_FIRE_ASSERT preserves them rather than substituting
// __FILE__/__LINE__, matching the project's "keep the original assert coordinates" precedent.
#define CGSDPT_FIRE_ASSERT(condition, msg, file, line)            \
    CGS_ASSERT_AT(condition, msg, file, line)
// D12: the shared if-form CGS_ASSERT_AT (the statement form LegacySrc shows). This macro used
// to expand its own do { if ... } while (0): the XDK treats a call inside the do/while as a
// loop site and inlines differently there.






namespace
{
    const char* const KPC_SOURCE_FILE =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsDebugPoolTextures.cpp";

    // The pool stores its in-use bit at bit 1 of the per-entry status byte (the X360 `& 2` test).
    const u8  KU8_ENTRY_STATUS_INUSE = 2;

    // Resource-type registry ids the texture-pool browser keys off (X360 cmpwi cr6, typeId, {0,0x23,0x2A}).
    const u32 KU_TYPEID_TEXTURE  = 0;     // a texture pool entry (Update only registers these)
    const u32 KU_TYPEID_INSTANCE = 35;    // 0x23: an instance-list entry
    const u32 KU_TYPEID_MODEL    = 42;    // 0x2A: a model entry

    // Render layout constants (X360 .rdata floats).
    const f32 KF_TEXT_LINE_STEP = 12.0f;   // flt_82013FB0  vertical step between stat lines
    const f32 KF_TEXT_SCALE     = 10.0f;   // flt_82004A20  stat-line text scale
    const f32 KF_DISPLAY_INSET  = 100.0f;  // flt_820049E0  texture-display box inset from the window edges

    // The X360 packs an opaque-black text colour (li r8, 0xFF000000 == -16777216) for the stat lines.
    // KU_TEXT_COLOUR retired (no DWARF name): its 7 use(s) spell rw::RGBA(0, 0, 0, 255), the immediate the u32 constant gave

}

namespace CgsResource
{
    // ================================================================================================
    // AllocateDebugMemory  @0x828EED50
    // Carve the texture-entry snapshot array out of the debug resource allocator. The X360 builds a
    // single-entry resource descriptor { m_size = 0x8000 (= KI_MAX_TEXTURE_ENTRIES * 16), m_alignment
    // = 0x10 } on the stack, dispatches the allocator's resource-allocate virtual, takes the
    // main-memory base of the carved resource into mpTextureEntries (this+0x44), and asserts it.
    // ================================================================================================
    // ARTIST828DAC68 (raw body): preserve the untouched entry byte-size
    // and padding, and leave miTotalTextures for the original Update producer.
    void DebugPoolTextures::Reset(const Pool* lpPool, DebugTextureRenderCallback lpCallback,
                                  void* lpCallbackUserData, EDebugSortMode leSortMode,
                                  EDebugTextureRenderMode leRenderMode)
    {
        CgsDev::DebugUI::Window::Prepare(612.0f, 512.0f, lpPool->GetName(), KX_FLAGNORMAL);
        // Statement order from the PS3 line table (CgsDebugPoolTextures.cpp:80..:98); the loop's four stores
        // each reload mpTextureEntries in ARTIST (0x828DACEC..0x828DAD1C), so there is no entry reference.
        mpPool = lpPool;
        miTextureIndex = 0;
        muTextureEntryIndex = 0xFFFFu;
        mpRenderTextureCallback = lpCallback;
        mpCallbackUserData = lpCallbackUserData;
        miNumModelsThatUseCurrentTexture = 0;
        miNumInstancesThatUseCurrentTexture = 0;
        mbDoFullAnalysisNextFrame = true;
        meSortMode = leSortMode;
        meRenderMode = leRenderMode;
        s32 liIndex;
        for (liIndex = 0; liIndex < KI_MAX_TEXTURE_ENTRIES; ++liIndex)
        {
            mpTextureEntries[liIndex].mpTexture = 0;
            mpTextureEntries[liIndex].muEntryIndex = 0xFFFFu;
            mpTextureEntries[liIndex].muInstancesThatUseTexture = 0xFFFFu;
            mpTextureEntries[liIndex].muModelsThatUseTexture = 0xFFFFu;
        }
    }

    void DebugPoolTextures::AllocateDebugMemory(rw::IResourceAllocator* lpDebugAllocator)
    {
        // DWARF call list: rw::IResourceAllocator::AllocateMemoryResource, which builds the (size, alignment)
        // ResourceDescriptor and allocates (ARTIST 0x828EED60..0x828EEDC0 expands it, size 0x8000, alignment 0x10).
        mpTextureEntries = static_cast<TextureEntry*>(
            lpDebugAllocator->AllocateMemoryResource(KI_MAX_TEXTURE_ENTRIES * sizeof(TextureEntry), 16, 0));

        CGSDPT_FIRE_ASSERT(mpTextureEntries != 0, "Could not allocate memory for texture entries\n",
                           KPC_SOURCE_FILE, 515);
    }

    // ================================================================================================
    // CountInstancesThatUseTexture  @0x828E5C68
    // Sweep every in-use instance-list entry of the pool; for each instance's model, count how many
    // use lpTexture. The X360 walks mpResourceEntries[i] (in-use bit set), keeps the instance-list
    // entries (type id 35), then iterates the list's live instances (bounds-checked against its array
    // size) and tests CgsGraphics::Model::UsesTexture per instance model.
    // ================================================================================================
    s32 DebugPoolTextures::CountInstancesThatUseTexture(renderengine::Texture* lpTexture)
    {
        s32 liCount = 0;

        const u32 luMaxResources = mpPool->GetMaxResources();
        for (u32 luEntry = 0; luEntry < luMaxResources; ++luEntry)
        {
            if ((mpPool->GetEntryStatusDirect(luEntry) & KU8_ENTRY_STATUS_INUSE) == 0)
                continue;

            const Entry* lpEntry = mpPool->GetEntryDirect(luEntry);
            if (lpEntry->mpResourceType->GetCachedId() != KU_TYPEID_INSTANCE)
                continue;

            const CgsGraphics::InstanceList* lpList =
                static_cast<const CgsGraphics::InstanceList*>(lpEntry->GetResourceMemory().m_baseResources[0]);
            if (lpList->muNumInstances == 0)
                continue;

            for (u32 luInstance = 0; luInstance < lpList->muNumInstances; ++luInstance)
            {
                CGSDPT_FIRE_ASSERT(luInstance < lpList->muArraySize, "Instance index out of range",
                                   "..\\..\\..\\GameShared\\GameClasses\\Graphics/Instances/CgsInstance.h", 288);

                // Keep the inlined accessor's original assertion coordinates above,
                // resolving both serialized four-byte slots through the shared types.
                const CgsGraphics::Ptr32<CgsGraphics::Instance> lInstances = { lpList->muaInstances };
                const CgsGraphics::Instance& lrInstance = lInstances[luInstance];
                const CgsGraphics::Model* lpModel = lrInstance.mpModel.Get();
                if (lpModel->UsesTexture(lpTexture))
                    ++liCount;
            }
        }

        return liCount;
    }

    // ================================================================================================
    // CountModelsThatUseTexture  @0x828E5D78
    // Sweep every in-use model entry (type id 42) of the pool and count how many use lpTexture.
    // ================================================================================================
    s32 DebugPoolTextures::CountModelsThatUseTexture(renderengine::Texture* lpTexture)
    {
        s32 liCount = 0;

        const u32 luMaxResources = mpPool->GetMaxResources();
        for (u32 luEntry = 0; luEntry < luMaxResources; ++luEntry)
        {
            if ((mpPool->GetEntryStatusDirect(luEntry) & KU8_ENTRY_STATUS_INUSE) == 0)
                continue;

            const Entry* lpEntry = mpPool->GetEntryDirect(luEntry);
            if (lpEntry->mpResourceType->GetCachedId() != KU_TYPEID_MODEL)
                continue;

            const CgsGraphics::Model* lpModel =
                static_cast<const CgsGraphics::Model*>(lpEntry->GetResourceMemory().m_baseResources[0]);
            if (lpModel->UsesTexture(lpTexture))
                ++liCount;
        }

        return liCount;
    }

    // ================================================================================================
    // RegisterTexture  @0x828E5E28
    // Snapshot pool entry luPoolEntryIndex into texture-entry slot liSlot: store the texture pointer,
    // the source pool-entry index, and the graphics-system (video) memory size; when lbDoFullAnalysis
    // is set, also count the models/instances that use it. The X360 asserts the slot is in range.
    // ================================================================================================
    void DebugPoolTextures::RegisterTexture(s32 liSlot, u16 luPoolEntryIndex, bool lbDoFullAnalysis)
    {
        CGSDPT_FIRE_ASSERT(liSlot < KI_MAX_TEXTURE_ENTRIES, "Index out of range\n", KPC_SOURCE_FILE, 545);

        const Entry*           lpEntry = mpPool->GetEntryDirect(luPoolEntryIndex);
        renderengine::Texture* lpTexture =
            static_cast<renderengine::Texture*>(lpEntry->GetResourceMemory().m_baseResources[0]);

        // The X360 takes the graphics-system descriptor's m_size (entry+0x10) as the entry's data size.
        const u32 luDataSize = lpEntry->mResourceDescriptor.m_baseResourceDescriptors[1].m_size;

        TextureEntry& lrEntry = mpTextureEntries[liSlot];
        lrEntry.mpTexture     = lpTexture;
        lrEntry.muEntryIndex  = luPoolEntryIndex;
        lrEntry.muDataSize    = luDataSize;

        if (lbDoFullAnalysis)
        {
            lrEntry.muModelsThatUseTexture    = static_cast<u16>(CountModelsThatUseTexture(lpTexture));
            lrEntry.muInstancesThatUseTexture = static_cast<u16>(CountInstancesThatUseTexture(lpTexture));
        }
    }

    // ================================================================================================
    // Render  @0x828FFB78  (Window::Render override)
    // Draw the base window chrome, then (if a pool is bound and a texture is selected) print the
    // selected texture's stats line-by-line and draw the texture itself in the display box.
    // ================================================================================================
    void DebugPoolTextures::Render(CgsDev::Debug2DImmediateRender* lpRender)
    {
        Window::Render(lpRender);

        if (mpPool == 0 || muTextureEntryIndex == 0xFFFF)
            return;

        const Entry* lpEntry = mpPool->GetEntryDirect(muTextureEntryIndex);
        renderengine::Texture* lpTexture =
            static_cast<renderengine::Texture*>(lpEntry->GetResourceMemory().m_baseResources[0]);

        char lacText[512];
        f32  lfY = GetY();

        CgsCore::SPrintf(lacText, sizeof(lacText), "Texture %d of %d", miTextureIndex, miTotalTextures);
        lpRender->DrawText(lacText, GetX(), lfY, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        lfY += KF_TEXT_LINE_STEP;
        CgsCore::SPrintf(lacText, sizeof(lacText), "Width: %d", lpTexture->GetWidth());
        lpRender->DrawText(lacText, GetX(), lfY, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        lfY += KF_TEXT_LINE_STEP;
        CgsCore::SPrintf(lacText, sizeof(lacText), "Height: %d", lpTexture->GetHeight());
        lpRender->DrawText(lacText, GetX(), lfY, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        lfY += KF_TEXT_LINE_STEP;
        CgsCore::SPrintf(lacText, sizeof(lacText), "Models: %d", miNumModelsThatUseCurrentTexture);
        lpRender->DrawText(lacText, GetX(), lfY, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        lfY += KF_TEXT_LINE_STEP;
        CgsCore::SPrintf(lacText, sizeof(lacText), "Instances: %d", miNumInstancesThatUseCurrentTexture);
        lpRender->DrawText(lacText, GetX(), lfY, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        // "MM" = main-memory size (descriptor[0]); the X360 reads it straight off the selected entry.
        lfY += KF_TEXT_LINE_STEP;
        const u32 luMainMemSize = lpEntry->mResourceDescriptor.m_baseResourceDescriptors[0].m_size;
        CgsCore::SPrintf(lacText, sizeof(lacText), "MM: %u", luMainMemSize);
        lpRender->DrawText(lacText, GetX(), lfY, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        // "VM" = graphics-system (video) memory, formatted MB/KB/B.
        const u32 luVideoMemSize = lpEntry->mResourceDescriptor.m_baseResourceDescriptors[1].m_size;
        const u32 luMB = luVideoMemSize >> 20;
        const u32 luKB = (luVideoMemSize - (luMB << 20)) >> 10;
        const u32 luB  = luVideoMemSize - (((luMB << 10) + luKB) << 10);
        char lacVideoMem[256];
        CgsCore::SPrintf(lacVideoMem, sizeof(lacVideoMem), "%uMB %uKB %uB", luMB, luKB, luB);
        CgsCore::SPrintf(lacText, sizeof(lacText), "VM: %s", lacVideoMem);
        lpRender->DrawText(lacText, GetX(), lfY + KF_TEXT_LINE_STEP, KF_TEXT_SCALE, rw::RGBA(0, 0, 0, 255));

        // Draw the selected texture into the display box: from (mfX + 100, mfY) to (mfWidth - 100, mfHeight).
        const Vector2 lv2Position = Vector2(GetX() + KF_DISPLAY_INSET, GetY());
        const Vector2 lv2Size     = Vector2(GetWidth() - KF_DISPLAY_INSET, GetHeight());
        RenderTextureDisplay(lpRender, lv2Position, lv2Size);
    }

    // ================================================================================================
    // RenderTextureDisplay  @0x828F82E0
    // Dispatch the selected texture to the active render mode. The thumbnail modes pass their grid
    // size (8 / 16 / 32). Out-of-range render modes draw nothing.
    // ================================================================================================
    void DebugPoolTextures::RenderTextureDisplay(CgsDev::Debug2DImmediateRender* lpRender,
                                                 Vector2 lv2Position, Vector2 lv2Size)
    {
        const Entry*           lpEntry   = mpPool->GetEntryDirect(muTextureEntryIndex);
        renderengine::Texture* lpTexture =
            static_cast<renderengine::Texture*>(lpEntry->GetResourceMemory().m_baseResources[0]);

        switch (meRenderMode)
        {
        case E_DEBUGTEXTURERENDERMODE_ACTUALSIZE:
            RenderTextureActualSize(lpTexture, lv2Position, lv2Size);
            break;
        case E_DEBUGTEXTURERENDERMODE_STRETCH:
            RenderTextureStretched(lpTexture, lv2Position, lv2Size, true, true);
            break;
        case E_DEBUGTEXTURERENDERMODE_THUMBNAILS8x8:
            RenderThumbnails(lpRender, lv2Position, lv2Size, 8);
            break;
        case E_DEBUGTEXTURERENDERMODE_THUMBNAILS16x16:
            RenderThumbnails(lpRender, lv2Position, lv2Size, 16);
            break;
        case E_DEBUGTEXTURERENDERMODE_THUMBNAILS32x32:
            RenderThumbnails(lpRender, lv2Position, lv2Size, 32);
            break;
        default:
            break;
        }
    }

    // ================================================================================================
    // RenderTexture  @0x828E5B28
    // Map a screen-space (position, size) box into normalised-by-screen coordinates and hand it to the
    // registered render callback (mpRenderTextureCallback) along with the texture + user data. The
    // X360 reads the screen size from the window Metrics ({mfScreenWidth, mfScreenHeight}) and divides
    // the box by it (the vrefp/Newton reciprocal sequence == a float divide). No-op if no callback.
    // ================================================================================================
    void DebugPoolTextures::RenderTexture(renderengine::Texture* lpTexture, Vector2 lv2Position, Vector2 lv2Size,
                                          bool lbFlag0, bool lbFlag1)
    {
        const CgsDev::DebugUI::Metrics& lrMetrics = GetMetrics();
        const Vector2 lv2ScreenSize = Vector2(lrMetrics.mfScreenWidth, lrMetrics.mfScreenHeight);

        if (mpRenderTextureCallback == 0)
            return;

        // Normalise the box by the virtual screen size (X360 divides position & size by screen size).
        const Vector2 lv2NormPosition =
        Vector2(lv2Position.mV.x / lv2ScreenSize.mV.x, lv2Position.mV.y / lv2ScreenSize.mV.y);
        const Vector2 lv2NormSize =
        Vector2(lv2Size.mV.x / lv2ScreenSize.mV.x, lv2Size.mV.y / lv2ScreenSize.mV.y);

        mpRenderTextureCallback(lpTexture, lv2NormPosition, lv2NormSize,
                                mpCallbackUserData, lbFlag0, lbFlag1);
    }

    // ================================================================================================
    // RenderTextureActualSize  @0x828EEE08
    // Draw the texture at 1:1 pixels, centred in the box. If the texture is wider than the box's width
    // limit or taller than its height limit, fall back to the stretched draw instead.
    // ================================================================================================
    void DebugPoolTextures::RenderTextureActualSize(renderengine::Texture* lpTexture,
                                                    Vector2 lv2Position, Vector2 lv2Size)
    {
        const u32 luWidth  = lpTexture->GetWidth();
        const u32 luHeight = lpTexture->GetHeight();

        // lv2Size carries the box limits: x = max width (a27), y = max height (a28).
        if (luWidth > static_cast<u32>(lv2Size.mV.x) || luHeight > static_cast<u32>(lv2Size.mV.y))
        {
            RenderTextureStretched(lpTexture, lv2Position, lv2Size, true, true);
        }

        // Centre the actual-size quad inside the box: position + (size - texelSize) * 0.5.
        const Vector2 lv2TexelSize =
        Vector2(static_cast<f32>(lpTexture->GetWidth()), static_cast<f32>(lpTexture->GetHeight()));
        const Vector2 lv2Centre =
        Vector2(lv2Position.mV.x + (lv2Size.mV.x - lv2TexelSize.mV.x) * 0.5f, lv2Position.mV.y + (lv2Size.mV.y - lv2TexelSize.mV.y) * 0.5f);
        RenderTexture(lpTexture, lv2Centre, lv2TexelSize, true, true);
    }

    // ================================================================================================
    // RenderTextureStretched  @0x828E5F10
    // Draw the texture scaled to fit the box while preserving aspect ratio, centred. The X360 compares
    // the texture's width vs height (vcmpgtfp) and scales by the dominant axis so the longer side fills
    // the box, then centres the result.
    // ================================================================================================
    void DebugPoolTextures::RenderTextureStretched(renderengine::Texture* lpTexture,
                                                   Vector2 lv2Position, Vector2 lv2Size,
                                                   bool lbFlag0, bool lbFlag1)
    {
        const f32 lfTexWidth  = static_cast<f32>(lpTexture->GetWidth());
        const f32 lfTexHeight = static_cast<f32>(lpTexture->GetHeight());

        // Centre of the box (position + size*0.5).
        const Vector2 lv2Centre =
        Vector2(lv2Position.mV.x + lv2Size.mV.x * 0.5f, lv2Position.mV.y + lv2Size.mV.y * 0.5f);

        // Fit the longer texture axis to the box: scale the box extent by (shorter/longer) on the
        // minor axis. The X360 branch tests texWidth > texHeight and divides the box's longer side by
        // the texture aspect (vrefp reciprocal == divide).
        Vector2 lv2Fitted;
        if (lfTexWidth > lfTexHeight)
        {
            lv2Fitted.mV.x = lv2Size.mV.x;
            lv2Fitted.mV.y = lv2Size.mV.x * (lfTexHeight / lfTexWidth);
        }
        else
        {
            lv2Fitted.mV.x = lv2Size.mV.y * (lfTexWidth / lfTexHeight);
            lv2Fitted.mV.y = lv2Size.mV.y;
        }
        lv2Fitted.mV.z = 0.0f;
        lv2Fitted.mV.w = 0.0f;

        // Position the fitted quad centred (centre - fitted*0.5).
        const Vector2 lv2FittedPos =
        Vector2(lv2Centre.mV.x - lv2Fitted.mV.x * 0.5f, lv2Centre.mV.y - lv2Fitted.mV.y * 0.5f);
        RenderTexture(lpTexture, lv2FittedPos, lv2Fitted, lbFlag0, lbFlag1);
    }

    // ================================================================================================
    // RenderThumbnails  @0x828E60A8
    // Draw the textures as a liGridSize x liGridSize grid of thumbnails, paged so the selected texture's
    // page is shown. The X360 computes per-cell size from the box and the grid count, walks the visible
    // page's cells, draws each cell's texture stretched, and draws a highlight box (sub_8281C3E0) around
    // the selected cell.
    // ================================================================================================
    void DebugPoolTextures::RenderThumbnails(CgsDev::Debug2DImmediateRender* lpRender,
                                             Vector2 lv2Position, Vector2 lv2Size, s32 liGridSize)
    {
        // Page maths (X360 divwu/twllei guards). cellsPerPage = grid^2; the selected texture's page is
        // shown, and the selected cell within the page gets a highlight box.
        const s32 liCellsPerPage = liGridSize * liGridSize;
        const s32 liSelected     = miTextureIndex;
        const s32 liPage         = liSelected / liCellsPerPage;
        const s32 liCellInPage   = liSelected % liCellsPerPage;
        const s32 liPageStart    = liPage * liCellsPerPage;

        // The outer frame deducts 8 from its extent (82004C88) and adds 4 to its
        // origin (82004EF4). The separate inter-cell gap at 82004270 is 3.
        const Vector2 lv2FrameSize =
        Vector2(lv2Size.mV.x - 8.0f, lv2Size.mV.y - 8.0f);
        const Vector2 lv2FramePosition =
        Vector2(lv2Position.mV.x + 4.0f, lv2Position.mV.y + 4.0f);

        // ARTIST 828E61E4 subtracts the three-unit gap. Keep the separate half-
        // stride/half-cell products and subtraction at 828E6230..6264, rather
        // than replacing the rounded inset calculation with a fixed constant.
        const f32 lfInvGrid = 1.0f / static_cast<f32>(liGridSize);
        const Vector2 lv2CellStride =
        Vector2(lv2FrameSize.mV.x * lfInvGrid, lv2FrameSize.mV.y * lfInvGrid);
        const Vector2 lv2CellSize =
        Vector2(lv2CellStride.mV.x - 3.0f, lv2CellStride.mV.y - 3.0f);
        // ARTIST828E6230..828E6264 keeps both products before subtracting the inset.
        const f32 lfHalfStrideScale = 0.5f;
        volatile f32 lfHalfStrideX = lv2CellStride.mV.x * lfHalfStrideScale;
        volatile f32 lfHalfStrideY = lv2CellStride.mV.y * lfHalfStrideScale;
        volatile f32 lfHalfCellX = lv2CellSize.mV.x * 0.5f;
        volatile f32 lfHalfCellY = lv2CellSize.mV.y * 0.5f;
        const Vector2 lv2CellInset =
        Vector2(lfHalfStrideX - lfHalfCellX, lfHalfStrideY - lfHalfCellY);

        // Background frame for the whole grid (the X360's first RenderTexture call before the loop):
        // position = Position+{4,4}, size = Size-{8,8}, flags (true,false).
        RenderTexture(0, lv2FramePosition, lv2FrameSize, true, false);

        if (liGridSize > 0)
        {
            // v21 in the X360: the page-relative cell counter (0..cellsPerPage). Global entry index is
            // pageStart + cellCounter; the row/column counters bound the grid sweep. The grid stops as
            // soon as the entries run out (the X360 forces the row counter past the grid size).
            //
            // The per-cell top-left (X360 v46) starts at the framed origin and advances one cell stride
            // per column (X360 `v46.x += v52.x`, vaddfp/vrlimi128) and one stride per row (X360
            // `v46.y += v52.y`, x reset to the row-start origin, vrlimi128).
            Vector2 lv2CellOrigin = lv2FramePosition;
            s32  liCellCounter = 0;
            bool lbExhausted   = false;
            for (s32 liRow = 0; liRow < liGridSize && !lbExhausted; ++liRow)
            {
                s32 liGlobalIndex = liPageStart + liCellCounter;
                s32 liColumn      = 0;
                while (liColumn < liGridSize)
                {
                    if (liGlobalIndex >= miTotalTextures)
                    {
                        lbExhausted = true;
                        break;
                    }

                    if (liCellInPage == liCellCounter)
                    {
                        // The selected cell gets a highlight box (X360 sub_8281C3E0, colour
                        // 0xFF0000FF) spanning the full cell stride from its top-left corner.
                        lpRender->DrawBox(lv2CellOrigin.mV.x, lv2CellOrigin.mV.y,
                                          lv2CellOrigin.mV.x + lv2CellStride.mV.x,
                                          lv2CellOrigin.mV.y + lv2CellStride.mV.y, rw::RGBA(255, 0, 0, 255));
                    }

                    // Draw this cell's texture, centred in its stride region (origin + inset, size =
                    // cellSize); X360 `vaddfp128 v1,v0,v126` for the position, `vmr128 v2,v127` size.
                    const Vector2 lv2CellPosition =
                    Vector2(lv2CellOrigin.mV.x + lv2CellInset.mV.x, lv2CellOrigin.mV.y + lv2CellInset.mV.y);
                    RenderTextureStretched(mpTextureEntries[liGlobalIndex].mpTexture,
                                           lv2CellPosition, lv2CellSize, false, false);

                    lv2CellOrigin.mV.x += lv2CellStride.mV.x;   // advance one cell stride per column
                    ++liColumn;
                    ++liCellCounter;
                    ++liGlobalIndex;
                }
                // Next row: reset x to the row-start origin, advance y by one stride.
                lv2CellOrigin.mV.x  = lv2FramePosition.mV.x;
                lv2CellOrigin.mV.y += lv2CellStride.mV.y;
            }
        }

        // Closing RenderTexture call (the X360's final call after the grid): position = Position+{4,4},
        // size = Size-{8,8}, flags (false,true).
        RenderTexture(0, lv2FramePosition, lv2FrameSize, false, true);
    }

    // ================================================================================================
    // qsort comparators  @0x828DAD30 .. 0x828DAEC0
    // Each is a descending compare on its key (larger key sorts first): return -1 if a < b, else
    // (a > b). The X360 emits the same idiom: blt -> -1, else subfc/subfe/clrlwi (== a > b ? 1 : 0).
    // ================================================================================================

    s32 DebugPoolTextures::SortByAreaCallback(const void* lpA, const void* lpB)
    {
        const TextureEntry* lpEntryA = static_cast<const TextureEntry*>(lpA);
        const TextureEntry* lpEntryB = static_cast<const TextureEntry*>(lpB);
        const u32 luAreaA = lpEntryA->mpTexture->GetWidth()
                          * lpEntryA->mpTexture->GetHeight();
        const u32 luAreaB = lpEntryB->mpTexture->GetWidth()
                          * lpEntryB->mpTexture->GetHeight();
        if (luAreaA < luAreaB)
            return -1;
        return (luAreaA > luAreaB) ? 1 : 0;
    }

    s32 DebugPoolTextures::SortByWidthCallback(const void* lpA, const void* lpB)
    {
        const TextureEntry* lpEntryA = static_cast<const TextureEntry*>(lpA);
        const TextureEntry* lpEntryB = static_cast<const TextureEntry*>(lpB);
        if (lpEntryA->mpTexture->GetWidth() < lpEntryB->mpTexture->GetWidth())
            return -1;
        return lpEntryA->mpTexture->GetWidth() > lpEntryB->mpTexture->GetWidth();
    }

    s32 DebugPoolTextures::SortByHeightCallback(const void* lpA, const void* lpB)
    {
        const TextureEntry* lpEntryA = static_cast<const TextureEntry*>(lpA);
        const TextureEntry* lpEntryB = static_cast<const TextureEntry*>(lpB);
        if (lpEntryA->mpTexture->GetHeight() < lpEntryB->mpTexture->GetHeight())
            return -1;
        return lpEntryA->mpTexture->GetHeight() > lpEntryB->mpTexture->GetHeight();
    }

    s32 DebugPoolTextures::SortByDataSizeCallback(const void* lpA, const void* lpB)
    {
        const u32 luSizeA = static_cast<const TextureEntry*>(lpA)->muDataSize;
        const u32 luSizeB = static_cast<const TextureEntry*>(lpB)->muDataSize;
        if (luSizeA < luSizeB)
            return -1;
        return (luSizeA > luSizeB) ? 1 : 0;
    }

    s32 DebugPoolTextures::SortByModelUsageCallback(const void* lpA, const void* lpB)
    {
        const u16 luUsageB = static_cast<const TextureEntry*>(lpB)->muModelsThatUseTexture;
        const u16 luUsageA = static_cast<const TextureEntry*>(lpA)->muModelsThatUseTexture;
        if (luUsageA < luUsageB)
            return -1;
        return (luUsageA > luUsageB) ? 1 : 0;
    }

    s32 DebugPoolTextures::SortByInstanceUsageCallback(const void* lpA, const void* lpB)
    {
        const u16 luUsageB = static_cast<const TextureEntry*>(lpB)->muInstancesThatUseTexture;
        const u16 luUsageA = static_cast<const TextureEntry*>(lpA)->muInstancesThatUseTexture;
        if (luUsageA < luUsageB)
            return -1;
        return (luUsageA > luUsageB) ? 1 : 0;
    }

    // ================================================================================================
    // Update  @0x828EEB58  (Window::Update override)
    // Re-snapshot the pool's texture entries into mpTextureEntries, (re)sort by the active mode, then
    // clamp the selection and cache the selected texture's model/instance usage for Render to print.
    // ================================================================================================
    void DebugPoolTextures::Update(f32 lfTimeStep, CgsDev::DebugUI::InputEvent leEvent)
    {
        // The X360 first calls the base window update (the inliner folded it to the empty 0x8284CB38
        // body shared with BaseCollisionGenerator::Destruct -- reproduced as the base Update call).
        Window::Update(lfTimeStep, leEvent);

        // DWARF CgsDebugPoolTextures.cpp:219 luIndex (uint16_t) and :220 liTextureIndex (int32_t), both at
        // function scope. The pool test encloses the whole body (ARTIST 0x828EEB74 branches to the epilogue).
        if (mpPool != 0)
        {
            u16 luIndex;
            s32 liTextureIndex = -1;

            // Re-snapshot: register every in-use texture entry (type id 0) into a fresh, packed slot list.
            // ARTIST reloads the pool's resource count for each test of the u16 index (0x828EEBF4).
            for (luIndex = 0; luIndex < mpPool->GetMaxResources(); ++luIndex)
            {
                if ((mpPool->GetEntryStatusDirect(luIndex) & KU8_ENTRY_STATUS_INUSE) != 0)
                {
                    if (IsPartOfFilter(luIndex))
                    {
                        ++liTextureIndex;
                        RegisterTexture(liTextureIndex, luIndex, mbDoFullAnalysisNextFrame);
                    }
                }
            }

            // If the live texture count changed since last frame, request a full (usage-counting) analysis.
            if (miTotalTextures != liTextureIndex)
            {
                mbDoFullAnalysisNextFrame = true;
            }
            else
            {
                mbDoFullAnalysisNextFrame = false;
            }
            miTotalTextures = liTextureIndex;

            // (Re)sort the populated slots by the active mode (NONE leaves them in pool order).
            // PS3 lines :270..:300 call qsort in each case; ARTIST merges the six calls (0x828EEC68..0x828EECB8).
            if (liTextureIndex > 0)
            {
                switch (meSortMode)
                {
                case E_DEBUGSORTMODE_AREA:
                    qsort(mpTextureEntries, static_cast<size_t>(liTextureIndex), sizeof(TextureEntry), &SortByAreaCallback);
                    break;
                case E_DEBUGSORTMODE_WIDTH:
                    qsort(mpTextureEntries, static_cast<size_t>(liTextureIndex), sizeof(TextureEntry), &SortByWidthCallback);
                    break;
                case E_DEBUGSORTMODE_HEIGHT:
                    qsort(mpTextureEntries, static_cast<size_t>(liTextureIndex), sizeof(TextureEntry), &SortByHeightCallback);
                    break;
                case E_DEBUGSORTMODE_DATASIZE:
                    qsort(mpTextureEntries, static_cast<size_t>(liTextureIndex), sizeof(TextureEntry), &SortByDataSizeCallback);
                    break;
                case E_DEBUGSORTMODE_MODELUSAGE:
                    qsort(mpTextureEntries, static_cast<size_t>(liTextureIndex), sizeof(TextureEntry), &SortByModelUsageCallback);
                    break;
                case E_DEBUGSORTMODE_INSTANCEUSAGE:
                    qsort(mpTextureEntries, static_cast<size_t>(liTextureIndex), sizeof(TextureEntry), &SortByInstanceUsageCallback);
                    break;
                default:
                    break;
                }
            }

            // Clamp the selected index and refresh the selected pool-entry index from it (ARTIST lays the
            // in-range arm first, then the reset-to-first arm, then the empty arm).
            if (miTextureIndex >= 0 && miTextureIndex < miTotalTextures)
            {
                muTextureEntryIndex = mpTextureEntries[miTextureIndex].muEntryIndex;
            }
            else if (miTotalTextures > 0)
            {
                muTextureEntryIndex = mpTextureEntries[0].muEntryIndex;
                miTextureIndex      = 0;
            }
            else
            {
                muTextureEntryIndex = 0xFFFF;
                miTextureIndex      = -1;
            }

            // Cache the selected entry's model/instance usage for Render.
            if (miTextureIndex >= 0)
            {
                const TextureEntry& lrSelected = mpTextureEntries[miTextureIndex];
                miNumModelsThatUseCurrentTexture    = lrSelected.muModelsThatUseTexture;
                miNumInstancesThatUseCurrentTexture = lrSelected.muInstancesThatUseTexture;
            }
        }
    }

    // DWARF CgsDebugPoolTextures.h (private IsPartOfFilter(uint16_t luResourceIndex)); PS3 0xCBA684: the entry's
    // resource type has cached id 0 (a texture).
    bool DebugPoolTextures::IsPartOfFilter(u16 luResourceIndex)
    {
        if (mpPool->GetEntryDirect(luResourceIndex)->mpResourceType->GetCachedId() == KU_TYPEID_TEXTURE)
        {
            return true;
        }
        return false;
    }

    // ================================================================================================
    // GetSelectedTextureId  (DWARF :969) -- header surface; bodied by its own TU. Provided here as a
    // behaviour-faithful stub so the type is usable: the selected entry's id is the pool entry's ID.
    // ================================================================================================
}

// FOLDED FROM CgsDebugPoolTextures_wBT_01.cpp
#include "GameShared/GameClasses/System/Resource/CgsDebugPoolTextures.h"

// CgsResource debug texture-browser option names. Both tables are read from the image's data
// section (seven and five string pointers, in EDebugSortMode / EDebugTextureRenderMode order); the
// resource debug component copies them into its sort-mode and render-mode option lists.
namespace CgsResource
{
    const char* KAPC_DEBUGSORTMODENAMES[E_DEBUGSORTMODE_COUNT] =
    {
        "Nothing",
        "Area",
        "Width",
        "Height",
        "Data",
        "Model Usage",
        "Instance Usage",
    };

    const char* KAPC_DEBUGTEXTURERENDERMODE[E_DEBUGTEXTURERENDERMODE_COUNT] =
    {
        "Actual Size",
        "Stretched",
        "Thumbnails 8x8",
        "Thumbnails 16x16",
        "Thumbnails 32x32",
    };
}
