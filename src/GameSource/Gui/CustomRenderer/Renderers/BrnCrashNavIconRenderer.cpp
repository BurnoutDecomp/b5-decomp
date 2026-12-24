// ============================================================================
// BrnCrashNavIconRenderer.cpp -- BrnGui::CrashNavIconRenderer, the CORE half:
// lifecycle (ctor / Construct / Prepare / Release / Destruct / SetRenderEnabled / GetID),
// resources (InitResources / InitEventTypeUvs) and the event drain (RecvEvent).
//
// The RENDER half (RenderComponent + the Render* family, GetNumIcons /
// GetIconInformation / CalculateUVsForIndex / GetActiveIconType / IsIgnoredIcon) lives in
// the sibling TU BrnCrashNavIconRenderer_wK_01.cpp against the SAME header -- see the
// HEADER CONTRACT block at the top of BrnCrashNavIconRenderer.h.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Jan-2008):
//   CrashNavIconRenderer (ctor) @0x827E0B28   Construct        @0x82463520
//   Prepare                     @0x82463848   Release          @0x824470A8
//   Destruct                    @0x824470C8   GetID            @0x824470D8
//   SetRenderEnabled            @0x827E0CA0   RecvEvent        @0x82456168
//   InitResources               @0x8245CD20   InitEventTypeUvs @0x824566F0
//
// SOURCE OF TRUTH: the X360 pseudocode + asm is authoritative for behaviour; the DWARF
// (references/DecFIGS/.../BrnCrashNavIconRenderer.h) gives the declaration shapes/names.
//
// ASSERTS: the console builds several of these through CgsDev::Assert::gpcMessageBuffer +
// StrStream. Per the tree convention they are lowered to CGS_ASSERT with the recovered
// literal expression; the console's own BrnCrashNavIconRenderer.cpp line number is kept in
// a trailing comment (CGS_ASSERT stamps __FILE__/__LINE__ of THIS file).
//
// SEMANTIC-LEVEL SIMD: Construct's Im2dTransform seed is built on the X360 with
// lvx128/vperm/vsldoi/stvx128 into four 16-byte lanes. Those intrinsics have no portable
// PC equivalent, so the four lanes are written by name with the same values (the lane
// contents are unambiguous -- see the comment on the seed).
// ============================================================================

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Gui/CustomRenderer/Renderers/BrnCrashNavIconRenderer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture2d.h"   // renderengine::Texture2D (InitResources' lpTexture)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnCrashNavIconRenderer.cpp"
#include "GameSource/Gui/BrnGuiCache.h"                          // BrnGui::GuiCache (resource pump + GetTime)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // sResourceTuple / GuiEventLoadNotification
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"  // CgsLanguage::LanguageManager
#include "GameShared/GameClasses/Fonts/CgsFont.h"                // CgsResource::Font (macTypefaceFamilyName)
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                   // CgsID
#include "GameShared/GameClasses/Development/Log/CgsLog.h"       // CgsDev::Log / CgsDev::Message
#include <cstring>   // _strnicmp / strlen

// includes folded in from the BrnCrashNavIconRenderer_w*.cpp partfiles (2026-09-15)
#include "GameSource/Gui/BrnGuiWorldDataController.h"      // BrnGui::WorldDataController::GetTotalNumberOfOnlineLandmarks
#include "GameSource/GameState/Progression/BrnProfile.h"   // BrnProgression::ProfileEvent (GetIconInformation)
#include "SharedClasses/Progression/BrnRaceEventData.h"    // BrnProgression::RaceEventData (GetMode / GetEventInstanceId)
#include "GameSource/Gui/SatNav/BrnMapIconManager.h"       // BrnGui::MapIconManager::GetEventIconManager
#include "GameSource/Gui/View/BrnRoadSignIconManager.h"    // BrnGui::RoadSignIcon (RenderRoadSign's bank element -- reached through BrnMapIconManager.h too, named here because this TU dereferences it)
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"          // BrnGui::MapTransform
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"       // CgsGui::AptIm2dRenderBuffer
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h" // Im2dTransformToLogicalPC
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h"  // the shared GUI render states + screen transform
#include "rw/math/fpu/matrix33_operation.h"   // RotatateRect
#include "rw/math/fpu/vector3_operation.h"
#include "GameShared/GameClasses/Gui/View/CgsParticleSystem2d.h"   // CgsGui::ParticleSystem2d::GetRGBA (RenderRoadSign's text colour)
#include "rw/math/fpu/vector2_operation.h"                          // operator* / += / *= on Vector2Template<float> (RenderRoadSign's corners)
#include "rw/math/vpu/vector4_operation.h"                          // GetVector4_One

namespace BrnGui
{
namespace
{
    // -----------------------------------------------------------------------
    // File-local data tables (X360 .rdata / cinit).
    // -----------------------------------------------------------------------

    // DWARF spells RenderRoadSign's corner pairs `Basic2dColouredVertex::Vector2` (the SDK's fpu Vector2Template<float>) and
    // its atlas rects `Vector4` where the call list names rw::math::fpu::Vector4Template<float>.
    typedef CgsGraphics::Basic2dColouredVertex::Vector2 Basic2dVector2;
    typedef rw::math::fpu::Vector4Template<f32>         Basic4dVector4;

    // maResourcesToLoad / muNumResourcesToLoad (DWARF cpp:151 / cpp:164), X360
    // @0x82F25868 (six 8-byte tuples) with the count word immediately after at
    // @0x82F25898 -- which is exactly &maResourcesToLoad[6], and which is what
    // InitResources' ">= E_CRASHNAVICON_NUM" assert reads.
    //
    // The IDS are attested, not guessed: InitResources walks the first TWO tuples for the
    // two icon atlases (the loop's end pointer is the constant-folded &table[2]) and then
    // fetches 206 / 203 / 202 / 235 by literal id, and Prepare's stage-LOAD arm hands the
    // WHOLE six-entry table to GuiCache::EnsureResourcesAreLoaded -- so the six ids the
    // pump is asked for are exactly the six the initialiser consumes. Type 11 is
    // E_GUI_RESOURCETYPE_TEXTURE (GUITEXTURES.BIN), matching every id below:
    //   204 Icons_EventIcon_NotAttempted_Anim   205 Icons_EventIcon_Completed_Anim
    //   206 Icons_CrashNavIcon                  203 MainMapBackgroundMask
    //   202 PreRaceBackgroundMask               235 the road-sign plate atlas
    // The order is the image's (0x82F25868: 204, 205, 206, 235, 202, 203).
    const u32 KU_RESOURCETYPE_TEXTURE = 11u;   // E_GUI_RESOURCETYPE_TEXTURE


    // The five texture ids InitResources fetches by literal.
    const u32 KU_TEXTURE_ID_CRASHNAV_ICONS   = 206u;
    const u32 KU_TEXTURE_ID_BACKGROUND_MASK  = 203u;
    const u32 KU_TEXTURE_ID_PRERACE_MASK     = 202u;
    const u32 KU_TEXTURE_ID_ROAD_SIGNS       = 235u;

    // -----------------------------------------------------------------------
    // Atlas geometry (X360 .rdata flt_8205502C..flt_8205505C, DWARF cpp:29/35/41/47/85/91).
    // Indexed by ECrashNavIconType (0 = not-attempted atlas id 204, 1 = completed id 205).
    //
    // ⚠️ FLAG (values, not algorithm): the .rdata float CONTENTS are not in the symbol
    // export (the data segment is not dumped), so the six pairs below are carried over
    // from the sibling BrnSatNavRenderer's H3b image read of ITS atlas constants. That
    // carry-over is justified -- the sat-nav renderer indexes THE SAME two texture ids
    // (204/205) through the same 2-entry table -- and it is self-consistent with this
    // renderer's own usage (InitEventTypeUvs addresses frame indices up to 11, which needs
    // a 4x4 grid of 64px cells in a 256px page). The INDEXING/zoom algorithm below is
    // X360-proven; only these twelve floats are unverified against this build's .rdata.
    // -----------------------------------------------------------------------

    // DWARF cpp:134 -- the V offset the mini-icon rows sit at inside the same page. The
    // X360 adds this literal to each generated mini-icon V (InitEventTypeUvs @0x824566F0).

    // The event-type column -> atlas frame map InitEventTypeUvs' switch encodes. Columns 4
    // and 5 are DELIBERATELY crossed on the console (column 4 -> frame 6, column 5 ->
    // frame 5); everything else is column + 1.
    const s32 KAI_EVENTTYPE_TO_ICON_FRAME[CrashNavIconRenderer::KU_ICON_EVENT_TYPE_COUNT] =
    { 1, 2, 3, 4, 6, 5, 7, 8, 9, 10, 11 };

    // -----------------------------------------------------------------------
    // Event-type ids the renderer drains (the switch arms of RecvEvent @0x82456168).
    // -----------------------------------------------------------------------
    enum
    {
        KI_EVENT_DRAW_EVENT_ICONS       = 554,  // 0x22A  display type + fade + ignore list
        KI_EVENT_FILTER_EVENT_ICONS     = 557,  // 0x22D  game-mode filter
        KI_EVENT_SET_INSPECTED_ICON     = 558,  // 0x22E  the inspected event id
        KI_EVENT_SET_HOVERED_ICON       = 559,  // 0x22F  the hovered icon triple
        KI_EVENT_MAP_CURSOR_STATUS      = 560,  // 0x230  cursor position / states
        KI_EVENT_MAP_ICON_STATUS        = 561,  // 0x231  the live rival-icon bank
        KI_EVENT_ROAD_SIGN_ICON_STATUS  = 562   // 0x232  the road-sign bank + scale
    };

    // The load-notification request type the console accepts (FONTDATA); the ticker's
    // case-14 arm uses the identical gate.
    const s32 KI_REQUESTTYPE_FONTDATA = 16;

}
CgsGui::sResourceTuple CrashNavIconRenderer::maResourcesToLoad[6] = {
        { 204u, static_cast<CgsGui::ResourceRequestTypes>(KU_RESOURCETYPE_TEXTURE) },
        { 205u, static_cast<CgsGui::ResourceRequestTypes>(KU_RESOURCETYPE_TEXTURE) },
        { 206u, static_cast<CgsGui::ResourceRequestTypes>(KU_RESOURCETYPE_TEXTURE) },
        { 235u, static_cast<CgsGui::ResourceRequestTypes>(KU_RESOURCETYPE_TEXTURE) },
        { 202u, static_cast<CgsGui::ResourceRequestTypes>(KU_RESOURCETYPE_TEXTURE) },
        { 203u, static_cast<CgsGui::ResourceRequestTypes>(KU_RESOURCETYPE_TEXTURE) },
    };
u32 CrashNavIconRenderer::muNumResourcesToLoad = 6u;   // dword_82F25898

const f32 CrashNavIconRenderer::KAF_TEXTURE_WIDTH[2] = { 256.0f, 256.0f };   // flt_8205502C
const f32 CrashNavIconRenderer::KAF_TEXTURE_HEIGHT[2] = { 256.0f, 256.0f };   // flt_82055034
const f32 CrashNavIconRenderer::KAF_ICON_WIDTH[2] = {  64.0f,  64.0f };   // flt_8205503C
const f32 CrashNavIconRenderer::KAF_ICON_HEIGHT[2] = {  64.0f,  64.0f };   // flt_82055044
// The half extents in world units are the screen ratios times the map extent; ARTIST computes them in four start-up initializers
// (0x82C51C38 / C70 / CA8 / CE0, slots 0x82CD0AE0..0x82CD0AEC; 3000.0 at 0x82058954, 2500.0 at 0x820550BC).
f32 CrashNavIconRenderer::KAF_ICON_HALFWIDTH_SCREENSPACE[2] = { 0.025f, 0.025f };   // :53 0x82F25C14
f32 CrashNavIconRenderer::KAF_ICON_HALFHEIGHT_SCREENSPACE[2] = { 0.04444444552f, 0.04444444552f };   // :59 0x82F25BD4
f32 CrashNavIconRenderer::KAF_ICON_HALFWIDTH_WORLDSIZE[2] = { KAF_ICON_HALFWIDTH_SCREENSPACE[0] * 3000.0f, KAF_ICON_HALFWIDTH_SCREENSPACE[1] * 3000.0f };   // :67 0x82058954, writes 0x82FB36F8
f32 CrashNavIconRenderer::KAF_ICON_HALFHEIGHT_WORLDSIZE[2] = { KAF_ICON_HALFHEIGHT_SCREENSPACE[0] * 3000.0f, KAF_ICON_HALFHEIGHT_SCREENSPACE[1] * 3000.0f };   // :73 0x82058954, writes 0x82FB3710
const f32 CrashNavIconRenderer::KAF_MINI_ICON_WIDTH[2] = {  32.0f,  32.0f };   // flt_82055054
const f32 CrashNavIconRenderer::KAF_MINI_ICON_HEIGHT[2] = {  32.0f,  32.0f };   // flt_8205505C
f32 CrashNavIconRenderer::KAF_MINI_ICON_HALFWIDTH_SCREENSPACE[2] = { 0.0125f, 0.0125f };   // :97 0x82F25BCC
f32 CrashNavIconRenderer::KAF_MINI_ICON_HALFHEIGHT_SCREENSPACE[2] = { 0.02222222276f, 0.02222222276f };   // :103 0x82F25C34
f32 CrashNavIconRenderer::KAF_MINI_ICON_HALFWIDTH_WORLDSIZE[2] = { KAF_MINI_ICON_HALFWIDTH_SCREENSPACE[0] * 2500.0f, KAF_MINI_ICON_HALFWIDTH_SCREENSPACE[1] * 2500.0f };   // :111 0x820550BC, writes 0x82FB3718
f32 CrashNavIconRenderer::KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE[2] = { KAF_MINI_ICON_HALFHEIGHT_SCREENSPACE[0] * 2500.0f, KAF_MINI_ICON_HALFHEIGHT_SCREENSPACE[1] * 2500.0f };   // :117 0x820550BC, writes 0x82FB3700
const f32 CrashNavIconRenderer::KF_MINI_ICON_TEXTURE_OFFSET = 0.75f;


// ---------------------------------------------------------------------------
// @0x827E0B28 -- the C++ constructor. On the console this is entirely compiler-generated:
// it installs the class vtable (off_820D0034), default-constructs the five renderengine
// resource descriptors (five 5-dword zero runs, one of them a 2-iteration loop over
// maIconResources), marks the Array<u32,5> unconstructed (`stw -1, 0x144`), and runs the
// ten embedded CrashNavMapIcon constructors (eight rivals at +0x1D0 stride 0x1F0, two
// start/finish icons at +0x1160) -- which is what installs off_820CEB64 / off_820CEB40 /
// off_82072F8C into each icon's three vtable slots.
//
// Nothing here is hand-written game logic: on the host the compiler emits the icon
// sub-object constructions and the vtable itself, so the body only has to reproduce the
// two zero-seeds the console's generated ctor performs on POD members.
// ---------------------------------------------------------------------------
// CrashNavIconRenderer::CrashNavIconRenderer is implicit: DWARF BrnCrashNavIconRenderer.h:97 lists no declaration line.
    // `stw r5(-1), 0x144(r3)` -- the Array<u32,5> count word starts on the KI_UNCONSTRUCTED sentinel; the
    // member's own constructor (Array<T,N>::Array(), DWARF CgsArray.h:52) stores it, so no explicit call is
    // written (it stored the word a second time). Construct() below flips it to 0 before the Appends.

// ---------------------------------------------------------------------------
// @0x82463520 -- Construct. Chains the base, seeds the whole record, builds the five
// online start-points to ignore, constructs the road-sign table and the text object, and
// finally seeds the screen-space text transform.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::Construct()
{
    CustomRenderComponentInterface::Construct();

    mePrepareStage = E_PREPARESTAGE_START;   // stw 0, 0x54
    meReleaseStage = E_RELEASESTAGE_DONE;    // stw 1, 0x58 -- nothing to release yet

    // `stw r11(0), 0x80(r31)` @0x82463554 -- the one word of the 48-byte mRenderMainMapEvent
    // the console seeds; the rest is overwritten wholesale by the first event 223.
    // ⭐ MEMBER CORRECTED 2026-08-29 (FIX2). This mapped to mbIsActive, but with
    // GuiEventRenderMainMap's committed layout (mv4MapRect +0x60, mv4ViewRect +0x70) the byte
    // at +0x80 is mpActiveTextures and mbIsActive is +0x8C -- the byte RenderIcons reads for
    // its half-alpha arm and which the console never seeds here. As written, a live POINTER
    // member was left as ctor garbage while an unrelated flag got zeroed.
    mRenderMainMapEvent.mpActiveTextures = 0;

    mpGuiCache                   = 0;   // 0x90
    mpHeapAllocator              = 0;   // 0x94
    mpBackgroundMaskTextureState = 0;   // 0xB0
    mpPreRaceMaskTextureState    = 0;   // 0xC8
    mpIconsTextureState          = 0;   // 0x110
    mpRoadSignsTextureState      = 0;   // 0x128

    maIconResources[0] = rw::Resource();
    maIconResources[1] = rw::Resource();

    mapIconTextureStates[0] = 0;   // 0xF4
    mapIconTextureStates[1] = 0;   // 0xF8

    // stw 5, 0x12C -- "no icon set displayed" until an event 554 arrives.
    meIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT;

    // stw 6, 0x3034 -- the game-mode filter's "no filter" seed (RaceEventData::EModeType).
    meGameModeFilter = 6;

    mbRenderEventStarts = false;   // stb 0, 0x34A4

    // The four big UV tables: the console zeroes the FIRST FIVE (u,v) pairs of each with
    // `std r30` (0x3038/0x3040/0x3048/0x3050/0x3058 and the matching runs at +0x30E8 /
    // +0x3198 / +0x3248). It does NOT clear the remaining 17 entries of each table --
    // InitEventTypeUvs overwrites all 22 before the first draw. Reproduced store-for-store.
    for (s32 li = 0; li < 5; ++li)
    {
        mav2IconUvTopLeft[0][li].x     = 0.0f;  mav2IconUvTopLeft[0][li].y     = 0.0f;
        mav2IconUvBottomLeft[0][li].x  = 0.0f;  mav2IconUvBottomLeft[0][li].y  = 0.0f;
        mav2IconUvTopRight[0][li].x    = 0.0f;  mav2IconUvTopRight[0][li].y    = 0.0f;
        mav2IconUvBottomRight[0][li].x = 0.0f;  mav2IconUvBottomRight[0][li].y = 0.0f;
    }

    mbOldTypeFading          = false;                                          // stb 0, 0x34A5
    meFadingIconDisplayType  = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT; // stw 5, 0x34A8
    mfIconFadeStartTime      = 0.0f;                                           // stfs f31, 0x34AC
    mfIconFadeEndTime        = 0.0f;                                           // stfs f31, 0x34B0

    muInspectedEventID = 0;   // stw 0, 0x148

    // The two 24-byte hover records (std/std/stw/stw at +0x150.. and +0x168..).
    mHoveredEventIcon.mHoveredDriveThroughID = 0;
    mHoveredEventIcon.mHoveredPlayerID       = 0;
    mHoveredEventIcon.muHoveredEventID       = 0;
    mHoveredEventIcon.mpcHoveredRoadName     = 0;
    mHoveredEventIconLastFrame.mHoveredDriveThroughID = 0;
    mHoveredEventIconLastFrame.mHoveredPlayerID       = 0;
    mHoveredEventIconLastFrame.muHoveredEventID       = 0;
    mHoveredEventIconLastFrame.mpcHoveredRoadName     = 0;

    miSelectedIndex           = 0;      // stw 0,    0x180
    mfHoveredIconScaleFactor  = 1.0f;   // stfs f30, 0x184
    mfHoveredIconScaleEndTime = 0.0f;   // stfs f31, 0x188
    mfHoveredIconGrowing      = false;  // stb  0,   0x18C
    mfPlayerIconPulseScale    = 1.0f;   // stfs f30, 0x190
    mfPlayerIconPulseEndTime  = 0.0f;   // stfs f31, 0x194

    // BrnGui::RoadSignList::Construct(this + 0x154C) -- the 65-entry authored table.
    mRoadSignList.Construct();

    mRoadSignIconStatus.mpRoadSignIcons = 0;   // stw 0, 0x1544
    mpTextRenderer                      = 0;   // stw 0, 0x3030

    // CgsGraphics::TextObject::Construct(this + 0x2FB4, 0, 0) -- no alternate colours.
    mTextObject.Construct(0, 0);

    // `stvx128 v0(zero), r31, 0x1A0` clears the cursor record's leading 16-byte lane, then
    // the two state words are seeded. (mfCursorScaleFactor at +0x1C0 is NOT written by the
    // console's Construct -- see the header note.)
    mGuiEventMapCursorStatus.mv2Position.SetZero();
    mGuiEventMapCursorStatus.miDisplayState   = 2;   // stw 2, 0x1B0
    mGuiEventMapCursorStatus.miAnimationState = 4;   // stw 4, 0x1B4

    mGuiEventMapIconStatus.liNumberOfIcons = 0;   // stw 0, 0x1C8
    mGuiEventMapIconStatus.lpSatNavIcons   = 0;   // stw 0, 0x1C4

    // The five online start-point event ids the crash-nav map must never draw an icon for
    // (`stw 0, 0x144` = Array::Construct, then five int_5_::Append calls with the literals
    // 0x514F4 / 0x54B50 / 0x54B51 / 0x54C6E / 0x74AC0).
    mOnlineStartpointsToIgnore.Construct();
    mOnlineStartpointsToIgnore.Append(333044);   // 0x000514F4
    mOnlineStartpointsToIgnore.Append(346960);   // 0x00054B50
    mOnlineStartpointsToIgnore.Append(346961);   // 0x00054B51
    mOnlineStartpointsToIgnore.Append(347246);   // 0x00054C6E
    mOnlineStartpointsToIgnore.Append(477888);   // 0x00074AC0

    // ---- the text transform seed (X360 @0x82463744..0x82463830) ---------------------
    // Four 16-byte lanes are built on the stack and stored to this+0x10/+0x20/+0x30/+0x40
    // (mOriginXYZ / mRightUp / mColourShift / mColourScale), then TransformByAspectRatio
    // folds the display aspect in. The lane contents are unambiguous:
    //   +0x00 origin       (-1, 1, 0, 0)                 flt_820037C8 = -1.0, f30 = 1.0
    //   +0x10 right/up     (0.0015625, -0.0027777778, 0, 0)
    //                      flt_8203A474 = 1/640, flt_8203A478 = -1/360 -- i.e. the
    //                      1280x720 logical screen -> NDC basis (x/640 - 1, 1 - y/360).
    //                      The vperm/vsldoi pair merges lane 0 of one temp with lane 1 of
    //                      the other; that is the ONLY merge producing a usable basis.
    //   +0x20 colour shift (0, 0, 0, 0)
    //   +0x30 colour scale (1, 1, 1, 1)
    mTextTransform.mOriginXYZ.Set(-1.0f, 1.0f, 0.0f, 0.0f);
    // 82463810/1C vperm masks CDA350/CDA3C0 then82463828 vsldoi8:
    // {right.x,right.y,up.x,up.y} = {1/640,0,0,-1/360}.
    mTextTransform.mRightUp.Set(0.0015625f, 0.0f, 0.0f, (-0.0027777778f));
    mTextTransform.mColourShift.SetZero();
    mTextTransform.mColourScale.Set(1.0f, 1.0f, 1.0f, 1.0f);
    mTextTransform.TransformByAspectRatio();
}

// ---------------------------------------------------------------------------
// @0x82463848 -- the staged bring-up the CustomRendererManager pumps each frame.
// Returns true only once the whole chain is done.
// ---------------------------------------------------------------------------
bool CrashNavIconRenderer::Prepare(CgsGui::GuiEventQueueSmall* lpOutputEventQueue,
                                   rw::IResourceAllocator* lpHeapAllocator,
                                   rw::IResourceAllocator* lpTextureAllocator)
{
    (void)lpTextureAllocator;   // the console never latches the texture allocator here

    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mpHeapAllocator = lpHeapAllocator;   // stw r5, 0x94
        CGS_ASSERT_AT(lpOutputEventQueue != 0, "lpOutputEventQueue", CGS_ARTIST_FILE, 288);   // console line 288
        mpOutputEventQueue = lpOutputEventQueue;   // stw r4, 0x98
        mePrepareStage     = E_PREPARESTAGE_LOAD;
        return false;

    case E_PREPARESTAGE_LOAD:
        // The console tests the cache pointer first and falls through to "not ready" when
        // it is still null -- an assert here would fire every frame before the cache bind.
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
        meIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT;   // stw 5, 0x12C
        return true;

    default:
        // The console streams "Unhandled prepare stage <n> in CrashNavIconRenderer::Prepare"
        // through StrStream; lowered to the static message (console line 321).
        CGS_FAIL_STREAM_AT("Unhandled prepare stage " << mePrepareStage << " in CrashNavIconRenderer::Prepare\n", CGS_ARTIST_FILE, 321);
        return false;
    }
}

// ---------------------------------------------------------------------------
// @0x824470A8 -- Release. Drops the cache + allocator bindings and parks the display type.
// Four instructions on the console; it does NOT chain the base.
// ---------------------------------------------------------------------------
bool CrashNavIconRenderer::Release()
{
    mpGuiCache        = 0;   // stw 0, 0x90
    mpHeapAllocator   = 0;   // stw 0, 0x94
    meIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT;   // stw 5, 0x12C
    return true;
}

// ---------------------------------------------------------------------------
// @0x824470C8 -- Destruct. A single store; the console does not chain the (empty) base.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::Destruct()
{
    meIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT;   // stw 5, 0x12C
}

// ---------------------------------------------------------------------------
// @0x824470D8 -- the component's CgsID, constant-folded in the asm:
//   lis 0x5BCA / ori 0xAE62 / sldi 32 / oris 0x1C55 / ori 0x22EF
// ---------------------------------------------------------------------------
CgsID CrashNavIconRenderer::GetID() const
{
    return 0x5BCAAE621C5522EFull;
}

// ---------------------------------------------------------------------------
// The two DWARF overrides recovered 2026-08-29 (FIX2) from the component vtable
// off_820D0034 (the ctor @0x827E0B28 names it), read out of the raw image. Neither had an
// addressable ledger symbol because BOTH slots are ICF-folded leaves shared with other
// classes -- which is exactly why the header-first pass could not see them, and why they
// must be recovered from the vtable rather than from func_index. See the slot map in
// BrnCrashNavIconRenderer.h.
//
// Update -- vtable slot 6 -> 0x8284CB38, whose four bytes are `4E 80 00 20` == a bare
// `blr`. An EMPTY body, folded together with this class's own StartFade (slot 11) and
// ClearFadeState (slot 12). Reproduced as written: nothing to do per frame. The
// hover / pulse animation members this class owns are advanced inside the Render* bodies
// that read them (RenderEventIcon / RenderCursor / RenderDriveThrough / RenderRivals), not
// from here -- so the animation is frame-driven by drawing, on the console too.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::Update()
{
    // The original Construct seeds only this record's pointer. Copy its object
    // representation; the scale is read only when a real bank has been published.
}

// ---------------------------------------------------------------------------
// GetRenderLayer -- vtable slot 8 -> 0x82C296C8, whose eight bytes are
// `38 60 00 01 / 4E 80 00 20` == `li r3,1 ; blr`. The crash-nav map furniture draws in
// LAYER 1, not layer 2 like BrnInGameMessageRenderer / BrnBoostBarRenderer.
//
// This is the same numeric value as the base default, so declaring it changes no behaviour
// today -- but the DWARF declares the override, the slot is a distinct (ICF'd) body, and
// leaving it undeclared is what let the header claim "no opinion" about a value that
// BrnCustomRenderer.cpp:599 gates every draw on.
// ---------------------------------------------------------------------------
CgsGui::eCustomRenderLayer CrashNavIconRenderer::GetRenderLayer() const
{
    return CgsGui::E_CUSTOMRENDERLAYER_1;
}

// ---------------------------------------------------------------------------
// @0x827E0CA0 -- SetRenderEnabled. Beyond the base flag it RESETS the hover/selection
// state so a renderer that is switched back on does not draw a stale highlight.
//
// NOTE for the record: Hex-Rays renders the two `std r11` at +0x150/+0x158 as
// `*(result + 336) = 0x400000000LL`. That is a misread -- r11 is `li r11,0` two
// instructions earlier and every clearing store below uses it; the ONLY non-zero store is
// `stw r10,0x1B4` with `li r10,4`.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::SetRenderEnabled(bool lbRenderEnabled)
{
    mbRenderEnabled = lbRenderEnabled;   // stb r4, 4(r3)

    mHoveredEventIcon.mHoveredDriveThroughID = 0;   // std r11, 0x150
    mHoveredEventIcon.mHoveredPlayerID       = 0;   // std r11, 0x158
    mHoveredEventIcon.mpcHoveredRoadName     = 0;   // stw r11, 0x164
    mHoveredEventIcon.muHoveredEventID       = 0;   // stw r11, 0x160

    mGuiEventMapIconStatus.liNumberOfIcons = 0;     // stw r11, 0x1C8
    mGuiEventMapIconStatus.lpSatNavIcons   = 0;     // stw r11, 0x1C4
    mRoadSignIconStatus.mpRoadSignIcons    = 0;     // stw r11, 0x1544

    mGuiEventMapCursorStatus.miAnimationState = 4;  // stw r10(=4), 0x1B4
}

// ---------------------------------------------------------------------------
// @0x8245CD20 -- InitResources. Creates the six texture states the renderer draws with,
// in the console's order (the two icon atlases, the crash-nav icon page, the UV tables,
// then the two masks and the road-sign page).
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::InitResources()
{
    CGS_ASSERT_AT(muNumResourcesToLoad >= static_cast<u32>(E_CRASHNAVICON_NUM),
               "muNumResourcesToLoad >= E_CRASHNAVICON_NUM", CGS_ARTIST_FILE, 621);   // console line 621

    // DWARF BrnCrashNavIconRenderer.cpp:623..:625, declared after the assert: the index, the texture and ONE parameters
    // block at function scope (ARTIST 0x8245CD7C..0x8245CDE4 constructs it once after the assert and before the loop;
    // each texture then sets it again).
    s32 liTextureIndex;
    renderengine::Texture2D* lpTexture;
    renderengine::TextureState::Parameters lTextureStateParams;

    // The loop's console bound is the constant-folded end pointer &maResourcesToLoad[2],
    // i.e. exactly E_CRASHNAVICON_NUM entries -- NOT muNumResourcesToLoad.
    for (liTextureIndex = 0; liTextureIndex < E_CRASHNAVICON_NUM; ++liTextureIndex)
    {
        lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(maResourcesToLoad[liTextureIndex].muId));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 631);   // console line 631

        // DWARF's setters; ARTIST stores the texture, both filters, then the two address modes
        // (0x8245CE2C..0x8245CE40).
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
                   "mapIconTextureStates[liTextureIndex]", CGS_ARTIST_FILE, 642);   // console line 642
    }

    lpTexture = static_cast<renderengine::Texture2D*>(mpGuiCache->GetLoadedResource(KU_TEXTURE_ID_CRASHNAV_ICONS));
    CGS_ASSERT_AT(lpTexture != 0, "lpTexture != NULL", CGS_ARTIST_FILE, 647);   // console line 647
    lTextureStateParams.SetTexture(lpTexture);
    lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mIconsTextureStateResource = mpHeapAllocator->Allocate(
        renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
    mpIconsTextureState = renderengine::TextureState::Initialize(mIconsTextureStateResource, lTextureStateParams);
    CGS_ASSERT_AT(mpIconsTextureState != 0, "mpIconsTextureState", CGS_ARTIST_FILE, 658);   // console line 658

    // The console fills the UV tables here, BETWEEN the icon page and the masks.
    InitEventTypeUvs();

    lpTexture = static_cast<renderengine::Texture2D*>(mpGuiCache->GetLoadedResource(KU_TEXTURE_ID_BACKGROUND_MASK));
    CGS_ASSERT_AT(lpTexture != 0, "lpTexture != NULL", CGS_ARTIST_FILE, 665);   // console line 665
    lTextureStateParams.SetTexture(lpTexture);
    lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mBackgroundMaskTextureStateResource = mpHeapAllocator->Allocate(
        renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
    mpBackgroundMaskTextureState =
        renderengine::TextureState::Initialize(mBackgroundMaskTextureStateResource, lTextureStateParams);
    CGS_ASSERT_AT(mpBackgroundMaskTextureState != 0, "mpBackgroundMaskTextureState", CGS_ARTIST_FILE, 676);   // line 676

    lpTexture = static_cast<renderengine::Texture2D*>(mpGuiCache->GetLoadedResource(KU_TEXTURE_ID_PRERACE_MASK));
    CGS_ASSERT_AT(lpTexture != 0, "lpTexture != NULL", CGS_ARTIST_FILE, 680);   // console line 680
    lTextureStateParams.SetTexture(lpTexture);
    lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mPreRaceMaskTextureStateResource = mpHeapAllocator->Allocate(
        renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
    mpPreRaceMaskTextureState =
        renderengine::TextureState::Initialize(mPreRaceMaskTextureStateResource, lTextureStateParams);
    CGS_ASSERT_AT(mpPreRaceMaskTextureState != 0, "mpPreRaceMaskTextureState", CGS_ARTIST_FILE, 691);   // line 691

    lpTexture = static_cast<renderengine::Texture2D*>(mpGuiCache->GetLoadedResource(KU_TEXTURE_ID_ROAD_SIGNS));
    CGS_ASSERT_AT(lpTexture != 0, "lpTexture != NULL", CGS_ARTIST_FILE, 694);   // console line 694
    lTextureStateParams.SetTexture(lpTexture);
    lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mRoadSignsTextureStateResource = mpHeapAllocator->Allocate(
        renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
    mpRoadSignsTextureState =
        renderengine::TextureState::Initialize(mRoadSignsTextureStateResource, lTextureStateParams);
    CGS_ASSERT_AT(mpRoadSignsTextureState != 0, "mpRoadSignsTextureState", CGS_ARTIST_FILE, 705);   // line 705
}

// ---------------------------------------------------------------------------
// @0x824566F0 -- InitEventTypeUvs. Fills the four big UV corner tables (2 icon-type rows x
// KU_ICON_EVENT_TYPE_COUNT event-type columns) and the four mini-icon tables (2 x 6) from
// the atlas geometry.
//
// The console body is a straight cell walk over a uniform grid: for each icon-type row the
// column's atlas FRAME index comes from the switch (KAI_EVENTTYPE_TO_ICON_FRAME), the frame
// is split into (atlasRow, atlasCol) by the page's columns-per-row, and the four corners
// fall out as (col * w/W, row * h/H) .. plus one cell. The mini-icon pass uses the frame
// index directly and pushes every V down by KF_MINI_ICON_TEXTURE_OFFSET.
//
// (The X360 export of this function carries "local variable allocation has failed"; the
// arithmetic above is nonetheless unambiguous -- the four destination pointers are
// this+0x3038 / +0x30E8 / +0x3198 / +0x3248 stepped by 8 per column and 88 per row, and the
// mini pass writes this+0x32F8 / +0x3358 / +0x33B8 / +0x3418 stepped by 8. The two integer
// divides carry the console's `twllei/twlgei` divide-by-zero and overflow traps, which are
// compiler-inserted PPC guards with no PC equivalent.)
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::InitEventTypeUvs()
{
    for (s32 liIconType = 0; liIconType < E_CRASHNAVICON_NUM; ++liIconType)
    {
        const f32 lfInvTextureWidth  = 1.0f / KAF_TEXTURE_WIDTH[liIconType];
        const f32 lfInvTextureHeight = 1.0f / KAF_TEXTURE_HEIGHT[liIconType];
        const f32 lfCellWidth        = KAF_ICON_WIDTH[liIconType];
        const f32 lfCellHeight       = KAF_ICON_HEIGHT[liIconType];
        // `(int)(KAF_TEXTURE_WIDTH / KAF_ICON_WIDTH)` -- the console truncates the float
        // ratio to an int and divides the frame index by it.
        const s32 liColumnsPerRow    = static_cast<s32>(KAF_TEXTURE_WIDTH[liIconType] / lfCellWidth);

        for (u32 luColumn = 0; luColumn < KU_ICON_EVENT_TYPE_COUNT; ++luColumn)
        {
            const s32 liFrame    = KAI_EVENTTYPE_TO_ICON_FRAME[luColumn];
            const s32 liAtlasRow = liFrame / liColumnsPerRow;
            const s32 liAtlasCol = liFrame % liColumnsPerRow;

            const f32 lfU0 = static_cast<f32>(liAtlasCol) * lfCellWidth  * lfInvTextureWidth;
            const f32 lfV0 = static_cast<f32>(liAtlasRow) * lfCellHeight * lfInvTextureHeight;
            const f32 lfU1 = lfU0 + lfCellWidth  * lfInvTextureWidth;
            const f32 lfV1 = lfV0 + lfCellHeight * lfInvTextureHeight;

            mav2IconUvTopLeft    [liIconType][luColumn].x = lfU0;
            mav2IconUvTopLeft    [liIconType][luColumn].y = lfV0;
            mav2IconUvBottomLeft [liIconType][luColumn].x = lfU0;
            mav2IconUvBottomLeft [liIconType][luColumn].y = lfV1;
            mav2IconUvTopRight   [liIconType][luColumn].x = lfU1;
            mav2IconUvTopRight   [liIconType][luColumn].y = lfV0;
            mav2IconUvBottomRight[liIconType][luColumn].x = lfU1;
            mav2IconUvBottomRight[liIconType][luColumn].y = lfV1;
        }
    }

    for (s32 liIconType = 0; liIconType < E_CRASHNAVICON_NUM; ++liIconType)
    {
        const f32 lfInvTextureWidth  = 1.0f / KAF_TEXTURE_WIDTH[liIconType];
        const f32 lfInvTextureHeight = 1.0f / KAF_TEXTURE_HEIGHT[liIconType];
        const f32 lfCellWidth        = KAF_MINI_ICON_WIDTH[liIconType];
        const f32 lfCellHeight       = KAF_MINI_ICON_HEIGHT[liIconType];
        const s32 liColumnsPerRow    = static_cast<s32>(KAF_TEXTURE_WIDTH[liIconType] / lfCellWidth);

        for (s32 liColumn = 0; liColumn < E_CRASHNAVICON_EVENTTYPE_MINI_INDEX_COUNT; ++liColumn)
        {
            // The mini pass indexes the atlas by the mini-icon index directly (no remap).
            const s32 liAtlasRow = liColumn / liColumnsPerRow;
            const s32 liAtlasCol = liColumn % liColumnsPerRow;

            const f32 lfU0 = static_cast<f32>(liAtlasCol) * lfCellWidth  * lfInvTextureWidth;
            const f32 lfV0 = static_cast<f32>(liAtlasRow) * lfCellHeight * lfInvTextureHeight;
            const f32 lfU1 = lfU0 + lfCellWidth  * lfInvTextureWidth;
            const f32 lfV1 = lfV0 + lfCellHeight * lfInvTextureHeight;

            // Every generated V is pushed into the mini-icon band of the same page.
            mav2MiniIconUvTopLeft    [liIconType][liColumn].x = lfU0;
            mav2MiniIconUvTopLeft    [liIconType][liColumn].y = lfV0 + KF_MINI_ICON_TEXTURE_OFFSET;
            mav2MiniIconUvBottomLeft [liIconType][liColumn].x = lfU0;
            mav2MiniIconUvBottomLeft [liIconType][liColumn].y = lfV1 + KF_MINI_ICON_TEXTURE_OFFSET;
            mav2MiniIconUvTopRight   [liIconType][liColumn].x = lfU1;
            mav2MiniIconUvTopRight   [liIconType][liColumn].y = lfV0 + KF_MINI_ICON_TEXTURE_OFFSET;
            mav2MiniIconUvBottomRight[liIconType][liColumn].x = lfU1;
            mav2MiniIconUvBottomRight[liIconType][liColumn].y = lfV1 + KF_MINI_ICON_TEXTURE_OFFSET;
        }
    }
}

// ---------------------------------------------------------------------------
// @0x82456168 -- RecvEvent. The renderer's whole input surface: the GuiCache bind, the
// road-sign font adopt, the per-frame map view record, and the five crash-nav status
// payloads the map screen publishes on channel 41.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventType)
{
    {
        static s32 saiSeen[8] = { 0 };
        s32 liSlot = -1;
        switch (liEventType)
        {
        case KI_EVENT_RENDER_MAIN_MAP:       liSlot = 0; break;
        case KI_EVENT_DRAW_EVENT_ICONS:      liSlot = 1; break;
        case KI_EVENT_FILTER_EVENT_ICONS:    liSlot = 2; break;
        case KI_EVENT_MAP_CURSOR_STATUS:     liSlot = 3; break;
        case KI_EVENT_MAP_ICON_STATUS:       liSlot = 4; break;
        case KI_EVENT_ROAD_SIGN_ICON_STATUS: liSlot = 5; break;
        case KI_EVENT_GUI_CACHE:             liSlot = 6; break;
        default: break;
        }
    }
    switch (liEventType)
    {
    case KI_EVENT_GUI_CACHE:
    {
        // The payload carries a NATIVE-WIDTH cache pointer on this host; a word-0 read
        // would truncate it to 32 bits (the SatNavRenderer H3b boot-AV lesson). Typed read.
        GuiCache* const* lppCache = reinterpret_cast<GuiCache* const*>(lpEvent);
        CGS_ASSERT_STREAM_AT(*lppCache != 0, "Invalid GUI cache pointer", CGS_ARTIST_FILE, 380);   // console line 380
        mpGuiCache = *lppCache;   // stw, 0x90
        break;
    }

    case KI_EVENT_LOAD_NOTIFICATION:
    {
        // Adopt the road-sign font. The console's assert text names the ticker
        // ("InGameMessageRenderer::RecvEvent") -- a copy-paste in the shipped source that
        // is reproduced verbatim (console line 491).
        const CgsGui::GuiEventLoadNotification* lpcNotification =
            reinterpret_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        CGS_ASSERT_STREAM_AT(lpcNotification != 0 && lpcNotification->mResourceHandle.mpResourceMemory != 0,
    "Invalid resource data sent InGameMessageRenderer::RecvEvent", CGS_ARTIST_FILE, 491);
        if (lpcNotification == 0)
            break;
        if (static_cast<s32>(lpcNotification->meRequestType) != KI_REQUESTTYPE_FONTDATA)
            break;   // `lwz r11,8(r31); cmpwi 0x10; bne default`

        CgsResource::SafeResourceHandle<CgsResource::Font> lFont;
        lFont.mpResourceMemory = lpcNotification->mResourceHandle.mpResourceMemory;
        lFont.mpSourceEntry    = lpcNotification->mResourceHandle.mpSourceEntry;
        CGS_ASSERT_AT(lFont.mpResourceMemory != 0,
                   "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 497);   // console line 497
        if (lFont.mpResourceMemory == 0)
            break;

        CgsResource::Font* lpFont = static_cast<CgsResource::Font*>(lFont);
        const char* lpcFontName = lpFont->macTypefaceFamilyName;   // the console's Font+336 read

        // While the renderer still has NO font, adopt the language default (the console
        // compares the loaded typeface family against LanguageManager::GetDefaultFont()).
        // HasDefaultFont() gate: PC-only -- PrepareDefaultFont is unreconstructed, so an
        // unconditional GetDefaultFont() fires its own assert on every early font load
        // (the ticker's precedent, BrnInGameMessageRenderer.cpp).
        if (mTextObject.mpFont.mpResourceMemory == 0 && mpLanguageManager != 0 &&
            mpLanguageManager->HasDefaultFont())
        {
            const char* lpcDefault = mpLanguageManager->GetDefaultFont();
            if (lpcDefault != 0 &&
                _strnicmp(lpcFontName, lpcDefault, std::strlen(lpcDefault)) == 0)
            {
                mTextObject.mpFont = lFont;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "CrashNavIconRenderer: using default font " << lpcFontName << "\n";
                }
            }
        }

        // ...and always prefer the dedicated road-sign face when it arrives. ARTIST
        // compares the first 11 characters against "B5EACONDISS"
        // (DWARF KAC_ROAD_SIGN_FONT_NAME, char[12]).
        if (_strnicmp(lpcFontName, "B5EACONDISS", 11) == 0)
        {
            mTextObject.mpFont = lFont;
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "CrashNavIconRenderer: using font " << lpcFontName << "\n";
            }
        }
        break;
    }

    case KI_EVENT_RENDER_MAIN_MAP:
        // ARTIST 0x82456460..0x8245646C: memcpy(this + 0x60, event, 0x30) -- the same copy MainMapRenderer::RecvEvent
        // (0x82449F58) makes; on the 32-bit native tree the 48-byte record has no widened pointer to truncate.
        memcpy(&mRenderMainMapEvent, lpEvent, 0x30);
        break;

    case KI_EVENT_DRAW_EVENT_ICONS:
    {
        const GuiEventDrawEventIcons* lpcDrawIcons =
            reinterpret_cast<const GuiEventDrawEventIcons*>(lpEvent);

        // Early-out when nothing about the icon pass changed.
        if (lpcDrawIcons->GetDrawIcons() == mbRenderEventStarts &&
            lpcDrawIcons->GetDisplayType() == meIconDisplayType)
        {
            break;
        }

        // A positive fade time starts a cross-fade from the CURRENT display type. When the
        // renderer is currently parked on COUNT ("nothing shown") the console fades from
        // the INCOMING type instead, so the first reveal fades in rather than snapping.
        if (lpcDrawIcons->GetFadeTime() > 0.0f)
        {
            mbOldTypeFading = true;                               // stb 1, 0x34A5
            const f32 lfNow = mpGuiCache->GetTime();
            mfIconFadeStartTime = lfNow;                          // stfs, 0x34AC
            mfIconFadeEndTime   = lpcDrawIcons->GetFadeTime() + lfNow;   // stfs, 0x34B0

            GuiEventDrawEventIcons::EIconDisplayType leFadingFrom = meIconDisplayType;
            if (leFadingFrom == GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT)
                leFadingFrom = lpcDrawIcons->GetDisplayType();
            meFadingIconDisplayType = leFadingFrom;               // stw, 0x34A8
        }

        mbRenderEventStarts = lpcDrawIcons->GetDrawIcons();       // stb, 0x34A4
        meIconDisplayType   = lpcDrawIcons->GetDisplayType();     // stw, 0x12C
        lpcDrawIcons->GetIgnoreIcons(mauIconsToIgnore, &miNumIconsToIgnore); // +0x3478 / +0x34A0
        break;
    }

    case KI_EVENT_FILTER_EVENT_ICONS:
    {
        // DWARF lpFilterEventIcons (cpp:428): the mode word into +0x3034.
        const GuiEventFilterEventIcons* lpFilterEventIcons =
            reinterpret_cast<const GuiEventFilterEventIcons*>(lpEvent);
        meGameModeFilter = lpFilterEventIcons->meModeToFilter;
        break;
    }

    case KI_EVENT_SET_INSPECTED_ICON:
    {
        // DWARF lpInspectedEventIcon (cpp:436): the id word into +0x148.
        const GuiEventSetInspectedEventIcon* lpInspectedEventIcon =
            reinterpret_cast<const GuiEventSetInspectedEventIcon*>(lpEvent);
        muInspectedEventID = lpInspectedEventIcon->muInspectedEventID;
        break;
    }

    case KI_EVENT_SET_HOVERED_ICON:
    {
        const GuiEventSetHoveredEventIcon* lpcHovered =
            reinterpret_cast<const GuiEventSetHoveredEventIcon*>(lpEvent);

        // The console's guard (@0x8245656C..0x824565B8) is a three-way "at most one of
        // them may be set" test over the drive-through id, the rival/player id and the
        // event id; it fires when two or more are non-zero. Written as the count the
        // branch lattice computes.
        {
            const s32 liActiveHovers =
                ((lpcHovered->mHoveredDriveThroughID != 0) ? 1 : 0) +
                ((lpcHovered->mHoveredPlayerID       != 0) ? 1 : 0) +
                ((lpcHovered->muHoveredEventID       != 0) ? 1 : 0);
            CGS_ASSERT_STREAM_AT(liActiveHovers <= 1,
    "Invalid icon hover state - cannot hover over two icon types at once.", CGS_ARTIST_FILE, 451); // line 451
        }

        // The console copies three doublewords (its whole 24-byte record) into +0x150;
        // typed assignment carries the host-width road-name pointer too.
        mHoveredEventIcon = *lpcHovered;
        break;
    }

    case KI_EVENT_MAP_CURSOR_STATUS:
        CGS_ASSERT_AT(lpEvent != 0, "lpMapCursorStatus", CGS_ARTIST_FILE, 461);   // console line 461
        if (lpEvent != 0)
        {
            // Four doublewords into +0x1A0 on the console == the whole record.
            mGuiEventMapCursorStatus = *reinterpret_cast<const GuiEventMapCursorStatus*>(lpEvent);
        }
        break;

    case KI_EVENT_MAP_ICON_STATUS:
        CGS_ASSERT_AT(lpEvent != 0, "lpMapIconStatus", CGS_ARTIST_FILE, 471);   // console line 471
        if (lpEvent != 0)
        {
            // Two words into +0x1C4 (bank pointer + count).
            mGuiEventMapIconStatus = *reinterpret_cast<const GuiEventMapIconStatus*>(lpEvent);
        }
        break;

    case KI_EVENT_ROAD_SIGN_ICON_STATUS:
        CGS_ASSERT_AT(lpEvent != 0, "lRoadSignIconStatus", CGS_ARTIST_FILE, 481);   // console line 481
        if (lpEvent != 0)
        {
            // Two words into +0x1544 (bank pointer + scale factor).
            mRoadSignIconStatus = *reinterpret_cast<const GuiEventRoadSignIconStatus*>(lpEvent);
        }
        break;

    default:
        break;
    }
}

} // namespace BrnGui

// ============================================================================
// FOLDED FROM BrnCrashNavIconRenderer_wK_01.cpp (wave K) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnCrashNavIconRenderer_wK_01.cpp -- BrnGui::CrashNavIconRenderer, the RENDER half.
//
// Partner TU of BrnCrashNavIconRenderer.cpp (the CORE half: ctor / Construct / Prepare /
// Release / Destruct / RecvEvent / GetID / SetRenderEnabled / InitResources /
// InitEventTypeUvs). Both compile against the SAME committed header -- see the HEADER
// CONTRACT block at the top of BrnCrashNavIconRenderer.h.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Jan-2008):
//   RenderComponent      @0x8246AE38   RenderIcons         @0x8246A410
//   RenderEventIcon      @0x8245D210   RenderCursor        @0x8245D8C0
//   RenderQuad           @0x8245DB90   RotatateRect        @0x8245DD28
//   RenderDriveThroughs  @0x82469038   RenderDriveThrough  @0x824639F8
//   RenderRoadSigns      @0x824692D8   RenderStartFinish   @0x82465210
//   RenderRivals         @0x82465468   GetNumIcons         @0x82456C68
//
//   GetIconInformation   @0x82456D80   RenderRoadSign      @0x82463E78
//
// ---------------------------------------------------------------------------
// THE DRAW TARGET, and the SatNav-311 trap the brief names
// ---------------------------------------------------------------------------
// Every Render* below takes CgsGraphics::ImRenderBuffer<Basic2dColouredTexturedVertex>*,
// resolved from the ImRendererSet exactly as BrnBoostBarRenderer.cpp's ResolveBoostBarBuffer
// and BrnSatNavRenderer.cpp's RenderComponent already do. The console reaches it as
// `*lpRendererSet` then `+ 4`; that `+ 4` IS CgsGui::AptIm2dRenderBuffer::mCommandBuffer,
// so on this host it is reached BY NAME. Nothing in this TU applies an X360 byte offset to
// a host object: every member read below is a named field. (The SatNav H3b 311 defect was
// exactly the opposite -- a raw console offset re-applied on the 64-bit gate.)
//
// TWO consequences of the host width that this TU reproduces deliberately:
//  * mRivalIcons / mStartFinishIcons / mGuiEventMapIconStatus.lpSatNavIcons are walked with
//    array indexing and named CrashNavMapIcon methods. On the console the element is the
//    0x1F0-byte GUI component and the icon subobject sits at element+0x90 (hence the
//    RenderRivals `this + 608` vs the RenderDriveThroughs `this + 464` pair, 0x90 apart) --
//    a distinction that does not survive to the host and must not be re-introduced.
//  * every packed vertex colour goes through PackVertexColour/UnpackConsoleColour below,
//    never a raw u32 store: the console's word is big-endian [r][g][b][a] and the host
//    vertex is the little-endian struct RGBA8 {r,g,b,a}. (Same convention
//    BrnBoostBarRenderer.cpp's PackBillboardDiffuse note cites this function for.)
//
// SEMANTIC-LEVEL SIMD: RenderEventIcon's coordinate-space build and RenderQuad's colour
// pack are hand-vectorised VMX128 on the console (lvx128/vperm/vrlimi128/vmaddfp/vmulfp128
// /fctidz). Those have no portable PC equivalent, so they are reconstructed at the semantic
// level through the named MapTransform helpers and named struct fields -- the policy
// rw/math/vpu/types.h states and BrnMapUtils.cpp / BrnSatNavRenderer.cpp already follow.
//
// ASSERTS are lowered to CGS_ASSERT with the recovered expression; the console's own
// BrnCrashNavIconRenderer.cpp line number rides in a trailing comment (CGS_ASSERT stamps
// __FILE__/__LINE__ of THIS file).
// ============================================================================

namespace BrnGui
{
// ---------------------------------------------------------------------------
// ⚠️ PRE-EXISTING ODR FORK -- why SetMaskRect is declared here instead of included.
//
// Its declaration's home is GameSource/Gui/BrnCustomRendererManager.h, which is what this
// TU wants to include (BrnBoostBarRenderer.cpp does exactly that). But that header pulls
// GameSource/Gui/CustomRenderer/Renderers/BrnNetworkPlayerImageRenderer.h, whose line 75
// re-defines `BrnGui::GuiEventNetworkPlayerImage` -- a type whose canonical home is
// GameSource/Gui/BrnGuiDemangledEventTypes.h:172, which THIS TU already pulls (through
// BrnCrashNavIconRenderer.h, for GuiEventSetHoveredEventIcon id 559). Including both is a
// hard C2011. The fork is not mine and pre-dates this wave: GameBridgeGameStateToX.cpp:56,
// GameBridgeGameStateToX_EventFlowGuiEvents.cpp:65-81 and GameBridgeWorldToGui.cpp:37 all
// record it, and the second of those already names the fix ("remove the
// GuiEventNetworkPlayerImage fork from BrnNetworkPlayerImageRenderer.h:75") -- which needs
// the demangled home to grow the real {NetworkTexture*, s32} shape first, and is a
// network-player-image wave, not a crash-nav one.
//
// A FUNCTION declaration is not a type fork: the signature below is copied verbatim from
// BrnCustomRendererManager.h:235 and links against the one body in BrnCustomRenderer.cpp
// (X360 @0x82450D28). Replace it with the include the moment the type fork is retired.
// ---------------------------------------------------------------------------
void SetMaskRect(CgsGraphics::ImRenderBuffer<CgsGraphics::Basic2dColouredTexturedVertex>& lrCmd,
                 const renderengine::TextureState* lpMaskTextureState,
                 const Vector4& lv4Rect, const Vector4& lv4MaskUv);

namespace
{
    // -----------------------------------------------------------------------
    // Device (1280x720) -> normalised screen. The console keeps these two as
    // FUNCTION-LOCAL statics with a lazy first-use guard word, one pair per render
    // function: RenderDriveThrough (flt_82FB382C/3830, guard dword_82FB3834),
    // RenderStartFinish (flt_82FB39E4/39E8, guard dword_82FB39EC), RenderRivals
    // (flt_82FB3AA8/3AAC, guard dword_82FB3AB0) and RenderRoadSign (flt_82FB39C8/39CC,
    // guard dword_82FB39D0). The VALUES are recovered -- they are stored by the guarded
    // init arm inside the function bodies themselves, so unlike the .rdata floats below
    // they are not a data-segment read. Hoisted to one file-local pair: the guards are a
    // compiler-generated first-use latch over a constant, with no observable ordering.
    // -----------------------------------------------------------------------

    // -----------------------------------------------------------------------
    // The icon zoom band. RenderIcons @0x8246A4E8-0x8246A524:
    //   lfIconScale   = 3500 / mfZoomLevel                         (flt_82058790 == 1/3500)
    //   lfInvZoomBand = 1 / clamp(mfZoomLevel, 3500, 5500)         (flt_8205878C / flt_82058788)
    // flt_8205878C is already committed as 3500.0f elsewhere in the tree
    // (VehiclePhysics.cpp KF_CRASH_SCRUB_MASS names the same .rdata word).
    // -----------------------------------------------------------------------

    // -----------------------------------------------------------------------
    // ⭐ RECOVERED 2026-08-29 (FIX2) -- dword_82055064[6], GetIconInformation's OFFLINE-events
    // "event mode -> MINI-icon column" remap. Read store-for-store out of the raw image
    // (file offset = VA - 0x82000000, big-endian): 0x82055064 = { 3, 1, 5, 4, 2, 4 }.
    //
    // Indexed by BrnProgression::RaceEventData::EModeType and answering an
    // ECrashNavEventTypeMiniIconIndex, which is what makes the six values legible:
    //   E_MODE_RACE(0)          -> 3 = MINI_INDEX_RACE
    //   E_MODE_ROAD_RAGE(1)     -> 1 = MINI_INDEX_ROADRAGE
    //   E_MODE_STUNT_ATTACK(2)  -> 5 = MINI_INDEX_STUNT
    //   E_MODE_SURVIVOR(3)      -> 4 = MINI_INDEX_MARKEDMAN
    //   E_MODE_BURNING_ROUTE(4) -> 2 = MINI_INDEX_BURNINGROUTE
    //   E_MODE_PURSUIT(5)       -> 4 = MINI_INDEX_MARKEDMAN
    // -- every entry lands inside E_CRASHNAVICON_EVENTTYPE_MINI_INDEX_COUNT (6), which is the
    // independent check that the table was read at the right address and the right width.
    //
    // It is byte-identical to the sat-nav twin dword_82054E48, already committed as
    // BrnSatNavRenderer.cpp's KAU_EVENTTYPE_TO_ICONROW; both were re-read from the image for
    // this note, so this is a measurement of two tables, not a copy of one.
    // -----------------------------------------------------------------------
    const u32 KAU_EVENTMODE_TO_MINI_ICON_COLUMN[6] = { 3, 1, 5, 4, 2, 4 };

    // The console moves an icon record's position with ONE whole-register `lvx128`/`stvx128`
    // pair, so all four lanes travel; the host types are distinct (Vector4 lane in, Vector3
    // out), and the copy is spelled out rather than cast so every lane travels.
    inline void CopyPositionLane(Vector3& lrv3Out, const Vector4& lrv4Lane)
    {
        lrv3Out.SetVector(lrv4Lane.GetVector());
    }

    // Remaining packed colour and normalized geometry, measured in the image.
    const u32 KU_ICON_BASE_COLOUR              = 0xFFFFFFFFu;   // dword_82F25BC8
    // Read big-endian from the ARTIST image, 0x82F25C48..0x82F25C84.
    // These are authored normalized extents/offsets, not a 32-pixel derivation.

    // -----------------------------------------------------------------------
    // RECOVERED function-local statics (their init arms are in the function bodies, so
    // these ARE image values -- no FLAG). Grouped here so each render function reads as
    // the console's own straight-line code.
    // -----------------------------------------------------------------------

    // RenderCursor @0x8245D8C0 (flt_82FB3770..377C, guard dword_82FB3780).
    const f32 KAF_CURSOR_UV[4] = { 0.0f, 0.0f, 0.515625f, 0.515625f };

    // RenderStartFinish @0x82465210 (flt_82FB39D4..39E0, guard dword_82FB39EC). Device
    // pixels: a 64x64 quad nudged up-left off the marker's own device position.

    // RenderRivals @0x82465468 (flt_82FB3AA0/3AA4, guard dword_82FB3AB0).

    // The hover grow/shrink timing the three hover paths share (RenderEventIcon
    // @0x8245D2xx, RenderDriveThrough @0x82463Bxx, RenderRivals @0x824656xx and
    // RenderCursor all inline the same two literals). DWARF h:371/372 names them
    // KF_SELECTED_GROW_TIME / KF_SELECTED_SHRINK_TIME; the reciprocals 4.0 and 10.0 are
    // what the console actually multiplies by.

    // ---- small shared helpers (all X360-inlined) ---------------------------

    f32 Clamp01_CrashNavIconRenderer(f32 lfValue)
    {
        if (lfValue < 0.0f) return 0.0f;
        if (lfValue > 1.0f) return 1.0f;
        return lfValue;
    }

    // The console's `fctidz` + low-byte read of a 0..255 float lane.
    u8 ColourLaneToByte(f32 lfLane)
    {
        f32 lfScaled = lfLane;
        if (lfScaled < 0.0f) lfScaled = 0.0f;
        if (lfScaled > 1.0f) lfScaled = 1.0f;
        return static_cast<u8>(static_cast<s32>(lfScaled * 255.0f));
    }

    // RenderQuad's colour pack, isolated. The console clamps v1 to [0,1], multiplies by
    // the all-255 vector at unk_8305A950, truncates each lane and shuffles the four bytes
    // so the stored word is big-endian [x][y][z][w] -- i.e. memory order r,g,b,a. On the
    // host that memory order IS struct RGBA8, so the shuffle folds away and the lanes are
    // assigned by name.
    CgsGraphics::RGBA8 PackVertexColour(const Vector4& lrv4Colour)
    {
        return CgsGraphics::RGBA8(ColourLaneToByte(lrv4Colour.GetX().GetFloat()),
                                  ColourLaneToByte(lrv4Colour.GetY().GetFloat()),
                                  ColourLaneToByte(lrv4Colour.GetZ().GetFloat()),
                                  ColourLaneToByte(lrv4Colour.GetW().GetFloat()));
    }

    // The inverse fold for RenderIcons' packed event-icon colour word, which travels as a
    // raw u32 (dword_82F25BC8 with its low byte rewritten) and lands straight in the four
    // vertices. Console memory order is [r][g][b][a] with `a` in the low byte of the word.
    CgsGraphics::RGBA8 UnpackConsoleColour(u32 luColour)
    {
        return CgsGraphics::RGBA8(static_cast<u8>(luColour >> 24), static_cast<u8>(luColour >> 16),
                                  static_cast<u8>(luColour >> 8), static_cast<u8>(luColour));
    }

    CgsGraphics::Basic2dColouredVertex::Vector2 MakeV2_CrashNavIconRenderer(f32 lfX, f32 lfY)
    {
        CgsGraphics::Basic2dColouredVertex::Vector2 lv2;
        lv2.x = lfX;
        lv2.y = lfY;
        return lv2;
    }

    Vector4 MakeV4_CrashNavIconRenderer(f32 lfX, f32 lfY, f32 lfZ, f32 lfW)
    {
        return Vector4(lfX, lfY, lfZ, lfW);
    }

    // The console's opaque-white quad colour: `vspltisw v0,1` + `vcfsx`/`vcsxwfp128`,
    // i.e. the splatted 1.0 vector every RenderQuad call site but RenderRivals passes.
    Vector4 OpaqueWhite()
    {
        return MakeV4_CrashNavIconRenderer(1.0f, 1.0f, 1.0f, 1.0f);
    }

    // Resolve the 2D command buffer out of the renderer set. Identical to
    // BrnBoostBarRenderer.cpp's ResolveBoostBarBuffer and BrnSatNavRenderer.cpp's inline
    // read: the console's `v4 = *a2` is the AptIm2dRenderBuffer and its `v4 + 4` is that
    // object's mCommandBuffer, so on the host both collapse to this named member.
    CgsGraphics::Im2dRenderBuffer*
    ResolveCrashNavBuffer(CgsGui::ImRendererSet* lpRendererSet)
    {
        if (lpRendererSet == 0)
            return 0;
        CgsGui::AptIm2dRenderBuffer* lpAptBuffer =
            *reinterpret_cast<CgsGui::AptIm2dRenderBuffer* const*>(lpRendererSet);
        return lpAptBuffer;
    }

    // RenderStartFinish's two atlas rects (flt at sp; literals in the body).
    const Basic4dVector4 KAV4_STARTFINISH_UV_START( 0.25f, 0.5f, 0.5f,  0.75f );   // IconState 51 0x82054E9C 0x82004018
    const Basic4dVector4 KAV4_STARTFINISH_UV_FINISH( 0.5f,  0.5f, 0.75f, 0.75f );   // IconState 52 0x82004018

    // The drive-through icon's static screen nudge: flt_82FB37E4 == 0.0125f
    // * -0.5, flt_82FB37E8 == 0 (the guarded init arm computes the first from the .rdata
    // half-width, so it inherits that constant's FLAG and nothing more).
}
const f32 CrashNavIconRenderer::KF_SELECTED_GROW_TIME = 0.25f;   // 1/4.0
const f32 CrashNavIconRenderer::KF_SELECTED_SHRINK_TIME = 0.1f;   // 1/10.0


// ---------------------------------------------------------------------------
// @0x8245DD28 -- RotatateRect (DWARF spelling, sic; cpp:2747). Rotate the axis-aligned screen rect
// {x0,y0,x1,y1} about its own centre by lfRotationInRadians and emit the four corners in
// the buffer's strip order: TL, BL, TR, BR.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RotatateRect(Basic4dVector4 lv4InputRect, f32 lfRotationInRadians,
                                        CgsGraphics::Basic2dColouredVertex::Vector2& lv2TopLeft,
                                        CgsGraphics::Basic2dColouredVertex::Vector2& lv2BottomLeft,
                                        CgsGraphics::Basic2dColouredVertex::Vector2& lv2TopRight,
                                        CgsGraphics::Basic2dColouredVertex::Vector2& lv2BottomRight)
{
    typedef rw::math::fpu::Vector3Template<f32> Vector3;

    f32 lfCosRotation = rw::math::fpu::Cos(lfRotationInRadians);   // DWARF cpp:2749
    f32 lfSinRotation = rw::math::fpu::Sin(lfRotationInRadians);   // DWARF cpp:2750
    rw::math::fpu::Matrix33Template<f32> lm33Rotation =            // DWARF cpp:2752
    {
        lfCosRotation, lfSinRotation, 0.0f,
        -lfSinRotation, lfCosRotation, 0.0f,
        0.0f, 0.0f, 1.0f
    };

    Vector3 lv3OriginOffsets(lv4InputRect.X(), lv4InputRect.Y(), 0.0f);   // DWARF cpp:2754
    Vector3 lv3Position((lv4InputRect.Z() - lv3OriginOffsets.X()) * 0.5f + lv3OriginOffsets.X(),
                        (lv4InputRect.W() - lv3OriginOffsets.Y()) * 0.5f + lv3OriginOffsets.Y(), 0.0f);   // DWARF cpp:2755

    Vector3 lv3TopLeftOrigin(lv4InputRect.X() - lv3Position.X(), lv4InputRect.Y() - lv3Position.Y(), 0.0f);       // DWARF cpp:2757
    Vector3 lv3BottomLeftOrigin(lv4InputRect.X() - lv3Position.X(), lv4InputRect.W() - lv3Position.Y(), 0.0f);    // DWARF cpp:2758
    Vector3 lv3TopRightOrigin(lv4InputRect.Z() - lv3Position.X(), lv4InputRect.Y() - lv3Position.Y(), 0.0f);      // DWARF cpp:2759
    Vector3 lv3BottomRightOrigin(lv4InputRect.Z() - lv3Position.X(), lv4InputRect.W() - lv3Position.Y(), 0.0f);   // DWARF cpp:2760

    Vector3 lv3TopLeftRotated = lv3TopLeftOrigin * lm33Rotation;            // DWARF cpp:2762
    Vector3 lv3BottomLeftRotated = lv3BottomLeftOrigin * lm33Rotation;      // DWARF cpp:2763
    Vector3 lv3TopRightRotated = lv3TopRightOrigin * lm33Rotation;          // DWARF cpp:2764
    Vector3 lv3BottomRightRotated = lv3BottomRightOrigin * lm33Rotation;    // DWARF cpp:2765

    Vector3 lv3TopLeft = lv3TopLeftRotated + lv3Position;            // DWARF cpp:2767
    Vector3 lv3BottomLeft = lv3BottomLeftRotated + lv3Position;      // DWARF cpp:2768
    Vector3 lv3TopRight = lv3TopRightRotated + lv3Position;          // DWARF cpp:2769
    Vector3 lv3BottomRight = lv3BottomRightRotated + lv3Position;    // DWARF cpp:2770

    lv2TopLeft = Basic2dVector2(lv3TopLeft.X(), lv3TopLeft.Y());
    lv2BottomLeft = Basic2dVector2(lv3BottomLeft.X(), lv3BottomLeft.Y());
    lv2TopRight = Basic2dVector2(lv3TopRight.X(), lv3TopRight.Y());
    lv2BottomRight = Basic2dVector2(lv3BottomRight.X(), lv3BottomRight.Y());
}

// ---------------------------------------------------------------------------
// @0x8245DB90 -- RenderQuad. Four screen-space corners + one UV RECT {u0,v0,u1,v1} + one
// 0..1 colour -> a four-vertex triangle strip through the bound texture/blend states.
//
// The vertex/UV pairing is X360-verbatim (@0x8245DBB8-0x8245DC50):
//   v0 = TL, uv (u0,v0)   v1 = BL, uv (u0,v1)   v2 = TR, uv (u1,v0)   v3 = BR, uv (u1,v1)
// Primitive type 6 == triangle strip, the same literal every 2D quad in the tree submits.
//
// ⭐ PARAMETER ORDER CORRECTED 2026-08-29 (FIX2) to the DWARF row (h:575): colour 6th BY
// VALUE, then the two states, then the UV rect LAST. See the header for the register proof.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderQuad(Im2dCommandBuffer* lpRenderBuffer,
                                      const CgsGraphics::Basic2dColouredVertex::Vector2& lrv2TopLeft,
                                      const CgsGraphics::Basic2dColouredVertex::Vector2& lrv2BottomLeft,
                                      const CgsGraphics::Basic2dColouredVertex::Vector2& lrv2TopRight,
                                      const CgsGraphics::Basic2dColouredVertex::Vector2& lrv2BottomRight,
                                      Vector4 lv4Colour,
                                      const renderengine::TextureState* lpTextureState,
                                      const renderengine::BlendState* lpBlendState,
                                      const Basic4dVector4& lrv4UvRect)
{
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];   // DWARF cpp:2710

    // DWARF call list: eight Vector2Template::Set (a position and a UV per corner), then ParticleSystem2d::GetRGBA /
    // rw::RGBA::RGBA / RGBA8::RGBA8 once each -- the colour is one chained assignment of that one conversion (ARTIST
    // 0x8245DC58..0x8245DCE4 packs it once and stores the word into the four vertices).
    lVertexList[0].mv2Pos.Set(lrv2TopLeft.x, lrv2TopLeft.y);
    lVertexList[0].mv2Tex0UV.Set(lrv4UvRect.X(), lrv4UvRect.Y());
    lVertexList[1].mv2Pos.Set(lrv2BottomLeft.x, lrv2BottomLeft.y);
    lVertexList[1].mv2Tex0UV.Set(lrv4UvRect.X(), lrv4UvRect.W());
    lVertexList[2].mv2Pos.Set(lrv2TopRight.x, lrv2TopRight.y);
    lVertexList[2].mv2Tex0UV.Set(lrv4UvRect.Z(), lrv4UvRect.Y());
    lVertexList[3].mv2Pos.Set(lrv2BottomRight.x, lrv2BottomRight.y);
    lVertexList[3].mv2Tex0UV.Set(lrv4UvRect.Z(), lrv4UvRect.W());
    lVertexList[3].mv4Colour = lVertexList[2].mv4Colour = lVertexList[1].mv4Colour = lVertexList[0].mv4Colour =
        renderengine::RGBA8(CgsGui::ParticleSystem2d::GetRGBA(lv4Colour));

    lpRenderBuffer->SetState(lpTextureState);   // X360 Basic2dColouredTexturedVertex_::SetState
    lpRenderBuffer->SetState(lpBlendState);     // X360 sub_82458EC0
    lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
}

// ---------------------------------------------------------------------------
// DWARF cpp:2797 -- CalculateUVsForIndex. The atlas cell walk InitEventTypeUvs (core half)
// and RenderEventIcon both inline on the console: split liIndex into (row, column) by the
// page's columns-per-row and emit that cell's four corner UVs.
//
// The core half open-codes the same walk inside InitEventTypeUvs (which is where the X360
// actually inlines it); this out-of-line copy exists because the DWARF declares it and the
// header carries the declaration.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::CalculateUVsForIndex(s32 liIndex,
                                                CgsGraphics::Basic2dColouredVertex::Vector2& lrv2TopLeft,
                                                CgsGraphics::Basic2dColouredVertex::Vector2& lrv2BottomLeft,
                                                CgsGraphics::Basic2dColouredVertex::Vector2& lrv2TopRight,
                                                CgsGraphics::Basic2dColouredVertex::Vector2& lrv2BottomRight,
                                                f32 lfTextureWidth, f32 lfTextureHeight,
                                                f32 lfIconWidth, f32 lfIconHeight)
{
    // The console truncates the float ratio to an int and divides the frame index by it.
    const s32 liColumnsPerRow = static_cast<s32>(lfTextureWidth / lfIconWidth);
    const s32 liAtlasRow      = (liColumnsPerRow != 0) ? (liIndex / liColumnsPerRow) : 0;
    const s32 liAtlasCol      = (liColumnsPerRow != 0) ? (liIndex % liColumnsPerRow) : 0;

    const f32 lfInvW = 1.0f / lfTextureWidth;
    const f32 lfInvH = 1.0f / lfTextureHeight;

    const f32 lfU0 = static_cast<f32>(liAtlasCol) * lfIconWidth  * lfInvW;
    const f32 lfV0 = static_cast<f32>(liAtlasRow) * lfIconHeight * lfInvH;
    const f32 lfU1 = lfU0 + lfIconWidth  * lfInvW;
    const f32 lfV1 = lfV0 + lfIconHeight * lfInvH;

    lrv2TopLeft     = MakeV2_CrashNavIconRenderer(lfU0, lfV0);
    lrv2BottomLeft  = MakeV2_CrashNavIconRenderer(lfU0, lfV1);
    lrv2TopRight    = MakeV2_CrashNavIconRenderer(lfU1, lfV0);
    lrv2BottomRight = MakeV2_CrashNavIconRenderer(lfU1, lfV1);
}

// ---------------------------------------------------------------------------
// h:512 -- GetActiveIconType. The display type every icon pass keys off: while a cross-fade
// is running the FADING type wins, otherwise the live one. The console inlines this at the
// head of GetNumIcons (@0x82456C68) and GetIconInformation (@0x82456D80) as the identical
// `if (mbOldTypeFading == 1) ... else ...` pair.
// ---------------------------------------------------------------------------
GuiEventDrawEventIcons::EIconDisplayType CrashNavIconRenderer::GetActiveIconType() const
{
    if (mbOldTypeFading == true)   // cmplwi 1 @0x82456C78
        return meFadingIconDisplayType;
    return meIconDisplayType;
}

// ---------------------------------------------------------------------------
// h:536 -- IsIgnoredIcon. Linear scan of the event's own ignore list (RenderIcons
// @0x8246A770-0x8246A7A8: the loop bound is re-read from miNumIconsToIgnore every
// iteration, reproduced).
// ---------------------------------------------------------------------------
bool CrashNavIconRenderer::IsIgnoredIcon(u32 luEventId) const
{
    for (s32 li = 0; li < miNumIconsToIgnore; ++li)
    {
        if (mauIconsToIgnore[li] == luEventId)
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// @0x82456C68 -- GetNumIcons. How many event icons the ACTIVE display type has.
// ---------------------------------------------------------------------------
u32 CrashNavIconRenderer::GetNumIcons() const
{
    switch (GetActiveIconType())
    {
    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS:
        return mpGuiCache->GetNumProfileEvents();

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS:
        return mpGuiCache->GetNumEventStarts();

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS:
    {
        // The console clamps to the 2D icon bank's capacity (EventIconManager's own
        // KI_MAX_2DEVENTICONS == 175, the literal in the asm).
        s32 liCount = mpGuiCache->GetWorldDataController()->GetTotalNumberOfOnlineLandmarks();
        if (liCount >= EventIconManager::KI_MAX_2DEVENTICONS)
            liCount = EventIconManager::KI_MAX_2DEVENTICONS;
        return static_cast<u32>(liCount);
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_FINISH_POINTS:
        return mpGuiCache->GetNumOnlineFinishPoints();

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_PRESETS:
        return static_cast<u32>(mpGuiCache->GetNumPresetEvents());

    default:
        CGS_FAIL_AT("Invalid icon display type in GetNumIcons", CGS_ARTIST_FILE, 899);   // console line 899
        return 0;
    }
}

// ---------------------------------------------------------------------------
// @0x82456D80 -- GetIconInformation. Everything the icon pass needs about icon `luIndex` of
// the ACTIVE display type: is it filtered out, does it draw as a MINI icon, its event id,
// its icon-type row, its event-type column, and its world position.
//
// ⭐ UNBLOCKED 2026-08-29 (FIX2). The previous pass parked this as "needs a conductor link
// stub, blocked on four unrecoverable inputs". All four turned out to be recoverable, and
// three of them were already in the tree:
//
//  (a) dword_82055064[6], the OFFLINE arm's event-mode -> icon-column remap, IS in the raw
//      image (VA 0x82055064, file offset 0x55064, big-endian): { 3, 1, 5, 4, 2, 4 }. It is
//      byte-for-byte the SAME table as its sat-nav twin dword_82054E48, which the tree
//      already commits as BrnSatNavRenderer.cpp's KAU_EVENTTYPE_TO_ICONROW -- the earlier
//      note that "a different address means it cannot stand in" was right to refuse to guess
//      and wrong about the values: both are now READ, not assumed.
//
//  (b) GuiCache +0x9E58 / +0x9E5C are NOT unnamed: BrnGuiCache.h carves them as
//      meGameModeType (GetGameMode()) and muEventID (GetEventID()).
//
//  (c) "GuiCache +0x4AF8 / +0x4AFC, the counter pair whose equality promotes an event-type-4
//      icon to column 10" DOES NOT EXIST -- it is a Hex-Rays artefact. The asm
//      @0x82456F7C-0x82456F8C is
//          lwz r11, 0x90(r31)   ; mpGuiCache
//          ld  r10, 0x10(r3)    ; the EVENT RECORD's +0x10 doubleword
//          ld  r11, 0x4AF8(r11) ; the cache's mLocalPlayerOriginalCarId (one 8-byte CgsID)
//          cmpld cr6, r10, r11
//      i.e. ONE 64-bit compare of the event's +0x10 id against the player's original car id,
//      which the decompiler split into two bogus 32-bit reads of the same CgsID's halves.
//      This is the burning-route special case: a BURNING_ROUTE event whose car is the
//      player's own car is the CURRENT burning route, and takes column 10 instead of 4.
//
//  (d) the two "indexed cache accessors the header does not expose": GetOnlineFinishPoint IS
//      declared (X360 @0x82506940), and the event-start indexer is X360 @0x824F8830 -- the
//      address the cache header had mislabelled GetNumEventStarts. Both reachable by name
//      now; see the address-correction note in BrnGuiCache.h.
//
// ARGUMENT ORDER is the console's, pinned register-for-register: r26=lpbFiltered,
// r22=lpbUseMiniIcon, r28=lpuEventID, r24=lpeIconType, r25=lpuEventTypeIndex, r23=position.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::GetIconInformation(u32 luIndex, bool* lpbFiltered,
                                              bool* lpbUseMiniIcon, u32* lpuEventID,
                                              ECrashNavIconType* lpeIconType,
                                              u32* lpuEventTypeIndex,
                                              Vector3& lrv3Position) const
{
    CGS_ASSERT_AT(lpbFiltered != 0, "lpbFiltered", CGS_ARTIST_FILE, 926);     // console line 926
    CGS_ASSERT_AT(lpuEventID != 0, "lpuEventID", CGS_ARTIST_FILE, 927);       // console line 927
    CGS_ASSERT_AT(lpeIconType != 0, "lpeIconType", CGS_ARTIST_FILE, 928);     // console line 928

    switch (GetActiveIconType())
    {
    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS:
    {
        const BrnProgression::ProfileEvent* lpProfileEvent = mpGuiCache->GetProfileEvent(luIndex);

        const u32 luEventId = lpProfileEvent->GetID();

        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpDisplayInfo =
            mpGuiCache->GetEventStartInfoFromEventID(luEventId);
        const BrnProgression::RaceEventData* lpEventInfo =
            mpGuiCache->GetWorldDataController()->GetEventInfoFromEventId(luEventId);

        *lpuEventID = luEventId;

        if (lpEventInfo == 0 || lpDisplayInfo == 0)   // same bring-up guard
        {
            *lpbFiltered       = true;
            *lpbUseMiniIcon    = false;
            *lpeIconType       = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
            *lpuEventTypeIndex = 0;
            lrv3Position.SetZero();
            return;
        }

        // ---- the filter arm -------------------------------------------------------------
        // The cache's game-mode word decides WHICH filter applies. -1 (no mode) and 15 mean
        // "we are on the map, filter by the renderer's own game-mode filter"; anything else
        // means "we are inside an event, so only THAT event's icon survives".
        const s32 liCacheGameMode = mpGuiCache->GetGameMode();
        const bool lbUseModeFilter = (liCacheGameMode == -1 || liCacheGameMode == 15);

        const u8 lu8EventMode = lpEventInfo->GetMode();

        if (lbUseModeFilter)
        {
            // Survives when the renderer's filter matches this event's mode, or when the
            // filter is E_MODE_COUNT (6) == "no filter".
            *lpbFiltered = !(meGameModeFilter == static_cast<s32>(lu8EventMode) ||
                             meGameModeFilter == 6);
        }
        else
        {
            *lpbFiltered = (luEventId != mpGuiCache->GetEventID());
        }

        *lpuEventTypeIndex = lu8EventMode;

        // ---- the icon-type row -----------------------------------------------------------
        // Completed if the player has a rank or non-rank win, or a special-event win on a
        // BURNING_ROUTE event. (The same predicate BrnSatNavRenderer.cpp uses, which tests the
        // REMAPPED row == 2 -- identical, since the remap sends mode 4 to row 2.)
        const u16 lu16Flags = lpProfileEvent->GetFlags();
        const bool lbCompleted =
            (lu16Flags & BrnProgression::ProfileEvent::E_FLAG_RANK_WIN) != 0 ||
            (lu16Flags & BrnProgression::ProfileEvent::E_FLAG_NON_RANK_WIN) != 0 ||
            ((lu16Flags & BrnProgression::ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE) != 0 &&
             lu8EventMode == BrnProgression::RaceEventData::E_MODE_BURNING_ROUTE);
        *lpeIconType = lbCompleted ? E_CRASHNAVICON_EVENT_COMPLETED
                                   : E_CRASHNAVICON_EVENT_NOTATTEMPTED;

        // ---- the CURRENT burning route gets its own column --------------------------------
        // FLAG (name, not value): the doubleword compared here is +0x10 on the event record,
        // which the tree exposes as GetEventInstanceId() -- the name the sat-nav wave gave it.
        // The console compares it against the cache's mLocalPlayerOriginalCarId, so on a
        // BURNING_ROUTE record that word is the event's REQUIRED CAR id. Same word either way;
        // the accessor name is the one the tree already commits.
        if (*lpuEventTypeIndex == BrnProgression::RaceEventData::E_MODE_BURNING_ROUTE &&
            lpEventInfo->GetEventInstanceId() == mpGuiCache->GetLocalPlayerOriginalCarId())
        {
            *lpuEventTypeIndex = 10;
        }

        lrv3Position = lpDisplayInfo->GetPosition();   // lvx128 r27 -> stvx128 r23

        // ---- the MINI-icon arm -------------------------------------------------------------
        // An icon that is neither the hovered one nor inside a mode-filtered view draws as the
        // small badge, through the mini-icon column remap. Two disjoint arms with the
        // console's own early returns (asm @0x82456FA0-0x8245701C).
        const u32 luColumn        = *lpuEventTypeIndex;
        const bool lbNotHovered   = (mHoveredEventIcon.muHoveredEventID != luEventId);
        const bool lbNoModeFilter = (meGameModeFilter == 6);

        if (luColumn < KU_ICON_EVENT_TYPE_ONLINE_OFFSET && lbNotHovered && lbNoModeFilter)
        {
            *lpuEventTypeIndex = KAU_EVENTMODE_TO_MINI_ICON_COLUMN[luColumn];
            *lpbUseMiniIcon    = true;
            return;
        }
        if (luColumn == 10 && lbNotHovered && lbNoModeFilter)
        {
            // The current burning route's mini badge is column 0 (`stw r30(=0), 0(r25)`) ==
            // E_CRASHNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE.
            *lpuEventTypeIndex = E_CRASHNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE;
            *lpbUseMiniIcon    = true;
            return;
        }
        *lpbUseMiniIcon = false;
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS:
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromIndex(luIndex);

        // The console makes the online-event lookup for its asserts and drops the result.
        mpGuiCache->GetWorldDataController()->GetOnlineEventInfoFromEventId(
            lpEventStart->GetEventID());

        *lpuEventID        = lpEventStart->GetEventID();
        *lpeIconType       = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpuEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;   // li r10, 6

        // The five authored start-points Construct appended are keyed on the JUNCTION id
        // (`lwz r11, 0x14(r29)` -> the Array<unsigned int,5>::Contains stack argument).
        *lpbFiltered    = mOnlineStartpointsToIgnore.Contains(lpEventStart->GetJunctionID());
        *lpbUseMiniIcon = false;

        lrv3Position = lpEventStart->GetPosition();
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS:
    {
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
        mpGuiCache->GetOnlineLandmarkInfoAtPositionInList(static_cast<s32>(luIndex), &lIconInfo);

        // `lhz r11, var_70 / extsh` -- the sign-extended landmark-index half-word @+0x20.
        *lpuEventID        = static_cast<u32>(static_cast<s32>(lIconInfo.GetLandmarkIndexHalf()));
        *lpbFiltered       = false;
        *lpeIconType       = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpuEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        *lpbUseMiniIcon    = false;

        CopyPositionLane(lrv3Position, lIconInfo.GetPositionLane());
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_FINISH_POINTS:
    {
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
        mpGuiCache->GetOnlineFinishPoint(static_cast<s32>(luIndex), &lIconInfo);

        *lpuEventID        = static_cast<u32>(static_cast<s32>(lIconInfo.GetLandmarkIndexHalf()));
        *lpbFiltered       = false;
        *lpeIconType       = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpbUseMiniIcon    = false;
        *lpuEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;

        CopyPositionLane(lrv3Position, lIconInfo.GetPositionLane());
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_PRESETS:
    {
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpPresetEvent = mpGuiCache->GetPresetEvent(static_cast<s32>(luIndex));
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpDisplayInfo =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(lpPresetEvent->GetTrafficLightTriggerId());

        // Again made for its asserts; the result is dropped.
        mpGuiCache->GetWorldDataController()->GetOnlineEventInfoFromEventId(
            lpDisplayInfo->GetEventID());

        // The console re-fetches the preset record for the id store (`bl GetPresetEvent`
        // twice); reproduced through the one pointer -- the accessor is pure.
        *lpuEventID        = lpPresetEvent->GetEventID();
        *lpbFiltered       = false;
        *lpeIconType       = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpbUseMiniIcon    = false;
        *lpuEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;

        lrv3Position = lpDisplayInfo->GetPosition();
        break;
    }

    default:
        CGS_FAIL("Invalid icon display type in GetIconInformation");   // console line 1101
        break;
    }
}

// ---------------------------------------------------------------------------
// @0x8245D8C0 -- RenderCursor. One quad for the map cursor, off the crash-nav icon page.
//
// The console's structure is an outer `if (miAnimationState != 4)` with the SAME test
// repeated on the non-hover arm (a compiler artefact of the shared tail); the inner test
// can never fail, so it is not reproduced. `miAnimationState = 4` at the end is the
// one-shot latch: the cursor draws once per published GuiEventMapCursorStatus (event 560),
// which the map component republishes every frame.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderCursor(Im2dCommandBuffer* lpRenderBuffer)
{
    CGS_ASSERT_AT(mpIconsTextureState != 0, "mpIconsTextureState", CGS_ARTIST_FILE, 1474);   // console line 1474

    if (mGuiEventMapCursorStatus.miAnimationState == 4)
        return;

    const f32 lfPosX = mGuiEventMapCursorStatus.mv2Position.mV.v[0];   // device pixels
    const f32 lfPosY = mGuiEventMapCursorStatus.mv2Position.mV.v[1];

    f32 lfHalfWidth;
    f32 lfHalfHeight;
    f32 lfCentreX;
    f32 lfCentreY;

    if (mGuiEventMapCursorStatus.miDisplayState == 0)
    {
        // The "snapped to an icon" cursor: it eases from half size up to full over
        // KF_SELECTED_GROW_TIME while the shared hover grow is running.
        lfHalfWidth  = 0.052f;
        lfHalfHeight = 0.09f;
        lfCentreX    = (-0.007f) + lfPosX * 0.00078125001f;
        lfCentreY    = 0.015f + lfPosY * 0.0013888889f;

        const f32 lfNow = mpGuiCache->GetTime();
        if (mfHoveredIconScaleEndTime > lfNow && mfHoveredIconGrowing)
        {
            // lerp(0.5, 1.0, clamp01(1 - (end - now) * 4))
            const f32 lfT = Clamp01_CrashNavIconRenderer(1.0f - (mfHoveredIconScaleEndTime - lfNow) * 4.0f);
            mfCursorScaleFactor = 0.5f + (1.0f - 0.5f) * lfT;
        }
        else
        {
            mfCursorScaleFactor = 1.0f;
        }
        lfHalfWidth  *= mfCursorScaleFactor;
        lfHalfHeight *= mfCursorScaleFactor;
    }
    else
    {
        // The free cursor: fixed size, its own screen nudge.
        lfHalfWidth  = 0.026f;
        lfHalfHeight = 0.045f;
        lfCentreX    = (-0.0035f) + lfPosX * 0.00078125001f;
        lfCentreY    = 0.007f + lfPosY * 0.0013888889f;
    }

    // The console builds the four vertices inline (it does NOT go through RenderQuad here)
    // with a hard 0xFFFFFFFF colour word -- opaque white in the same [r][g][b][a] order
    // RenderQuad packs.
    const CgsGraphics::RGBA8 lColour(255, 255, 255, 255);

    const f32 lfLeft   = lfCentreX - lfHalfWidth;
    const f32 lfRight  = lfCentreX + lfHalfWidth;
    const f32 lfTop    = lfCentreY - lfHalfHeight;
    const f32 lfBottom = lfCentreY + lfHalfHeight;

    CgsGraphics::Basic2dColouredTexturedVertex laVertices[4];
    laVertices[0].mv2Pos = MakeV2_CrashNavIconRenderer(lfLeft,  lfTop);
    laVertices[1].mv2Pos = MakeV2_CrashNavIconRenderer(lfLeft,  lfBottom);
    laVertices[2].mv2Pos = MakeV2_CrashNavIconRenderer(lfRight, lfTop);
    laVertices[3].mv2Pos = MakeV2_CrashNavIconRenderer(lfRight, lfBottom);
    laVertices[0].mv2Tex0UV = MakeV2_CrashNavIconRenderer(KAF_CURSOR_UV[0], KAF_CURSOR_UV[1]);
    laVertices[1].mv2Tex0UV = MakeV2_CrashNavIconRenderer(KAF_CURSOR_UV[0], KAF_CURSOR_UV[3]);
    laVertices[2].mv2Tex0UV = MakeV2_CrashNavIconRenderer(KAF_CURSOR_UV[2], KAF_CURSOR_UV[1]);
    laVertices[3].mv2Tex0UV = MakeV2_CrashNavIconRenderer(KAF_CURSOR_UV[2], KAF_CURSOR_UV[3]);
    for (s32 li = 0; li < 4; ++li)
        laVertices[li].mv4Colour = lColour;

    lpRenderBuffer->SetState(mpIconsTextureState);
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);   // X360 dword_83010F20
    lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), laVertices, 4);

    mGuiEventMapCursorStatus.miAnimationState = 4;
}

// ---------------------------------------------------------------------------
// @0x82469038 -- RenderDriveThroughs. One pass over the live crash-nav icon bank the map
// component published this frame (event 561): SORT each icon into the renderer's own
// per-frame banks by its IconState, and draw the drive-throughs as it goes.
//
//   states 1..25   (PLAYER_* / RIVAL_*)  -> copied into mRivalIcons
//   states 36..39  (the four drive-throughs) -> drawn now, UNLESS it is the hovered one,
//                  in which case its index is parked in miSelectedIndex so RenderIcons can
//                  redraw it LAST (on top of everything else)
//   states 51..52  (the custom-rendered start/finish pair) -> copied into mStartFinishIcons
//
// The console's loop bound is `while (v6 <= v3[114])` -- i.e. `<= liNumberOfIcons`, one
// past the published count. Reproduced as written: it is the shipped behaviour, and the
// bank is a fixed-capacity array whose slot past the count is live storage, not a fault.
// (Guarded below only by the same non-null test the console makes on the bank pointer.)
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderDriveThroughs(Im2dCommandBuffer* lpRenderBuffer, f32 lfScale)
{
    if (mGuiEventMapIconStatus.liNumberOfIcons <= 0 ||
        mGuiEventMapIconStatus.lpSatNavIcons == 0)
    {
        return;
    }

    for (s32 liIndex = 0; liIndex <= mGuiEventMapIconStatus.liNumberOfIcons; ++liIndex)
    {
        // ARTIST 0x82469038 dispatches through a 52-entry jump table over states 1..52 (a `switch`):
        // 36..39 (the drive-throughs) first, then 1..25 (player / rival markers), then 51..52 (the
        // pre-race start/finish pair); every other state leaves the loop body. The element is
        // subscripted at each use (bank + 496*i): DWARF lists only liIconIndex and the two streams.
        switch (mGuiEventMapIconStatus.lpSatNavIcons[liIndex].GetState())
        {
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_JUNKYARD:
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_BODYSHOP:
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_GAS_STATION:
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_PAINT_SHOP:
            // states 36..39 -- a drive-through.
            // muId (uint32_t) against the 64-bit CgsID mHoveredDriveThroughID: ARTIST's compare is `cmpld`.
            if (mGuiEventMapIconStatus.lpSatNavIcons[liIndex].muId != mHoveredEventIcon.mHoveredDriveThroughID)
                RenderDriveThrough(lpRenderBuffer, liIndex, lfScale);
            else
                miSelectedIndex = liIndex;   // deferred to the end of RenderIcons
            break;

        case MapIconBrnBase::E_ICONSTATE_PLAYER_OFFLINE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_YELLOW:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_RED:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_BLUE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_PINK:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_GREEN:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_ORANGE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_PURPLE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_CYAN:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_WHITE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_GRAY:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_BLACK:
        case MapIconBrnBase::E_ICONSTATE_RIVAL:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_YELLOW:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_RED:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_BLUE:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_PINK:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_GREEN:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_ORANGE:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_PURPLE:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_CYAN:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_WHITE:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_GRAY:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_BLACK:
            // states 1..25 -- a player or rival marker.
            CGS_ASSERT_STREAM_AT(miRivalIconsCount < KI_MAX_RIVALS,
    "Trying to store too many rivals", CGS_ARTIST_FILE, 1652);   // console line 1652
            mRivalIcons[miRivalIconsCount] = mGuiEventMapIconStatus.lpSatNavIcons[liIndex];
            ++miRivalIconsCount;
            break;

        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_START_POINT:
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT:
            // states 51..52 -- the pre-race start/finish pair.
            CGS_ASSERT_STREAM_AT(miStartFinishIconCount < KI_NUM_STARTFINISH_ICONS,
    "Trying to add too many start finishes", CGS_ARTIST_FILE, 1663);   // console line 1663
            mStartFinishIcons[miStartFinishIconCount] = mGuiEventMapIconStatus.lpSatNavIcons[liIndex];
            ++miStartFinishIconCount;
            break;

        default:
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// @0x824639F8 -- RenderDriveThrough. One drive-through icon, atlas rect picked by its
// IconState, with the shared hover grow/shrink animation when it is the hovered one.
//
// Rebuilt on DWARF's `_compile/BrnGuiCustomRendererUnity.cpp:13553` entry (r38): the normaliser, the four atlas
// rects and the screen offset are FUNCTION-LOCAL statics with ARTIST's first-use guard word 0x82FB3834 (bit n = the
// n-th guarded declaration), the three tuning floats are plain .data statics (0x82F25C70..0x82F25C78, no guard).
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderDriveThrough(Im2dCommandBuffer* lpRenderBuffer,
                                              s32 liIconIndex, f32 lfZoomFactor)
{
    // DWARF cpp:1696 -- guard bit 0x1, .data 0x82FB382C.
    static Basic2dVector2 KV_DEVICE_SPACE_NORMALISER(0.00078125f, 0.0013888889f);   // 0x8203A46C 0x82057DD0

    // DWARF cpp:1698..:1701 -- guard bits 0x2..0x10, .data 0x82FB381C / 0x82FB380C / 0x82FB37FC / 0x82FB37EC.
    static Basic4dVector4 KV_BODYSHOP_UV_RECT(0.296875f, 0.625f, 0.59375f, 0.98828125f);   // 0x820580B4 0x820580B8 0x820580BC 0x820580C0
    static Basic4dVector4 KV_GAS_STATION_UV_RECT(0.59375f, 0.625f, 0.890625f, 0.98828125f);   // 0x820580BC 0x820580B8 0x820580B0 0x820580C0
    static Basic4dVector4 KV_JUNKYARD_UV_RECT(0.59375f, 0.26171875f, 0.890625f, 0.625f);   // 0x820580BC 0x820580AC 0x820580B0 0x820580B8
    static Basic4dVector4 KV_PAINT_SHOP_UV_RECT(0.0f, 0.625f, 0.296875f, 0.98828125f);   // 0x820580B8 0x820580B4 0x820580C0

    // DWARF cpp:1703 / :1704 -- non-const statics, so ARTIST keeps them in .data (0x82F25C78 / 0x82F25C74: 0.0125f / 0.03f).
    static f32 KF_DRIVETHROUGH_HALFWIDTH_UNSELECTED = 0.0125f;
    static f32 KF_DRIVETHROUGH_HALFHEIGHT_UNSELECTED = 0.03f;

    // DWARF cpp:1706 -- guard bit 0x20, .data 0x82FB37E4: the half width times 0x82004C78 (-0.5f).
    static Basic2dVector2 KV_DRIVETHROUGH_OFFSET(KF_DRIVETHROUGH_HALFWIDTH_UNSELECTED * -0.5f, 0.0f);

    Basic4dVector4 lv4UVRect;   // DWARF cpp:1708
    switch (mGuiEventMapIconStatus.lpSatNavIcons[liIconIndex].GetState())
    {
    case MapIconBrnBase::E_ICONSTATE_CRASHNAV_BODYSHOP:    lv4UVRect = KV_BODYSHOP_UV_RECT;   break;
    case MapIconBrnBase::E_ICONSTATE_CRASHNAV_GAS_STATION: lv4UVRect = KV_GAS_STATION_UV_RECT; break;
    case MapIconBrnBase::E_ICONSTATE_CRASHNAV_JUNKYARD:    lv4UVRect = KV_JUNKYARD_UV_RECT;   break;
    case MapIconBrnBase::E_ICONSTATE_CRASHNAV_PAINT_SHOP:  lv4UVRect = KV_PAINT_SHOP_UV_RECT;  break;
    default:
        return;   // the console's `default: goto <epilogue>` -- draw nothing
    }

    Vector2 lv2PositionVpu = mGuiEventMapIconStatus.lpSatNavIcons[liIconIndex].GetPosition();   // DWARF cpp:1746, device pixels
    Basic2dVector2 lv2Position(lv2PositionVpu.GetX(), lv2PositionVpu.GetY());                  // DWARF cpp:1747
    lv2Position *= KV_DEVICE_SPACE_NORMALISER;
    lv2Position += KV_DRIVETHROUGH_OFFSET;

    f32 lfIconHalfWidth;    // DWARF cpp:1751
    f32 lfIconHalfHeight;   // DWARF cpp:1752

    if (mGuiEventMapIconStatus.lpSatNavIcons[liIconIndex].muId != mHoveredEventIcon.mHoveredDriveThroughID)
    {
        lfIconHalfWidth = KF_DRIVETHROUGH_HALFWIDTH_UNSELECTED * lfZoomFactor;
        lfIconHalfHeight = KF_DRIVETHROUGH_HALFHEIGHT_UNSELECTED * lfZoomFactor;
    }
    else
    {
        lfIconHalfWidth = KF_DRIVETHROUGH_HALFWIDTH_UNSELECTED;
        lfIconHalfHeight = KF_DRIVETHROUGH_HALFHEIGHT_UNSELECTED;

        f32 lfTimeNow = mpGuiCache->GetTime();   // DWARF cpp:1764

        // DWARF cpp:1766 -- 0x82F25C70, -0.02f.
        static f32 KF_DRIVETHROUGH_SCALE_OFFSET = -0.02f;

        // A NEW hover restarts the grow leg.
        if (mHoveredEventIconLastFrame.mHoveredDriveThroughID != mHoveredEventIcon.mHoveredDriveThroughID)
        {
            mfHoveredIconScaleFactor = 1.0f;
            mfHoveredIconScaleEndTime = lfTimeNow + KF_SELECTED_GROW_TIME;
            mfHoveredIconGrowing = true;
        }

        if (mfHoveredIconScaleEndTime > lfTimeNow)
        {
            if (mfHoveredIconGrowing)
            {
                // Growing: the icon lifts off the map as it swells 1.0 -> 2.2.
                f32 lfProp = rw::math::fpu::Clamp((mfHoveredIconScaleEndTime - lfTimeNow) / KF_SELECTED_GROW_TIME, 0.0f, 1.0f);   // DWARF cpp:1782
                mfHoveredIconScaleFactor = 2.2f - lfProp * (2.2f - 1.0f);   // 0x8200C6C0 (2.2f), 0x82009B84 (2.2f - 1.0f)
                lv2Position += Basic2dVector2(0.0f, KF_DRIVETHROUGH_SCALE_OFFSET + (0.0f - KF_DRIVETHROUGH_SCALE_OFFSET) * lfProp) * lfZoomFactor;
            }
            else
            {
                // Settling: already lifted, easing 2.2 -> 2.0.
                f32 lfProp = rw::math::fpu::Clamp((mfHoveredIconScaleEndTime - lfTimeNow) / KF_SELECTED_SHRINK_TIME, 0.0f, 1.0f);   // DWARF cpp:1790
                mfHoveredIconScaleFactor = 2.0f + lfProp * (2.2f - 2.0f);   // 0x8200C6C0 (2.2f); 0x820580A8 holds 2.2f - 2.0f (0.20000005), not 0.2f
                lv2Position += Basic2dVector2(0.0f, KF_DRIVETHROUGH_SCALE_OFFSET) * lfZoomFactor;
            }
        }
        else
        {
            // Settled: full lift, and the grow leg hands over to the shrink leg once.
            if (mfHoveredIconGrowing)
            {
                mfHoveredIconGrowing = false;
                mfHoveredIconScaleEndTime = lfTimeNow + KF_SELECTED_SHRINK_TIME;
            }
            lv2Position += Basic2dVector2(0.0f, lfZoomFactor * KF_DRIVETHROUGH_SCALE_OFFSET);
        }

        lfIconHalfWidth *= mfHoveredIconScaleFactor;
        lfIconHalfHeight *= mfHoveredIconScaleFactor;
        lfIconHalfWidth *= lfZoomFactor;
        lfIconHalfHeight *= lfZoomFactor;
    }

    Basic4dVector4 lv4DrawRect(lv2Position.x - lfIconHalfWidth, lv2Position.y - lfIconHalfHeight,
                               lv2Position.x + lfIconHalfWidth, lv2Position.y + lfIconHalfHeight);   // DWARF cpp:1817
    RenderQuad(lpRenderBuffer,
               Basic2dVector2(lv4DrawRect.X(), lv4DrawRect.Y()),   // TL
               Basic2dVector2(lv4DrawRect.X(), lv4DrawRect.W()),   // BL
               Basic2dVector2(lv4DrawRect.Z(), lv4DrawRect.Y()),   // TR
               Basic2dVector2(lv4DrawRect.Z(), lv4DrawRect.W()),   // BR
               rw::math::vpu::GetVector4_One(),
               mpIconsTextureState,
               CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard,   // X360 dword_83010F20
               lv4UVRect);
}

// ---------------------------------------------------------------------------
// @0x824692D8 -- RenderRoadSigns. Walk the 65 authored road-sign records; draw every one
// whose road id is NOT the hovered road, and park the hovered one's index in
// miSelectedIndex so RenderIcons redraws it last (on top).
//
// The console copy-constructs each record onto the stack first (RoadSign::RoadSign
// @0x8244BAD8) purely to reach mpcRoadId; on the host the record is read in place.
// The gate is the published bank pointer, not the list itself: with no
// GuiEventRoadSignIconStatus this frame there are no icon records to key off.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderRoadSigns(Im2dCommandBuffer* lpRenderBuffer)
{
    if (mRoadSignIconStatus.mpRoadSignIcons == 0)
        return;

    // DWARF h:1850 liRoadIndex / h:1854 `RoadSign lRoadSign`: the record is copy-constructed onto the stack
    // (RoadSign::RoadSign @0x8244BAD8, called out of line at 0x82469308) purely to reach mpcRoadId.
    for (s32 liRoadIndex = 0; liRoadIndex < RoadSignList::KI_NUM_ROAD_SIGNS; ++liRoadIndex)
    {
        RoadSign lRoadSign = mRoadSignList.maRoadSigns[liRoadIndex];

        // strcmp(sign.mpcRoadId, mHoveredEventIcon.mpcHoveredRoadName) == 0 hovers the sign; a null hovered
        // name short-circuits straight to "draw it". The XDK expands strcmp to ARTIST's inline byte walk.
        if (mHoveredEventIcon.mpcHoveredRoadName != 0 &&
            strcmp(lRoadSign.mpcRoadId, mHoveredEventIcon.mpcHoveredRoadName) == 0)
            miSelectedIndex = liRoadIndex;   // deferred to the end of RenderIcons
        else
            RenderRoadSign(lpRenderBuffer, liRoadIndex);
    }
}

// ---------------------------------------------------------------------------
// @0x82465210 -- RenderStartFinish. The pre-race start and finish markers, from the bank
// RenderDriveThroughs filled this frame. Both quads are a fixed 64x64 device-pixel square
// nudged up and to the left of the marker's own device position; the atlas rect is picked
// by which of the two custom-rendered states the icon carries.
//
// Rebuilt on DWARF's `_compile/BrnGuiCustomRendererUnity.cpp:13096` entry (r38): the normaliser, the two half
// extents and the screen offset are function-local statics behind ARTIST's guard word 0x82FB39EC (bit n = the
// n-th guarded declaration: 0x82FB39E4, 0x82FB39E0, 0x82FB39DC, 0x82FB39D4).
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderStartFinish(Im2dCommandBuffer* lpRenderBuffer)
{
    // DWARF cpp:2313 -- guard bit 0x1. Non-const: the dump prints `const` for the locals that are (RenderRivals' colours).
    static Basic2dVector2 KV_DEVICE_SPACE_NORMALISER(0.00078125f, 0.0013888889f);   // 0x8203A46C 0x82057DD0

    Basic2dVector2 lv2TopLeft;       // DWARF cpp:2315
    Basic2dVector2 lv2BottomLeft;    // DWARF cpp:2316
    Basic2dVector2 lv2TopRight;      // DWARF cpp:2317
    Basic2dVector2 lv2BottomRight;   // DWARF cpp:2318

    Basic4dVector4 lv4IconUV;        // DWARF cpp:2320

    // DWARF cpp:2322 / :2323 -- 0x82FB39E0 / 0x82FB39DC, each behind its guard bit (0x2 / 0x4). PS3 multiplies 0.5f by the
    // 64.0f of the icon size tables; ARTIST stores the product 32.0f (0x82013FA8).
    static f32 lfThisIconHalfWidth = 0.5f * KAF_ICON_WIDTH[E_CRASHNAVICON_EVENT_NOTATTEMPTED];
    static f32 lfThisIconHalfHeight = 0.5f * KAF_ICON_HEIGHT[E_CRASHNAVICON_EVENT_NOTATTEMPTED];

    // DWARF cpp:2325 -- guard bit 0x8, .data 0x82FB39D4.
    static Basic2dVector2 KV_START_FINISH_OFFSET(-10.0f, -25.0f);   // 0x82013A7C 0x8201BC80

    s32 liStartFinishIndex;   // DWARF cpp:2327
    for (liStartFinishIndex = 0; liStartFinishIndex < miStartFinishIconCount; ++liStartFinishIndex)
    {
        switch (mStartFinishIcons[liStartFinishIndex].GetState())
        {
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_START_POINT:
            lv4IconUV = Basic4dVector4(0.25f, 0.5f, 0.5f, 0.75f);   // 0x82054E9C 0x82001DA0 0x82004018
            break;
        case MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT:
            lv4IconUV = Basic4dVector4(0.5f, 0.5f, 0.75f, 0.75f);   // 0x82001DA0 0x82004018
            break;
        default:
            continue;   // the console's fall-through: neither arm ran, nothing drawn
        }

        Vector2 lv2PositionVpu = mStartFinishIcons[liStartFinishIndex].GetPosition();   // DWARF cpp:2358, device pixels
        Basic2dVector2 lv2Position(lv2PositionVpu.GetX(), lv2PositionVpu.GetY());       // DWARF cpp:2359

        lv2TopLeft.Set(-lfThisIconHalfWidth, -lfThisIconHalfHeight);
        lv2TopLeft += lv2Position;
        lv2TopLeft += KV_START_FINISH_OFFSET;
        lv2TopLeft *= KV_DEVICE_SPACE_NORMALISER;
        lv2BottomLeft.Set(-lfThisIconHalfWidth, lfThisIconHalfHeight);
        lv2BottomLeft += lv2Position;
        lv2BottomLeft += KV_START_FINISH_OFFSET;
        lv2BottomLeft *= KV_DEVICE_SPACE_NORMALISER;
        lv2TopRight.Set(lfThisIconHalfWidth, -lfThisIconHalfHeight);
        lv2TopRight += lv2Position;
        lv2TopRight += KV_START_FINISH_OFFSET;
        lv2TopRight *= KV_DEVICE_SPACE_NORMALISER;
        lv2BottomRight.Set(lfThisIconHalfWidth, lfThisIconHalfHeight);
        lv2BottomRight += lv2Position;
        lv2BottomRight += KV_START_FINISH_OFFSET;
        lv2BottomRight *= KV_DEVICE_SPACE_NORMALISER;

        RenderQuad(lpRenderBuffer, lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight,
                   rw::math::vpu::GetVector4_One(),
                   // The console loads `lwz r9, 0xF4(r29)` @0x824653A8 with r29 = this: +0xF4 is
                   // mapIconTextureStates[0] == E_CRASHNAVICON_EVENT_NOTATTEMPTED (id 204), not mpIconsTextureState.
                   mapIconTextureStates[E_CRASHNAVICON_EVENT_NOTATTEMPTED],
                   CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard,
                   lv4IconUV);
    }
}

// ---------------------------------------------------------------------------
// @0x82465468 -- RenderRivals. The player and rival markers, from the bank
// RenderDriveThroughs filled this frame. Each is one rotated, alpha-scaled quad in its
// team colour; the LOCAL player additionally gets a pulsing halo quad drawn underneath it.
//
// The eleven team colours and the 32x32 half-extents are recovered function-local statics
// (their init arms carry the literals); only 1.15f is .rdata.
//
// NOTE the shared hover state this function drives: it is the same
// mfHoveredIconScaleFactor / mfHoveredIconScaleEndTime / mfHoveredIconGrowing triple that
// RenderCursor and RenderDriveThrough read, keyed here on mHoveredPlayerID.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderRivals(Im2dCommandBuffer* lpRenderBuffer)
{
    s32 liIndex;   // DWARF cpp:2407

    // DWARF cpp:2409 -- guard bit 0x1 of 0x82FB3AB0, 0x82FB3AA8.
    static Basic2dVector2 KV_DEVICE_SPACE_NORMALISER(0.00078125f, 0.0013888889f);   // 0x8203A46C 0x82057DD0

    // DWARF cpp:2412 / :2417 -- ARTIST 0x824654C8..0x82465518.
    Basic4dVector4 lv4PlayerIconUV(
        mav2IconUvTopLeft[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_INDEX].x,
        mav2IconUvTopLeft[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_INDEX].y,
        mav2IconUvBottomRight[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_INDEX].x,
        mav2IconUvBottomRight[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_INDEX].y);
    Basic4dVector4 lv4PlayerIconOverlayUV(
        mav2IconUvTopLeft[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_OVERLAY_INDEX].x,
        mav2IconUvTopLeft[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_OVERLAY_INDEX].y,
        mav2IconUvBottomRight[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_OVERLAY_INDEX].x,
        mav2IconUvBottomRight[E_CRASHNAVICON_EVENT_NOTATTEMPTED][KI_PLAYER_ICON_OVERLAY_INDEX].y);

    // DWARF cpp:2422 / :2423 -- 0x82FB3AA4 / 0x82FB3AA0, guard bits 0x2 / 0x4 (see RenderStartFinish).
    static f32 lfThisIconHalfWidth = 0.5f * KAF_ICON_WIDTH[E_CRASHNAVICON_EVENT_NOTATTEMPTED];
    static f32 lfThisIconHalfHeight = 0.5f * KAF_ICON_HEIGHT[E_CRASHNAVICON_EVENT_NOTATTEMPTED];

    // DWARF :2425-:2435, function-local statics: ARTIST builds each behind its guard bit (0x82FB3AB0) on the first call.
    static const Vector4 KV_PLAYER_COLOUR_YELLOW( 1.0f, 0.95294118f, 0.023529412f, 1.0f );   // 0x82FB3A90
    static const Vector4 KV_PLAYER_COLOUR_RED( 0.91764706f, 0.082352944f, 0.19607843f, 1.0f );   // 0x82FB3A80
    static const Vector4 KV_PLAYER_COLOUR_BLUE( 0.18431373f, 0.38431373f, 0.66274512f, 1.0f );   // 0x82FB3A70
    static const Vector4 KV_PLAYER_COLOUR_PINK( 0.79215688f, 0.50980395f, 0.73333335f, 1.0f );   // 0x82FB3A60
    static const Vector4 KV_PLAYER_COLOUR_GREEN( 0.3137255f, 0.72156864f, 0.24313726f, 1.0f );   // 0x82FB3A50
    static const Vector4 KV_PLAYER_COLOUR_ORANGE( 0.82745099f, 0.3764706f, 0.14901961f, 1.0f );   // 0x82FB3A40
    static const Vector4 KV_PLAYER_COLOUR_PURPLE( 0.43137255f, 0.18039216f, 0.78823531f, 1.0f );   // 0x82FB3A30
    static const Vector4 KV_PLAYER_COLOUR_CYAN( 0.10588235f, 0.97647059f, 0.88627452f, 1.0f );   // 0x82FB3A20
    static const Vector4 KV_PLAYER_COLOUR_WHITE( 1.0f, 1.0f, 1.0f, 1.0f );   // 0x82FB3A10
    static const Vector4 KV_PLAYER_COLOUR_GRAY( 0.58823532f, 0.58823532f, 0.58823532f, 1.0f );   // 0x82FB3A00
    static const Vector4 KV_PLAYER_COLOUR_BLACK( 0.0f, 0.0f, 0.0f, 1.0f );   // 0x82FB39F0

    for (liIndex = 0; liIndex < miRivalIconsCount; ++liIndex)
    {
        // ARTIST jump table 0x82465944: a player state raises the flag and falls into the rival state of its colour; the
        // three uncoloured player states and the default take the yellow.
        Vector4 lv4TintColour;      // DWARF :2439
        bool lbIsPlayer = false;    // DWARF :2440
        switch (mRivalIcons[liIndex].GetState())
        {
        case MapIconBrnBase::E_ICONSTATE_PLAYER_RED:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL:
        case MapIconBrnBase::E_ICONSTATE_RIVAL_RED:
            lv4TintColour = KV_PLAYER_COLOUR_RED;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_BLUE:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_BLUE:
            lv4TintColour = KV_PLAYER_COLOUR_BLUE;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_PINK:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_PINK:
            lv4TintColour = KV_PLAYER_COLOUR_PINK;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_GREEN:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_GREEN:
            lv4TintColour = KV_PLAYER_COLOUR_GREEN;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_ORANGE:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_ORANGE:
            lv4TintColour = KV_PLAYER_COLOUR_ORANGE;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_PURPLE:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_PURPLE:
            lv4TintColour = KV_PLAYER_COLOUR_PURPLE;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_CYAN:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_CYAN:
            lv4TintColour = KV_PLAYER_COLOUR_CYAN;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_WHITE:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_WHITE:
            lv4TintColour = KV_PLAYER_COLOUR_WHITE;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_GRAY:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_GRAY:
            lv4TintColour = KV_PLAYER_COLOUR_GRAY;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_BLACK:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_BLACK:
            lv4TintColour = KV_PLAYER_COLOUR_BLACK;
            break;
        case MapIconBrnBase::E_ICONSTATE_PLAYER_OFFLINE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE:
        case MapIconBrnBase::E_ICONSTATE_PLAYER_YELLOW:
            lbIsPlayer = true;
        case MapIconBrnBase::E_ICONSTATE_RIVAL_YELLOW:
        default:
            lv4TintColour = KV_PLAYER_COLOUR_YELLOW;
            break;
        }

        // The hover state the player markers share with the cursor and the drive-throughs, keyed on the hovered player's id.
        if (mHoveredEventIconLastFrame.mHoveredPlayerID != mHoveredEventIcon.mHoveredPlayerID)
        {
            mfHoveredIconScaleFactor = 1.0f;
            mfHoveredIconScaleEndTime = mpGuiCache->GetTime() + KF_SELECTED_GROW_TIME;
            mfHoveredIconGrowing = true;
        }
        else if (mfHoveredIconScaleEndTime < mpGuiCache->GetTime() && mHoveredEventIconLastFrame.mHoveredPlayerID != 0)
        {
            mfHoveredIconGrowing = false;
            mfHoveredIconScaleFactor = 1.0f;
        }

        // The icon's fade is authored 0..100 (0x82002138).
        lv4TintColour.SetW(mRivalIcons[liIndex].GetAlpha() * 0.01f);

        Vector2 lv2PositionVpu = mRivalIcons[liIndex].GetPosition();                 // DWARF cpp:2599, device pixels
        Basic2dVector2 lv2Position(lv2PositionVpu.GetX(), lv2PositionVpu.GetY());    // DWARF cpp:2600

        Basic4dVector4 lv4QuadRect(lv2Position.x - lfThisIconHalfWidth, lv2Position.y - lfThisIconHalfHeight,
                                   lv2Position.x + lfThisIconHalfWidth, lv2Position.y + lfThisIconHalfHeight);   // DWARF cpp:2603

        Basic2dVector2 lv2TopLeft;       // DWARF cpp:2608
        Basic2dVector2 lv2BottomLeft;    // DWARF cpp:2609
        Basic2dVector2 lv2TopRight;      // DWARF cpp:2610
        Basic2dVector2 lv2BottomRight;   // DWARF cpp:2611

        // The local player's pulse goes under the icon.
        if (lbIsPlayer)
        {
            f32 lfTimeNow = mpGuiCache->GetTime();       // DWARF cpp:2615
            static f32 KF_PLAYER_PULSE_TIME = 1.15f;     // DWARF cpp:2616, 0x82F25C84

            if (mfPlayerIconPulseEndTime > lfTimeNow)
            {
                f32 lfProp = rw::math::fpu::Clamp((mfPlayerIconPulseEndTime - lfTimeNow) / KF_PLAYER_PULSE_TIME, 0.0f, 1.0f);   // DWARF cpp:2620
                mfPlayerIconPulseScale = 2.5f - lfProp * (2.5f - 1.0f);   // 0x82005548 (2.5f), 0x82054EFC (1.5f)
            }
            else
            {
                mfPlayerIconPulseEndTime = lfTimeNow + KF_PLAYER_PULSE_TIME;
                mfPlayerIconPulseScale = 1.0f;
            }

            Basic4dVector4 lv4PulseRect(lv2Position.x - mfPlayerIconPulseScale * lfThisIconHalfWidth,
                                        lv2Position.y - mfPlayerIconPulseScale * lfThisIconHalfHeight,
                                        lv2Position.x + mfPlayerIconPulseScale * lfThisIconHalfWidth,
                                        lv2Position.y + mfPlayerIconPulseScale * lfThisIconHalfHeight);   // DWARF cpp:2629

            Vector4 lv4PulseColour = lv4TintColour;   // DWARF cpp:2634
            lv4PulseColour.SetW(2.0f - mfPlayerIconPulseScale);   // 0x82001D9C

            RotatateRect(lv4PulseRect, mRivalIcons[liIndex].GetRotation(), lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight);
            lv2TopLeft *= KV_DEVICE_SPACE_NORMALISER;
            lv2BottomLeft *= KV_DEVICE_SPACE_NORMALISER;
            lv2TopRight *= KV_DEVICE_SPACE_NORMALISER;
            lv2BottomRight *= KV_DEVICE_SPACE_NORMALISER;

            RenderQuad(lpRenderBuffer, lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight,
                       lv4PulseColour,
                       mapIconTextureStates[E_CRASHNAVICON_EVENT_NOTATTEMPTED],
                       CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard,
                       lv4PlayerIconOverlayUV);
        }

        RotatateRect(lv4QuadRect, mRivalIcons[liIndex].GetRotation(), lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight);
        lv2TopLeft *= KV_DEVICE_SPACE_NORMALISER;
        lv2BottomLeft *= KV_DEVICE_SPACE_NORMALISER;
        lv2TopRight *= KV_DEVICE_SPACE_NORMALISER;
        lv2BottomRight *= KV_DEVICE_SPACE_NORMALISER;

        RenderQuad(lpRenderBuffer, lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight,
                   lv4TintColour,
                   mapIconTextureStates[E_CRASHNAVICON_EVENT_NOTATTEMPTED],
                   CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard,
                   lv4PlayerIconUV);
    }
}

// ---------------------------------------------------------------------------
// @0x8245D210 -- RenderEventIcon. One event icon: place it, cull it against the map's view
// rect, draw its atlas cell, and publish its DEVICE-space position into the caller's
// EventIcon2D run (which RenderIcons hands on to the manager's 2D icon bank).
//
// The four f32* are the caller's once-per-frame half-extent tables, indexed by
// leIconType; the "mini" pair is taken when lbUseMiniIcon is raised.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderEventIcon(Im2dCommandBuffer* lpRenderBuffer,
                                           bool lbUseMiniIcon, bool lbFiltered,
                                           ECrashNavIconType leIconType,
                                           u32 luEventId, u32 luEventTypeIndex,
                                           Vector3 lv3Position,
                                           const f32* lpafMiniHalfWidth,
                                           const f32* lpafMiniHalfHeight,
                                           const f32* lpafHalfWidth,
                                           const f32* lpafHalfHeight,
                                           u32 luColour,
                                           EventIconManager::EventIcon2D* lpaIcon2D,
                                           s32* lpiIconCount)
{
    f32 lfHalfWidth;
    f32 lfHalfHeight;

    if (lbUseMiniIcon)
    {
        lfHalfWidth  = lpafMiniHalfWidth[leIconType];
        lfHalfHeight = lpafMiniHalfHeight[leIconType];
    }
    else
    {
        lfHalfWidth  = lpafHalfWidth[leIconType];
        lfHalfHeight = lpafHalfHeight[leIconType];
    }

    // The OFFLINE-events view grows the hovered event's icon with the shared hover
    // animation. (`!v56 && a6 == *(a1 + 352)`: the ACTIVE display type is
    // OFFLINE_EVENTS and this is the hovered event id.)
    if (!lbUseMiniIcon &&
        GetActiveIconType() == GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS &&
        luEventId == mHoveredEventIcon.muHoveredEventID)
    {
        const f32 lfNow = mpGuiCache->GetTime();

        // A NEW hover restarts the grow leg (from half size, so the icon pops).
        if (mHoveredEventIconLastFrame.muHoveredEventID != mHoveredEventIcon.muHoveredEventID)
        {
            mfHoveredIconScaleFactor  = 0.5f;
            mfHoveredIconGrowing      = true;
            mfHoveredIconScaleEndTime = lfNow + KF_SELECTED_GROW_TIME;
        }

        if (mfHoveredIconScaleEndTime <= lfNow)
        {
            if (mfHoveredIconGrowing)
            {
                mfHoveredIconGrowing      = false;
                mfHoveredIconScaleEndTime = lfNow + KF_SELECTED_SHRINK_TIME;
            }
        }
        else if (mfHoveredIconGrowing)
        {
            // lerp(1.1, 0.5, ...) run the console's way round: base 1.1, delta (0.5 - 1.1).
            const f32 lfT = Clamp01_CrashNavIconRenderer(1.0f -
                (mfHoveredIconScaleEndTime - lfNow) * 4.0f);
            mfHoveredIconScaleFactor = 1.1f + (0.5f - 1.1f) * (1.0f - lfT);
        }
        else
        {
            // Settling back: base 1.0, delta (1.1 - 1.0).
            const f32 lfT = Clamp01_CrashNavIconRenderer(1.0f -
                (mfHoveredIconScaleEndTime - lfNow) * 10.0f);
            mfHoveredIconScaleFactor = 1.0f + (1.1f - 1.0f) * (1.0f - lfT);
        }

        lfHalfWidth  *= mfHoveredIconScaleFactor;
        lfHalfHeight *= mfHoveredIconScaleFactor;
    }

    // ---- world -> the map's on-screen view rect --------------------------------------
    // The console builds MakeCoordSpaceFromRect(mv4MapRect) and
    // MakeCoordSpaceFromRect(mv4ViewRect) inline as two VMX 3x3s and hands both to
    // Transform(point, from, to) == inverse(from) o to. The (x, z) flatten is the
    // unk_82CDA450 vperm lane pick -- the same one BrnSatNavRenderer.cpp documents.
    const Vector2 lv2Flat(lv3Position.GetX().GetFloat(),
                          lv3Position.GetZ().GetFloat());

    const Vector2 lv2Screen = MapTransform::Transform(
        lv2Flat,
        MapTransform::MakeCoordSpaceFromRect(mRenderMainMapEvent.mv4MapRect),
        MapTransform::MakeCoordSpaceFromRect(mRenderMainMapEvent.mv4ViewRect));

    const f32 lfLeft   = lv2Screen.mV.v[0] - lfHalfWidth;
    const f32 lfRight  = lv2Screen.mV.v[0] + lfHalfWidth;
    const f32 lfTop    = lv2Screen.mV.v[1] - lfHalfHeight;
    const f32 lfBottom = lv2Screen.mV.v[1] + lfHalfHeight;

    // ---- the four-way overlap test against the view rect ------------------------------
    // (@0x8245D5xx: four vcmpgtfp. against lanes 0..3 of mv4ViewRect, chained; the whole
    // chain is guarded on top by `!lbFiltered`.)
    if (!(lfRight > mRenderMainMapEvent.mv4ViewRect.GetX().GetFloat())) return;
    if (!(mRenderMainMapEvent.mv4ViewRect.GetZ().GetFloat() > lfLeft))  return;
    if (!(lfBottom > mRenderMainMapEvent.mv4ViewRect.GetY().GetFloat())) return;
    if (!(mRenderMainMapEvent.mv4ViewRect.GetW().GetFloat() > lfTop))    return;
    if (lbFiltered) return;

    // ---- the atlas cell ---------------------------------------------------------------
    // The console indexes the pre-built UV tables directly (the mini tables have 6 columns
    // per icon-type row, the big tables KU_ICON_EVENT_TYPE_COUNT).
    CgsGraphics::Basic2dColouredVertex::Vector2 lv2UvTL;
    CgsGraphics::Basic2dColouredVertex::Vector2 lv2UvBL;
    CgsGraphics::Basic2dColouredVertex::Vector2 lv2UvTR;
    CgsGraphics::Basic2dColouredVertex::Vector2 lv2UvBR;
    if (lbUseMiniIcon)
    {
        lv2UvTL = mav2MiniIconUvTopLeft    [leIconType][luEventTypeIndex];
        lv2UvBL = mav2MiniIconUvBottomLeft [leIconType][luEventTypeIndex];
        lv2UvTR = mav2MiniIconUvTopRight   [leIconType][luEventTypeIndex];
        lv2UvBR = mav2MiniIconUvBottomRight[leIconType][luEventTypeIndex];
    }
    else
    {
        lv2UvTL = mav2IconUvTopLeft    [leIconType][luEventTypeIndex];
        lv2UvBL = mav2IconUvBottomLeft [leIconType][luEventTypeIndex];
        lv2UvTR = mav2IconUvTopRight   [leIconType][luEventTypeIndex];
        lv2UvBR = mav2IconUvBottomRight[leIconType][luEventTypeIndex];
    }

    // The console builds the strip inline here rather than through RenderQuad, because it
    // carries FOUR independent corner UVs (RenderQuad only takes a rect) and a
    // pre-packed colour word.
    const CgsGraphics::RGBA8 lColour = UnpackConsoleColour(luColour);

    CgsGraphics::Basic2dColouredTexturedVertex laVertices[4];
    laVertices[0].mv2Pos = MakeV2_CrashNavIconRenderer(lfLeft,  lfTop);     laVertices[0].mv2Tex0UV = lv2UvTL;
    laVertices[1].mv2Pos = MakeV2_CrashNavIconRenderer(lfLeft,  lfBottom);  laVertices[1].mv2Tex0UV = lv2UvBL;
    laVertices[2].mv2Pos = MakeV2_CrashNavIconRenderer(lfRight, lfTop);     laVertices[2].mv2Tex0UV = lv2UvTR;
    laVertices[3].mv2Pos = MakeV2_CrashNavIconRenderer(lfRight, lfBottom);  laVertices[3].mv2Tex0UV = lv2UvBR;
    for (s32 li = 0; li < 4; ++li)
        laVertices[li].mv4Colour = lColour;

    lpRenderBuffer->SetState(mapIconTextureStates[leIconType]);
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), laVertices, 4);

    // ---- publish the icon's DEVICE-space position -------------------------------------
    // The second Transform hop is normalised-space -> device-space (the console passes
    // &smm33NormalisedSpace and &smm33DeviceSpace by address); the run is the caller's
    // scratch, appended in place with its own count.
    const Vector2 lv2Device = MapTransform::Transform(
        lv2Screen, MapTransform::GetNormalisedSpace(), MapTransform::GetDeviceSpace());

    lpaIcon2D[*lpiIconCount].muEventID       = luEventId;
    lpaIcon2D[*lpiIconCount].mfEventIconPosX = lv2Device.mV.v[0];
    lpaIcon2D[*lpiIconCount].mfEventIconPosY = lv2Device.mV.v[1];
    ++(*lpiIconCount);
}

// ---------------------------------------------------------------------------
// @0x8246A410 -- RenderIcons. The whole in-mask draw list, in the console's order:
//   the event icons (with the cross-fade alpha)      -> RenderEventIcon
//   the map furniture, MAINMAP view only             -> RenderDriveThroughs / RenderRoadSigns / RenderCursor
//   the ONE deferred hovered thing, on top           -> RenderDriveThrough / RenderEventIcon / RenderRoadSign
//   the start/finish pair, then the rivals           -> RenderStartFinish / RenderRivals
//   publish the 2D icon run, then roll the per-frame state
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderIcons(Im2dCommandBuffer* lpRenderBuffer)
{
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1120);           // console line 1120
    CGS_ASSERT_AT(lpRenderBuffer != 0, "lpRenderBuffer", CGS_ARTIST_FILE, 1121);   // console line 1121
    CGS_ASSERT_AT(mRenderMainMapEvent.mfZoomLevel != 0.0f,
               "mRenderMainMapEvent.mfZoomLevel != 0.0f", CGS_ARTIST_FILE, 1122);   // console line 1122

    const f32 lfZoom = mRenderMainMapEvent.mfZoomLevel;

    miSelectedIndex        = -1;
    miRivalIconsCount      = 0;
    miStartFinishIconCount = 0;

    // The drive-through / road-sign scale, and the event-icon zoom band.
    const f32 lfIconScale = 1.0f / (lfZoom * (1.0f / 3500.0f));
    f32 lfBandedZoom = lfZoom;
    if (lfBandedZoom < 3500.0f) lfBandedZoom = 3500.0f;
    if (lfBandedZoom > 5500.0f)       lfBandedZoom = 5500.0f;
    const f32 lfInvBandedZoom = 1.0f / lfBandedZoom;

    // The four half-extent tables, scaled once for the whole frame.
    f32 lafHalfWidth     [E_CRASHNAVICON_NUM];
    f32 lafHalfHeight    [E_CRASHNAVICON_NUM];
    f32 lafMiniHalfWidth [E_CRASHNAVICON_NUM];
    f32 lafMiniHalfHeight[E_CRASHNAVICON_NUM];
    for (s32 liType = 0; liType < E_CRASHNAVICON_NUM; ++liType)
    {
        lafHalfWidth     [liType] = KAF_ICON_HALFWIDTH_WORLDSIZE      [liType] * lfInvBandedZoom;
        lafHalfHeight    [liType] = KAF_ICON_HALFHEIGHT_WORLDSIZE     [liType] * lfInvBandedZoom;
        lafMiniHalfWidth [liType] = KAF_MINI_ICON_HALFWIDTH_WORLDSIZE [liType] * lfInvBandedZoom;
        lafMiniHalfHeight[liType] = KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE[liType] * lfInvBandedZoom;
    }

    EventIconManager::EventIcon2D la2DIcons[EventIconManager::KI_MAX_2DEVENTICONS];
    s32 li2DIconCount = 0;

    u32 luIconColour = KU_ICON_BASE_COLOUR;

    // ---- the event-icon pass -----------------------------------------------------------
    if (mbRenderEventStarts)
    {
        const u32 luNumIcons = GetNumIcons();

        // The cross-fade alpha (only the colour word's low/alpha byte is ever rewritten).
        if (mbOldTypeFading)
        {
            const f32 lfNow = mpGuiCache->GetTime();   // carries the :250 -FLT_MAX assert
            if (lfNow > mfIconFadeEndTime)
            {
                mfIconFadeEndTime       = 0.0f;
                mbOldTypeFading         = false;
                meFadingIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT;
            }
            else
            {
                CGS_ASSERT_AT(lfNow >= mfIconFadeStartTime,
                           "lfCurrentTime >= mfIconFadeStartTime", CGS_ARTIST_FILE, 1182);   // console line 1182
                const f32 lfT = (lfNow - mfIconFadeStartTime) /
                                (mfIconFadeEndTime - mfIconFadeStartTime);
                // The console's two fsel-clamped arms. (The export's operand order for the
                // second arm's fsel pair is garbled -- Hex-Rays splits it across a reused
                // f0 -- but the two legs are unambiguous: fade IN when the incoming set is
                // being switched on, OUT otherwise.)
                const f32 lfAlpha = (mbRenderEventStarts ? Clamp01_CrashNavIconRenderer(lfT) : (1.0f - Clamp01_CrashNavIconRenderer(lfT))) * 255.0f;
                luIconColour = (luIconColour & 0xFFFFFF00u) |
                               static_cast<u32>(static_cast<s32>(lfAlpha));
            }
        }
        else if (!mRenderMainMapEvent.mbIsActive)
        {
            // The map is not the active view: the icons go half-alpha
            // (`clrrwi r11, r20, 7 / ori r11, 0x80` -- the byte lands on exactly 0x80).
            luIconColour = (luIconColour & 0xFFFFFF00u) | 0x80u;
        }

        for (u32 luIndex = 0; luIndex < luNumIcons; ++luIndex)
        {
            bool              lbFiltered      = false;
            bool              lbUseMiniIcon   = false;
            u32               luEventId       = 0;
            ECrashNavIconType leIconType      = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
            u32               luEventTypeIndex = 0;
            Vector3           lv3Position;

            GetIconInformation(luIndex, &lbFiltered, &lbUseMiniIcon, &luEventId,
                               &leIconType, &luEventTypeIndex, lv3Position);

            CGS_ASSERT_STREAM_AT(luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT,
    "Event type index is too big.", CGS_ARTIST_FILE, 1209);   // console line 1209

            if (IsIgnoredIcon(luEventId))
                continue;

            if (luEventId == mHoveredEventIcon.muHoveredEventID)
            {
                miSelectedIndex = static_cast<s32>(luIndex);   // deferred to the top
            }
            else
            {
                RenderEventIcon(lpRenderBuffer, lbUseMiniIcon, lbFiltered, leIconType,
                                luEventId, luEventTypeIndex,
                                lv3Position,
                                lafMiniHalfWidth, lafMiniHalfHeight,
                                lafHalfWidth, lafHalfHeight,
                                luIconColour, la2DIcons, &li2DIconCount);
            }
        }
    }

    // ---- the map furniture, MAINMAP view only ------------------------------------------
    if (mRenderMainMapEvent.meMapType == GuiEventRenderMainMap::E_MAPTYPE_MAINMAP)
    {
        RenderDriveThroughs(lpRenderBuffer, lfIconScale);
        RenderRoadSigns(lpRenderBuffer);
        RenderCursor(lpRenderBuffer);
    }

    // ---- the one deferred hovered thing, redrawn on top --------------------------------
    if (miSelectedIndex != -1)
    {
        if (mHoveredEventIcon.mHoveredDriveThroughID != 0)
        {
            RenderDriveThrough(lpRenderBuffer, miSelectedIndex, lfIconScale);
        }
        else if (mHoveredEventIcon.muHoveredEventID != 0)
        {
            bool              lbFiltered      = false;
            bool              lbUseMiniIcon   = false;
            u32               luEventId       = 0;
            ECrashNavIconType leIconType      = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
            u32               luEventTypeIndex = 0;
            Vector3           lv3Position;

            GetIconInformation(static_cast<u32>(miSelectedIndex), &lbFiltered, &lbUseMiniIcon,
                               &luEventId, &leIconType, &luEventTypeIndex, lv3Position);

            CGS_ASSERT_STREAM_AT(luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT,
    "Event type index is too big.", CGS_ARTIST_FILE, 1256);   // console line 1256

            RenderEventIcon(lpRenderBuffer, lbUseMiniIcon, lbFiltered, leIconType,
                            luEventId, luEventTypeIndex,
                            lv3Position,
                            lafMiniHalfWidth, lafMiniHalfHeight,
                            lafHalfWidth, lafHalfHeight,
                            luIconColour, la2DIcons, &li2DIconCount);
        }
        else if (mHoveredEventIcon.mpcHoveredRoadName != 0 &&
                 mRoadSignIconStatus.mpRoadSignIcons != 0)
        {
            RenderRoadSign(lpRenderBuffer, miSelectedIndex);
        }
    }

    RenderStartFinish(lpRenderBuffer);
    RenderRivals(lpRenderBuffer);

    // ---- publish this frame's 2D icon run ----------------------------------------------
    // X360: `lwz r11, 0x4060(cache)` (mpMapIconManager) then `+ 0xA1B4` (the embedded
    // EventIconManager) -- reached here through the named accessor.
    mpGuiCache->GetMapIconManager()->GetEventIconManager().Update2DIcons(la2DIcons, li2DIconCount);

    // ---- roll the per-frame state ------------------------------------------------------
    // The published banks are consumed: they only live for the frame that published them.
    mGuiEventMapIconStatus.liNumberOfIcons = 0;
    mGuiEventMapIconStatus.lpSatNavIcons   = 0;
    mRoadSignIconStatus.mpRoadSignIcons    = 0;

    // ...and the hover record rolls into the last-frame slot, which is what every
    // "did the hover CHANGE this frame" test above keys off.
    mHoveredEventIconLastFrame = mHoveredEventIcon;
    mHoveredEventIcon.mHoveredDriveThroughID = 0;
    mHoveredEventIcon.mHoveredPlayerID       = 0;
    mHoveredEventIcon.muHoveredEventID       = 0;
    mHoveredEventIcon.mpcHoveredRoadName     = 0;
}

// ---------------------------------------------------------------------------
// @0x8246AE38 -- RenderComponent. The per-frame entry the GUI CustomRendererManager calls:
// open the buffer, install the cull-none rasteriser and the shared 2D screen transform,
// push the map's own mask over the view rect, draw everything, pop, close.
//
// The mask texture is picked by the published map type:
//   MAINMAP(0)                  -> mpBackgroundMaskTextureState (texture id 203)
//   PRERACE(1), LOADING_MAP(2)  -> mpPreRaceMaskTextureState    (texture id 202)
//   anything >= 3               -> mpBackgroundMaskTextureState
// (The console reaches the last two through the `v8 = v7 < 3` predicate it also feeds to
// the vsldoi that builds the {0,0,1,1} mask-UV vector -- the vector is the same on every
// arm, so only the texture pick survives here.)
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RenderComponent(CgsGui::ImRendererSet* lpRendererSet)
{
    CGS_ASSERT_AT(mePrepareStage == E_PREPARESTAGE_DONE,
               "mePrepareStage == E_PREPARESTAGE_DONE", CGS_ARTIST_FILE, 552);   // console line 552
    CGS_ASSERT_AT(lpRendererSet != 0, "lpImRenderers", CGS_ARTIST_FILE, 555);       // ARTIST 0x8246AE88: li r5,0x22b

    Im2dCommandBuffer* lpRenderBuffer = ResolveCrashNavBuffer(lpRendererSet);
    CGS_ASSERT_AT(lpRenderBuffer != 0, "lpImRenderers->mpIm2dRenderBuffer", CGS_ARTIST_FILE, 556);   // console line 556

    lpRenderBuffer->BeginRendering();                                   // X360 sub_824587B0
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);     // X360 dword_83010F3C
    lpRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());    // X360 unk_83011090

    const renderengine::TextureState* lpMaskTextureState;
    if (mRenderMainMapEvent.meMapType == GuiEventRenderMainMap::E_MAPTYPE_MAINMAP)
        lpMaskTextureState = mpBackgroundMaskTextureState;
    else if (mRenderMainMapEvent.meMapType < GuiEventRenderMainMap::E_MAPTYPE_COUNT)
        lpMaskTextureState = mpPreRaceMaskTextureState;
    else
        lpMaskTextureState = mpBackgroundMaskTextureState;

    // The mask covers the whole published view rect at the mask texture's full UV range
    // (the `vspltisw 1 / vcfsx / vperm / vsldoi` block builds exactly {0,0,1,1}).
    SetMaskRect(*lpRenderBuffer, lpMaskTextureState,
                mRenderMainMapEvent.mv4ViewRect, MakeV4_CrashNavIconRenderer(0.0f, 0.0f, 1.0f, 1.0f));

    RenderIcons(lpRenderBuffer);

    lpRenderBuffer->PopMask();
    lpRenderBuffer->EndRendering();                                     // X360 sub_82458898
}

// ============================================================================
// @0x82463E78 -- RenderRoadSign. One authored road sign: its pole quad, its coloured plate
// quad, and its two text lines, all anchored on the live RoadSignIcon's world position.
//
// Rebuilt on DWARF's `_compile/BrnGuiCustomRendererUnity.cpp:13182` entry (r37): the 28 `KV_*` constants are FUNCTION-LOCAL
// statics with ARTIST's first-use guard bits (dword 0x82FB39D0, bit n = the n-th declaration), the record is copy-assigned
// onto the stack (RoadSign::operator= 0x8244BBB8) and the road id is looked up in KAPC_ROADICON_FRAME_NAMES (DWARF
// BrnGuiShared.cpp:10, ARTIST .data 0x82F27C98).
void CrashNavIconRenderer::RenderRoadSign(Im2dCommandBuffer* lpRenderBuffer, s32 liIconIndex)
{
    CGS_ASSERT_STREAM_AT(mpTextRenderer != 0, "Text renderer not set!", CGS_ARTIST_FILE, 1884);   // lStrStream, DWARF cpp:1883

    // DWARF cpp:1890..:1897 -- the device-space normaliser and the five quad half sizes (ARTIST's guard bits 0x1..0x20).
    static Basic2dVector2 KV_DEVICE_SPACE_NORMALISER(0.00078125f, 0.0013888889f);   // 0x8203A46C 0x82057DD0
    static Basic2dVector2 KV_LARGE_SIGN_QUAD_HALF_SIZE(109.5f, 24.0f);                  // 0x82058190 0x82025D50
    static Basic2dVector2 KV_MID2_SIGN_QUAD_HALF_SIZE(80.5f, 24.0f);                    // 0x8205818C 0x82025D50
    static Basic2dVector2 KV_MID1_SIGN_QUAD_HALF_SIZE(68.0f, 24.0f);                    // 0x82058188 0x82025D50
    static Basic2dVector2 KV_SMALL_SIGN_QUAD_HALF_SIZE(53.0f, 24.0f);                   // 0x82058184 0x82025D50
    static Basic2dVector2 KV_POST_QUAD_HALF_SIZE(24.0f, 50.0f);                         // 0x82025D50 0x820138DC

    // DWARF cpp:1899..:1902 -- the text colours (guard bits 0x40..0x200).
    static Vector4 KV_GREEN_TEXT_COLOUR(0.90196079f, 0.90196079f, 0.90196079f, 1.0f);   // 0x82058180 0x82001C98
    static Vector4 KV_RED_TEXT_COLOUR(0.90196079f, 0.90196079f, 0.90196079f, 1.0f);     // 0x82058180 0x82001C98
    static Vector4 KV_SILVER_TEXT_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);                       // 0x82001CC0 0x82001C98
    static Vector4 KV_GOLD_TEXT_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);                         // 0x82001CC0 0x82001C98

    // DWARF cpp:1905..:1922 -- the atlas rects (guard bits 0x400..0x8000000). KV_SHEEN_UV is initialised and never read.
    static Basic4dVector4 KV_GOLD_LARGE_UV(0.0f, 0.0f, 0.46875f, 0.1015625f);   // 0x8205817C 0x820543CC
    static Basic4dVector4 KV_GOLD_MID1_UV(0.35546875f, 0.42578125f, 0.6484375f, 0.52734375f);   // 0x82058174 0x82058170 0x82058178 0x8205816C
    static Basic4dVector4 KV_GOLD_MID2_UV(0.4765625f, 0.109375f, 0.82421875f, 0.2109375f);   // 0x82058160 0x82058164 0x8205815C 0x82058168
    static Basic4dVector4 KV_GOLD_SMALL_UV(0.0f, 0.875f, 0.2265625f, 0.9765625f);   // 0x82054E64 0x82058158 0x82058154
    static Basic4dVector4 KV_RED_LARGE_UV(0.0f, 0.109375f, 0.46875f, 0.2109375f);   // 0x82058164 0x8205817C 0x82058168
    static Basic4dVector4 KV_RED_MID1_UV(0.35546875f, 0.53515625f, 0.6484375f, 0.63671875f);   // 0x82058174 0x82058150 0x82058178 0x8205814C
    static Basic4dVector4 KV_RED_MID2_UV(0.0f, 0.328125f, 0.34765625f, 0.4296875f);   // 0x82058140 0x82058144 0x82058148
    static Basic4dVector4 KV_RED_SMALL_UV(0.4765625f, 0.21875f, 0.703125f, 0.3203125f);   // 0x82058160 0x82058138 0x82058134 0x8205813C
    static Basic4dVector4 KV_GREEN_LARGE_UV(0.4765625f, 0.0f, 0.9453125f, 0.1015625f);   // 0x82058160 0x82058130 0x820543CC
    static Basic4dVector4 KV_GREEN_MID1_UV(0.0f, 0.65625f, 0.29296875f, 0.7578125f);   // 0x82058128 0x8205812C 0x82058124
    static Basic4dVector4 KV_GREEN_MID2_UV(0.0f, 0.4375f, 0.34765625f, 0.5390625f);   // 0x82058120 0x82058144 0x8205811C
    static Basic4dVector4 KV_SIGN_POLE_UV(0.30078125f, 0.65625f, 0.39453125f, 0.87109375f);   // 0x82058118 0x82058128 0x82058114 0x82058110
    static Basic4dVector4 KV_GREEN_SMALL_UV(0.7109375f, 0.21875f, 0.9375f, 0.3203125f);   // 0x8205810C 0x82058138 0x82058108 0x8205813C
    static Basic4dVector4 KV_SILVER_LARGE_UV(0.0f, 0.21875f, 0.46875f, 0.3203125f);   // 0x82058138 0x8205817C 0x8205813C
    static Basic4dVector4 KV_SILVER_MID1_UV(0.0f, 0.765625f, 0.29296875f, 0.8671875f);   // 0x82058104 0x8205812C 0x82058100
    static Basic4dVector4 KV_SILVER_MID2_UV(0.0f, 0.546875f, 0.34765625f, 0.6484375f);   // 0x820580FC 0x82058144 0x82058178
    static Basic4dVector4 KV_SILVER_SMALL_UV(0.67578125f, 0.328125f, 0.90234375f, 0.4296875f);   // 0x820580F8 0x82058140 0x820580F4 0x82058148
    static Basic4dVector4 KV_SHEEN_UV(0.35546875f, 0.328125f, 0.66796875f, 0.41796875f);   // 0x82058174 0x82058140 0x820580F0 0x820580EC

    RoadSign lRoadSign;                                          // DWARF cpp:1925
    lRoadSign = mRoadSignList.maRoadSigns[liIconIndex];          // RoadSign::operator= 0x8244BBB8
    s32 liRoadSignIconIndex;                                     // DWARF cpp:1927

    for (liRoadSignIconIndex = 0; liRoadSignIconIndex < 65; ++liRoadSignIconIndex)
    {
        if (strcmp(lRoadSign.mpcRoadId, KAPC_ROADICON_FRAME_NAMES[liRoadSignIconIndex]) == 0)
        {
            break;
        }
        if (liRoadSignIconIndex == E_ROADICON_COUNT)
        {
            return;
        }
    }

    // The shared hover latch (PS3 cpp:1945..:1955), keyed on the hovered ROAD NAME.
    if ((mHoveredEventIconLastFrame.mpcHoveredRoadName == 0 && mHoveredEventIcon.mpcHoveredRoadName != 0) ||
        (mHoveredEventIcon.mpcHoveredRoadName != 0 &&
         strcmp(mHoveredEventIconLastFrame.mpcHoveredRoadName, mHoveredEventIcon.mpcHoveredRoadName) != 0))
    {
        mfHoveredIconScaleFactor = 1.0f;
        mfHoveredIconScaleEndTime = mpGuiCache->GetTime() + KF_SELECTED_GROW_TIME;
        mfHoveredIconGrowing = true;
    }
    else if (mfHoveredIconScaleEndTime < mpGuiCache->GetTime() && mHoveredEventIconLastFrame.mpcHoveredRoadName != 0)
    {
        mfHoveredIconGrowing = false;
        mfHoveredIconScaleFactor = 1.0f;
    }


    Basic4dVector4 lv4SignUVRect;                                // DWARF cpp:1959
    Basic4dVector4 lv4PostUVRect;                                // DWARF cpp:1960
    Vector4 lv4TextColour;                                       // DWARF cpp:1961
    Basic2dVector2 lv2TopLeft;                                   // DWARF cpp:1964
    Basic2dVector2 lv2BottomLeft;
    Basic2dVector2 lv2TopRight;
    Basic2dVector2 lv2BottomRight;
    Vector2 lv2ScreenPosVpu;                                     // DWARF cpp:1969
    Basic2dVector2 lv2ScreenPos;                                 // DWARF cpp:1970

    lv4PostUVRect = KV_SIGN_POLE_UV;
    lv2ScreenPosVpu = MapTransform::WorldToDevice(MapTransform::Unflatten(mRoadSignIconStatus.mpRoadSignIcons[liRoadSignIconIndex].mv2WorldPos), false);
    lv2ScreenPos.Set(lv2ScreenPosVpu.GetX(), lv2ScreenPosVpu.GetY());

    // ---- the POLE quad ---------------------------------------------------------------
    lv2TopLeft.Set(-KV_POST_QUAD_HALF_SIZE.x, -KV_POST_QUAD_HALF_SIZE.y);
    lv2TopLeft = lv2TopLeft * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomLeft.Set(-KV_POST_QUAD_HALF_SIZE.x, KV_POST_QUAD_HALF_SIZE.y);
    lv2BottomLeft = lv2BottomLeft * mRoadSignIconStatus.mfScaleFactor;
    lv2TopRight.Set(KV_POST_QUAD_HALF_SIZE.x, -KV_POST_QUAD_HALF_SIZE.y);
    lv2TopRight = lv2TopRight * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomRight.Set(KV_POST_QUAD_HALF_SIZE.x, KV_POST_QUAD_HALF_SIZE.y);
    lv2BottomRight = lv2BottomRight * mRoadSignIconStatus.mfScaleFactor;
    Basic2dVector2 lv2PoleOffset = lRoadSign.mvPoleOffset * mRoadSignIconStatus.mfScaleFactor;   // DWARF cpp:1984
    lv2TopLeft += lv2ScreenPos;
    lv2BottomLeft += lv2ScreenPos;
    lv2TopRight += lv2ScreenPos;
    lv2BottomRight += lv2ScreenPos;
    lv2TopLeft += lv2PoleOffset;
    lv2BottomLeft += lv2PoleOffset;
    lv2TopRight += lv2PoleOffset;
    lv2BottomRight += lv2PoleOffset;
    lv2TopLeft *= KV_DEVICE_SPACE_NORMALISER;
    lv2BottomLeft *= KV_DEVICE_SPACE_NORMALISER;
    lv2TopRight *= KV_DEVICE_SPACE_NORMALISER;
    lv2BottomRight *= KV_DEVICE_SPACE_NORMALISER;

    RenderQuad(lpRenderBuffer, lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight,
               rw::math::vpu::GetVector4_One(),
               mpRoadSignsTextureState,
               CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard,
               lv4PostUVRect);

    // ---- the PLATE quad: the size picks the half extents, the colour picks the atlas rect and the text colour ----
    switch (lRoadSign.meSignSize)
    {
    case RoadSign::E_SIGNSIZE_LARGE:
        lv2TopLeft.Set(-KV_LARGE_SIGN_QUAD_HALF_SIZE.x, -KV_LARGE_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomLeft.Set(-KV_LARGE_SIGN_QUAD_HALF_SIZE.x, KV_LARGE_SIGN_QUAD_HALF_SIZE.y);
        lv2TopRight.Set(KV_LARGE_SIGN_QUAD_HALF_SIZE.x, -KV_LARGE_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomRight.Set(KV_LARGE_SIGN_QUAD_HALF_SIZE.x, KV_LARGE_SIGN_QUAD_HALF_SIZE.y);
        lv2TopLeft = lv2TopLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomLeft = lv2BottomLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2TopRight = lv2TopRight * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomRight = lv2BottomRight * mRoadSignIconStatus.mfScaleFactor;
        switch (mRoadSignIconStatus.mpRoadSignIcons[liRoadSignIconIndex].meSignColour)
        {
        case RoadSignIcon::E_SIGN_COLOUR_GREEN:
            lv4SignUVRect = KV_GREEN_LARGE_UV;
            lv4TextColour = KV_GREEN_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_RED:
            lv4SignUVRect = KV_RED_LARGE_UV;
            lv4TextColour = KV_RED_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_SILVER:
            lv4SignUVRect = KV_SILVER_LARGE_UV;
            lv4TextColour = KV_SILVER_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_GOLD:
            lv4SignUVRect = KV_GOLD_LARGE_UV;
            lv4TextColour = KV_GOLD_TEXT_COLOUR;
            break;
        default:
            CGS_FAIL_AT("Unknown sign colour", CGS_ARTIST_FILE, 2050);
            return;
        }
        break;
    case RoadSign::E_SIGNSIZE_MID_1:
        lv2TopLeft.Set(-KV_MID1_SIGN_QUAD_HALF_SIZE.x, -KV_MID1_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomLeft.Set(-KV_MID1_SIGN_QUAD_HALF_SIZE.x, KV_MID1_SIGN_QUAD_HALF_SIZE.y);
        lv2TopRight.Set(KV_MID1_SIGN_QUAD_HALF_SIZE.x, -KV_MID1_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomRight.Set(KV_MID1_SIGN_QUAD_HALF_SIZE.x, KV_MID1_SIGN_QUAD_HALF_SIZE.y);
        lv2TopLeft = lv2TopLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomLeft = lv2BottomLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2TopRight = lv2TopRight * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomRight = lv2BottomRight * mRoadSignIconStatus.mfScaleFactor;
        switch (mRoadSignIconStatus.mpRoadSignIcons[liRoadSignIconIndex].meSignColour)
        {
        case RoadSignIcon::E_SIGN_COLOUR_GREEN:
            lv4SignUVRect = KV_GREEN_MID1_UV;
            lv4TextColour = KV_GREEN_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_RED:
            lv4SignUVRect = KV_RED_MID1_UV;
            lv4TextColour = KV_RED_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_SILVER:
            lv4SignUVRect = KV_SILVER_MID1_UV;
            lv4TextColour = KV_SILVER_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_GOLD:
            lv4SignUVRect = KV_GOLD_MID1_UV;
            lv4TextColour = KV_GOLD_TEXT_COLOUR;
            break;
        default:
            CGS_FAIL_AT("Unknown sign colour", CGS_ARTIST_FILE, 2096);
            return;
        }
        break;
    case RoadSign::E_SIGNSIZE_MID_2:
        lv2TopLeft.Set(-KV_MID2_SIGN_QUAD_HALF_SIZE.x, -KV_MID2_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomLeft.Set(-KV_MID2_SIGN_QUAD_HALF_SIZE.x, KV_MID2_SIGN_QUAD_HALF_SIZE.y);
        lv2TopRight.Set(KV_MID2_SIGN_QUAD_HALF_SIZE.x, -KV_MID2_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomRight.Set(KV_MID2_SIGN_QUAD_HALF_SIZE.x, KV_MID2_SIGN_QUAD_HALF_SIZE.y);
        lv2TopLeft = lv2TopLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomLeft = lv2BottomLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2TopRight = lv2TopRight * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomRight = lv2BottomRight * mRoadSignIconStatus.mfScaleFactor;
        switch (mRoadSignIconStatus.mpRoadSignIcons[liRoadSignIconIndex].meSignColour)
        {
        case RoadSignIcon::E_SIGN_COLOUR_GREEN:
            lv4SignUVRect = KV_GREEN_MID2_UV;
            lv4TextColour = KV_GREEN_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_RED:
            lv4SignUVRect = KV_RED_MID2_UV;
            lv4TextColour = KV_RED_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_SILVER:
            lv4SignUVRect = KV_SILVER_MID2_UV;
            lv4TextColour = KV_SILVER_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_GOLD:
            lv4SignUVRect = KV_GOLD_MID2_UV;
            lv4TextColour = KV_GOLD_TEXT_COLOUR;
            break;
        default:
            CGS_FAIL_AT("Unknown sign colour", CGS_ARTIST_FILE, 2142);
            return;
        }
        break;
    case RoadSign::E_SIGNSIZE_SMALL:
        lv2TopLeft.Set(-KV_SMALL_SIGN_QUAD_HALF_SIZE.x, -KV_SMALL_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomLeft.Set(-KV_SMALL_SIGN_QUAD_HALF_SIZE.x, KV_SMALL_SIGN_QUAD_HALF_SIZE.y);
        lv2TopRight.Set(KV_SMALL_SIGN_QUAD_HALF_SIZE.x, -KV_SMALL_SIGN_QUAD_HALF_SIZE.y);
        lv2BottomRight.Set(KV_SMALL_SIGN_QUAD_HALF_SIZE.x, KV_SMALL_SIGN_QUAD_HALF_SIZE.y);
        lv2TopLeft = lv2TopLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomLeft = lv2BottomLeft * mRoadSignIconStatus.mfScaleFactor;
        lv2TopRight = lv2TopRight * mRoadSignIconStatus.mfScaleFactor;
        lv2BottomRight = lv2BottomRight * mRoadSignIconStatus.mfScaleFactor;
        switch (mRoadSignIconStatus.mpRoadSignIcons[liRoadSignIconIndex].meSignColour)
        {
        case RoadSignIcon::E_SIGN_COLOUR_GREEN:
            lv4SignUVRect = KV_GREEN_SMALL_UV;
            lv4TextColour = KV_GREEN_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_RED:
            lv4SignUVRect = KV_RED_SMALL_UV;
            lv4TextColour = KV_RED_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_SILVER:
            lv4SignUVRect = KV_SILVER_SMALL_UV;
            lv4TextColour = KV_SILVER_TEXT_COLOUR;
            break;
        case RoadSignIcon::E_SIGN_COLOUR_GOLD:
            lv4SignUVRect = KV_GOLD_SMALL_UV;
            lv4TextColour = KV_GOLD_TEXT_COLOUR;
            break;
        default:
            CGS_FAIL_AT("Unknown sign colour", CGS_ARTIST_FILE, 2188);
            return;
        }
        break;
    default:
        CGS_FAIL_AT("Unknown sign size", CGS_ARTIST_FILE, 2197);
        return;
    }

    Basic2dVector2 lv2RoadSignOffset = lRoadSign.mvSignOffset * mRoadSignIconStatus.mfScaleFactor;   // DWARF cpp:2208
    lv2TopLeft += lv2ScreenPos;
    lv2BottomLeft += lv2ScreenPos;
    lv2TopRight += lv2ScreenPos;
    lv2BottomRight += lv2ScreenPos;
    lv2TopLeft += lv2RoadSignOffset;
    lv2BottomLeft += lv2RoadSignOffset;
    lv2TopRight += lv2RoadSignOffset;
    lv2BottomRight += lv2RoadSignOffset;
    lv2TopLeft *= KV_DEVICE_SPACE_NORMALISER;
    lv2BottomLeft *= KV_DEVICE_SPACE_NORMALISER;
    lv2TopRight *= KV_DEVICE_SPACE_NORMALISER;
    lv2BottomRight *= KV_DEVICE_SPACE_NORMALISER;

    RenderQuad(lpRenderBuffer, lv2TopLeft, lv2BottomLeft, lv2TopRight, lv2BottomRight,
               rw::math::vpu::GetVector4_One(),
               mpRoadSignsTextureState,
               CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard,
               lv4SignUVRect);

    // ---- the two text lines ---------------------------------------------------------------
    static f32 KF_FONTFACTOR = 1.15f;     // DWARF cpp:2235, ARTIST .data 0x82F25C80
    static f32 KF_CHAR_SPACING = 0.9f;    // DWARF cpp:2236, ARTIST .data 0x82F25C7C
    Basic2dVector2 lv2TopLeftBounds;      // DWARF cpp:2247
    Basic2dVector2 lv2BottomRightBounds;  // DWARF cpp:2248

    // Line 0 -- right-aligned inside the authored text box.
    lv2TopLeftBounds = lRoadSign.mvTextOffset * mRoadSignIconStatus.mfScaleFactor;
    lv2TopLeftBounds += lv2ScreenPos;
    lv2TopLeftBounds += lRoadSign.mavIndividualTextOffsets[0] * mRoadSignIconStatus.mfScaleFactor;
    lv2TopLeftBounds += Basic2dVector2(lRoadSign.mavTextBoxBounds[0].X(), lRoadSign.mavTextBoxBounds[0].Y()) * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomRightBounds = lRoadSign.mvTextOffset * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomRightBounds += lv2ScreenPos;
    lv2BottomRightBounds += lRoadSign.mavIndividualTextOffsets[0] * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomRightBounds += Basic2dVector2(lRoadSign.mavTextBoxBounds[0].Z(), lRoadSign.mavTextBoxBounds[0].W()) * mRoadSignIconStatus.mfScaleFactor;
    // DWARF h:68 declares mapcText as `char *[2]`; TextObject::SetText takes the font's CgsUtf8 text (CgsFontRenderer.h:96).
    mTextObject.SetText(reinterpret_cast<const CgsResource::CgsUtf8*>(lRoadSign.mapcText[0]));
    mTextObject.mfFontHeight = (lRoadSign.mafFontSize[0] * KF_FONTFACTOR) * mRoadSignIconStatus.mfScaleFactor;
    mTextObject.mTextColour = CgsGui::ParticleSystem2d::GetRGBA(lv4TextColour);
    mTextObject.mv2TopLeft = lv2TopLeftBounds;
    mTextObject.mv2BottomRight = lv2BottomRightBounds;
    mTextObject.mfCharSpacingMultiplier = KF_CHAR_SPACING;
    mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_RIGHT;
    mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.mpUtf8String));
    lpRenderBuffer->SetTransform(mTextTransform);
    mpTextRenderer->RenderString(lpRenderBuffer, mTextObject);

    // Line 1 -- left-aligned at a bare anchor point.
    lv2TopLeftBounds = lRoadSign.mvTextOffset * mRoadSignIconStatus.mfScaleFactor;
    lv2TopLeftBounds += lv2ScreenPos;
    lv2TopLeftBounds += lRoadSign.mavIndividualTextOffsets[1] * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomRightBounds = lRoadSign.mvTextOffset * mRoadSignIconStatus.mfScaleFactor;
    lv2BottomRightBounds += lv2ScreenPos;
    lv2BottomRightBounds += lRoadSign.mavIndividualTextOffsets[1] * mRoadSignIconStatus.mfScaleFactor;
    // DWARF h:68 char *[2] mapcText, CgsFontRenderer.h:96 SetText(const CgsUtf8*): the same cast as line 0.
    mTextObject.SetText(reinterpret_cast<const CgsResource::CgsUtf8*>(lRoadSign.mapcText[1]));
    mTextObject.mfFontHeight = (lRoadSign.mafFontSize[1] * KF_FONTFACTOR) * mRoadSignIconStatus.mfScaleFactor;
    mTextObject.mTextColour = CgsGui::ParticleSystem2d::GetRGBA(lv4TextColour);
    mTextObject.mv2TopLeft = lv2TopLeftBounds;
    mTextObject.mv2BottomRight = lv2BottomRightBounds;
    mTextObject.mfCharSpacingMultiplier = KF_CHAR_SPACING;
    mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_LEFT;
    mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.mpUtf8String));
    mpTextRenderer->RenderString(lpRenderBuffer, mTextObject);

    lpRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());   // unk_83011090
}
} // namespace BrnGui
