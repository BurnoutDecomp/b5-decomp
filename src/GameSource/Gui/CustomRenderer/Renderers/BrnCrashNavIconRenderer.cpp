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
    // DWARF BrnCrashNavIconRenderer.cpp:721..:723 are the only locals; ARTIST compares both loop indices unsigned
    // (cmplwi 0x82456798, 0x82456ADC, 0x82456B94) and inlines CalculateUVsForIndex in both passes.
    s32 liTextureIndex;
    u32 luIconTypeIndex;
    u32 luEventTypeIndex;

    // ---- full icon set: 2 icon types x 11 event types ----
    for (luIconTypeIndex = 0; luIconTypeIndex < E_CRASHNAVICON_NUM; ++luIconTypeIndex)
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
                liTextureIndex = 6;
                break;
            case 5:
                liTextureIndex = 5;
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
                CGS_FAIL_AT("BrnCrashNavIconRenderer.InitEventTypeUvs(): Unknown event type. Using default. This error is skippable.",
                            CGS_ARTIST_FILE, 802);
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
    for (luIconTypeIndex = 0; luIconTypeIndex < E_CRASHNAVICON_NUM; ++luIconTypeIndex)
    {
        for (luEventTypeIndex = 0; luEventTypeIndex < E_CRASHNAVICON_EVENTTYPE_MINI_INDEX_COUNT; ++luEventTypeIndex)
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

// ---------------------------------------------------------------------------
// @0x82456168 -- RecvEvent. The renderer's whole input surface: the GuiCache bind, the
// road-sign font adopt, the per-frame map view record, and the five crash-nav status
// payloads the map screen publishes on channel 41.
// ---------------------------------------------------------------------------
void CrashNavIconRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
{
    switch (lEventType)
    {
    case KI_EVENT_GUI_CACHE:
    {
        const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid GUI cache pointer", CGS_ARTIST_FILE, 380);
        mpGuiCache = lpCacheEvent->mpCachePointer;
        break;
    }

    case KI_EVENT_RENDER_MAIN_MAP:
        mRenderMainMapEvent = *static_cast<const GuiEventRenderMainMap*>(lpEvent);   // 0x82456460, 0x30 bytes
        break;

    case KI_EVENT_DRAW_EVENT_ICONS:
    {
        const GuiEventDrawEventIcons* lpDrawIconsEvent = reinterpret_cast<const GuiEventDrawEventIcons*>(lpEvent);
        if (lpDrawIconsEvent->GetDrawIcons() != mbRenderEventStarts || lpDrawIconsEvent->GetDisplayType() != meIconDisplayType)
        {
            if (lpDrawIconsEvent->GetFadeTime() > 0.0f)
            {
                mbOldTypeFading = true;
                mfIconFadeStartTime = mpGuiCache->GetTime();
                mfIconFadeEndTime = mfIconFadeStartTime + lpDrawIconsEvent->GetFadeTime();
                meFadingIconDisplayType = meIconDisplayType == GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT
                                              ? lpDrawIconsEvent->GetDisplayType() : meIconDisplayType;
            }
            mbRenderEventStarts = lpDrawIconsEvent->GetDrawIcons();
            meIconDisplayType = lpDrawIconsEvent->GetDisplayType();
            lpDrawIconsEvent->GetIgnoreIcons(mauIconsToIgnore, &miNumIconsToIgnore);
        }
        break;
    }

    case KI_EVENT_FILTER_EVENT_ICONS:
    {
        const GuiEventFilterEventIcons* lpFilterEventIcons = reinterpret_cast<const GuiEventFilterEventIcons*>(lpEvent);
        meGameModeFilter = lpFilterEventIcons->meModeToFilter;
        break;
    }

    case KI_EVENT_SET_INSPECTED_ICON:
    {
        const GuiEventSetInspectedEventIcon* lpInspectedEventIcon = reinterpret_cast<const GuiEventSetInspectedEventIcon*>(lpEvent);
        muInspectedEventID = lpInspectedEventIcon->muInspectedEventID;
        break;
    }

    case KI_EVENT_SET_HOVERED_ICON:
    {
        const GuiEventSetHoveredEventIcon* lpHoveredEventIcon = reinterpret_cast<const GuiEventSetHoveredEventIcon*>(lpEvent);
        // At most one of the three ids is set. ARTIST tests nothing set or a drive-through alone first: both read the same two
        // words, so its compare of the drive-through id (0x82456574) has no branch.
        CGS_ASSERT_STREAM_AT((lpHoveredEventIcon->mHoveredDriveThroughID == 0 && lpHoveredEventIcon->mHoveredPlayerID == 0 && lpHoveredEventIcon->muHoveredEventID == 0) ||
                             (lpHoveredEventIcon->mHoveredDriveThroughID != 0 && lpHoveredEventIcon->mHoveredPlayerID == 0 && lpHoveredEventIcon->muHoveredEventID == 0) ||
                             (lpHoveredEventIcon->mHoveredDriveThroughID == 0 && lpHoveredEventIcon->mHoveredPlayerID != 0 && lpHoveredEventIcon->muHoveredEventID == 0) ||
                             (lpHoveredEventIcon->mHoveredDriveThroughID == 0 && lpHoveredEventIcon->mHoveredPlayerID == 0 && lpHoveredEventIcon->muHoveredEventID != 0),
                             "Invalid icon hover state - cannot hover over two icon types at once.", CGS_ARTIST_FILE, 451);
        mHoveredEventIcon = *lpHoveredEventIcon;
        break;
    }

    case KI_EVENT_MAP_CURSOR_STATUS:
    {
        const GuiEventMapCursorStatus* lpMapCursorStatus = reinterpret_cast<const GuiEventMapCursorStatus*>(lpEvent);
        CGS_ASSERT_AT(lpMapCursorStatus != 0, "lpMapCursorStatus", CGS_ARTIST_FILE, 461);
        mGuiEventMapCursorStatus = *lpMapCursorStatus;
        break;
    }

    case KI_EVENT_MAP_ICON_STATUS:
    {
        const GuiEventMapIconStatus* lpMapIconStatus = reinterpret_cast<const GuiEventMapIconStatus*>(lpEvent);
        CGS_ASSERT_AT(lpMapIconStatus != 0, "lpMapIconStatus", CGS_ARTIST_FILE, 471);
        mGuiEventMapIconStatus = *lpMapIconStatus;
        break;
    }

    case KI_EVENT_ROAD_SIGN_ICON_STATUS:
    {
        const GuiEventRoadSignIconStatus* lRoadSignIconStatus = reinterpret_cast<const GuiEventRoadSignIconStatus*>(lpEvent);
        CGS_ASSERT_AT(lRoadSignIconStatus != 0, "lRoadSignIconStatus", CGS_ARTIST_FILE, 481);
        mRoadSignIconStatus = *lRoadSignIconStatus;
        break;
    }

    case KI_EVENT_LOAD_NOTIFICATION:
    {
        const CgsGui::GuiEventLoadNotification* lpLoadNotification = static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        // The message names InGameMessageRenderer in the console's own text (0x820577D8).
        CGS_ASSERT_STREAM_AT(*static_cast<void* const*>(lpLoadNotification->mResourceHandle.mpResourceMemory) != 0,
                             "Invalid resource data sent InGameMessageRenderer::RecvEvent", CGS_ARTIST_FILE, 491);
        if (lpLoadNotification->meRequestType == KI_REQUESTTYPE_FONTDATA)
        {
            CgsResource::SafeResourceHandle<CgsResource::Font> lpFont;
            lpFont = lpLoadNotification->mResourceHandle;
            CGS_ASSERT_AT(lpFont != CgsResource::NULLResourceHandle, "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 497);

            const char* lpcFontName = lpFont->macTypefaceFamilyName;
            if (mTextObject.mpFont == CgsResource::NULLResourceHandle &&
                _strnicmp(lpcFontName, mpLanguageManager->GetDefaultFont(), std::strlen(mpLanguageManager->GetDefaultFont())) == 0)
            {
                mTextObject.mpFont = lpFont;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "CrashNavIconRenderer: using default font " << mTextObject.mpFont->macTypefaceFamilyName << "/"
                                               << mTextObject.mpFont->macTypefaceStyleName << "\n";
                }
            }
            if (_strnicmp(lpcFontName, "B5EACONDISS", 11) == 0)
            {
                mTextObject.mpFont = lpFont;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "CrashNavIconRenderer: using font " << mTextObject.mpFont->macTypefaceFamilyName << "/"
                                               << mTextObject.mpFont->macTypefaceStyleName << "\n";
                }
            }
        }
        break;
    }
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
// A consequence of the host width that this TU reproduces deliberately:
//  * mRivalIcons / mStartFinishIcons / mGuiEventMapIconStatus.lpSatNavIcons are walked with
//    array indexing and named CrashNavMapIcon methods. On the console the element is the
//    0x1F0-byte GUI component and the icon subobject sits at element+0x90 (hence the
//    RenderRivals `this + 608` vs the RenderDriveThroughs `this + 464` pair, 0x90 apart) --
//    a distinction that does not survive to the host and must not be re-introduced.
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
// BrnCustomRendererManager.h and links against the one body in BrnCustomRenderer.cpp
// (X360 @0x82450BE0). Replace it with the include the moment the type fork is retired.
// ---------------------------------------------------------------------------
void SetMaskRect(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer,
                 const renderengine::TextureState* lpTextureState,
                 const rw::math::vpu::Vector4& lrv4Rect,
                 const rw::math::vpu::Vector4& lrv4MaskUVs);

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
}
const renderengine::RGBA8 CrashNavIconRenderer::K_WHITE_COLOUR(255, 255, 255, 255);   // DWARF; 0x82F25BC8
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
    rw::math::fpu::Matrix33Template<f32> lm33Rotation(             // DWARF cpp:2752
        lfCosRotation, lfSinRotation, 0.0f,
        -lfSinRotation, lfCosRotation, 0.0f,
        0.0f, 0.0f, 1.0f );

    // Half the rect's size, then its centre (0x8245DD78..0x8245DD9C); DWARF lists the two Vector3Template::Set calls.
    Vector3 lv3OriginOffsets;
    Vector3 lv3Position;
    lv3OriginOffsets.Set((lv4InputRect.Z() - lv4InputRect.X()) * 0.5f, (lv4InputRect.W() - lv4InputRect.Y()) * 0.5f, 0.0f);
    lv3Position.Set(lv4InputRect.X() + lv3OriginOffsets.X(), lv4InputRect.Y() + lv3OriginOffsets.Y(), 0.0f);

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
void CrashNavIconRenderer::CalculateUVsForIndex(s32 liFrame,
                                          CgsGraphics::Basic2dColouredVertex::Vector2& lv2TopLeft, CgsGraphics::Basic2dColouredVertex::Vector2& lv2BottomLeft,
                                          CgsGraphics::Basic2dColouredVertex::Vector2& lv2TopRight, CgsGraphics::Basic2dColouredVertex::Vector2& lv2BottomRight,
                                          f32 lfTextureWidth, f32 lfTextureHeight,
                                          f32 lfIconWidth, f32 lfIconHeight)
{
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
        if (luEventId == mauIconsToIgnore[li])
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
void CrashNavIconRenderer::GetIconInformation(u32 luIconIndex, bool* lpbFiltered, bool* lpbIsMiniIcon, u32* lpuEventID,
                                              ECrashNavIconType* lpeIconType, u32* lpEventTypeIndex, Vector3& lPosition) const
{
    CGS_ASSERT_AT(lpbFiltered != 0, "lpbFiltered", CGS_ARTIST_FILE, 926);
    CGS_ASSERT_AT(lpuEventID != 0, "lpuEventID", CGS_ARTIST_FILE, 927);
    CGS_ASSERT_AT(lpeIconType != 0, "lpeIconType", CGS_ARTIST_FILE, 928);

    const GuiEventDrawEventIcons::EIconDisplayType leActiveIconType = GetActiveIconType();
    switch (leActiveIconType)
    {
    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS:
    {
        const BrnProgression::ProfileEvent* lpProfileEvent = mpGuiCache->GetProfileEvent(luIconIndex);
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromEventID(lpProfileEvent->GetID());
        const BrnProgression::RaceEventData* lpRaceEventData =
            mpGuiCache->GetWorldDataController()->GetEventInfoFromEventId(lpProfileEvent->GetID());

        *lpuEventID = lpProfileEvent->GetID();

        // In freeburn the game-mode filter decides; in an event only that event's own icon stays.
        if (mpGuiCache->IsInFreeburn())
        {
            *lpbFiltered = meGameModeFilter != lpRaceEventData->GetMode() && meGameModeFilter != 6;
        }
        else
        {
            *lpbFiltered = mpGuiCache->GetEventID() != lpProfileEvent->GetID();
        }

        *lpEventTypeIndex = lpRaceEventData->GetMode();
        if ((lpProfileEvent->GetFlags() & BrnProgression::ProfileEvent::E_FLAG_RANK_WIN) != 0 ||
            (lpProfileEvent->GetFlags() & BrnProgression::ProfileEvent::E_FLAG_NON_RANK_WIN) != 0 ||
            ((lpProfileEvent->GetFlags() & BrnProgression::ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE) != 0 &&
             *lpEventTypeIndex == BrnProgression::RaceEventData::E_MODE_BURNING_ROUTE))
        {
            *lpeIconType = E_CRASHNAVICON_EVENT_COMPLETED;
        }
        else
        {
            *lpeIconType = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        }

        // The burning route of the car the player owns has its own icon.
        if (*lpEventTypeIndex == BrnProgression::RaceEventData::E_MODE_BURNING_ROUTE)
        {
            if (lpRaceEventData->GetSpecialEventCarId() == mpGuiCache->GetLocalPlayerOriginalCarId())
            {
                *lpEventTypeIndex = 10;
            }
        }

        lPosition = lpEventStart->GetPosition();

        if (*lpEventTypeIndex < KU_ICON_EVENT_TYPE_ONLINE_OFFSET && mHoveredEventIcon.muHoveredEventID != lpProfileEvent->GetID() && meGameModeFilter == 6)
        {
            *lpEventTypeIndex = KAU_EVENTMODE_TO_MINI_ICON_COLUMN[*lpEventTypeIndex];
            *lpbIsMiniIcon = true;
        }
        else if (*lpEventTypeIndex == 10 && mHoveredEventIcon.muHoveredEventID != lpProfileEvent->GetID() && meGameModeFilter == 6)
        {
            *lpEventTypeIndex = E_CRASHNAVICON_EVENTTYPE_MINI_INDEX_CURRENT_BURNINGROUTE;
            *lpbIsMiniIcon = true;
        }
        else
        {
            *lpbIsMiniIcon = false;
        }
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS:
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromIndex(luIconIndex);
        // ARTIST fetches the event record and reads nothing from it (0x82457048).
        const BrnProgression::RaceEventData* lpRaceEventData =
            mpGuiCache->GetWorldDataController()->GetOnlineEventInfoFromEventId(lpEventStart->GetEventID());
        (void)lpRaceEventData;

        *lpuEventID = lpEventStart->GetEventID();
        *lpeIconType = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        *lpbFiltered = mOnlineStartpointsToIgnore.Contains(lpEventStart->GetJunctionID());
        *lpbIsMiniIcon = false;
        lPosition = lpEventStart->GetPosition();
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS:
    {
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
        mpGuiCache->GetOnlineLandmarkInfoAtPositionInList(static_cast<s32>(luIconIndex), &lIconInfo);

        *lpuEventID = lIconInfo.GetLandmarkIndexHalf();
        *lpbFiltered = false;
        *lpeIconType = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        *lpbIsMiniIcon = false;
        lPosition.mV = lIconInfo.GetPositionLane().mV;
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_FINISH_POINTS:
    {
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
        mpGuiCache->GetOnlineFinishPoint(static_cast<s32>(luIconIndex), &lIconInfo);

        *lpuEventID = lIconInfo.GetLandmarkIndexHalf();
        *lpbFiltered = false;
        *lpeIconType = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpbIsMiniIcon = false;
        *lpEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        lPosition.mV = lIconInfo.GetPositionLane().mV;
        break;
    }

    case GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_PRESETS:
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(
                mpGuiCache->GetPresetEvent(static_cast<s32>(luIconIndex))->GetTrafficLightTriggerId());
        const BrnProgression::RaceEventData* lpRaceEventData =
            mpGuiCache->GetWorldDataController()->GetOnlineEventInfoFromEventId(lpEventStart->GetEventID());
        (void)lpRaceEventData;   // fetched and unused, as above (0x82457150)

        *lpuEventID = mpGuiCache->GetPresetEvent(static_cast<s32>(luIconIndex))->GetEventID();
        *lpbFiltered = false;
        *lpeIconType = E_CRASHNAVICON_EVENT_NOTATTEMPTED;
        *lpbIsMiniIcon = false;
        *lpEventTypeIndex = KU_ICON_EVENT_TYPE_ONLINE_OFFSET;
        lPosition = lpEventStart->GetPosition();
        break;
    }

    default:
        CGS_FAIL_AT("Invalid icon display type in GetIconInformation", CGS_ARTIST_FILE, 1101);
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
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];

    // Animation state 4: the cursor is hidden (0x8245D918).
    if (mGuiEventMapCursorStatus.miAnimationState != 4)
    {
        static Basic4dVector4 KV_CURSOR_UV_RECT(0.0f, 0.0f, 0.515625f, 0.515625f);   // 0x82FB3770, guard 0x82FB3780; 0x82057DD4

        static f32 KF_CURSOR_HALF_WIDTH_SELECTED = 0.052f;       // 0x82F25C64
        static f32 KF_CURSOR_HALF_HEIGHT_SELECTED = 0.09f;       // 0x82F25C60

        static f32 KF_CURSOR_X_OFFSET_SELECTED = -0.007f;        // 0x82F25C5C
        static f32 KF_CURSOR_Y_OFFSET_SELECTED = 0.015f;         // 0x82F25C58

        static f32 KF_CURSOR_HALF_WIDTH_UNSELECTED = 0.026f;     // 0x82F25C54
        static f32 KF_CURSOR_HALF_HEIGHT_UNSELECTED = 0.045f;    // 0x82F25C50

        static f32 KF_CURSOR_X_OFFSET_UNSELECTED = -0.0035f;     // 0x82F25C4C
        static f32 KF_CURSOR_Y_OFFSET_UNSELECTED = 0.007f;       // 0x82F25C48

        f32 lfCursorHalfWidth;
        f32 lfCursorHalfHeight;

        lVertexList[0].mv2Tex0UV.Set(KV_CURSOR_UV_RECT.X(), KV_CURSOR_UV_RECT.Y());
        lVertexList[1].mv2Tex0UV.Set(KV_CURSOR_UV_RECT.X(), KV_CURSOR_UV_RECT.W());
        lVertexList[2].mv2Tex0UV.Set(KV_CURSOR_UV_RECT.Z(), KV_CURSOR_UV_RECT.Y());
        lVertexList[3].mv2Tex0UV.Set(KV_CURSOR_UV_RECT.Z(), KV_CURSOR_UV_RECT.W());
        lVertexList[0].mv4Colour = CgsGraphics::RGBA8(255, 255, 255, 255);
        lVertexList[1].mv4Colour = CgsGraphics::RGBA8(255, 255, 255, 255);
        lVertexList[2].mv4Colour = CgsGraphics::RGBA8(255, 255, 255, 255);
        lVertexList[3].mv4Colour = CgsGraphics::RGBA8(255, 255, 255, 255);

        // Screen pixels to device space: 1 / 1280 (0x8203A46C) and 1 / 720 (0x82057DD0).
        f32 lfCursorX = static_cast<f32>(mGuiEventMapCursorStatus.mv2Position.X()) * 0.00078125f;
        f32 lfCursorY = static_cast<f32>(mGuiEventMapCursorStatus.mv2Position.Y()) * 0.0013888889f;

        if (mGuiEventMapCursorStatus.miDisplayState == 0)
        {
            lfCursorHalfWidth = KF_CURSOR_HALF_WIDTH_SELECTED;
            lfCursorHalfHeight = KF_CURSOR_HALF_HEIGHT_SELECTED;
            lfCursorX += KF_CURSOR_X_OFFSET_SELECTED;
            lfCursorY += KF_CURSOR_Y_OFFSET_SELECTED;

            f32 lfTimeNow = mpGuiCache->GetTime();
            if (mfHoveredIconScaleEndTime > lfTimeNow && mfHoveredIconGrowing)
            {
                f32 lfProp = rw::math::vpu::Clamp((mfHoveredIconScaleEndTime - lfTimeNow) / KF_SELECTED_GROW_TIME, 0.0f, 1.0f);
                mfCursorScaleFactor = rw::math::vpu::Lerp(1.0f, 0.5f, lfProp);
            }
            else
            {
                mfCursorScaleFactor = 1.0f;
            }
            lfCursorHalfWidth *= mfCursorScaleFactor;
            lfCursorHalfHeight *= mfCursorScaleFactor;
        }
        else if (mGuiEventMapCursorStatus.miAnimationState != 4)
        {
            lfCursorHalfWidth = KF_CURSOR_HALF_WIDTH_UNSELECTED;
            lfCursorHalfHeight = KF_CURSOR_HALF_HEIGHT_UNSELECTED;
            lfCursorX += KF_CURSOR_X_OFFSET_UNSELECTED;
            lfCursorY += KF_CURSOR_Y_OFFSET_UNSELECTED;
        }
        else
        {
            return;
        }

        lVertexList[0].mv2Pos.Set(lfCursorX - lfCursorHalfWidth, lfCursorY - lfCursorHalfHeight);
        lVertexList[1].mv2Pos.Set(lfCursorX - lfCursorHalfWidth, lfCursorY + lfCursorHalfHeight);
        lVertexList[2].mv2Pos.Set(lfCursorX + lfCursorHalfWidth, lfCursorY - lfCursorHalfHeight);
        lVertexList[3].mv2Pos.Set(lfCursorX + lfCursorHalfWidth, lfCursorY + lfCursorHalfHeight);

        lpRenderBuffer->SetState(mpIconsTextureState);
        lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);

        mGuiEventMapCursorStatus.miAnimationState = 4;
    }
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

        lv2BottomRight.Set(lfThisIconHalfWidth, lfThisIconHalfHeight);
        lv2BottomRight += lv2Position;
        lv2BottomRight += KV_START_FINISH_OFFSET;
        lv2BottomRight *= KV_DEVICE_SPACE_NORMALISER;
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
void CrashNavIconRenderer::RenderEventIcon(Im2dCommandBuffer* lpRenderBuffer, bool lbIsMiniIcon, bool lbFiltered, ECrashNavIconType leIconType,
                                           u32 luEventID, u32 luEventTypeIndex, Vector3 lv3Position,
                                           f32* lafMiniIconHalfWidth, f32* lafMiniIconHalfHeight, f32* lafIconHalfWidth, f32* lafIconHalfHeight,
                                           renderengine::RGBA8 lAlphaedColour, EventIconManager::EventIcon2D* la2DEventIcons, s32* lpiNum2DEventIcons)
{
    Vector2 lv2PositionFlattenedWorldSpace;
    Vector2 lv2PositionPosScreenSpace;
    Vector2 lv2PositionPosNormalised;

    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];

    f32 lfEventStartX;
    f32 lfEventStartY;

    f32 lfThisIconHalfWidth;
    f32 lfThisIconHalfHeight;

    if (lbIsMiniIcon)
    {
        lfThisIconHalfWidth = lafMiniIconHalfWidth[leIconType];
        lfThisIconHalfHeight = lafMiniIconHalfHeight[leIconType];
    }
    else
    {
        lfThisIconHalfWidth = lafIconHalfWidth[leIconType];
        lfThisIconHalfHeight = lafIconHalfHeight[leIconType];

        // The hovered offline event grows to 1.1 and settles back to 1.0.
        if (GetActiveIconType() == GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS && luEventID == mHoveredEventIcon.muHoveredEventID)
        {
            f32 lfTimeNow = mpGuiCache->GetTime();
            if (mHoveredEventIconLastFrame.muHoveredEventID != mHoveredEventIcon.muHoveredEventID)
            {
                mfHoveredIconScaleFactor = 0.5f;
                mfHoveredIconScaleEndTime = lfTimeNow + KF_SELECTED_GROW_TIME;
                mfHoveredIconGrowing = true;
            }

            if (mfHoveredIconScaleEndTime > lfTimeNow)
            {
                if (mfHoveredIconGrowing)
                {
                    f32 lfProp = rw::math::vpu::Clamp((mfHoveredIconScaleEndTime - lfTimeNow) / KF_SELECTED_GROW_TIME, 0.0f, 1.0f);
                    mfHoveredIconScaleFactor = rw::math::vpu::Lerp(1.1f, 0.5f, lfProp);
                }
                else
                {
                    f32 lfProp = rw::math::vpu::Clamp((mfHoveredIconScaleEndTime - lfTimeNow) / KF_SELECTED_SHRINK_TIME, 0.0f, 1.0f);
                    mfHoveredIconScaleFactor = rw::math::vpu::Lerp(1.0f, 1.1f, lfProp);
                }
            }
            else if (mfHoveredIconGrowing)
            {
                mfHoveredIconGrowing = false;
                mfHoveredIconScaleEndTime = lfTimeNow + KF_SELECTED_SHRINK_TIME;
            }

            lfThisIconHalfWidth *= mfHoveredIconScaleFactor;
            lfThisIconHalfHeight *= mfHoveredIconScaleFactor;
        }
    }

    lv2PositionFlattenedWorldSpace = MapTransform::Flatten(lv3Position);
    lv2PositionPosScreenSpace = MapTransform::Transform(lv2PositionFlattenedWorldSpace, MapTransform::MakeCoordSpaceFromRect(mRenderMainMapEvent.mv4MapRect),
                                                        MapTransform::MakeCoordSpaceFromRect(mRenderMainMapEvent.mv4ViewRect) * MapTransform::GetNormalisedSpace());
    lfEventStartX = lv2PositionPosScreenSpace.X();
    lfEventStartY = lv2PositionPosScreenSpace.Y();

    if (lfEventStartX + lfThisIconHalfWidth > mRenderMainMapEvent.mv4ViewRect.X() &&
        lfEventStartX - lfThisIconHalfWidth < mRenderMainMapEvent.mv4ViewRect.Z() &&
        lfEventStartY + lfThisIconHalfHeight > mRenderMainMapEvent.mv4ViewRect.Y() &&
        lfEventStartY - lfThisIconHalfHeight < mRenderMainMapEvent.mv4ViewRect.W() &&
        !lbFiltered)
    {
        lVertexList[0].mv2Pos.Set(lfEventStartX - lfThisIconHalfWidth, lfEventStartY - lfThisIconHalfHeight);
        lVertexList[1].mv2Pos.Set(lfEventStartX - lfThisIconHalfWidth, lfEventStartY + lfThisIconHalfHeight);
        lVertexList[2].mv2Pos.Set(lfEventStartX + lfThisIconHalfWidth, lfEventStartY - lfThisIconHalfHeight);
        lVertexList[3].mv2Pos.Set(lfEventStartX + lfThisIconHalfWidth, lfEventStartY + lfThisIconHalfHeight);
        lVertexList[0].mv4Colour = lAlphaedColour;
        lVertexList[1].mv4Colour = lAlphaedColour;
        lVertexList[2].mv4Colour = lAlphaedColour;
        lVertexList[3].mv4Colour = lAlphaedColour;

        if (lbIsMiniIcon)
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

        lpRenderBuffer->SetState(mapIconTextureStates[leIconType]);
        lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);

        lv2PositionPosNormalised = MapTransform::Transform(lv2PositionPosScreenSpace, MapTransform::GetNormalisedSpace(), MapTransform::GetDeviceSpace());
        la2DEventIcons[*lpiNum2DEventIcons].muEventID = luEventID;
        la2DEventIcons[*lpiNum2DEventIcons].mfEventIconPosX = lv2PositionPosNormalised.X();
        la2DEventIcons[*lpiNum2DEventIcons].mfEventIconPosY = lv2PositionPosNormalised.Y();
        ++*lpiNum2DEventIcons;
    }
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
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1120);
    CGS_ASSERT_AT(lpRenderBuffer != 0, "lpRenderBuffer", CGS_ARTIST_FILE, 1121);
    CGS_ASSERT_AT(mRenderMainMapEvent.mfZoomLevel != 0.0f, "mRenderMainMapEvent.mfZoomLevel != 0.0f", CGS_ARTIST_FILE, 1122);

    miSelectedIndex = -1;
    miRivalIconsCount = 0;
    miStartFinishIconCount = 0;

    // 0x8205878C = 3500.0f, 0x82058788 = 5500.0f; ARTIST divides by 3500 as a product with 0x82058790.
    f32 lfInvZoom = 1.0f / rw::math::fpu::Clamp(mRenderMainMapEvent.mfZoomLevel, 3500.0f, 5500.0f);
    f32 lfZoomLevel = 1.0f / (mRenderMainMapEvent.mfZoomLevel / 3500.0f);

    u32 luIconIndex;
    u32 luNumIcons;
    u32 luEventID;
    ECrashNavIconType leIconType;
    bool lbFiltered;
    bool lbIsMiniIcon;
    Vector3 lv3Position;
    u32 luEventTypeIndex;

    s32 liIconTypeIndex;

    f32 lafIconHalfWidth[E_CRASHNAVICON_NUM];
    f32 lafIconHalfHeight[E_CRASHNAVICON_NUM];
    f32 lafMiniIconHalfWidth[E_CRASHNAVICON_NUM];
    f32 lafMiniIconHalfHeight[E_CRASHNAVICON_NUM];
    for (liIconTypeIndex = 0; liIconTypeIndex < E_CRASHNAVICON_NUM; ++liIconTypeIndex)
    {
        lafIconHalfWidth[liIconTypeIndex] = KAF_ICON_HALFWIDTH_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
        lafIconHalfHeight[liIconTypeIndex] = KAF_ICON_HALFHEIGHT_WORLDSIZE[liIconTypeIndex] * lfInvZoom;

        lafMiniIconHalfWidth[liIconTypeIndex] = KAF_MINI_ICON_HALFWIDTH_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
        lafMiniIconHalfHeight[liIconTypeIndex] = KAF_MINI_ICON_HALFHEIGHT_WORLDSIZE[liIconTypeIndex] * lfInvZoom;
    }

    EventIconManager::EventIcon2D la2DEventIcons[EventIconManager::KI_MAX_2DEVENTICONS];
    s32 liNum2DEventIcons = 0;

    renderengine::RGBA8 lAlphaedColour = K_WHITE_COLOUR;

    if (mbRenderEventStarts)
    {
        luNumIcons = GetNumIcons();

        if (mbOldTypeFading)
        {
            f32 lfCurrentTime = mpGuiCache->GetTime();
            if (lfCurrentTime > mfIconFadeEndTime)
            {
                mfIconFadeEndTime = 0.0f;
                mbOldTypeFading = false;
                meFadingIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT;
            }
            else
            {
                CGS_ASSERT_AT(lfCurrentTime >= mfIconFadeStartTime, "lfCurrentTime >= mfIconFadeStartTime", CGS_ARTIST_FILE, 1182);
                f32 lfPropAlpha = (lfCurrentTime - mfIconFadeStartTime) / (mfIconFadeEndTime - mfIconFadeStartTime);
                if (mbRenderEventStarts == true)
                {
                    lAlphaedColour.SetAlpha(static_cast<u8>(rw::math::vpu::Clamp(lfPropAlpha * 255.0f, 0.0f, 255.0f)));
                }
                else
                {
                    // The bounds are swapped in the console's code (0x8246A6A8..0x8246A6B4: the larger of 255, then the smaller
                    // of 0). The arm is never reached: the flag was tested above.
                    lAlphaedColour.SetAlpha(static_cast<u8>(rw::math::vpu::Clamp((1.0f - lfPropAlpha) * 255.0f, 255.0f, 0.0f)));
                }
            }
        }
        else if (!mRenderMainMapEvent.mbIsActive)
        {
            lAlphaedColour.SetAlpha(128);
        }

        for (luIconIndex = 0; luIconIndex < luNumIcons; ++luIconIndex)
        {
            GetIconInformation(luIconIndex, &lbFiltered, &lbIsMiniIcon, &luEventID, &leIconType, &luEventTypeIndex, lv3Position);
            CGS_ASSERT_STREAM_AT(luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT, "Event type index is too big.", CGS_ARTIST_FILE, 1209);

            if (!IsIgnoredIcon(luEventID))
            {
                if (luEventID != mHoveredEventIcon.muHoveredEventID)
                {
                    RenderEventIcon(lpRenderBuffer, lbIsMiniIcon, lbFiltered, leIconType, luEventID, luEventTypeIndex, lv3Position,
                                    lafMiniIconHalfWidth, lafMiniIconHalfHeight, lafIconHalfWidth, lafIconHalfHeight,
                                    lAlphaedColour, la2DEventIcons, &liNum2DEventIcons);
                }
                else
                {
                    miSelectedIndex = luIconIndex;
                }
            }
        }
    }

    if (mRenderMainMapEvent.meMapType == GuiEventRenderMainMap::E_MAPTYPE_MAINMAP)
    {
        RenderDriveThroughs(lpRenderBuffer, lfZoomLevel);
        RenderRoadSigns(lpRenderBuffer);
        RenderCursor(lpRenderBuffer);
    }

    // The selected icon is drawn last, over the others.
    if (miSelectedIndex != -1)
    {
        if (mHoveredEventIcon.mHoveredDriveThroughID != 0)
        {
            RenderDriveThrough(lpRenderBuffer, miSelectedIndex, lfZoomLevel);
        }
        else if (mHoveredEventIcon.muHoveredEventID != 0)
        {
            GetIconInformation(miSelectedIndex, &lbFiltered, &lbIsMiniIcon, &luEventID, &leIconType, &luEventTypeIndex, lv3Position);
            CGS_ASSERT_STREAM_AT(luEventTypeIndex < KU_ICON_EVENT_TYPE_COUNT, "Event type index is too big.", CGS_ARTIST_FILE, 1256);

            RenderEventIcon(lpRenderBuffer, lbIsMiniIcon, lbFiltered, leIconType, luEventID, luEventTypeIndex, lv3Position,
                            lafMiniIconHalfWidth, lafMiniIconHalfHeight, lafIconHalfWidth, lafIconHalfHeight,
                            lAlphaedColour, la2DEventIcons, &liNum2DEventIcons);
        }
        else if (mHoveredEventIcon.mpcHoveredRoadName != 0 && mRoadSignIconStatus.mpRoadSignIcons != 0)
        {
            RenderRoadSign(lpRenderBuffer, miSelectedIndex);
        }
    }

    RenderStartFinish(lpRenderBuffer);
    RenderRivals(lpRenderBuffer);

    mpGuiCache->GetMapIconManager()->GetEventIconManager().Update2DIcons(la2DEventIcons, liNum2DEventIcons);

    mHoveredEventIconLastFrame = mHoveredEventIcon;
    mHoveredEventIcon.mHoveredDriveThroughID = 0;
    mHoveredEventIcon.mHoveredPlayerID = 0;
    mHoveredEventIcon.mpcHoveredRoadName = 0;
    mHoveredEventIcon.muHoveredEventID = 0;

    mGuiEventMapIconStatus.liNumberOfIcons = 0;
    mGuiEventMapIconStatus.lpSatNavIcons = 0;

    mRoadSignIconStatus.mpRoadSignIcons = 0;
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
void CrashNavIconRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    using rw::math::vpu::GetVecFloat_Zero;
    using rw::math::vpu::GetVecFloat_One;

    CGS_ASSERT_AT(mePrepareStage == E_PREPARESTAGE_DONE,
               "mePrepareStage == E_PREPARESTAGE_DONE", CGS_ARTIST_FILE, 552);   // console line 552
    CGS_ASSERT_AT(lpImRenderers != 0, "lpImRenderers", CGS_ARTIST_FILE, 555);       // ARTIST 0x8246AE88: li r5,0x22b
    CGS_ASSERT_AT(lpImRenderers->mpIm2dRenderBuffer != 0, "lpImRenderers->mpIm2dRenderBuffer", CGS_ARTIST_FILE, 556);

    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = lpImRenderers->mpIm2dRenderBuffer;

    lpIm2dRenderBuffer->BeginRendering();
    lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    lpIm2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());

    // One mask per map type; ARTIST builds the unit UV rect in every arm (0x8246AEF4..0x8246AFC4).
    switch (mRenderMainMapEvent.meMapType)
    {
    case GuiEventRenderMainMap::E_MAPTYPE_MAINMAP:
        SetMaskRect(lpIm2dRenderBuffer, mpBackgroundMaskTextureState, mRenderMainMapEvent.mv4ViewRect,
                    ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        break;
    case 1:
        SetMaskRect(lpIm2dRenderBuffer, mpPreRaceMaskTextureState, mRenderMainMapEvent.mv4ViewRect,
                    ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        break;
    case 2:
        SetMaskRect(lpIm2dRenderBuffer, mpPreRaceMaskTextureState, mRenderMainMapEvent.mv4ViewRect,
                    ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        break;
    default:
        SetMaskRect(lpIm2dRenderBuffer, mpBackgroundMaskTextureState, mRenderMainMapEvent.mv4ViewRect,
                    ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        break;
    }

    RenderIcons(lpIm2dRenderBuffer);

    lpIm2dRenderBuffer->PopMask();
    lpIm2dRenderBuffer->EndRendering();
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
