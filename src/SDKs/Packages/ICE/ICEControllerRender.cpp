// ============================================================================
// SDKs/Packages/ICE/ICEControllerRender.cpp
//
// ICE::ICEController -- the in-game ICE camera-take editor/driver. This TU bodies
// the RENDER group of the controller's 23 functions:
//
//   * Render           -- the top-level editor overlay entry. Gated on the editor
//                         being active (miState > 0): draws a full-screen backdrop
//                         poly, then (if the "show UI" toggle is set) the status
//                         line, the animated logo + widescreen marker, the two
//                         time bars (RenderBars), the active menu (RenderMenus)
//                         and -- in the edit-start/edit-end-key states -- the 3D
//                         look-at target box (RenderTargetBox).
//   * RenderBars       -- fill + draw the two timeline bars (the main bar and the
//                         secondary/assembly bar) plus the read-out info list:
//                         per-marker segment boxes, the play head, the numeric
//                         time read-outs and the per-state read-out lines.
//   * RenderMenus      -- draw the menu widget(s) selected by the editor state
//                         (each preceded by a RefreshMenu fill).
//   * RenderTargetBox  -- place the editor's 3D look-at target box at the take's
//                         decoded look-at point (a reference-space transform from
//                         the camera-space handler, times the look-at offset) and
//                         draw it.
//
// The reconstruction reverses compiler inlining of the embedded ICETake / widget /
// author-base field accesses back into named-member access against the layout in
// ICEController.hpp; the widget draw work is delegated to the committed widget
// Render/Reset/SetTimeInfo APIs and ICERender.
//
// FLAG (ICEAuthor base): the controller IS-AN ICEAuthor and the bodies here call a
// few ICEAuthor methods (GetCurrentSubtakeGuid / IsEndKeyState) on `this`. Until the
// ICEAuthor base lands on the struct (see ICEController.hpp), those calls are made
// through a static_cast<ICEAuthor*>(this) -- the controller shares the author's
// `this`, and the author fields sit at the same offsets. FLAGged at each call site.
//
// The marker colours and the tables that select them are ARTIST's (see the colour constants below). FLAG: the walk over
// the channel's intervals is still a summary of ARTIST's marker loop.
// ============================================================================

#include "SDKs/Packages/ICE/ICEController.hpp"
#include "SDKs/Packages/ICE/ICEAuthor.hpp"                    // ICE::ICEAuthor (the base; GetCurrentSubtakeGuid / IsEndKeyState)
#include "SDKs/Packages/ICE/ICEData.hpp"                      // ICE::ICETake / ICEChannel value+interval queries
#include "SDKs/Packages/ICE/ICEDataEnums.hpp"                 // ICE::ICEElementDescriptions[] / eICESpace
#include "SDKs/Packages/ICE/ICERender.hpp"                    // ICE::ICERender::RenderPoly / ScrShadowPrintf
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"        // ICE::CameraSpaceHandler::GetTransformToWorld (RenderTargetBox)
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.hpp"   // ICE::ICEWidgetTimeBar::Render / Reset / SetTimeInfo
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetInfoList.hpp"  // ICE::ICEWidgetInfoList::Render
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenu.hpp"      // ICE::ICEWidgetMenu::Render
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetLogo.hpp"      // ICE::ICEWidgetLogo::Render
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetWideScrMarker.hpp" // ICE::ICEWidgetWideScrMarker::Render
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetTargetBox.hpp" // ICE::ICEWidgetTargetBox::Render
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT (project assert macro)
#include "rw/math/vpu/matrix44affine_operation.h"             // rw::math::vpu::TransformVector (RenderTargetBox)

namespace ICE
{

// ----------------------------------------------------------------------------
// Shared draw constants.
// ----------------------------------------------------------------------------

// ICE frame rate: time(seconds) -> frames (the marker/read-out maths scale by 30).
static const f32 KF_ICE_FRAME_RATE = 30.0f;

// Round-to-nearest bias added before the frame-count truncation.
static const f32 KF_ICE_ROUND_BIAS = 0.00050000002f;

// Reciprocal of ICE_PARAMETER_MAX (65535): unpacks a u16 interval-key parameter back
// into the unit interval [0,1]. The marker times are stored as quantized u16s.
static const f32 KF_ICE_PARAM_UNPACK = 0.000015259022f; // == 1.0f / 65535.0f

// The editor bar's screen-space origin (the X/Y the main time bar is built at by
// ConstructMenus, and the base ScrShadowPrintf position for the status line). PLACEHOLDER:
// the two base coordinates are ICE data-segment floats with no symbol/reference.
// FLAG: placeholder origin (the exact screen position is not recoverable).
static const f32 KF_ICE_BAR_BASE_X = 40.0f;
static const f32 KF_ICE_BAR_BASE_Y = 40.0f;

// Status-line text size (the editor sub-take name caption uses 16.0).
static const f32 KF_ICE_STATUS_TEXT_SIZE = 16.0f;

// The look-at target box is built from the take's element-description indices 3/4/5
// (the look-at X/Y/Z target-offset elements) sampled at the resolved key.
static const s32 KI_ICE_ELEM_LOOKAT_X = 3;
static const s32 KI_ICE_ELEM_LOOKAT_Y = 4;
static const s32 KI_ICE_ELEM_LOOKAT_Z = 5;

// The take element whose decoded value selects the look-at reference space.
static const s32 KI_ICE_ELEM_LOOKAT_SPACE = 31;

// The editor's namespace-scope colour constants (PS3 symbol table: ICE::BAR_*_COLOR, ICE::COLOR_*_BOX). ARTIST registers each as a
// dynamic initializer (a Vector4 built from four floats) in its `_cinit` table in this definition order, so the order below is
// ARTIST's: the three bar outlines, the default / override bar fills, one LO / HI pair per ICE space (SCENE before HYBRID), the
// assembly bar colours and the five box colours. Each line cites its table slot, its initializer and the .bss slot it writes.
// Names and order: PS3 symbol table, whose initializer stores the same four lanes for each name, in this same order.
static const Vector4 BAR_OUTLINE_DEFAULT_COLOR           (100.0f, 100.0f, 100.0f, 128.0f);   // 0x82CD1130 <- init 0x82C57248, dest 0x82FB65E0
static const Vector4 BAR_OUTLINE_LINEAR_COLOR            (96.0f, 128.0f, 128.0f, 128.0f);   // 0x82CD1134 <- init 0x82C57280, dest 0x82FB6600
static const Vector4 BAR_OUTLINE_CUBIC_COLOR             (128.0f, 96.0f, 128.0f, 128.0f);   // 0x82CD1138 <- init 0x82C572B8, dest 0x82FB6930
static const Vector4 BAR_FILL_DEFAULT_LO_COLOR           (20.0f, 60.0f, 20.0f, 128.0f);   // 0x82CD113C <- init 0x82C572F0, dest 0x82FB6660
static const Vector4 BAR_FILL_DEFAULT_HI_COLOR           (20.0f, 200.0f, 20.0f, 128.0f);   // 0x82CD1140 <- init 0x82C57330, dest 0x82FB6990
static const Vector4 BAR_FILL_OVERRIDE_LO_COLOR          (80.0f, 40.0f, 20.0f, 128.0f);   // 0x82CD1144 <- init 0x82C57370, dest 0x82FB6920
static const Vector4 BAR_FILL_OVERRIDE_HI_COLOR          (200.0f, 100.0f, 20.0f, 128.0f);   // 0x82CD1148 <- init 0x82C573B8, dest 0x82FB6760
static const Vector4 BAR_CAR_SPACE_LO_COLOR              (60.0f, 20.0f, 20.0f, 128.0f);   // 0x82CD114C <- init 0x82C57400, dest 0x82FB66E0
static const Vector4 BAR_CAR_SPACE_HI_COLOR              (160.0f, 20.0f, 20.0f, 128.0f);   // 0x82CD1150 <- init 0x82C57440, dest 0x82FB6890
static const Vector4 BAR_WORLD_SPACE_LO_COLOR            (20.0f, 20.0f, 80.0f, 128.0f);   // 0x82CD1154 <- init 0x82C57480, dest 0x82FB68C0
static const Vector4 BAR_WORLD_SPACE_HI_COLOR            (20.0f, 20.0f, 200.0f, 128.0f);   // 0x82CD1158 <- init 0x82C574C0, dest 0x82FB65A0
static const Vector4 BAR_SCENE_SPACE_LO_COLOR            (60.0f, 60.0f, 20.0f, 128.0f);   // 0x82CD115C <- init 0x82C57500, dest 0x82FB68F0
static const Vector4 BAR_SCENE_SPACE_HI_COLOR            (160.0f, 160.0f, 20.0f, 128.0f);   // 0x82CD1160 <- init 0x82C57540, dest 0x82FB6550
static const Vector4 BAR_HYBRID_SPACE_LO_COLOR           (60.0f, 20.0f, 80.0f, 128.0f);   // 0x82CD1164 <- init 0x82C57580, dest 0x82FB69A0
static const Vector4 BAR_HYBRID_SPACE_HI_COLOR           (160.0f, 20.0f, 200.0f, 128.0f);   // 0x82CD1168 <- init 0x82C575C8, dest 0x82FB6520
static const Vector4 BAR_CAR2_SPACE_LO_COLOR             (20.0f, 60.0f, 80.0f, 128.0f);   // 0x82CD116C <- init 0x82C57610, dest 0x82FB6560
static const Vector4 BAR_CAR2_SPACE_HI_COLOR             (20.0f, 160.0f, 200.0f, 128.0f);   // 0x82CD1170 <- init 0x82C57658, dest 0x82FB6700
static const Vector4 BAR_TRAFFIC_LIGHT_SPACE_LO_COLOR    (20.0f, 80.0f, 20.0f, 128.0f);   // 0x82CD1174 <- init 0x82C576A0, dest 0x82FB6730
static const Vector4 BAR_TRAFFIC_LIGHT_SPACE_HI_COLOR    (20.0f, 200.0f, 20.0f, 128.0f);   // 0x82CD1178 <- init 0x82C576E0, dest 0x82FB6860
static const Vector4 BAR_TAKEDOWN_SPACE_LO_COLOR         (60.0f, 80.0f, 60.0f, 128.0f);   // 0x82CD117C <- init 0x82C57720, dest 0x82FB6830
static const Vector4 BAR_TAKEDOWN_SPACE_HI_COLOR         (160.0f, 200.0f, 160.0f, 128.0f);   // 0x82CD1180 <- init 0x82C57760, dest 0x82FB6720
static const Vector4 BAR_IMPACT_SPACE_LO_COLOR           (20.0f, 80.0f, 60.0f, 128.0f);   // 0x82CD1184 <- init 0x82C577A0, dest 0x82FB6590
static const Vector4 BAR_IMPACT_SPACE_HI_COLOR           (20.0f, 200.0f, 160.0f, 128.0f);   // 0x82CD1188 <- init 0x82C577E8, dest 0x82FB66D0
static const Vector4 BAR_REVERSE_TAKEDOWN_SPACE_LO_COLOR (80.0f, 60.0f, 20.0f, 128.0f);   // 0x82CD118C <- init 0x82C57830, dest 0x82FB6690
static const Vector4 BAR_REVERSE_TAKEDOWN_SPACE_HI_COLOR (200.0f, 160.0f, 20.0f, 128.0f);   // 0x82CD1190 <- init 0x82C57878, dest 0x82FB6620
static const Vector4 BAR_GAMEPLAY_SPACE_LO_COLOR         (40.0f, 60.0f, 60.0f, 128.0f);   // 0x82CD1194 <- init 0x82C578C0, dest 0x82FB65F0
static const Vector4 BAR_GAMEPLAY_SPACE_HI_COLOR         (100.0f, 160.0f, 160.0f, 128.0f);   // 0x82CD1198 <- init 0x82C57900, dest 0x82FB68E0
static const Vector4 BAR_HEADING_SPACE_LO_COLOR          (40.0f, 60.0f, 30.0f, 128.0f);   // 0x82CD119C <- init 0x82C57940, dest 0x82FB69B0
static const Vector4 BAR_HEADING_SPACE_HI_COLOR          (100.0f, 160.0f, 80.0f, 128.0f);   // 0x82CD11A0 <- init 0x82C57988, dest 0x82FB6640
static const Vector4 BAR_BYSTANDER_SPACE_LO_COLOR        (60.0f, 30.0f, 40.0f, 128.0f);   // 0x82CD11A4 <- init 0x82C579D0, dest 0x82FB66C0
static const Vector4 BAR_BYSTANDER_SPACE_HI_COLOR        (160.0f, 80.0f, 100.0f, 128.0f);   // 0x82CD11A8 <- init 0x82C57A18, dest 0x82FB6540
static const Vector4 BAR_HEADING2_SPACE_LO_COLOR         (30.0f, 60.0f, 40.0f, 128.0f);   // 0x82CD11AC <- init 0x82C57A60, dest 0x82FB6750
static const Vector4 BAR_HEADING2_SPACE_HI_COLOR         (80.0f, 160.0f, 100.0f, 128.0f);   // 0x82CD11B0 <- init 0x82C57AA8, dest 0x82FB66F0
static const Vector4 BAR_LOOSE_HEADING_SPACE_LO_COLOR    (40.0f, 60.0f, 40.0f, 128.0f);   // 0x82CD11B4 <- init 0x82C57AF0, dest 0x82FB6840
static const Vector4 BAR_LOOSE_HEADING_SPACE_HI_COLOR    (100.0f, 160.0f, 100.0f, 128.0f);   // 0x82CD11B8 <- init 0x82C57B30, dest 0x82FB6630
static const Vector4 BAR_ASSEMBLY_OUTLINE_COLOR          (200.0f, 200.0f, 200.0f, 128.0f);   // 0x82CD11BC <- init 0x82C57B70, dest 0x82FB6530
static const Vector4 BAR_ASSEMBLY_NO_TAKE_COLOR          (100.0f, 100.0f, 100.0f, 128.0f);   // 0x82CD11C0 <- init 0x82C57BA8, dest 0x82FB6610
static const Vector4 BAR_ASSEMBLY_HAS_TAKE_COLOR         (20.0f, 200.0f, 20.0f, 128.0f);   // 0x82CD11C4 <- init 0x82C57BE0, dest 0x82FB6870
static const Vector4 COLOR_BACK_BOX                      (0.0f, 0.0f, 0.0f, 200.0f);   // 0x82CD11C8 <- init 0x82C57C20, dest 0x82FB65D0
static const Vector4 COLOR_SELECTED_BOX                  (20.0f, 100.0f, 20.0f, 128.0f);   // 0x82CD11CC <- init 0x82C57C58, dest 0x82FB6570
static const Vector4 COLOR_CONFIRM_BOX                   (20.0f, 200.0f, 20.0f, 128.0f);   // 0x82CD11D0 <- init 0x82C57C98, dest 0x82FB6680
static const Vector4 COLOR_ERROR_BOX                     (200.0f, 20.0f, 20.0f, 128.0f);   // 0x82CD11D4 <- init 0x82C57CD8, dest 0x82FB6670
static const Vector4 COLOR_NONE_BOX                      (20.0f, 20.0f, 200.0f, 128.0f);   // 0x82CD11D8 <- init 0x82C57D18, dest 0x82FB65C0

// The marker fills by ICE space and by raw-focus override, { LO, HI } (PS3 symbol table: ICE::SpaceBarColors, 112 bytes, and
// ICE::OverrideBarColors, 16 bytes, both global). ARTIST 0x82F28030 and 0x82F280A0 hold these pointers in this order.
const Vector4* SpaceBarColors[eICE_NUM_SPACES][2] =
{
    { &BAR_CAR_SPACE_LO_COLOR, &BAR_CAR_SPACE_HI_COLOR },
    { &BAR_WORLD_SPACE_LO_COLOR, &BAR_WORLD_SPACE_HI_COLOR },
    { &BAR_HYBRID_SPACE_LO_COLOR, &BAR_HYBRID_SPACE_HI_COLOR },
    { &BAR_SCENE_SPACE_LO_COLOR, &BAR_SCENE_SPACE_HI_COLOR },
    { &BAR_CAR2_SPACE_LO_COLOR, &BAR_CAR2_SPACE_HI_COLOR },
    { &BAR_TRAFFIC_LIGHT_SPACE_LO_COLOR, &BAR_TRAFFIC_LIGHT_SPACE_HI_COLOR },
    { &BAR_TAKEDOWN_SPACE_LO_COLOR, &BAR_TAKEDOWN_SPACE_HI_COLOR },
    { &BAR_IMPACT_SPACE_LO_COLOR, &BAR_IMPACT_SPACE_HI_COLOR },
    { &BAR_REVERSE_TAKEDOWN_SPACE_LO_COLOR, &BAR_REVERSE_TAKEDOWN_SPACE_HI_COLOR },
    { &BAR_GAMEPLAY_SPACE_LO_COLOR, &BAR_GAMEPLAY_SPACE_HI_COLOR },
    { &BAR_HEADING_SPACE_LO_COLOR, &BAR_HEADING_SPACE_HI_COLOR },
    { &BAR_BYSTANDER_SPACE_LO_COLOR, &BAR_BYSTANDER_SPACE_HI_COLOR },
    { &BAR_HEADING2_SPACE_LO_COLOR, &BAR_HEADING2_SPACE_HI_COLOR },
    { &BAR_LOOSE_HEADING_SPACE_LO_COLOR, &BAR_LOOSE_HEADING_SPACE_HI_COLOR },
};
const Vector4* OverrideBarColors[2][2] =
{
    { &BAR_FILL_DEFAULT_LO_COLOR, &BAR_FILL_DEFAULT_HI_COLOR },
    { &BAR_FILL_OVERRIDE_LO_COLOR, &BAR_FILL_OVERRIDE_HI_COLOR },
};

// ============================================================================
// ICEController::Render
//
// The top-level editor overlay. No-op unless the editor owns the camera
// (miState > 0). It always draws the full-screen backdrop poly into the editor
// render context (mRenderContext, passed by address); then, when the "show UI"
// toggle (miShowUi) is set, it draws the status caption (only in status mode 2 with
// a live count), the animated logo + widescreen marker, the time bars, the menus,
// and -- in the EDIT_START_KEY / EDIT_END_KEY states with the aux flag set -- the
// look-at target box.
// ============================================================================
void ICEController::Render()
{
    // ARTIST 0x8253B104..0x8253B120 materialises the state test as a bool before branching.
    const bool lbEditing = miState > 0;
    if (lbEditing)
    {
        // The backdrop quad: the unit square (left 0, top 0, right 1, bottom 1, depth 1.0: flt_82001CC0 /
        // flt_82001C98), black and fully transparent, drawn through RenderPoly's six-argument form
        // (0x8253B1E4 li r9, 0) with the editor's draw context (this + 0xF6C) as `this`.
        Poly lBackdrop;
        lBackdrop.Vertices[2].X() = 1.0f;
        lBackdrop.Vertices[3].X() = 0.0f;
        lBackdrop.Vertices[1].X() = lBackdrop.Vertices[2].X();
        lBackdrop.Vertices[0].X() = lBackdrop.Vertices[3].X();
        lBackdrop.Vertices[1].Y() = 0.0f;
        lBackdrop.Vertices[3].Y() = 1.0f;
        lBackdrop.Vertices[0].Y() = lBackdrop.Vertices[1].Y();
        lBackdrop.Vertices[2].Y() = lBackdrop.Vertices[3].Y();
        lBackdrop.Vertices[3].Z() = 1.0f;
        lBackdrop.Vertices[2].Z() = lBackdrop.Vertices[3].Z();
        lBackdrop.Vertices[1].Z() = lBackdrop.Vertices[2].Z();
        lBackdrop.Vertices[0].Z() = lBackdrop.Vertices[1].Z();
        const Vector4 lBackdropColour(0.0f, 0.0f, 0.0f, 0.0f);
        mRenderContext.RenderPoly(&lBackdrop, &lBackdropColour, &lBackdropColour, &lBackdropColour, &lBackdropColour);

        if (miShowUi)
        {
            if (miStatusCount > 0 && miStatusMode == 2)
            {
                // ARTIST 0x8253B2CC..0x8253B2E8 passes 720C as the FORMAT, at 150 / 180 and size 16 (flt_82004000).
                // Its following native bytes are preserved without claiming a text capacity.
                mRenderContext.ScrShadowPrintf(150, 180, 16.0f, &miStatusText);
            }
            mLogo.Render(&mRenderContext);
            mWideScrMarker.Render(&mRenderContext);

            const s32 liStateBeforeMenus = miState;
            RenderBars();
            RenderMenus();

            if (liStateBeforeMenus == E_ICE_AUTHOR_STATE_EDIT_END_KEY || liStateBeforeMenus == E_ICE_AUTHOR_STATE_EDIT_START_KEY)
            {
                if (miFlagAux)
                    RenderTargetBox();
            }
        }
    }
}

// ============================================================================
// ============================================================================
// ICEController::RenderBars
//
// Fill and draw the two editor timeline bars and the read-out info list.
//
// Structure (per the draw path):
//   1. Reset the main time bar.
//   2. When the status flag is set, print the current sub-take name caption (its
//      source depends on the editor state: the assembly source in ASSEMBLY_MARK,
//      the live sub-take name otherwise, "Invalid"/"Not Selected" fallbacks).
//   3. Resolve the channel to draw markers for (channel 0 when status, else the
//      current channel), look up its marker count, and clamp the selected marker.
//   4. Walk the channel's marker-description table; for each live marker compute its
//      normalised time (the quantized u16 interval key * 1/65535), push it into the
//      bar's marker slot with a style-selected colour, and flag hard-cut boundaries.
//   5. Compute the bar's time window / domain from the take parameter + length and
//      hand the (time,total) read-out to SetTimeInfo.
//   6. Repeat the per-marker fill for the secondary/assembly bar.
//   7. Refresh the read-out info list, set the per-state read-out lines, then draw
//      the info list and both bars.
//
// FLAG: the marker walk is summarised; its colour selection follows ARTIST.
// ============================================================================
void ICEController::RenderBars()
{
    ICEAuthor* lpAuthor = static_cast<ICEAuthor*>(this); // is-a author

    const s32 liState = miState;

    // (1) Clear the main bar back to its empty state.
    mTimeBar.Reset();

    // (2) Status caption: the current sub-take name (+ a category line). Drawn only
    // when the status flag (the time-bar's auxiliary read-out flag) is set.
    if (mTimeBar.mbShowAux)
    {
        // The category sub-line (held in the sub-take source record). PLACEHOLDER:
        // the record's name field offset is reached through the sub-take source
        // pointer; modelled as the source's own name.
        // FLAG: placeholder category text (source-record name-field offset inferred).
        const char* lpcCategory = mpSubTakeSource
            ? reinterpret_cast<const char*>(mpSubTakeSource)
            : "";

        const char* lpcName;
        if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK)                 // 8
        {
            // Assembly-mark: the assembly edit-source take's name, or "Not Selected".
            // The source is the author-base sub-take data pointer (controller +0x18).
            // FLAG (ICEAuthor base): mpSubTakeData lives on the ICEAuthor base; reached
            //       through the author cast until the base lands on the controller.
            const ICETakeData* lpAssemblySource = lpAuthor->mpSubTakeData;
            lpcName = lpAssemblySource
                ? reinterpret_cast<const char*>(lpAssemblySource)
                : "Not Selected";
        }
        else if (lpAuthor->GetCurrentSubtakeGuid() == -1)
        {
            lpcName = "Invalid";
        }
        else
        {
            // The live sub-take name reached through the sub-take source virtual
            // (mpSubTakeSource). PLACEHOLDER name-field offset.
            // FLAG: placeholder sub-take name text.
            lpcName = mpSubTakeSource
                ? reinterpret_cast<const char*>(mpSubTakeSource)
                : "";
        }

        mRenderContext.ScrShadowPrintf((s32)(KF_ICE_BAR_BASE_X + 2.0f), 16,
                                   KF_ICE_STATUS_TEXT_SIZE, "%s", lpcName);
        mRenderContext.ScrShadowPrintf((s32)(KF_ICE_BAR_BASE_X + 2.0f),
                                   (s32)(KF_ICE_BAR_BASE_Y + 55.0f),
                                   KF_ICE_STATUS_TEXT_SIZE, "%s", lpcCategory);

        // Clear the bar's auxiliary read-out gate after the caption.
        mTimeBar.mbShowAux = 0;
    }

    // (3) The channel to draw markers for: channel 0 while the status flag is set,
    // otherwise the current channel.
    const s32 liBarChannel = mTimeBar.mbShowAux ? 0 : miCurrentChannel;

    const u16 lu16NumIntervals  = mEditTake.GetNumIntervals(liBarChannel);
    u16       lu16SelectedKey   = mEditTake.GetCurrentInterval(liBarChannel);
    if (lu16SelectedKey >= lu16NumIntervals)
        lu16SelectedKey = 0;

    // No intervals on this channel: push a single zero-time marker and skip the walk.
    if (lu16NumIntervals == 0)
    {
        if (mTimeBar.miNumMarkers < KI_ICE_TIMEBAR_MAX_MARKERS)
        {
            mTimeBar.maMarkers[mTimeBar.miNumMarkers].mfTime = 0.0f;
            ++mTimeBar.miNumMarkers;
        }
        lu16SelectedKey = 0;
    }
    else
    {
        // (4) Per-marker fill: a walk over the channel's intervals. Each interval's normalised time is the quantized
        // key parameter * 1/65535; the box colours follow ARTIST's selection (0x825391B8..0x82539334); a hard-cut
        // boundary flags the marker.

        // The channel's interpolation element (ARTIST 0x82539044..0x825390C4, sp+0x94): the first of its key elements whose
        // descriptor names a valid element in miCubicLinear, -1 when none does.
        s32 liInterpElement = -1;
        {
            const ICEElementChannel& lrElementChannel = gaICEElementChannels[liBarChannel];
            for (s32 liKeyElement = 0; liKeyElement < lrElementChannel.miNumKeyElements; ++liKeyElement)
            {
                const s32 liCubicLinear = ICEElementDescriptions[lrElementChannel.maiKeyElements[liKeyElement]].miCubicLinear;
                if (IsElementValid(liCubicLinear))
                {
                    liInterpElement = liCubicLinear;
                    break;
                }
            }
        }

        for (u16 lu16Interval = 0; lu16Interval < lu16NumIntervals; ++lu16Interval)
        {
            f32 lfTime;
            if (lu16Interval == 0)
            {
                lfTime = 0.0f;
            }
            else if (lu16Interval < lu16NumIntervals)
            {
                const u16 lu16Key = mEditTake.GetIntervalKey(liBarChannel,
                                                             (u16)(lu16Interval - 1));
                lfTime = (f32)lu16Key * KF_ICE_PARAM_UNPACK;
            }
            else
            {
                lfTime = 1.0f;
            }

            if (mTimeBar.miNumMarkers < KI_ICE_TIMEBAR_MAX_MARKERS)
            {
                const s32  liSlot     = mTimeBar.miNumMarkers;
                const bool lbSelected = (liState >= E_ICE_AUTHOR_STATE_SCRUBBER) // >= 7
                                        && (lu16Interval == lu16SelectedKey);

                ICEWidgetTimeBarMarker& lrMarker = mTimeBar.maMarkers[liSlot];
                lrMarker.mfTime = lfTime;

                // The marker's four colour vectors: [0] and [1] the fill, [2] and [3] the outline (ARTIST 0x82539318..0x82539334).
                // The default fill is the green pair (HI when the marker is the selected key). Channel 0 fills from the space of the
                // eye and of the look-at point, channel 2 from the raw-focus override flag.
                const Vector4* lpFillA = lbSelected ? &BAR_FILL_DEFAULT_HI_COLOR : &BAR_FILL_DEFAULT_LO_COLOR;
                const Vector4* lpFillB = lpFillA;
                const Vector4* lpOutlineA = &BAR_OUTLINE_DEFAULT_COLOR;
                const Vector4* lpOutlineB = &BAR_OUTLINE_DEFAULT_COLOR;
                if (liInterpElement != -1)
                {
                    if (liBarChannel == 0)
                    {
                        // Elements 28 CUBIC_EYE, 29 CUBIC_LOOK, 30 SPACE_EYE, 31 SPACE_LOOK (ARTIST 0x825391D8..0x82539270).
                        lpOutlineA = mEditTake.GetValueInt(28, lu16Interval) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                        lpOutlineB = mEditTake.GetValueInt(29, lu16Interval) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                        lpFillA = SpaceBarColors[mEditTake.GetValueInt(30, lu16Interval)][lbSelected];
                        lpFillB = SpaceBarColors[mEditTake.GetValueInt(31, lu16Interval)][lbSelected];
                    }
                    else
                    {
                        lpOutlineA = mEditTake.GetValueInt(liInterpElement, lu16Interval) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                        lpOutlineB = lpOutlineA;
                        if (liBarChannel == 2)   // element 39 RAWFOCUS_OVERRIDE (ARTIST 0x82539298..0x825392CC)
                        {
                            lpFillA = OverrideBarColors[mEditTake.GetValueInt(39, lu16Interval)][lbSelected];
                            lpFillB = lpFillA;
                        }
                    }
                }
                lrMarker.maColours[0] = *lpFillA;
                lrMarker.maColours[1] = *lpFillB;
                lrMarker.maColours[2] = *lpOutlineA;
                lrMarker.maColours[3] = *lpOutlineB;

                // A hard-cut interval boundary draws the keyframe sub-box (ARTIST 0x82539338: IsHardCut(interval, 1)).
                if (mEditTake.IsHardCut(liBarChannel, lu16Interval, 1))
                    lrMarker.mbIsKeyframe = 1;

                ++mTimeBar.miNumMarkers;
            }
        }
    }

    // (5) The bar's time window + domain. The take parameter is the playback param
    // (or the sub-parameter in the assembly-edit states); the take length scales it
    // to the read-out frame count.
    const f32 lfBarParam = (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT          // 9
                            || liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING) // 10
                           ? mEditTake.GetSubParameter()
                           : mEditTake.GetParameter();

    const ICETakeData* lpTakeData = mEditTake.GetData();
    const f32 lfTakeLength = lpTakeData ? lpTakeData->GetLength() : 0.0f;

    // The play-head normalised time of the selected key.
    f32 lfSelectedTime;
    if (lu16SelectedKey == 0)
        lfSelectedTime = 0.0f;
    else if (lu16SelectedKey < lu16NumIntervals)
        lfSelectedTime = (f32)mEditTake.GetIntervalKey(liBarChannel, lu16SelectedKey)
                         * KF_ICE_PARAM_UNPACK;
    else
        lfSelectedTime = 1.0f;
    (void)lfSelectedTime;

    // Hand the (current-time, total-time) read-out to the main bar.
    mTimeBar.SetTimeInfo(lfBarParam, lfTakeLength * KF_ICE_FRAME_RATE + KF_ICE_ROUND_BIAS);

    // (6) The secondary / assembly bar: Reset + the same per-marker fill (channel 10
    // = the assembly channel in the assembly-edit states, else channel 0).
    mTimeBar2.Reset();
    const s32 liSecondChannel = (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING)
                                ? 10 : 0;
    const u16 lu16Num2 = mEditTake.GetNumIntervals(liSecondChannel);
    if (lu16Num2 == 0)
    {
        if (mTimeBar2.miNumMarkers < KI_ICE_TIMEBAR_MAX_MARKERS)
        {
            mTimeBar2.maMarkers[mTimeBar2.miNumMarkers].mfTime = 0.0f;
            ++mTimeBar2.miNumMarkers;
        }
        if (liSecondChannel == 10)
        {
            // ARTIST 0x82539774..0x825397A8: the assembly channel's first marker takes the no-take fill and the assembly outline.
            ICEWidgetTimeBarMarker& lrFirstMarker = mTimeBar2.maMarkers[0];
            lrFirstMarker.maColours[2] = BAR_ASSEMBLY_OUTLINE_COLOR;
            lrFirstMarker.maColours[3] = BAR_ASSEMBLY_OUTLINE_COLOR;
            lrFirstMarker.maColours[0] = BAR_ASSEMBLY_NO_TAKE_COLOR;
            lrFirstMarker.maColours[1] = BAR_ASSEMBLY_NO_TAKE_COLOR;
        }
    }
    else
    {
        for (u16 lu16Interval = 0; lu16Interval < lu16Num2; ++lu16Interval)
        {
            if (mTimeBar2.miNumMarkers >= KI_ICE_TIMEBAR_MAX_MARKERS)
                break;
            const f32 lfTime = (lu16Interval == 0)
                ? 0.0f
                : (f32)mEditTake.GetIntervalKey(liSecondChannel,
                                                (u16)(lu16Interval - 1)) * KF_ICE_PARAM_UNPACK;
            ICEWidgetTimeBarMarker& lrMarker2 = mTimeBar2.maMarkers[mTimeBar2.miNumMarkers];
            lrMarker2.mfTime = lfTime;
            if (liSecondChannel == 10)
            {
                // ARTIST 0x82539954..0x825399BC: the assembly outline, and the has-take or no-take fill by element 47 at the key.
                lrMarker2.maColours[2] = BAR_ASSEMBLY_OUTLINE_COLOR;
                lrMarker2.maColours[3] = BAR_ASSEMBLY_OUTLINE_COLOR;
                const Vector4& lrTakeFill = mEditTake.GetValueInt(47, lu16Interval) ? BAR_ASSEMBLY_HAS_TAKE_COLOR : BAR_ASSEMBLY_NO_TAKE_COLOR;
                lrMarker2.maColours[0] = lrTakeFill;
                lrMarker2.maColours[1] = lrTakeFill;
            }
            else
            {
                // ARTIST 0x825398B8..0x8253994C: channel 0 fills from the eye and look-at spaces and flags its hard cuts.
                const bool lbSelected = (liState >= E_ICE_AUTHOR_STATE_SCRUBBER) // >= 7
                                        && (lu16Interval == mEditTake.GetCurrentInterval(liSecondChannel));
                lrMarker2.maColours[0] = *SpaceBarColors[mEditTake.GetValueInt(30, lu16Interval)][lbSelected];
                lrMarker2.maColours[1] = *SpaceBarColors[mEditTake.GetValueInt(31, lu16Interval)][lbSelected];
                if (mEditTake.IsHardCut(liSecondChannel, lu16Interval, 1))
                    lrMarker2.mbIsKeyframe = 1;
            }
            ++mTimeBar2.miNumMarkers;
        }
    }
    if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT)                     // 9
        mTimeBar2.SetTimeInfo(mEditTake.GetParameter(), lfTakeLength * KF_ICE_FRAME_RATE);

    // (7) Refresh + draw the read-outs and both bars.
    RefreshInfoList();

    // Per-state read-out line flags. Each editor state lights a different combination
    // of the time-bar / info-list read-out flags (the play head, the selection span,
    // the loop markers). The flag combinations are reconstructed from the draw path;
    // the individual read-out scratch fields they set are the time-bar's named flags.
    switch (liState)
    {
    case E_ICE_AUTHOR_STATE_PLAYING_ANIMATION:                          // 5
    case E_ICE_AUTHOR_STATE_SCRUBBER:                                   // 7
        mTimeBar.mbHasSelection = 1;
        mTimeBar.mbShowIcon     = 1;
        break;
    case E_ICE_AUTHOR_STATE_ASSEMBLY_MARK:                              // 8
        mTimeBar.mbHasSelection = 1;
        mTimeBar.mbShowIcon     = 1;
        break;
    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT:                              // 9
    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING:                      // 10
        mTimeBar.mbHasSelection = 1;
        mTimeBar.mbShowIcon     = 1;
        // The assembly read-out additionally checks element 47 (the assembly-loop
        // flag) to decide whether the loop marker is shown.
        if (mEditTake.GetValueInt(47) != 0)
            mTimeBar.mbHasSelection = 1;
        break;
    case E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS:                          // 11
        mTimeBar.mbShowIcon = 1;
        break;
    case E_ICE_AUTHOR_STATE_START_KEY_SELECTED:                        // 12
    case E_ICE_AUTHOR_STATE_END_KEY_SELECTED:                          // 13
        mTimeBar.mbShowIcon = 1;
        // The key-selected read-out marks the selected key and the end-edge flag.
        {
            const s32 liEndEdge = IsEndKeyState(-1);
            mTimeBar.miMarkerSelA = (s32)lu16SelectedKey;
            mTimeBar.miMarkerSelB = liEndEdge;
        }
        break;
    case E_ICE_AUTHOR_STATE_EDIT_START_KEY:                            // 14
    case E_ICE_AUTHOR_STATE_EDIT_END_KEY:                              // 15
        mTimeBar.mfSelFlagB    = 1.0f;
        mTimeBar.mbLoopActive  = (liState == E_ICE_AUTHOR_STATE_EDIT_END_KEY) ? 1 : 0;
        mTimeBar.mbShowIcon    = 1;
        break;
    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_START:                       // 17
    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_END:                         // 18
        mTimeBar.mbHasSelection = 1;
        mTimeBar.mbShowIcon     = 1;
        break;
    default:
        break;
    }

    mInfoList.Render(&mRenderContext);
    mTimeBar.Render(&mRenderContext);
    mTimeBar2.Render(&mRenderContext);
}

// ============================================================================
// ICEController::RenderMenus
//
// Draw the menu widget(s) the editor state selects. Each menu is refreshed (its
// cells filled by RefreshMenu) just before it is drawn. The state->menu mapping:
//   BROWSER (1)          -> main menu (refresh kind 0)
//   DELETE_CONFIRM (3)   -> main menu (kind 0) + cancel/delete menu (kind 5)
//   EXIT_CONFIRM (2)     -> commit/discard menu (kind 4)
//   INTERVAL_SETTINGS(11)-> interval main menu (kind 1)
//   SELECT_COPY_MODE(16) -> copy-elements menu (kind 3)
// ============================================================================
void ICEController::RenderMenus()
{
    // The state is read once (ARTIST keeps it in r29 across the RefreshMenu / Render calls, 0x82539EF8 and the
    // DELETE_CONFIRM test at 0x82539FBC); the arms follow ARTIST's block order.
    const s32 liState = miState;
    switch (liState)
    {
    case E_ICE_AUTHOR_STATE_EXIT_CONFIRM:                              // 2
        RefreshMenu(4);
        mpMenuAssembly->Render(&mRenderContext);
        break;
    case E_ICE_AUTHOR_STATE_SELECT_COPY_MODE:                         // 16
        RefreshMenu(3);
        mpMenuCommit->Render(&mRenderContext);
        break;
    case E_ICE_AUTHOR_STATE_BROWSER:                                    // 1
    case E_ICE_AUTHOR_STATE_DELETE_CONFIRM:                            // 3
        RefreshMenu(0);
        mpMenuMain->Render(&mRenderContext);
        if (liState == E_ICE_AUTHOR_STATE_DELETE_CONFIRM)
        {
            RefreshMenu(5);
            mpMenuCancel->Render(&mRenderContext);
        }
        break;
    case E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS:                         // 11
        RefreshMenu(1);
        mpMenuIntervalMain->Render(&mRenderContext);
        break;
    default:
        break;
    }
}

// ============================================================================
// ICEController::RenderTargetBox
//
// Place the editor's 3D look-at target box at the take's decoded look-at point and
// draw it. The look-at point is the take's element 3/4/5 (look-at X/Y/Z target
// offset) sampled at the resolved key, transformed by the reference-space matrix the
// camera-space handler hands back for the take's look-at space (decoded element 31).
//
// The transform is:  worldPoint = wAxis + xAxis*p.x + yAxis*p.y + zAxis*p.z
// (the reference-space affine's rows times the look-at offset), and the box widget's
// transform is filled with the reference-space rows + the transformed point as its
// translation row, then drawn.
// ============================================================================
void ICEController::RenderTargetBox()
{
    ICEAuthor* lpAuthor = static_cast<ICEAuthor*>(this); // is-a author

    // The look-at reference space is the take's decoded element 31.
    const s32 liSpace = mEditTake.GetValueInt(KI_ICE_ELEM_LOOKAT_SPACE);

    // The reference-space transform for that space (the camera-space handler returns a
    // 4-row affine by value). mpCameraSpaceHandler is the author-base camera-space
    // handler pointer (controller +0x08).
    // FLAG (ICEAuthor base): mpCameraSpaceHandler lives on the ICEAuthor base; reached
    //       through the author cast until the base lands on the controller layout.
    const Matrix44Affine lTransform =
        lpAuthor->mpCameraSpaceHandler->GetTransformToWorld((eICESpace)liSpace);

    // Resolve the look-at key edge for the current state (the END-key states bias the
    // key by +1), then add it to the channel's current interval key.
    const s32 liChannel = miCurrentChannel;

    // The current interval's key for this channel (0 when the channel has no keys).
    u16 lu16Key = 0;
    const u16 lu16Interval = mEditTake.GetCurrentInterval(liChannel);
    if (lu16Interval != 0)
    {
        const u16 lu16NumIntervals = mEditTake.GetNumIntervals(liChannel);
        if ((u16)(lu16Interval + 1) < lu16NumIntervals)
            lu16Key = mEditTake.GetIntervalKey(liChannel, lu16Interval);
        else
            lu16Key = (u16)(mEditTake.GetNumKeys(liChannel) - 2);
    }

    const s32 liEndEdge = IsEndKeyState(-1);
    const u16 lu16SampleKey = (u16)(lu16Key + liEndEdge);

    // Sample the look-at target offset (elements 3/4/5) at the resolved key.
    const Vector3 lLookAt(mEditTake.GetValueFloat(KI_ICE_ELEM_LOOKAT_X, lu16SampleKey),
                          mEditTake.GetValueFloat(KI_ICE_ELEM_LOOKAT_Y, lu16SampleKey),
                          mEditTake.GetValueFloat(KI_ICE_ELEM_LOOKAT_Z, lu16SampleKey));

    // Fill the box widget's transform: the reference-space rotation rows verbatim and the transformed look-at
    // point as the translation row (0x8253A164..0x8253A190: the three rows stored from v127..v125, then
    // vmulfp / vmaddfp / vmaddfp over the splatted look-at lanes and a vaddfp of wAxis).
    mTargetBox.mTransform.xAxis = lTransform.xAxis;
    mTargetBox.mTransform.yAxis = lTransform.yAxis;
    mTargetBox.mTransform.zAxis = lTransform.zAxis;
    mTargetBox.mTransform.wAxis = lTransform.wAxis + rw::math::vpu::TransformVector(lLookAt, lTransform);

    // The editor's draw context rides along in r4 (this + 0xF6C, 0x8253A154).
    mTargetBox.Render(&mRenderContext);
}

} // namespace ICE
