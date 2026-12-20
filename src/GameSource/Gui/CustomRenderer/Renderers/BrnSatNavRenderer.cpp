// BrnSatNavRenderer.cpp -- BrnGui::SatNavRenderer, the GUI custom-render component that
// draws the sat-nav / mini-map event icons and the player route highlight.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Jan-2008). All 13 ledger functions of this
// TU are here. See BrnSatNavRenderer.h for the layout policy.
//
// SOURCE-OF-TRUTH: X360 ARTIST pseudocode + asm is authoritative for behaviour; the DWARF
// (references/DecFIGS/.../BrnSatNavRenderer.h) gives the declaration shapes/names. No
// LegacySrc source exists for this TU.
//
// SEMANTIC-LEVEL SIMD: GetIconInformation and RenderIconsForSatNav are hand-vectorised on
// X360 (VMX128 lvx128/stvx128/vmaddfp/vrefp/vperm/vmsum3fp128). Those intrinsics have no
// portable PC equivalent, so the vector copies/transforms are reconstructed at the
// SEMANTIC level (faithful named-member math producing the same result), consistent with
// the policy in BrnMapUtils.h and rw/math/vpu/types.h. The control flow, side effects,
// asserts, early-outs and store targets are reproduced faithfully.
//
// ASSERTS: the X360 builds dynamic assert text through CgsDev::Assert::gpcMessageBuffer +
// StrStream; per the project convention these are lowered to the static-message
// Begin/Fire/End sequence with the recovered literal expression + the original file/line.

#include "GameSource/Gui/CustomRenderer/Renderers/BrnSatNavRenderer.h"

#include "GameSource/Gui/BrnGuiCache.h"                 // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"         // BrnGui::GuiEventJunctionInfo (the case-311 typed read)
#include "GameSource/Gui/BrnGuiWorldDataController.h"   // BrnGui::WorldDataController
#include "GameSource/GameState/Progression/BrnProfile.h"// BrnProgression::ProfileEvent
#include "SharedClasses/Progression/BrnRaceEventData.h" // BrnProgression::RaceEventData
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"       // BrnGui::MapTransform

#include "GameShared/GameClasses/Core/CgsAssert.h"      // BeginAssert/FireAssert/EndAssert
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h" // Im2dRenderBuffer (SetState/Render)
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // ImRenderBuffer<V> (the Apt 2D command buffer)
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // CgsGui::AptIm2dRenderBuffer (set slot 0)
#include "GameSource/Gui/BrnCustomRendererManager.h"    // BrnGui::SetMaskRect (the mask push helper)
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h" // vertex

#include <float.h>
#include <cstring> // memcpy
#include <cstdlib> // getenv ([DIAG] opt-in gate only)

namespace BrnGui
{
namespace
{
// ---------------------------------------------------------------------------
// File-local data tables (X360 .rdata / cinit). ⭐ H3b (2026-08-25): every value
// below is now READ OFF THE IMAGE (scratch h3b_dump6/7.txt) -- the old "data
// segment not dumped" placeholder FLAG is retired.
// ---------------------------------------------------------------------------

// Per-texture-resolution atlas dimensions (index 0 = SD, 1 = HD). DWARF h:213-216.

// Mini-icon atlas V offset added to the second texture row. flt_82054E64. The asm adds the
// literal 0.875 to each generated mini-icon V; DWARF names it KF_MINI_ICON_TEXTURE_OFFSET (h:236).

// RenderIconsForSatNav clamp band. flt_82054E68 == 0.025; its complement 0.975 (flt_82057F5C) is
// the upper edge. The visible-range gate compares against 0.0 (flt_82001CC0) / 1.0 (flt_82001C98).

// Per-(icon-type) icon half-extents, indexed by IconRendererSatNavIconInfo::meSatNavIconType
// (E_SATNAVICON_NUM == 2 entries each). RenderIconsForSatNav multiplies each by (1 / mfZoomLevel)
// once per frame (@0x8245FA9C-FAE4) to get the zoom-scaled half-width/half-height it passes to
// RenderSatNavIcon. The display-type-0 (profile) path uses the mini pair
// (KAF_MINI_ICON_HALFWIDTH_WORLDSIZE 0x82FB36F0, KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE 0x82FB3728);
// the online paths use the icon pair (KAF_ICON_HALFWIDTH_WORLDSIZE 0x82FB3720,
// KAF_ICON_HALFHEIGHT_WORLDSIZE 0x82FB3708): ARTIST 0x8245FCE8..0x8245FD04 and 0x824600F0..0x8246010C.


// maResourcesToLoad / muNumResourcesToLoad (DWARF h:147/154). The InitResources loop walks a
// 2-entry resource-tuple table (id + flags pairs, 8-byte stride) up to muNumResourcesToLoad.
// ⭐ H3b: tuple values read off the image @0x82F25708 = {204, 11}, {205, 11} -- the two
// sat-nav icon-atlas textures (ids 204/205, resource type 11); placeholder FLAG retired.

#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnSatNavRenderer.cpp"

// ONE site is left on this PC-era lowering: the clamp check of RenderIconsForSatNav (:1215). ARTIST
// 0x8245FF20..0x824600C8 builds it as a STREAMED assert (the StrStream over gpcMessageBuffer; the text
// "Failed to clamp icon to sat nav properly. lfEventStartX = ", lfEventStartX, " lfEventStartY = ",
// lfEventStartY, " lv2PositionNormalised", a Vector2 formatted through 0x82F31960, then "\n"). Our
// StrStream has no Vector2 insertion and the function is not yet on DWARF's locals (it carries
// lv2PositionPosNormalised and more), so the site stays here until RenderIconsForSatNav is rebuilt.
void FireSatNavAssert(const char* lpcExpression, s32 liLine)
{
    CgsDev::Assert::BeginAssert();
    CgsDev::Assert::FireAssert(lpcExpression, CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, liLine));
    CgsDev::Assert::EndAssert();
}

// PC fold of the X360's lazy texture-state creation in RenderComponent (@0x82466288 /
// @0x8246645C): descriptor {2,2,0,1,1,2,0,0,13,0,1, lod 0.0, flags 0,0,0,1,1} + the
// payload texture, through renderengine::TextureState::Initialize (font precedent).
renderengine::TextureState* CreatePayloadTextureState(rw::IResourceAllocator* lpAllocator,
    rw::Resource* lpResource, void* lpTexture)
{
    renderengine::TextureState::Parameters lParams;
    lParams.muAddressU = 2;
    lParams.muAddressV = 2;
    lParams.muMagFilter = 1;
    lParams.muMinFilter = 1;
    lParams.mpTexture = static_cast<renderengine::Texture*>(lpTexture);
    rw::ResourceDescriptor lDescriptor = renderengine::TextureState::GetResourceDescriptor(lParams);
    *lpResource = lpAllocator->DoAllocate(lDescriptor, 0);
    return renderengine::TextureState::Initialize(*lpResource, lParams);
}

} // anonymous namespace

// DWARF BrnSatNavRenderer.cpp:125, `const ESatNavEventTypeMiniIconIndex[7] K_ICON_MINI_ICON_MAP`
// (the PS3 line table reads it at :1313): event-type byte -> mini-icon row. ARTIST holds the seven
// words at 0x82054E48..0x82054E60 = {3, 1, 5, 4, 2, 4, 0}, the same pool as KAF_MINI_ICON_WIDTH
// (0x82054E38), KF_MINI_ICON_TEXTURE_OFFSET (0x82054E64) and the other tables of this file.
const SatNavRenderer::ESatNavEventTypeMiniIconIndex SatNavRenderer::K_ICON_MINI_ICON_MAP[7] = {
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_RACE,
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_ROADRAGE,
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_STUNT,
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_MARKEDMAN,
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_BURNINGROUTE,
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_MARKEDMAN,
    E_SATNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE,
};

// DWARF BrnSatNavRenderer.cpp:147 / :154. The 0x82F25708 tuples and the 0x82F25718 count are
// mutable image data (Prepare reads the count from the global, ARTIST 0x8245F89C).
CgsGui::sResourceTuple SatNavRenderer::maResourcesToLoad[2] = {
    { 204u, static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 205u, static_cast<CgsGui::ResourceRequestTypes>(11) },
};
u32 SatNavRenderer::muNumResourcesToLoad = 2u;
const f32 SatNavRenderer::KAF_TEXTURE_WIDTH[2] = { 256.0f, 256.0f };   // flt_82054E10
const f32 SatNavRenderer::KAF_TEXTURE_HEIGHT[2] = { 256.0f, 256.0f };   // flt_82054E18
const f32 SatNavRenderer::KAF_ICON_WIDTH[2] = {  64.0f,  64.0f };   // flt_82054E20
const f32 SatNavRenderer::KAF_ICON_HEIGHT[2] = {  64.0f,  64.0f };   // flt_82054E28
const f32 SatNavRenderer::KAF_MINI_ICON_WIDTH[2] = { 32.0f, 32.0f };   // flt_82054E38 (DWARF h:229)
const f32 SatNavRenderer::KAF_MINI_ICON_HEIGHT[2] = { 32.0f, 32.0f };   // flt_82054E40 (DWARF h:230)
const f32 SatNavRenderer::KF_MINI_ICON_TEXTURE_OFFSET = 0.875f;
// DWARF cpp:55..:119: the four icon and four mini half-extent pairs. The SCREENSPACE pairs are non-const globals with
// constant initialisers (ARTIST .data 0x82F25C2C / 0x82F25C1C / 0x82F25C24 / 0x82F25BDC: 32 / 1280, 32 / 720, 16 / 1280 and
// 16 / 720 as screen fractions) and so carry no start-up code; each WORLDSIZE pair is its SCREENSPACE pair scaled by the
// world extent 3000 (0x82058954) or 2500 (0x820550BC) in a CRT initialiser: 0x82C51218 (icon width, writes 0x82FB3720),
// 0x82C51250 (icon height, 0x82FB3708), 0x82C51288 (mini width, 0x82FB36F0) and 0x82C512C0 (mini height, 0x82FB3728).
f32 SatNavRenderer::KAF_ICON_HALFWIDTH_SCREENSPACE[2] = { 0.025f, 0.025f };   // 0x82F25C2C
f32 SatNavRenderer::KAF_ICON_HALFHEIGHT_SCREENSPACE[2] = { 0.044444446f, 0.044444446f };   // 0x82F25C1C
f32 SatNavRenderer::KAF_ICON_HALFWIDTH_WORLDSIZE[2] = { KAF_ICON_HALFWIDTH_SCREENSPACE[0] * 3000.0f, KAF_ICON_HALFWIDTH_SCREENSPACE[1] * 3000.0f };   // 0x82058954
f32 SatNavRenderer::KAF_ICON_HALFHEIGHT_WORLDSIZE[2] = { KAF_ICON_HALFHEIGHT_SCREENSPACE[0] * 2500.0f, KAF_ICON_HALFHEIGHT_SCREENSPACE[1] * 2500.0f };   // 0x820550BC
f32 SatNavRenderer::KAF_MINI_ICON_HALFWIDTH_SCREENSPACE[2] = { 0.0125f, 0.0125f };   // 0x82F25C24
f32 SatNavRenderer::KAF_MINI_ICON_HALFHEIGHT_SCREENSPACE[2] = { 0.022222223f, 0.022222223f };   // 0x82F25BDC
f32 SatNavRenderer::KAF_MINI_ICON_HALFWIDTH_WORLDSIZE[2] = { KAF_MINI_ICON_HALFWIDTH_SCREENSPACE[0] * 3000.0f, KAF_MINI_ICON_HALFWIDTH_SCREENSPACE[1] * 3000.0f };   // 0x82058954
f32 SatNavRenderer::KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE[2] = { KAF_MINI_ICON_HALFHEIGHT_SCREENSPACE[0] * 2500.0f, KAF_MINI_ICON_HALFHEIGHT_SCREENSPACE[1] * 2500.0f };   // 0x820550BC


// ===========================================================================
// SatNavRenderer
// ===========================================================================

// 0x827DD468 -- the embedded-subobject constructor the manager aggregate ctor runs
// (CustomRendererManager::CustomRendererManager). The X360 ctor sets the vptr (implicit in
// C++) and zero-initialises the pointer / resource-descriptor member range (+0x98..+0x120
// plus the 2-entry maIconResources/state slots at +0x128, stride 0x14), then `blr` -- it does
// NOT call Construct(); the manager runs the virtual Construct() as a separate pass afterwards.
// SatNavRenderer::SatNavRenderer is implicit: DWARF BrnSatNavRenderer.h:50 lists no declaration line.
    // ARTIST827DD468: the eight Resource members perform the zero stores.

// 0x8245F6C8
void SatNavRenderer::Construct()
{
    CustomRenderComponentInterface::Construct();

    // The statement order is the PS3 line table's (BrnSatNavRenderer.cpp:175..:204); every store
    // is read off ARTIST 0x8245F6C8..0x8245F7E0.
    mePrepareStage = E_PREPARESTAGE_START;       // +0x50
    meReleaseStage = E_RELEASESTAGE_START;       // +0x54
    mpHeapAllocator            = 0;              // +0x94
    mpMapTextureState          = 0;              // +0xAC
    mpMaskTextureState         = 0;              // +0xDC
    mpMaskBlendState           = 0;              // +0xF4
    mpRouteSegmentTextureState = 0;              // +0x10C
    mpRouteSegmentBlendState   = 0;              // +0x124

    // ARTIST 0x8245F710..0x8245F724: six `std r11` zero doublewords over +0x128..+0x157, which is
    // maIconResources[2] (two five-word Resources, 40 B) and mapIconTextureStates[2] (8 B). The PS3
    // line table gives them as two statements (:187 / :188: twelve zero words over the PS3's six-word
    // Resources, then two over the pointers), so each array is cleared by its own memset.
    memset(maIconResources, 0, sizeof(maIconResources));
    memset(mapIconTextureStates, 0, sizeof(mapIconTextureStates));

    meGameModeFilter    = 6;                     // +0x15C (PS3 :189)
    mbRenderEventStarts = false;                 // +0x5A0 (PS3 :190)
    meIconDisplayType   = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0x158 = 5 (PS3 :191)

    // ARTIST 0x8245F740..0x8245F78C: five `std r11` zero doublewords at the start of each of the four
    // full-icon UV tables (+0x160 / +0x210 / +0x2C0 / +0x370), 40 B each. The PS3 line table (:193..:196)
    // clears 48 B of each table, and 48 B / 40 B are sizeof(maIconResources) on the PS3 / X360 (a Resource
    // is six / five words), so the one size expression that fits both builds is that array's size.
    memset(mav2IconUvTopLeft, 0, sizeof(maIconResources));
    memset(mav2IconUvBottomLeft, 0, sizeof(maIconResources));
    memset(mav2IconUvTopRight, 0, sizeof(maIconResources));
    memset(mav2IconUvBottomRight, 0, sizeof(maIconResources));

    // DWARF BrnSatNav.h:74 (the PS3 line table inlines it at BrnSatNav.h:288..:292): the render
    // payload's three textures and two flags, then the X360 zoom word (ARTIST 0x8245F790..0x8245F7A4).
    mRenderSatNavEvent.Construct();

    mbDrawRoute           = false;               // +0x1878 (PS3 :201)
    mbRefreshSatNavIcons  = true;                // +0x5A1 (PS3 :203)
    muNumberOfSatNavIcons = 0;                   // +0x1870 (PS3 :204)

    // Map-quad colour: white at alpha 0xE5 (0xE5FFFFFF), stored at +0x08.
    mMapQuadColour = rw::RGBA(255, 255, 255, 0xE5);

    UpdateRendererTransform();

    miSatNavRendererPM = -1;                      // +0x187C (pre-seeded before AddMonitor)
    miSatNavRendererPM = CgsDev::PerfMonCpu::AddMonitor("SatNavRenderer", CgsDev::E_PMP_3, false, 2.0f, false);
    CGS_ASSERT_AT(miSatNavRendererPM >= 0, "miSatNavRendererPM >= 0", CGS_ARTIST_FILE, 226);   // ARTIST 0x8245F7F0
}

// 0x82445850
void SatNavRenderer::Destruct()
{
    // The X360 forwards to the base destructor, then resets the display type to the "no
    // display" sentinel.
    CustomRenderComponentInterface::Destruct();
    meIconDisplayType = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0x158 = 5
}

// 0x82445888 -- the component's CgsID (64-bit content hash). Constant-folded in the asm to
// 0xB6744D9D6FE80000. ⭐ H3b: was a `u32 GetComponentID()` shadow (not the base's GetID
// slot, and truncated); the real override returns the full CgsID.
CgsID SatNavRenderer::GetID() const
{
    return 0xB6744D9D6FE80000ull;
}

// 0x8245F828
// ⭐ H3b: the old local signature `Prepare(void*, void*, void*)` SHADOWED the base
// virtual (GuiEventQueueSmall*, IResourceAllocator*, IResourceAllocator*) -- the
// manager's dispatch would have hit the base default AND the old body latched the
// EVENT QUEUE as the heap allocator. Real override + the real a1[1] latch now.
bool SatNavRenderer::Prepare(CgsGui::GuiEventQueueSmall* lpEventQueue,
                             rw::IResourceAllocator* lpHeapAllocator,
                             rw::IResourceAllocator* lpTextureAllocator)
{
    (void)lpEventQueue;
    (void)lpTextureAllocator;

    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mpHeapAllocator = lpHeapAllocator;   // +0x94 (the X360 latches a1[1])
        mePrepareStage  = E_PREPARESTAGE_LOAD;
        return false;

    case E_PREPARESTAGE_LOAD:
        if (mpGuiCache != 0 &&
            mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mePrepareStage = E_PREPARESTAGE_INIT;
        }
        return false;

    case E_PREPARESTAGE_INIT:
        InitResources();
        mePrepareStage = E_PREPARESTAGE_DONE;
        return false;

    case E_PREPARESTAGE_DONE:
        mePrepareStage    = E_PREPARESTAGE_DONE;
        meIconDisplayType = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0x158 = 5
        return true;

    default:
        // ARTIST 0x8245F828: the streamed assert form (StrStream constructed and written out of line).
        CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in SatNavRender component ", CGS_ARTIST_FILE, 285);
        return false;
    }
}

// 0x824456E0
bool SatNavRenderer::Release()
{
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
        meReleaseStage = E_RELEASESTAGE_START;   // ARTIST 0x82445760 stores 0 before the first free
        // Free each owned texture/blend state through the resource allocator's destroy slot
        // (X360 (*(*mpHeapAllocator + 0x14))(mpHeapAllocator, &resource)). The allocator type is
        // uncommitted, so the dispatch is omitted but the null-out side effects are reproduced.
        // ⭐ 2026-09-15 (issue #25): the descriptor/pointer PAIRS the asm actually frees are
        // (+0x98,+0xAC) (+0xC8,+0xDC) (+0xE0,+0xF4) (+0xF8,+0x10C) (+0x110,+0x124) -- FIVE, and
        // mpMapBlendState (+0xC4) is NOT among them (0x824456E0 has no test of 0xC4 at all).
        // This list was shifted one slot: it freed mpMapBlendState and never freed
        // mpRouteSegmentBlendState. Same off-by-one as Construct.
        if (mpMapTextureState) { mpHeapAllocator->Free(mMapTextureStateResource); mpMapTextureState = 0; }
        if (mpMaskTextureState) { mpHeapAllocator->Free(mMaskTextureStateResource); mpMaskTextureState = 0; }
        if (mpMaskBlendState) { mpHeapAllocator->Free(mMaskBlendStateResource); mpMaskBlendState = 0; }
        if (mpRouteSegmentTextureState) { mpHeapAllocator->Free(mRouteSegmentTextureStateResource); mpRouteSegmentTextureState = 0; }
        if (mpRouteSegmentBlendState) { mpHeapAllocator->Free(mRouteSegmentBlendStateResource); mpRouteSegmentBlendState = 0; }
        // fall through into E_RELEASESTAGE_DONE (ARTIST 0x82445824 is the shared tail)

    case E_RELEASESTAGE_DONE:
        meReleaseStage    = E_RELEASESTAGE_DONE;
        meIconDisplayType = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0x158 = 5
        return true;

    default:
        // ARTIST 0x82445708: the streamed assert form (StrStream constructed and written out of line).
        CGS_ASSERT_STREAM_AT(false, " unknown release stage in SatNavRender component ", CGS_ARTIST_FILE, 361);
        return false;
    }
}

// 0x82449940 (⭐ H3b: base-signature override -- the old `const void*` shadowed it)
void SatNavRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
{
    // ARTIST 0x82449968: the streamed assert form (StrStream constructed and written out of line).
    CGS_ASSERT_STREAM_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_FILE, 416);

    // The arms follow the reference line table (cpp:423 render payload, :429 cache, :438
    // junction info, :452 enable icons, :462 refresh). The event pointer addresses the payload
    // (ARTIST reads word 0 of the record directly), so each arm views it as its event struct.
    switch (lEventType)
    {
    case 212:
        // ARTIST 0x82449A00: the 48-byte payload is copied whole by a CRT memcpy call (a struct
        // assignment compiles to an inline doubleword loop instead).
        memcpy(&mRenderSatNavEvent, lpEvent, sizeof(GuiEventRenderSatNav));   // +0x60
        break;

    case 64:
    {
        // ARTIST 0x82449A38: DWARF lpCacheEvent (cpp:429), word 0 is the cache pointer.
        const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0, "lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 430);
        mpGuiCache = lpCacheEvent->mpCachePointer;   // +0x90
        break;
    }

    case 311:
    {
        // ARTIST 0x82449A70: DWARF lpJunctionInfo (cpp:438), RefreshSatNavIconInfo(event id at +0x10).
        const GuiEventJunctionInfo* lpJunctionInfo = reinterpret_cast<const GuiEventJunctionInfo*>(lpEvent);
        RefreshSatNavIconInfo(lpJunctionInfo->miEventID);
        break;
    }

    case 204:
    {
        // ARTIST 0x82449A18: DWARF lpEnableSatNavIcons (cpp:452); the byte at +8 goes to +0x5A0,
        // word 0 to +0x158 and word 4 to +0x15C.
        const GuiEventEnableSatNavIcons* lpEnableSatNavIcons = reinterpret_cast<const GuiEventEnableSatNavIcons*>(lpEvent);
        mbRenderEventStarts = lpEnableSatNavIcons->mbIconsEnabled;
        meIconDisplayType   = lpEnableSatNavIcons->meIconDisplayType;
        meGameModeFilter    = lpEnableSatNavIcons->meModeToFilter;
        break;
    }

    case 415:
    case 556:
        mbRefreshSatNavIcons = true;   // +0x5A1
        break;
    }
}

// 0x82451400
u32 SatNavRenderer::GetNumIcons() const
{
    switch (meIconDisplayType)
    {
    case GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS:      // 0
        return mpGuiCache->GetNumProfileEvents();

    case GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS: // 1
        return static_cast<u32>(mpGuiCache->GetNumPresetEvents());

    case GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS:  // 2
    {
        WorldDataController* const lpWdc = mpGuiCache->GetWorldDataController();
        const s32 liCount = lpWdc->GetTotalNumberOfOnlineLandmarks();
        if (liCount >= 175)
            return 175;
        return static_cast<u32>(liCount);
    }

    default:
        CGS_FAIL_AT("Invalid icon display type in GetNumIcons", CGS_ARTIST_FILE, 858);
        return 0;
    }
}

// 0x82449AA8 -- fill *lpInfo with the cached icon record for icon `luIndex`, sourced from the
// profile / preset / online-landmark list per the current display type.
void SatNavRenderer::GetIconInformation(u32 luIconIndex, IconRendererSatNavIconInfo* lpSatNavIconInfo) const
{
    // DWARF BrnSatNavRenderer.cpp:884..:886 (offline), :923 / :924 (preset), :941 (landmark); the
    // statement order is the PS3 line table's (:889..:917, :926..:935, :941..:952).
    switch (meIconDisplayType)
    {
    case GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS:      // 0 (profile)
    {
        const BrnProgression::ProfileEvent* lpProfileEvent = mpGuiCache->GetProfileEvent(luIconIndex);
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromEventID(lpProfileEvent->GetID());
        const BrnProgression::RaceEventData* lpRaceEventData =
            mpGuiCache->GetWorldDataController()->GetEventInfoFromEventId(lpProfileEvent->GetID());

        lpSatNavIconInfo->miEventId = lpProfileEvent->GetID();
        lpSatNavIconInfo->muEventTypeIndex = K_ICON_MINI_ICON_MAP[lpRaceEventData->GetMode()];

        // Completed when the player has a rank or non-rank win, or a special-event win on a
        // Burning Route row (ARTIST 0x82449C0C..0x82449C44 branches to the two stores).
        if ((lpProfileEvent->GetFlags() & BrnProgression::ProfileEvent::E_FLAG_RANK_WIN) != 0 ||
            (lpProfileEvent->GetFlags() & BrnProgression::ProfileEvent::E_FLAG_NON_RANK_WIN) != 0 ||
            ((lpProfileEvent->GetFlags() & BrnProgression::ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE) != 0 &&
             lpSatNavIconInfo->muEventTypeIndex == E_SATNAVICON_EVENTTYPE_MINI_INDEX_BURNINGROUTE))
            lpSatNavIconInfo->meSatNavIconType = E_SATNAVICON_EVENT_COMPLETED;
        else
            lpSatNavIconInfo->meSatNavIconType = E_SATNAVICON_EVENT_NOTATTEMPTED;

        // ARTIST 0x82449C48..0x82449C68 compares the event's whole CgsID at +0x10 against
        // cache+0x4AF8: the current car's Burning Route takes row 0.
        if (lpSatNavIconInfo->muEventTypeIndex == E_SATNAVICON_EVENTTYPE_MINI_INDEX_BURNINGROUTE)
        {
            if (lpRaceEventData->GetSpecialEventCarId() == mpGuiCache->GetLocalPlayerOriginalCarId())
                lpSatNavIconInfo->muEventTypeIndex = E_SATNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE;
        }

        lpSatNavIconInfo->mv3Position = lpEventStart->GetPosition();
        break;
    }

    case GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS: // 1 (preset)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(
                mpGuiCache->GetPresetEvent(static_cast<s32>(luIconIndex))->GetTrafficLightTriggerId());   // presetEvent[+0x20]
        const BrnProgression::RaceEventData* lpRaceEventData =
            mpGuiCache->GetWorldDataController()->GetEventInfoFromEventId(lpEventStart->GetEventID());   // display[+0x18]

        lpSatNavIconInfo->miEventId = mpGuiCache->GetPresetEvent(static_cast<s32>(luIconIndex))->GetEventID();   // presetEvent[+0x28]
        lpSatNavIconInfo->meSatNavIconType = E_SATNAVICON_EVENT_NOTATTEMPTED;
        lpSatNavIconInfo->muEventTypeIndex = lpRaceEventData->GetOnlineMode() + KU_ICON_EVENT_TYPE_ONLINE_OFFSET;   // ARTIST 0x82449B94
        lpSatNavIconInfo->mv3Position = lpEventStart->GetPosition();
        break;
    }

    case GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS:  // 2 (online landmark)
    {
        GuiEventUpdateSatNav::SatNavIconInfo lSatNavIconInfo;
        mpGuiCache->GetOnlineLandmarkInfoAtPositionInList(static_cast<s32>(luIconIndex), &lSatNavIconInfo);

        lpSatNavIconInfo->miEventId = lSatNavIconInfo.GetLandmarkIndexHalf();   // sign-extended @0x20
        lpSatNavIconInfo->meSatNavIconType = E_SATNAVICON_EVENT_NOTATTEMPTED;
        lpSatNavIconInfo->muEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        lpSatNavIconInfo->mv3Position.SetVector(lSatNavIconInfo.GetPositionLane().GetVector());
        break;
    }

    default:
        CGS_FAIL_AT("Invalid icon display type in GetIconInformation", CGS_ARTIST_FILE, 958);
        break;
    }
}

// DWARF BrnSatNavRenderer.cpp:983. ARTIST holds no out-of-line copy: InitEventTypeUvs 0x82450E88 expands it at
// 0x824511B0 and 0x824512E0 (the class declares it a private member).
void SatNavRenderer::CalculateUVsForIndex(s32 liFrame,
                                          CgsGraphics::Basic2dColouredVertex::Vector2& lv2TopLeft, CgsGraphics::Basic2dColouredVertex::Vector2& lv2BottomLeft,
                                          CgsGraphics::Basic2dColouredVertex::Vector2& lv2TopRight, CgsGraphics::Basic2dColouredVertex::Vector2& lv2BottomRight,
                                          f32 lfTextureWidth, f32 lfTextureHeight,
                                          f32 lfIconWidth, f32 lfIconHeight)
{
    // DWARF BrnSatNavRenderer.cpp:985..:992 are the seven locals, the four Vector2Template::Set calls the call list.
    // The XDK turns the repeated divisions by one texture size into one reciprocal and multiplies (ARTIST
    // 0x824511CC / 0x824511DC: fdivs 1.0f / width, 1.0f / height), and the atlas width over the icon width is the
    // per-line count (0x824511C0).
    s32 liNumIconsPerLine = static_cast<s32>(lfTextureWidth / lfIconWidth);
    s32 liRow = liFrame / liNumIconsPerLine;
    s32 liColumn = liFrame % liNumIconsPerLine;

    f32 lfLeft = (liColumn * lfIconWidth) / lfTextureWidth;
    f32 lfRight = lfLeft + lfIconWidth / lfTextureWidth;
    f32 lfTop = (liRow * lfIconHeight) / lfTextureHeight;
    f32 lfBottom = lfTop + lfIconHeight / lfTextureHeight;

    lv2TopLeft.Set(lfLeft, lfTop);
    lv2BottomLeft.Set(lfLeft, lfBottom);
    lv2TopRight.Set(lfRight, lfTop);
    lv2BottomRight.Set(lfRight, lfBottom);
}

// 0x8245A1D8
void SatNavRenderer::InitResources()
{
    CGS_ASSERT_AT(muNumResourcesToLoad >= static_cast<u32>(E_SATNAVICON_NUM),
                  "muNumResourcesToLoad >= E_SATNAVICON_NUM", CGS_ARTIST_FILE, 652);

    // DWARF declares the three locals at function scope after the assert (cpp:654-656); the
    // parameters block's constructor stores run once, before the loop (ARTIST 0x8245A234-0x8245A29C).
    s32 liTextureIndex;
    renderengine::Texture2D* lpTexture;
    renderengine::TextureState::Parameters lTextureStateParams;

    // The console's loop bound is the constant-folded end pointer &maResourcesToLoad[2], i.e.
    // E_SATNAVICON_NUM entries (ARTIST 0x8245A384), not muNumResourcesToLoad.
    for (liTextureIndex = 0; liTextureIndex < E_SATNAVICON_NUM; ++liTextureIndex)
    {
        lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(maResourcesToLoad[liTextureIndex].muId));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 662);

        // Sampler parameters through DWARF's setters in its call order (ARTIST 0x8245A2E4-0x8245A2F8
        // stores the texture, both filters, then the two address modes).
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);

        maIconResources[liTextureIndex] = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mapIconTextureStates[liTextureIndex] =
            renderengine::TextureState::Initialize(maIconResources[liTextureIndex], lTextureStateParams);
        CGS_ASSERT_AT(mapIconTextureStates[liTextureIndex] != 0,
                      "mapIconTextureStates[liTextureIndex]", CGS_ARTIST_FILE, 673);
    }

    InitEventTypeUvs();
}

// 0x82450E88 -- generate the per-event-type icon UV tables (and mini-icon tables) by walking
// the icon atlas. The X360 emits a verbose "unknown event type" debug-print path for the switch
// default; here the frame number is just the icon's 1-based index, so the switch (cases 0..10 ->
// 1..11) reduces to `frameNumber = eventType + 1`.
void SatNavRenderer::InitEventTypeUvs()
{
    // DWARF BrnSatNavRenderer.cpp:693..:695 are the only locals. ARTIST compares every loop index unsigned
    // (cmplwi at 0x82450F30, 0x824512B8, 0x82451254, 0x824512EC / 0x82451354, 0x824513EC), so the two unsigned locals
    // are the loop indices and liTextureIndex is the frame number the switch hands to CalculateUVsForIndex (an int:
    // ARTIST divides it with divw). Line numbers are the PS3 line table's (:697 / :699 the loops, :702 the switch,
    // :774 the assert, :784 / :797 the two CalculateUVsForIndex calls, :789 / :791 the mini-icon loops).
    s32 liTextureIndex;
    u32 luIconTypeIndex;
    u32 luEventTypeIndex;

    // ---- full icon set: 2 icon types x 11 event types ----
    for (luIconTypeIndex = 0; luIconTypeIndex < E_SATNAVICON_NUM; ++luIconTypeIndex)
    {
        for (luEventTypeIndex = 0; luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT; ++luEventTypeIndex)
        {
            // ARTIST 0x82450F30..0x82450FD0: a jump table over event types 0..10, one `break` per case.
            switch (luEventTypeIndex)
            {
            case 0:
                liTextureIndex = 1;
                break;
            case 1:
                liTextureIndex = 2;
                break;
            case 2:
                liTextureIndex = 3;
                break;
            case 3:
                liTextureIndex = 4;
                break;
            case 4:
                liTextureIndex = 5;
                break;
            case 5:
                liTextureIndex = 6;
                break;
            case 6:
                liTextureIndex = 7;
                break;
            case 7:
                liTextureIndex = 8;
                break;
            case 8:
                liTextureIndex = 9;
                break;
            case 9:
                liTextureIndex = 10;
                break;
            case 10:
                liTextureIndex = 11;
                break;
            default:
                // ARTIST 0x82450FD4..0x824511AC: the filtered debug print (flag 0x82F31908 & 1, stream 0x82F31904), the
                // skippable assert (line 0x306) and the default frame 0.
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "WARNING: Unknown event type. Count = " << KU_ICON_EVENT_TYPE_COUNT
                                               << " KU_ICON_EVENT_TYPE_ONLINE_OFFSET = " << KU_ICON_EVENT_TYPE_ONLINE_OFFSET
                                               << " KU_ICON_EVENT_TYPE_ADDITIONAL_OFFSET = " << KU_ICON_EVENT_TYPE_ADDITIONAL_OFFSET
                                               << " Index = " << luEventTypeIndex << "\n";
                }
                CGS_FAIL_AT("BrnSatNavIconRenderer.InitEventTypeUvs(): Unknown event type. Using default. This error is skippable.",
                            CGS_ARTIST_FILE, 774);
                liTextureIndex = 0;
                break;
            }

            CalculateUVsForIndex(
                liTextureIndex,
                mav2IconUvTopLeft[luIconTypeIndex][luEventTypeIndex],
                mav2IconUvBottomLeft[luIconTypeIndex][luEventTypeIndex],
                mav2IconUvTopRight[luIconTypeIndex][luEventTypeIndex],
                mav2IconUvBottomRight[luIconTypeIndex][luEventTypeIndex],
                KAF_TEXTURE_WIDTH[luIconTypeIndex], KAF_TEXTURE_HEIGHT[luIconTypeIndex],
                KAF_ICON_WIDTH[luIconTypeIndex], KAF_ICON_HEIGHT[luIconTypeIndex]);
        }
    }

    // ---- mini-icon set: 2 icon types x 6 mini icons; lower atlas band (+offset V) ----
    for (luIconTypeIndex = 0; luIconTypeIndex < E_SATNAVICON_NUM; ++luIconTypeIndex)
    {
        for (luEventTypeIndex = 0; luEventTypeIndex < E_SATNAVICON_EVENTTYPE_MINI_INDEX_COUNT; ++luEventTypeIndex)
        {
            CalculateUVsForIndex(
                luEventTypeIndex,
                mav2MiniIconUvTopLeft[luIconTypeIndex][luEventTypeIndex],
                mav2MiniIconUvBottomLeft[luIconTypeIndex][luEventTypeIndex],
                mav2MiniIconUvTopRight[luIconTypeIndex][luEventTypeIndex],
                mav2MiniIconUvBottomRight[luIconTypeIndex][luEventTypeIndex],
                KAF_TEXTURE_WIDTH[luIconTypeIndex], KAF_TEXTURE_HEIGHT[luIconTypeIndex],
                KAF_MINI_ICON_WIDTH[luIconTypeIndex], KAF_MINI_ICON_HEIGHT[luIconTypeIndex]);

            mav2MiniIconUvTopLeft[luIconTypeIndex][luEventTypeIndex].SetY(
                mav2MiniIconUvTopLeft[luIconTypeIndex][luEventTypeIndex].GetY() + KF_MINI_ICON_TEXTURE_OFFSET);
            mav2MiniIconUvBottomLeft[luIconTypeIndex][luEventTypeIndex].SetY(
                mav2MiniIconUvBottomLeft[luIconTypeIndex][luEventTypeIndex].GetY() + KF_MINI_ICON_TEXTURE_OFFSET);
            mav2MiniIconUvTopRight[luIconTypeIndex][luEventTypeIndex].SetY(
                mav2MiniIconUvTopRight[luIconTypeIndex][luEventTypeIndex].GetY() + KF_MINI_ICON_TEXTURE_OFFSET);
            mav2MiniIconUvBottomRight[luIconTypeIndex][luEventTypeIndex].SetY(
                mav2MiniIconUvBottomRight[luIconTypeIndex][luEventTypeIndex].GetY() + KF_MINI_ICON_TEXTURE_OFFSET);
        }
    }
}

// 0x824514B0 -- (re)build the cached on-map icon set from the current event list, but only when a
// refresh was requested or the cache emptied between frames.
void SatNavRenderer::InitSatNavIcons()
{
    const u32 luNumberOfIcons = GetNumIcons();

    if (mbRefreshSatNavIcons ||
        (luNumberOfIcons != 0 && muNumberOfSatNavIcons == 0))
    {
        mbRefreshSatNavIcons  = false;
        muNumberOfSatNavIcons = 0;

        CGS_ASSERT_AT(luNumberOfIcons <= KU_MAX_SATNAV_ICONS,
            "luNumberOfIcons <= KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1265);

        for (u32 luIcon = 0; luIcon < luNumberOfIcons; ++luIcon)
        {
            GetIconInformation(luIcon, &maCachedSatNavIcons[luIcon]);
            ++muNumberOfSatNavIcons;
        }
    }
}

// 0x824458A0 -- add/refresh a single cached icon for one event id (driven by the
// REFRESH_ICON_INFO event). Finds an existing slot for the event or appends a new one.
void SatNavRenderer::RefreshSatNavIconInfo(s32 liEventId)
{
    // DWARF BrnSatNavRenderer.cpp:1288..:1290; statement order and line numbers from the PS3 line
    // table (:1292 assert, :1294..:1299 the scan, :1303 / :1304 the two lookups, :1306..:1308 the
    // asserts, :1311..:1314 the slot, :1316 / :1320 / :1322 the burning-route row, :1326 the count).
    // ARTIST 0x824458A0 has no null guard anywhere after the asserts.
    u32 luIconIndex;
    const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart;
    const BrnProgression::RaceEventData* lpRaceEventData;

    CGS_ASSERT_AT(muNumberOfSatNavIcons < KU_MAX_SATNAV_ICONS,
        "muNumberOfSatNavIcons < KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1292);

    // Search the cached icons for this event id. If found, there is nothing to do.
    for (luIconIndex = 0; luIconIndex < muNumberOfSatNavIcons; ++luIconIndex)
    {
        if (maCachedSatNavIcons[luIconIndex].miEventId == liEventId)
            return;
    }

    // GetWorldDataController is header-inline (BrnGuiCache.h:2324, ARTIST 0x8244593C) and carries
    // the mpWorldDataController assert itself.
    lpEventStart = mpGuiCache->GetEventStartInfoFromEventID(liEventId);
    lpRaceEventData = mpGuiCache->GetWorldDataController()->GetEventInfoFromEventId(liEventId);

    CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 1306);
    CGS_ASSERT_AT(lpRaceEventData != 0, "lpRaceEventData", CGS_ARTIST_FILE, 1307);
    CGS_ASSERT_AT(luIconIndex < KU_MAX_SATNAV_ICONS,
        "luIconIndex < KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1308);

    maCachedSatNavIcons[luIconIndex].miEventId = liEventId;
    maCachedSatNavIcons[luIconIndex].meSatNavIconType = E_SATNAVICON_EVENT_NOTATTEMPTED;
    maCachedSatNavIcons[luIconIndex].muEventTypeIndex =
        K_ICON_MINI_ICON_MAP[lpRaceEventData->GetMode()];
    maCachedSatNavIcons[luIconIndex].mv3Position = lpEventStart->GetPosition();

    // ARTIST 0x82445A18..0x82445A34: the current car's Burning Route takes row 0.
    if (maCachedSatNavIcons[luIconIndex].muEventTypeIndex == E_SATNAVICON_EVENTTYPE_MINI_INDEX_BURNINGROUTE)
    {
        if (lpRaceEventData->GetSpecialEventCarId() == mpGuiCache->GetLocalPlayerOriginalCarId())
            maCachedSatNavIcons[luIconIndex].muEventTypeIndex = E_SATNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE;
    }

    ++muNumberOfSatNavIcons;
}

// 0x8245F978 -- draw the visible sat-nav icons (those inside the map viewport) plus the closest
// off-screen icon clamped to the viewport edge. Heavily VMX-vectorised on X360; the per-icon
// world->device transform + viewport clamp is reconstructed at the semantic level via MapTransform.
void SatNavRenderer::RenderIconsForSatNav(CgsGraphics::Im2dRenderBuffer* lpRenderBuffer)
{
    // ARTIST 0x8245F9B8 / 0x8245F9DC / 0x8245FA0C: three plain asserts, lines 1013..1015.
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1013);
    CGS_ASSERT_AT(lpRenderBuffer != 0, "lpRenderBuffer", CGS_ARTIST_FILE, 1014);
    CGS_ASSERT_AT(mfZoomLevel != 0.0f, "mfZoomLevel != 0.0f", CGS_ARTIST_FILE, 1015);

    // The render pass only runs once event starts have been enabled (X360 gate on +0x5A0
    // mbRenderEventStarts).
    if (!mbRenderEventStarts)
        return;

    // (Re)build the per-icon SatNav info before iterating (X360 @0x8245FA60: `bl InitSatNavIcons`
    // unconditionally after the gate, before loading muNumberOfSatNavIcons @0x8245FA64).
    InitSatNavIcons();

    // The world-camera position is latched ONCE here (X360 @0x8245FA48 lvx128 v124, mpGuiCache,
    // 0x4AE0). The per-icon off-screen distance below measures against it.
    const Vector3& lv4CameraPos = mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition;

    // 1 / mfZoomLevel (X360 @0x8245FA4C fdivs f31, 1.0, mfZoomLevel). Every per-icon half-extent
    // is this-scaled.
    const f32 lfInvZoom = 1.0f / mfZoomLevel;

    // Pre-scale the per-icon-type half-extent tables by the inverse zoom (X360 @0x8245FA9C-FAE4:
    // a 2-iteration loop over meSatNavIconType in {0,1}). DWARF cpp:1051..:1054 names the four arrays; the loop
    // reads the four WORLDSIZE tables 0x82FB3720 (icon width), 0x82FB3708 (icon height), 0x82FB36F0 (mini width)
    // and 0x82FB3728 (mini height) and stores to +0x80 / +0x98 / +0x88 / +0x90.
    f32 lafIconHalfWidth[SatNavRenderer::E_SATNAVICON_NUM];
    f32 lafIconHalfHeight[SatNavRenderer::E_SATNAVICON_NUM];
    f32 lafMiniIconHalfWidth[SatNavRenderer::E_SATNAVICON_NUM];
    f32 lafMiniIconHalfHeight[SatNavRenderer::E_SATNAVICON_NUM];
    for (u32 luType = 0; luType < SatNavRenderer::E_SATNAVICON_NUM; ++luType)
    {
        lafIconHalfWidth[luType]       = KAF_ICON_HALFWIDTH_WORLDSIZE[luType]       * lfInvZoom;
        lafIconHalfHeight[luType]      = KAF_ICON_HALFHEIGHT_WORLDSIZE[luType]      * lfInvZoom;
        lafMiniIconHalfWidth[luType]   = KAF_MINI_ICON_HALFWIDTH_WORLDSIZE[luType]  * lfInvZoom;
        lafMiniIconHalfHeight[luType]  = KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE[luType] * lfInvZoom;
    }

    u32  luClosestIconIndex = KU_MAX_SATNAV_ICONS; // 150 == "none"
    u32  luCurrentCarRouteIcon   = KU_MAX_SATNAV_ICONS;
    s32  liNumDrawn         = 0;
    f32  lfClosestDistSq    = FLT_MAX;        // FLT_MAX
    bool lbDrawClosest      = false;

    if (muNumberOfSatNavIcons == 0)
        return;

    const bool lbProfileDisplay =
        (meIconDisplayType == GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS);

    for (u32 luIcon = 0; luIcon < muNumberOfSatNavIcons; ++luIcon)
    {
        IconRendererSatNavIconInfo& lIcon = maCachedSatNavIcons[luIcon];

        // Row 0 is the current car's Burning Route; its uncompleted icon gets
        // priority even outside the view (ARTIST 8245FB40 checks row and type).
        bool lbCurrentCarRoute = false;
        if (lIcon.muEventTypeIndex == 0 && lIcon.meSatNavIconType == E_SATNAVICON_EVENT_NOTATTEMPTED)
        {
            luCurrentCarRouteIcon = luIcon;
            lbCurrentCarRoute      = true;
        }

        CGS_ASSERT_AT(luIcon < KU_MAX_SATNAV_ICONS, "luIconIndex < KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1080);   // ARTIST 0x8245FB70

        // World -> device, then device -> screen-normalised, then MINIMAP-LOCAL. ⭐ H3b
        // (asm @0x8245FB94..0x8245FC7C, h3b_dump3.txt): the real chain is
        //   s = Transform(WorldToDevice(pos, false), DEVICE space, NORMALISED space)
        //   u = (s - viewRect.origin) / viewRect.size
        // The old transcription used (WorldSpace, DeviceSpace) AND dropped the view-rect
        // renormalisation entirely -- every gate below compares against the 0..1
        // minimap-local band, so icons would have been placed/clipped in the wrong space.
        const Vector4& lv4ViewRect = MapTransform::GetSatNavViewRect();
        const f32 lfViewW = lv4ViewRect.GetZ().GetFloat() - lv4ViewRect.GetX().GetFloat();
        const f32 lfViewH = lv4ViewRect.GetW().GetFloat() - lv4ViewRect.GetY().GetFloat();
        const Vector2 lv2Device = MapTransform::WorldToDevice(lIcon.mv3Position, false);
        Vector2 lv2Transformed  = MapTransform::Transform(
            lv2Device, MapTransform::GetDeviceSpace(), MapTransform::GetNormalisedSpace());
        lv2Transformed.mV.x = (lv2Transformed.mV.x - lv4ViewRect.GetX().GetFloat()) / lfViewW;   // the asm's vrefp(w) product
        lv2Transformed.mV.y = (lv2Transformed.mV.y - lv4ViewRect.GetY().GetFloat()) / lfViewH;

        if (lbCurrentCarRoute)
            continue;

        // Per-icon-type half-extents for this display mode (X360 r6 -> f2=lfHalfWidth,
        // r7 -> f4=lfHalfHeight; selected by meIconDisplayType == 0).
        const u32 luType = static_cast<u32>(lIcon.meSatNavIconType);
        const f32 lfHalfWidth  = lbProfileDisplay ? lafMiniIconHalfWidth[luType]
                                                  : lafIconHalfWidth[luType];
        const f32 lfHalfHeight = lbProfileDisplay ? lafMiniIconHalfHeight[luType]
                                                  : lafIconHalfHeight[luType];

        // Inside the viewport -> draw it. The visible test reads the TRANSFORMED result
        // (X360 @0x8245FCAC fcmpu f1/f3 vs 0.0/1.0, f1/f3 == var_1A0).
        if (lv2Transformed.mV.x >= 0.0f && lv2Transformed.mV.x <= 1.0f &&
            lv2Transformed.mV.y >= 0.0f && lv2Transformed.mV.y <= 1.0f)
        {
            RenderSatNavIcon(lv2Transformed.mV.x, lfHalfWidth, lv2Transformed.mV.y, lfHalfHeight,
                             lIcon.meSatNavIconType, lIcon.muEventTypeIndex, lpRenderBuffer);
            ++liNumDrawn;
        }

        // Near/outside an edge -> candidate for the "closest off-screen" marker. The edge test
        // also reads the TRANSFORMED result (X360 @0x8245FD14 fcmpu f31/f30 vs 0.025/0.975,
        // f31/f30 == var_1A0).
        if (lv2Transformed.mV.x <= 0.025f || lv2Transformed.mV.x >= 0.97500002f ||
            lv2Transformed.mV.y <= 0.025f || lv2Transformed.mV.y >= 0.97500002f)
        {
            // X360 distance = |iconPos - cameraPos|^2 over the first 3 lanes (vsubfp128 +
            // vmsum3fp128 @0x8245FD34). cameraPos is the GuiCache world-camera lane latched above.
            const Vector3& lv3 = lIcon.mv3Position;
            const f32 lfDx = lv3.GetX().GetFloat() - lv4CameraPos.GetX().GetFloat();
            const f32 lfDy = lv3.GetY().GetFloat() - lv4CameraPos.GetY().GetFloat();
            const f32 lfDz = lv3.GetZ().GetFloat() - lv4CameraPos.GetZ().GetFloat();
            const f32 lfDistSq    = lfDx * lfDx + lfDy * lfDy + lfDz * lfDz;
            const f32 lfAbsDistSq = lfDistSq < 0.0f ? -lfDistSq : lfDistSq; // X360 fabs @0x8245FD48
            if (lfAbsDistSq < lfClosestDistSq)
            {
                lfClosestDistSq    = lfAbsDistSq;
                luClosestIconIndex = luIcon;
            }
        }
    }

    // Decide whether to draw a clamped "closest off-screen" marker.
    if (liNumDrawn != 0)
    {
        if (luCurrentCarRouteIcon != KU_MAX_SATNAV_ICONS)
        {
            luClosestIconIndex = luCurrentCarRouteIcon;
            lbDrawClosest      = true;
        }
    }
    else if (luCurrentCarRouteIcon != KU_MAX_SATNAV_ICONS)
    {
        luClosestIconIndex = luCurrentCarRouteIcon;
        lbDrawClosest      = true;
    }
    else
    {
        // Nothing drawn and no current-car route: draw the nearest off-screen icon if one was found.
        lbDrawClosest = (lfClosestDistSq != FLT_MAX);
    }

    if (!lbDrawClosest)
        return;

    CGS_ASSERT_AT(luClosestIconIndex < KU_MAX_SATNAV_ICONS,
        "luClosestIconIndex < KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1172);   // ARTIST 0x8245FDDC

    IconRendererSatNavIconInfo& lClosest = maCachedSatNavIcons[luClosestIconIndex];
    // Same corrected chain as the in-loop transform (see the H3b note above), with the
    // clamped WorldToDevice (@0x8245FE0C passes true).
    const Vector4& lv4ViewRect = MapTransform::GetSatNavViewRect();
    const Vector2 lv2Device = MapTransform::WorldToDevice(lClosest.mv3Position, true);
    Vector2 lv2Transformed  = MapTransform::Transform(
        lv2Device, MapTransform::GetDeviceSpace(), MapTransform::GetNormalisedSpace());
    lv2Transformed.mV.x = (lv2Transformed.mV.x - lv4ViewRect.GetX().GetFloat()) / (lv4ViewRect.GetZ().GetFloat() - lv4ViewRect.GetX().GetFloat());
    lv2Transformed.mV.y = (lv2Transformed.mV.y - lv4ViewRect.GetY().GetFloat()) / (lv4ViewRect.GetW().GetFloat() - lv4ViewRect.GetY().GetFloat());

    // Clamp the marker into the visible band [0.025, 0.975] (X360 @0x8245FEBC-FF00).
    f32 lfEventStartX = lv2Transformed.mV.x;
    f32 lfEventStartY = lv2Transformed.mV.y;
    lfEventStartX = lfEventStartX < 0.025f ? 0.025f
                  : (lfEventStartX > 0.97500002f ? 0.97500002f : lfEventStartX);
    lfEventStartY = lfEventStartY < 0.025f ? 0.025f
                  : (lfEventStartY > 0.97500002f ? 0.97500002f : lfEventStartY);

    if (lfEventStartX >= 1.0f || lfEventStartX <= 0.0f ||
        lfEventStartY >= 1.0f || lfEventStartY <= 0.0f)
    {
        FireSatNavAssert("Failed to clamp icon to sat nav properly", 1215);
    }

    // Same per-icon-type half-extent selection as the in-loop draw (X360 @0x824600CC-82460108).
    const u32 luClosestType = static_cast<u32>(lClosest.meSatNavIconType);
    const f32 lfClosestHalfWidth  = lbProfileDisplay ? lafMiniIconHalfWidth[luClosestType]
                                                     : lafIconHalfWidth[luClosestType];
    const f32 lfClosestHalfHeight = lbProfileDisplay ? lafMiniIconHalfHeight[luClosestType]
                                                     : lafIconHalfHeight[luClosestType];

    RenderSatNavIcon(lfEventStartX, lfClosestHalfWidth, lfEventStartY, lfClosestHalfHeight,
                     lClosest.meSatNavIconType, lClosest.muEventTypeIndex, lpRenderBuffer);
}

// 0x8245A3A0 -- build the four-vertex quad (top-left, bottom-left, top-right, bottom-right) for
// one sat-nav icon and submit it through the immediate-mode render buffer. The quad colour is the
// renderer's map-quad colour byte-swapped to the vertex RGBA packing; the four UVs come from the
// per-(icon-type-row, event-type-column) corner tables -- the full-icon tables for the online
// display modes, the mini-icon tables for the profile (display-type-0) mode.
void SatNavRenderer::RenderSatNavIcon(f32 lfEventStartX, f32 lfThisIconHalfWidth, f32 lfEventStartY, f32 lfThisIconHalfHeight,
                                      ESatNavIconType leIconType, u32 luEventTypeIndex,
                                      CgsGraphics::Im2dRenderBuffer* lpRenderBuffer)
{
    // DWARF BrnSatNavRenderer.cpp:1348 `Im2dVertex[4] lVertexList` is this function's only local; the
    // asserts are ARTIST 0x8245A3E4 / 0x8245A408 / 0x8245A42C (plain form, lines 1350..1352).
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];

    CGS_ASSERT_AT(leIconType < E_SATNAVICON_NUM, "leIconType < E_SATNAVICON_NUM", CGS_ARTIST_FILE, 1350);
    CGS_ASSERT_AT(luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT,
        "luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT", CGS_ARTIST_FILE, 1351);
    CGS_ASSERT_AT(lpRenderBuffer != 0, "lpRenderBuffer", CGS_ARTIST_FILE, 1352);

    // Strip order top-left, bottom-left, top-right, bottom-right (ARTIST 0x8245A44C..0x8245A4C4).
    // The vertex colour is the map-quad colour through renderengine::RGBA8(const rw::RGBA &) (DWARF types.h:107),
    // one chained assignment: the PS3 line table gives one statement for the colour (:1361, a single reference to
    // mMapQuadColour) and ARTIST swizzles the colour ONCE and stores the word into the four vertices (0x8245A4B8..
    // 0x8245A4C8, vertex 0 first), where four separate statements make the XDK expand the swizzle four times (75.6).
    // The word ARTIST stores is the RGBA8(const RGBA &) swizzle with the alpha byte then re-applied from the colour's
    // top byte (SetAlpha shape: lbz 8(r31) at 0x8245A450, the low byte cleared by rlwinm ...,0,0,23 at 0x8245A4AC and
    // or-ed back at 0x8245A4B4). The re-applied value is the colour's own alpha, so the stored word is unchanged.
    lVertexList[0].mv4Colour = mMapQuadColour;
    lVertexList[0].mv4Colour.SetAlpha(mMapQuadColour.GetAlpha());
    lVertexList[3].mv4Colour = lVertexList[2].mv4Colour = lVertexList[1].mv4Colour = lVertexList[0].mv4Colour;

    lVertexList[0].mv2Pos.x = lfEventStartX - lfThisIconHalfWidth;
    lVertexList[0].mv2Pos.y = lfEventStartY - lfThisIconHalfHeight;
    lVertexList[1].mv2Pos.x = lfEventStartX - lfThisIconHalfWidth;
    lVertexList[1].mv2Pos.y = lfEventStartY + lfThisIconHalfHeight;
    lVertexList[2].mv2Pos.x = lfEventStartX + lfThisIconHalfWidth;
    lVertexList[2].mv2Pos.y = lfEventStartY - lfThisIconHalfHeight;
    lVertexList[3].mv2Pos.x = lfEventStartX + lfThisIconHalfWidth;
    lVertexList[3].mv2Pos.y = lfEventStartY + lfThisIconHalfHeight;

    // The profile (display type 0) mode draws the mini icons, the online modes the full icons
    // (ARTIST 0x8245A458: `cmpwi meIconDisplayType, 0`; rows of 6 against rows of 11).
    if (meIconDisplayType == GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS)
    {
        lVertexList[0].mv2Tex0UV = mav2MiniIconUvTopLeft[leIconType][luEventTypeIndex];
        lVertexList[1].mv2Tex0UV = mav2MiniIconUvBottomLeft[leIconType][luEventTypeIndex];
        lVertexList[2].mv2Tex0UV = mav2MiniIconUvTopRight[leIconType][luEventTypeIndex];
        lVertexList[3].mv2Tex0UV = mav2MiniIconUvBottomRight[leIconType][luEventTypeIndex];
    }
    else
    {
        lVertexList[0].mv2Tex0UV = mav2IconUvTopLeft[leIconType][luEventTypeIndex];
        lVertexList[1].mv2Tex0UV = mav2IconUvBottomLeft[leIconType][luEventTypeIndex];
        lVertexList[2].mv2Tex0UV = mav2IconUvTopRight[leIconType][luEventTypeIndex];
        lVertexList[3].mv2Tex0UV = mav2IconUvBottomRight[leIconType][luEventTypeIndex];
    }

    // SetState(texture), SetState(blend), Render(strip, 4): ARTIST 0x8245A5B4 / 0x8245A5C4 / 0x8245A5D8.
    lpRenderBuffer->SetState(mapIconTextureStates[leIconType]);
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
}

// 0x82465EC0 -- the per-frame sat-nav draw: install the zoomed view, build the map quad
// (unit square, per-corner map-texture UVs), push the circular mask, draw the quad and
// the icons. Decoded end-to-end from the X360 asm (scratch h3b_dump.txt); the VMX inline
// matrix work is reconstructed through the named MapTransform helpers (same math -- see
// each step's note).
void SatNavRenderer::RenderComponent(CgsGui::ImRendererSet* lpRendererSet)
{
    // The 2D command buffer (set slot 0 -- the console v6 = *a2, drawing through the
    // buffer subobject at +4; the [tut-ticker] precedent on this host).
    CgsGui::AptIm2dRenderBuffer* lpAptBuffer =
        *reinterpret_cast<CgsGui::AptIm2dRenderBuffer* const*>(lpRendererSet);
    if (lpAptBuffer == 0)
        return;
    CgsGraphics::ImRenderBuffer<CgsGraphics::Basic2dColouredTexturedVertex>& lrCmd =
        *lpAptBuffer;

    // Gate: both the map and the mask texture must have arrived in the render payload
    // (X360 lwz +0x7C / +0x80). Without them the console clears its output surface
    // (SetClear on the lazily-zeroed clear colour) inside a Begin/End bracket.
    if (mRenderSatNavEvent.mpMapTexture == 0 || mRenderSatNavEvent.mpMaskTexture == 0)
    {
        lrCmd.BeginRendering();
        static renderengine::ClearColorParameters sClear;
        static bool sbClearInitialised = false;
        if (!sbClearInitialised)
        {
            sbClearInitialised = true;
            sClear.m_color.SetVector(__vspltisw(0));
        }
        lrCmd.SetClear(sClear);
        lrCmd.EndRendering();
        return;
    }

    if (miSatNavRendererPM >= 0)
        CgsDev::PerfMonCpu::StartMonitor(miSatNavRendererPM);

    // The icon zoom scale: (clamp01(mph/120) + 1) * 700 (X360 @0x82465F30-F68,
    // flt_82056EDC == 1/120, flt_8205820C == 700).
    {
        f32 lfRatio = mRenderSatNavEvent.mfCarSpeedMph * 0.0083333338f;
        if (lfRatio < 0.0f) lfRatio = 0.0f;
        if (lfRatio > 1.0f) lfRatio = 1.0f;
        mfZoomLevel = (lfRatio + 1.0f) * 700.0f;
    }

    // The zoomed world window for this frame's payload (the component's own static rect
    // builder -- the renderer calls it with the PAYLOAD values, not the component's).
    Vector3 lav3Corners[4];
    SatNavComponent::GetZoomedCarWorldRect(
        lav3Corners,
        mRenderSatNavEvent.mv3CarPosition,
        mRenderSatNavEvent.mfCarSpeedMph,
        mRenderSatNavEvent.mfCarOrientation,
        mRenderSatNavEvent.mbRotateMap,
        mRenderSatNavEvent.mbUseTrajectory,
        mRenderSatNavEvent.miZoomLevel);

    // Corners flattened to the (x, z) map plane (the vperm ctrl 0x82CDA450 lane pick).
    Vector2 lv2C0; lv2C0.mV.x = lav3Corners[0].GetX().GetFloat(); lv2C0.mV.y = lav3Corners[0].GetZ().GetFloat(); lv2C0.mV.z = 0.0f; lv2C0.mV.w = 0.0f;
    Vector2 lv2C1; lv2C1.mV.x = lav3Corners[1].GetX().GetFloat(); lv2C1.mV.y = lav3Corners[1].GetZ().GetFloat(); lv2C1.mV.z = 0.0f; lv2C1.mV.w = 0.0f;
    Vector2 lv2C2; lv2C2.mV.x = lav3Corners[2].GetX().GetFloat(); lv2C2.mV.y = lav3Corners[2].GetZ().GetFloat(); lv2C2.mV.z = 0.0f; lv2C2.mV.w = 0.0f;

    // Install the zoomed spaces (X360 passes corners[0], corners[2], corners[1]).
    MapTransform::SetZoomedWorldRect(lv2C0, lv2C2, lv2C1);
    MapTransform::SetZoomedViewportRect(MapTransform::GetSatNavViewRect());

    // Per-corner map-texture UVs: unit corner -> world (the corner coord space) ->
    // world-rect-unit (inverse world space). The X360 folds both into one inline
    // matrix (cornerSpace o inv(worldSpace), then Transform's own inverse); composing
    // the two named steps below is the same product applied in the same order.
    // ⭐ [satnav rotation 2026-08-25] CORNER ORDER FIXED (was (C0, C1, C2) -- the map
    // quad's UV space must share the icon space's axes: xAxis = corners[2]-corners[0]
    // (screen right), yAxis = corners[1]-corners[0] (screen down), exactly the
    // SetZoomedWorldRect call above. The old order transposed the map texture under
    // correctly-placed icons. Pinning derivation: BrnMapUtils.cpp SetZoomedWorldRect.
    const Matrix33 lm33Corners = MapTransform::MakeCoordSpaceFromPoints(lv2C0, lv2C2, lv2C1);
    Vector2 lav2Uv[4];
    {
        static const f32 KAF_UNIT[4][2] = { {0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.0f}, {1.0f, 1.0f} };
        for (u32 lu = 0; lu < 4; ++lu)
        {
            Vector2 lv2Unit;
            lv2Unit.mV.x = KAF_UNIT[lu][0];
            lv2Unit.mV.y = KAF_UNIT[lu][1];
            lv2Unit.mV.z = 0.0f;
            lv2Unit.mV.w = 0.0f;
            const Vector2 lv2World = MapTransform::Transform(lv2Unit, lm33Corners);
            lav2Uv[lu] = MapTransform::Transform(
                lv2World, MapTransform::GetWorldSpace(), MapTransform::GetNormalisedSpace());
        }
    }

    // The map-quad colour: mMapQuadColour byte-reversed into the vertex RGBA8 (the same
    // swap RenderSatNavIcon documents; 0xE5FFFFFF -> translucent white).


    // The map quad: the unit square in the renderer's transform space (mTransform maps
    // it onto the on-screen minimap rect), one map-window UV per corner. Strip order
    // TL, BL, TR, BR (X360 vertex build @0x824661A4-0x82466250).
    CgsGraphics::Basic2dColouredTexturedVertex laVerts[4];
    static const f32 KAF_POS[4][2] = { {0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.0f}, {1.0f, 1.0f} };
    for (u32 lu = 0; lu < 4; ++lu)
    {
        laVerts[lu].mv2Pos.x    = KAF_POS[lu][0];
        laVerts[lu].mv2Pos.y    = KAF_POS[lu][1];
        laVerts[lu].mv4Colour   = mMapQuadColour;
        laVerts[lu].mv2Tex0UV.x = lav2Uv[lu].mV.x;
        laVerts[lu].mv2Tex0UV.y = lav2Uv[lu].mV.y;
    }

    // ---- the draw bracket (X360 @0x82466254-0x82466280) ----
    lrCmd.BeginRendering();
    lrCmd.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lrCmd.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    lrCmd.SetTransform(mTransform);

    // Lazy map / mask texture states from the payload textures (X360 @0x82466288 /
    // @0x8246645C; the same real-TextureState fold as InitResources -- see its H3b note).
    if (mpMapTextureState == 0)
        mpMapTextureState = CreatePayloadTextureState(
            mpHeapAllocator, &mMapTextureStateResource, mRenderSatNavEvent.mpMapTexture);
    lrCmd.SetState(mpMapTextureState);

    if (mpMapBlendState == 0)
    {
        renderengine::BlendState::Parameters lParams;
        lParams.maBlendFactor[0] = 0x07060600u;
        lParams.muState4 = 7;
        lParams.mbHasCustomBlendFactors = 1;
        const rw::ResourceDescriptor lDescriptor = renderengine::BlendState::GetResourceDescriptor(lParams);
        mMapBlendStateResource = mpHeapAllocator->DoAllocate(lDescriptor, 0);
        mpMapBlendState = renderengine::BlendState::Initialize(mMapBlendStateResource, lParams);
    }

    if (mpMaskTextureState == 0)
        mpMaskTextureState = CreatePayloadTextureState(
            mpHeapAllocator, &mMaskTextureStateResource, mRenderSatNavEvent.mpMaskTexture);

    // Push the minimap mask over the viewport rect, full mask-texture UV range
    // (X360 builds the {0,0,1,1} uv vector @0x82466524-0x8246654C, then SetMaskRect).
    {
        Vector4 lv4MaskUv;
        lv4MaskUv.Set(0.0f, 0.0f, 1.0f, 1.0f);
        SetMaskRect(lrCmd, mpMaskTextureState, MapTransform::GetSatNavViewRect(), lv4MaskUv);
    }

    // The map quad (prim type 6 == triangle strip, 4 vertices), then the icons, then
    // pop the mask and restore the default states (X360 @0x82466554-0x82466598).
    lrCmd.Render(static_cast<renderengine::PrimitiveType>(6), laVerts, 4);
    RenderIconsForSatNav(lpRendererSet->mpIm2dRenderBuffer);
    lrCmd.PopMask();
    lrCmd.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lrCmd.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    lrCmd.EndRendering();

    if (miSatNavRendererPM >= 0)
        CgsDev::PerfMonCpu::StopMonitor(miSatNavRendererPM);
}

// 0x8245F4D8 -- rebuild the screen-space mTransform from the on-screen viewport
// rectangle, in place. ⭐ H3b: the viewport rect is RECOVERED now (the live
// MapTransform::GetSatNavViewRect() static @0x82FB36A0, HD default {0.778125,
// 0.66527778, 0.93125, 0.86666667}) -- the old "unrecovered input, normalised-device
// default" FLAG body is retired.
//
// ARTIST8245F4D8 maps the viewport into clip space, then applies aspect correction.
void SatNavRenderer::UpdateRendererTransform()
{
    Vector4 lv4SatNavRect = MapTransform::GetSatNavViewRect();
    // The right and up vectors scale the rect's width and height in float: DWARF's call list names two
    // `VecFloat::operator float` conversions, and ARTIST reads each difference back from the stack with `lfs` and
    // multiplies with `fmuls` (0x8245F5FC..0x8245F604, 0x8245F610..0x8245F61C), not with a vector multiply.
    mTransform.Construct(
        rw::math::vpu::Vector2(lv4SatNavRect.GetX() * 2.0f - 1.0f, lv4SatNavRect.GetY() * -2.0f + 1.0f),
        rw::math::vpu::Vector2(2.0f * static_cast<float>(lv4SatNavRect.GetZ() - lv4SatNavRect.GetX()), 0.0f),
        rw::math::vpu::Vector2(0.0f, -2.0f * static_cast<float>(lv4SatNavRect.GetW() - lv4SatNavRect.GetY())),
        0.0f,
        Vector4(0.0f, 0.0f, 0.0f, 0.0f),
        Vector4(1.0f, 1.0f, 1.0f, 1.0f));
    mTransform.TransformByAspectRatio();
}

} // namespace BrnGui
