// BrnSatNavRenderer.cpp -- BrnGui::SatNavRenderer, the GUI custom-render component that
// draws the sat-nav / mini-map event icons and the player route highlight.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Jan-2008). All 13 ledger functions of this
// TU are here. See BrnSatNavRenderer.h for the layout policy.
//
// SOURCE-OF-TRUTH: X360 ARTIST pseudocode + asm is authoritative for behaviour; the DWARF
// (references/DecFIGS/.../BrnSatNavRenderer.h) gives the declaration shapes/names.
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
const f32 SatNavRenderer::KF_CLAMPED_ICON_OFFSET = 0.025f;   // 0x82054E68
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
}

namespace BrnGui
{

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

// 0x82445850
void SatNavRenderer::Destruct()
{
    // The X360 forwards to the base destructor, then resets the display type to the "no
    // display" sentinel.
    CustomRenderComponentInterface::Destruct();
    meIconDisplayType = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0x158 = 5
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
        CGS_ASSERT_AT(lpCacheEvent->mpCachePointer, "lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 430);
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

// 0x82465EC0 -- the per-frame sat-nav draw: install the zoomed view, build the map quad
// (unit square, per-corner map-texture UVs), push the circular mask, draw the quad and
// the icons. Decoded end-to-end from the X360 asm (scratch h3b_dump.txt); the VMX inline
// matrix work is reconstructed through the named MapTransform helpers (same math -- see
// each step's note).
void SatNavRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = lpImRenderers->mpIm2dRenderBuffer;   // cpp:489

    if (mRenderSatNavEvent.mpMapTexture == 0 || mRenderSatNavEvent.mpMaskTexture == 0)
    {
        lpIm2dRenderBuffer->BeginRendering();
        static const renderengine::RGBA32 KC_BACKGROUNDCOLOUR(0.0f, 0.0f, 0.0f, 0.0f);   // cpp:497; ARTIST guard 0x82FB3AD0, value 0x82FB3AC0
        renderengine::ClearColorParameters lClearColor;                                  // cpp:498
        lClearColor.SetColor(KC_BACKGROUNDCOLOUR);
        lpIm2dRenderBuffer->SetClear(lClearColor);
        lpIm2dRenderBuffer->EndRendering();
        return;
    }

    if (miSatNavRendererPM >= 0)
    {
        CgsDev::PerfMonCpu::StartMonitor(miSatNavRendererPM);
    }

    Vector3 lv3CarPosition   = mRenderSatNavEvent.mv3CarPosition;     // cpp:511
    f32     lfMapOrientation = mRenderSatNavEvent.mfCarOrientation;   // cpp:512
    f32     lfCarSpeedMph    = mRenderSatNavEvent.mfCarSpeedMph;      // cpp:513

    // The speed is read from the event here: with the local ARTIST's instruction order is lost from 0x82465FC0 on (one temporary).
    mfZoomLevel = (rw::math::vpu::Clamp(mRenderSatNavEvent.mfCarSpeedMph / 120.0f, 0.0f, 1.0f) + 1.0f) * 700.0f;   // PS3 :515 divides; the reciprocal at 0x82056EDC, 0x8205820C

    Vector3 lv3WorldPos[4];   // cpp:518
    SatNavComponent::GetZoomedCarWorldRect(lv3WorldPos, lv3CarPosition, lfCarSpeedMph, lfMapOrientation, mRenderSatNavEvent.mbRotateMap,
                                           mRenderSatNavEvent.mbUseTrajectory, mRenderSatNavEvent.miZoomLevel);
    MapTransform::SetZoomedWorldRect(MapTransform::Flatten(lv3WorldPos[0]), MapTransform::Flatten(lv3WorldPos[2]), MapTransform::Flatten(lv3WorldPos[1]));
    MapTransform::SetZoomedViewportRect(MapTransform::GetSatNavViewRect());

    // The map texture's coordinates at the corners of the view: from the view's unit square to the world, to the texture's.
    Matrix33 lm33CarSpace;           // cpp:530
    Matrix33 lm33WorldToView;        // cpp:531
    Matrix33 lm33NormalisedToView;   // cpp:532
    Vector2  lv2TexturePos[4];       // cpp:533
    lm33CarSpace = MapTransform::MakeCoordSpaceFromPoints(MapTransform::Flatten(lv3WorldPos[0]), MapTransform::Flatten(lv3WorldPos[2]), MapTransform::Flatten(lv3WorldPos[1]));
    lm33WorldToView = rw::math::vpu::Inverse(lm33CarSpace);
    lm33NormalisedToView = MapTransform::GetWorldSpace() * lm33WorldToView;
    lv2TexturePos[0] = MapTransform::Transform(rw::math::vpu::GetVector2_Zero(), lm33NormalisedToView, MapTransform::GetNormalisedSpace());
    lv2TexturePos[1] = MapTransform::Transform(rw::math::vpu::GetVector2_YAxis(), lm33NormalisedToView, MapTransform::GetNormalisedSpace());
    lv2TexturePos[2] = MapTransform::Transform(rw::math::vpu::GetVector2_XAxis(), lm33NormalisedToView, MapTransform::GetNormalisedSpace());
    lv2TexturePos[3] = MapTransform::Transform(rw::math::vpu::GetVector2_One(), lm33NormalisedToView, MapTransform::GetNormalisedSpace());

    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];   // cpp:540
    for (int i = 0; i < 4; i++)   // cpp:543
    {
        lVertexList[i].mv2Tex0UV.Set(lv2TexturePos[i].X(), lv2TexturePos[i].Y());
    }
    lVertexList[0].mv2Pos.Set(0.0f, 0.0f);
    lVertexList[1].mv2Pos.Set(0.0f, 1.0f);
    lVertexList[2].mv2Pos.Set(1.0f, 0.0f);
    lVertexList[3].mv2Pos.Set(1.0f, 1.0f);
    lVertexList[3].mv4Colour =   // cpp:556
    lVertexList[2].mv4Colour =
    lVertexList[1].mv4Colour =
    lVertexList[0].mv4Colour = mMapQuadColour;

    lpIm2dRenderBuffer->BeginRendering();
    lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    lpIm2dRenderBuffer->SetTransform(mTransform);

    if (mpMapTextureState == 0)
    {
        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(static_cast<renderengine::Texture2D*>(mRenderSatNavEvent.mpMapTexture));
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mMapTextureStateResource = mpHeapAllocator->Allocate(renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpMapTextureState = renderengine::TextureState::Initialize(mMapTextureStateResource, lTextureStateParams);
    }
    lpIm2dRenderBuffer->SetState(mpMapTextureState);

    if (mpMapBlendState == 0)
    {
        renderengine::BlendState::Parameters lBlendStateParams;   // cpp:587
        lBlendStateParams.SetColorWriteEnable(static_cast<renderengine::RenderTargetState::TargetID>(0), true, true, true, false);
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetSource(static_cast<renderengine::RenderTargetState::TargetID>(0), D3DBLEND_ZERO);
        lBlendStateParams.SetOperation(static_cast<renderengine::RenderTargetState::TargetID>(0), D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(static_cast<renderengine::RenderTargetState::TargetID>(0), D3DBLEND_SRCALPHA);
        mMapBlendStateResource = mpHeapAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
        mpMapBlendState = renderengine::BlendState::Initialize(mMapBlendStateResource, lBlendStateParams);
    }

    if (mpMaskTextureState == 0)
    {
        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(static_cast<renderengine::Texture2D*>(mRenderSatNavEvent.mpMaskTexture));
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mMaskTextureStateResource = mpHeapAllocator->Allocate(renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpMaskTextureState = renderengine::TextureState::Initialize(mMaskTextureStateResource, lTextureStateParams);
    }

    BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMaskTextureState, MapTransform::GetSatNavViewRect(),
                        Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One()));
    lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
    RenderIconsForSatNav(lpIm2dRenderBuffer);
    UnsetMaskRect(lpIm2dRenderBuffer);
    lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    lpIm2dRenderBuffer->EndRendering();

    if (miSatNavRendererPM >= 0)
    {
        CgsDev::PerfMonCpu::StopMonitor(miSatNavRendererPM);
    }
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

// 0x8245A1D8
void SatNavRenderer::InitResources()
{
    CGS_ASSERT_AT(muNumResourcesToLoad >= E_SATNAVICON_NUM,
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
        CGS_ASSERT_AT(mapIconTextureStates[liTextureIndex],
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

// 0x82445888 -- the component's CgsID (64-bit content hash). Constant-folded in the asm to
// 0xB6744D9D6FE80000. ⭐ H3b: was a `u32 GetComponentID()` shadow (not the base's GetID
// slot, and truncated); the real override returns the full CgsID.
CgsID SatNavRenderer::GetID() const
{
    return 0xB6744D9D6FE80000ull;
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

        lpSatNavIconInfo->miEventId = lSatNavIconInfo.mLandmarkIndex;   // sign-extended @0x20
        lpSatNavIconInfo->meSatNavIconType = E_SATNAVICON_EVENT_NOTATTEMPTED;
        lpSatNavIconInfo->muEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        lpSatNavIconInfo->mv3Position.SetVector(lSatNavIconInfo.mv3Position.GetVector());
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

// 0x8245F978 -- draw the visible sat-nav icons (those inside the map viewport) plus the closest
// off-screen icon clamped to the viewport edge. Heavily VMX-vectorised on X360; the per-icon
// world->device transform + viewport clamp is reconstructed at the semantic level via MapTransform.
void SatNavRenderer::RenderIconsForSatNav(CgsGraphics::Im2dRenderBuffer* lpRenderBuffer)
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1013);
    CGS_ASSERT_AT(lpRenderBuffer, "lpRenderBuffer", CGS_ARTIST_FILE, 1014);
    CGS_ASSERT_AT(mfZoomLevel != 0.0f, "mfZoomLevel != 0.0f", CGS_ARTIST_FILE, 1015);

    f32     lfInvZoom = 1.0f / mfZoomLevel;
    u32     luIconIndex;
    u32     luClosestIconIndex;
    u32     luCurrentBurningRouteIconIndex;
    u32     luNumRenderedIcons;
    bool    lbFiltered;
    Vector3 lv3Position;
    // Nobody reads these two. DWARF gives their names and types (:1027, :1028); that both start at zero is OUR ASSUMPTION: no build shows a
    // value, and ARTIST's registers at 0x8245FAA0..0x8245FAD8 need both to have one. Allowed by the maintainer for this function alone.
    Vector2 lv2PositionFlattenedWorldSpace(0.0f, 0.0f);
    Vector2 lv2PositionPosScreenSpace(0.0f, 0.0f);
    Vector2 lv2PositionPosNormalised;
    Vector3 lv3PlayerPos = mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition;   // ARTIST 0x8245FA48, before the gate
    f32     lfClosestIconMagnitudeSquared = rw::math::fpu::MAX_FLOAT;          // 0x8204F664, loaded again at the last test
    f32     lfEventStartX;
    f32     lfEventStartY;
    s32     liIconTypeIndex;

    if (mbRenderEventStarts)
    {
        InitSatNavIcons();

        luClosestIconIndex             = muNumberOfSatNavIcons;
        luNumRenderedIcons             = 0;
        luCurrentBurningRouteIconIndex = KU_MAX_SATNAV_ICONS;

        f32 lafIconHalfWidth[E_SATNAVICON_NUM];
        f32 lafIconHalfHeight[E_SATNAVICON_NUM];
        f32 lafMiniIconHalfWidth[E_SATNAVICON_NUM];
        f32 lafMiniIconHalfHeight[E_SATNAVICON_NUM];
        for (liIconTypeIndex = 0; liIconTypeIndex < E_SATNAVICON_NUM; ++liIconTypeIndex)
        {
            lafIconHalfWidth[liIconTypeIndex]      = KAF_ICON_HALFWIDTH_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
            lafIconHalfHeight[liIconTypeIndex]     = KAF_ICON_HALFHEIGHT_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
            lafMiniIconHalfWidth[liIconTypeIndex]  = KAF_MINI_ICON_HALFWIDTH_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
            lafMiniIconHalfHeight[liIconTypeIndex] = KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
        }

        for (luIconIndex = 0; luIconIndex < muNumberOfSatNavIcons; ++luIconIndex)
        {
            // The current car's Burning Route, not yet won, is drawn last, on the map's edge if need be.
            lbFiltered = false;
            if (static_cast<ESatNavEventTypeMiniIconIndex>(maCachedSatNavIcons[luIconIndex].muEventTypeIndex) == E_SATNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE &&
                maCachedSatNavIcons[luIconIndex].meSatNavIconType == E_SATNAVICON_EVENT_NOTATTEMPTED)
            {
                luCurrentBurningRouteIconIndex = luIconIndex;
                lbFiltered = true;
            }

            CGS_ASSERT_AT(luIconIndex < KU_MAX_SATNAV_ICONS, "luIconIndex < KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1080);

            lv3Position = maCachedSatNavIcons[luIconIndex].mv3Position;
            Vector2 lv2ScreenPixelPos = MapTransform::WorldToDevice(lv3Position, false);   // cpp:1085
            lv2PositionPosNormalised = MapTransform::Transform(lv2ScreenPixelPos, MapTransform::GetDeviceSpace(), MapTransform::GetNormalisedSpace());
            Vector4 lv4SatNavRect = MapTransform::GetSatNavViewRect();                     // cpp:1090
            lv2PositionPosNormalised = Vector2((lv2PositionPosNormalised.X() - lv4SatNavRect.X()) / (lv4SatNavRect.Z() - lv4SatNavRect.X()),
                                               (lv2PositionPosNormalised.Y() - lv4SatNavRect.Y()) / (lv4SatNavRect.W() - lv4SatNavRect.Y()));
            lfEventStartX = lv2PositionPosNormalised.X();
            lfEventStartY = lv2PositionPosNormalised.Y();

            if (!lbFiltered)
            {
                if (lfEventStartX >= 0.0f && lfEventStartX <= 1.0f && lfEventStartY >= 0.0f && lfEventStartY <= 1.0f)
                {
                    if (meIconDisplayType == GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS)
                    {
                        RenderSatNavIcon(lfEventStartX, lafMiniIconHalfWidth[maCachedSatNavIcons[luIconIndex].meSatNavIconType],
                                         lfEventStartY, lafMiniIconHalfHeight[maCachedSatNavIcons[luIconIndex].meSatNavIconType],
                                         maCachedSatNavIcons[luIconIndex].meSatNavIconType, maCachedSatNavIcons[luIconIndex].muEventTypeIndex, lpRenderBuffer);
                    }
                    else
                    {
                        RenderSatNavIcon(lfEventStartX, lafIconHalfWidth[maCachedSatNavIcons[luIconIndex].meSatNavIconType],
                                         lfEventStartY, lafIconHalfHeight[maCachedSatNavIcons[luIconIndex].meSatNavIconType],
                                         maCachedSatNavIcons[luIconIndex].meSatNavIconType, maCachedSatNavIcons[luIconIndex].muEventTypeIndex, lpRenderBuffer);
                    }
                    ++luNumRenderedIcons;
                }

                if (lfEventStartX <= KF_CLAMPED_ICON_OFFSET || lfEventStartX >= 1.0f - KF_CLAMPED_ICON_OFFSET || lfEventStartY <= KF_CLAMPED_ICON_OFFSET || lfEventStartY >= 1.0f - KF_CLAMPED_ICON_OFFSET)
                {
                    f32 lfMagnitudeSquared = std::abs(static_cast<f32>(MagnitudeSquared(lv3Position - lv3PlayerPos)));   // cpp:1138
                    if (lfMagnitudeSquared < lfClosestIconMagnitudeSquared)
                    {
                        lfClosestIconMagnitudeSquared = lfMagnitudeSquared;
                        luClosestIconIndex = luIconIndex;
                    }
                }
            }
        }

        // With nothing drawn, the burning route or else the closest icon; otherwise only the burning route.
        if (luNumRenderedIcons == 0 || luCurrentBurningRouteIconIndex != KU_MAX_SATNAV_ICONS)   // PS3 cpp:1152
        {
            bool lbShouldDisplayIcon;   // cpp:1154
            if (luCurrentBurningRouteIconIndex != KU_MAX_SATNAV_ICONS)
            {
                luClosestIconIndex = luCurrentBurningRouteIconIndex;
                lbShouldDisplayIcon = true;
            }
            else
            {
                lbShouldDisplayIcon = (lfClosestIconMagnitudeSquared != rw::math::fpu::MAX_FLOAT);
            }

            if (lbShouldDisplayIcon)
            {
                CGS_ASSERT_AT(luClosestIconIndex < KU_MAX_SATNAV_ICONS, "luClosestIconIndex < KU_MAX_SATNAV_ICONS", CGS_ARTIST_FILE, 1172);

                lv3Position = maCachedSatNavIcons[luClosestIconIndex].mv3Position;
                Vector2 lv2ScreenPixelPos = MapTransform::WorldToDevice(lv3Position, true);    // cpp:1177
                lv2PositionPosNormalised = MapTransform::Transform(lv2ScreenPixelPos, MapTransform::GetDeviceSpace(), MapTransform::GetNormalisedSpace());
                Vector4 lv4SatNavRect = MapTransform::GetSatNavViewRect();                     // cpp:1182
                lv2PositionPosNormalised = Vector2((lv2PositionPosNormalised.X() - lv4SatNavRect.X()) / (lv4SatNavRect.Z() - lv4SatNavRect.X()),
                                                   (lv2PositionPosNormalised.Y() - lv4SatNavRect.Y()) / (lv4SatNavRect.W() - lv4SatNavRect.Y()));
                lfEventStartX = lv2PositionPosNormalised.X();
                lfEventStartY = lv2PositionPosNormalised.Y();

                if (lfEventStartX < KF_CLAMPED_ICON_OFFSET)
                {
                    lfEventStartX = KF_CLAMPED_ICON_OFFSET;
                }
                else if (lfEventStartX > 1.0 - KF_CLAMPED_ICON_OFFSET)   // in double: 0x82057F28 holds 1.0 - 0.025f, not 0.975; the other three limits are single
                {
                    lfEventStartX = 1.0f - KF_CLAMPED_ICON_OFFSET;
                }

                if (lfEventStartY < KF_CLAMPED_ICON_OFFSET)
                {
                    lfEventStartY = KF_CLAMPED_ICON_OFFSET;
                }
                else if (lfEventStartY > 1.0f - KF_CLAMPED_ICON_OFFSET)
                {
                    lfEventStartY = 1.0f - KF_CLAMPED_ICON_OFFSET;
                }

                CGS_ASSERT_STREAM_AT(lfEventStartX < 1.0f && lfEventStartX > 0.0f && lfEventStartY < 1.0f && lfEventStartY > 0.0f,
                                     "Failed to clamp icon to sat nav properly. lfEventStartX = " << lfEventStartX << " lfEventStartY = " << lfEventStartY
                                     << " lv2PositionNormalised" << lv2PositionPosNormalised << "\n", CGS_ARTIST_FILE, 1215);

                if (meIconDisplayType == GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS)
                {
                    RenderSatNavIcon(lfEventStartX, lafMiniIconHalfWidth[maCachedSatNavIcons[luClosestIconIndex].meSatNavIconType],
                                     lfEventStartY, lafMiniIconHalfHeight[maCachedSatNavIcons[luClosestIconIndex].meSatNavIconType],
                                     maCachedSatNavIcons[luClosestIconIndex].meSatNavIconType, maCachedSatNavIcons[luClosestIconIndex].muEventTypeIndex, lpRenderBuffer);
                }
                else
                {
                    RenderSatNavIcon(lfEventStartX, lafIconHalfWidth[maCachedSatNavIcons[luClosestIconIndex].meSatNavIconType],
                                     lfEventStartY, lafIconHalfHeight[maCachedSatNavIcons[luClosestIconIndex].meSatNavIconType],
                                     maCachedSatNavIcons[luClosestIconIndex].meSatNavIconType, maCachedSatNavIcons[luClosestIconIndex].muEventTypeIndex, lpRenderBuffer);
                }
            }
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

    CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 1306);
    CGS_ASSERT_AT(lpRaceEventData, "lpRaceEventData", CGS_ARTIST_FILE, 1307);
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
    CGS_ASSERT_AT(lpRenderBuffer, "lpRenderBuffer", CGS_ARTIST_FILE, 1352);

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
}
