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
// The marker colours and the tables that select them are ARTIST's (see the colour constants below).
// ============================================================================

#include "SDKs/Packages/ICE/ICEController.hpp"
#include "SDKs/Packages/ICE/ICEControllerConstants.hpp"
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
// ICEController::RenderBars   @0x82538E18
//
// Fill and draw the two editor time bars and the read-out info list: the take captions (assembly mode), the main bar's markers
// for the edited channel, its frame numbers and caption, the second bar's markers (channel 0, or the assembly channel in
// assembly mode), the info list and the read-outs each editor state lights.
// ============================================================================
void ICEController::RenderBars()
{
    const s32 liState = miState;

    mTimeBar.Reset();

    if (mbAssemblyMode)
    {
        const char* lpcAssemblyName = mpAssemblyTakeData->GetName();
        const char* lpcTakeName;
        if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK)
        {
            // ARTIST compares the pointer as a signed word here (cmpwi, 0x82538E6C).
            lpcTakeName = (s32)mpSubTakeData ? mpSubTakeData->GetName() : "Not Selected";
        }
        else
        {
            const s32 liGuid = GetCurrentSubtakeGuid();
            if (liGuid != -1)
                lpcTakeName = mpSubTakeSource->GetTakeData(liGuid)->GetName();
            else
                lpcTakeName = "Invalid";
        }
        mRenderContext.ScrShadowPrintf((s32)(KF_ICE_TIMEBAR_X + 2.0f), (s32)(KF_ICE_TIMEBAR_Y - 25.0f), 16.0f, "%s", lpcTakeName);      // 25.0f 0x82004FD8
        mRenderContext.ScrShadowPrintf((s32)(KF_ICE_TIMEBAR_X + 2.0f), (s32)(KF_ICE_TIMEBAR_Y + 55.0f), 16.0f, "%s", lpcAssemblyName);  // 55.0f 0x8200805C
        mTimeBar.mbShowIcon = 0;
    }

    // The main bar: one marker per interval of the edited channel (channel 0 in assembly mode).
    const s32 liChannel = mbAssemblyMode ? 0 : miCurrentChannel;
    s32 liInterval = mEditTake.GetCurrentInterval(liChannel);
    if (liInterval >= mEditTake.GetNumIntervals(liChannel))
        liInterval = 0;

    if (mEditTake.GetNumIntervals(liChannel) == 0)
    {
        mTimeBar.AddMarker(0.0f);
        liInterval = 0;
    }
    else
    {
        // The interpolation element of the channel: the first its key elements name (ARTIST 0x82539054..0x825390C0).
        s32 liCubicLinear = -1;
        const ICEElementChannel& lrChannel = gaICEElementChannels[liChannel];
        for (s32 liKeyElement = 0; liKeyElement < lrChannel.miNumKeyElements; ++liKeyElement)
        {
            const s32 liElement = lrChannel.maiKeyElements[liKeyElement];
            if (IsElementValid(ICEElementDescriptions[liElement].miCubicLinear))
            {
                liCubicLinear = ICEElementDescriptions[liElement].miCubicLinear;
                break;
            }
        }
        for (s32 li = 0; li < mEditTake.GetNumIntervals(liChannel); ++li)
        {
            mTimeBar.AddMarker(mEditTake.GetIntervalStart(liChannel, (u16)li));

            const u8 lu8Selected = (liState >= E_ICE_AUTHOR_STATE_SCRUBBER && li == liInterval) ? 1 : 0;
            const Vector4* lpFillTop;
            const Vector4* lpFillBottom;
            const Vector4* lpOutlineTop;
            const Vector4* lpOutlineBottom;
            if (liCubicLinear != -1)
            {
                if (liChannel == 0)
                {
                    // Elements 28 CUBIC_EYE, 29 CUBIC_LOOK, 30 SPACE_EYE, 31 SPACE_LOOK (ARTIST 0x825391D8..0x82539270).
                    lpOutlineTop    = mEditTake.GetValueInt(28, (u16)li) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                    lpOutlineBottom = mEditTake.GetValueInt(29, (u16)li) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                    lpFillTop    = SpaceBarColors[mEditTake.GetValueInt(30, (u16)li)][lu8Selected ? 1 : 0];
                    lpFillBottom = SpaceBarColors[mEditTake.GetValueInt(31, (u16)li)][lu8Selected ? 1 : 0];
                }
                else if (liChannel == 2)
                {
                    lpOutlineTop = lpOutlineBottom = mEditTake.GetValueInt(liCubicLinear, (u16)li) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                    // Element 39 RAWFOCUS_OVERRIDE (ARTIST 0x82539298..0x825392CC).
                    lpFillTop = lpFillBottom = OverrideBarColors[mEditTake.GetValueInt(39, (u16)li)][lu8Selected ? 1 : 0];
                }
                else
                {
                    lpOutlineTop = lpOutlineBottom = mEditTake.GetValueInt(liCubicLinear, (u16)li) ? &BAR_OUTLINE_CUBIC_COLOR : &BAR_OUTLINE_LINEAR_COLOR;
                    lpFillTop = lpFillBottom = lu8Selected ? &BAR_FILL_DEFAULT_HI_COLOR : &BAR_FILL_DEFAULT_LO_COLOR;
                }
            }
            else
            {
                lpOutlineTop = lpOutlineBottom = &BAR_OUTLINE_DEFAULT_COLOR;
                lpFillTop = lpFillBottom = lu8Selected ? &BAR_FILL_DEFAULT_HI_COLOR : &BAR_FILL_DEFAULT_LO_COLOR;
            }
            mTimeBar.SetMarkerColour(li, 2, *lpOutlineTop);
            mTimeBar.SetMarkerColour(li, 3, *lpOutlineBottom);
            mTimeBar.SetMarkerColour(li, 0, *lpFillTop);
            mTimeBar.SetMarkerColour(li, 1, *lpFillBottom);
            if (mEditTake.IsHardCut(liChannel, (u16)li, 1))
                mTimeBar.SetMarkerKeyframe(li);
        }
    }

    f32 lfParameter;
    if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT || liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING)
        lfParameter = mEditTake.GetSubParameter();
    else
        lfParameter = mEditTake.GetParameter();
    mTimeBar.mfScreenLeft = lfParameter;

    f32 lfIntervalStart = mEditTake.GetIntervalStart(liChannel, (u16)liInterval);
    f32 lfIntervalEnd   = mEditTake.GetIntervalEnd(liChannel, (u16)liInterval);
    // Frames at 30 a second (0x82004F5C) with the bias 0.0005 (0x82029250), here and for the second bar.
    f32 lfRangeLo, lfRangeHi;
    s32 liCurrentFrame, liFirstFrame, liLastFrame, liStartFrame, liEndFrame;
    if (mbAssemblyMode)
    {
        lfRangeLo = mfZoomLo;
        lfRangeHi = mfZoomHi;
        liCurrentFrame = (s32)(mEditTake.GetSubTakeLength() * lfParameter * 30.0f + 0.00050000002f);
        liFirstFrame   = (s32)(mEditTake.GetSubTakeLength() * lfRangeLo * 30.0f + 0.00050000002f);
        liLastFrame    = (s32)(mEditTake.GetSubTakeLength() * lfRangeHi * 30.0f + 0.00050000002f);
        liStartFrame   = (s32)(mEditTake.GetSubTakeLength() * lfIntervalStart * 30.0f + 0.00050000002f);
        liEndFrame     = (s32)(mEditTake.GetSubTakeLength() * lfIntervalEnd * 30.0f + 0.00050000002f);
    }
    else
    {
        lfRangeLo = mfRangeLo;
        lfRangeHi = mfRangeHi;
        liCurrentFrame = (s32)(mEditTake.GetLength() * lfParameter * 30.0f + 0.00050000002f);
        liFirstFrame   = (s32)(mEditTake.GetLength() * lfRangeLo * 30.0f + 0.00050000002f);
        liLastFrame    = (s32)(mEditTake.GetLength() * lfRangeHi * 30.0f + 0.00050000002f);
        liStartFrame   = (s32)(mEditTake.GetLength() * lfIntervalStart * 30.0f + 0.00050000002f);
        liEndFrame     = (s32)(mEditTake.GetLength() * lfIntervalEnd * 30.0f + 0.00050000002f);
    }
    mTimeBar.SetDomain(lfRangeLo, lfRangeHi);
    mTimeBar.SetFrameNums(liInterval, liStartFrame, liEndFrame, liFirstFrame, liLastFrame, liCurrentFrame);
    mTimeBar.mfAuxValueA = mfBarFade;
    const f32 lfLength = mbAssemblyMode ? mEditTake.GetSubTakeLength() : mEditTake.GetLength();
    mTimeBar.mfAuxValueB = mEditTake.GetLength() * ((lfParameter - mfCursorParam) / mpMenuB->GetTimestep());
    mTimeBar.SetTimeInfo(lfParameter, lfLength, 30);

    // The second bar: channel 0, or the assembly channel in assembly mode.
    mTimeBar2.Reset();
    const s32 liChannel2 = mbAssemblyMode ? KI_ICE_ASSEMBLY_CHANNEL : 0;
    s32 liInterval2 = mEditTake.GetCurrentInterval(liChannel2);
    if (liInterval2 >= mEditTake.GetNumIntervals(liChannel2))
        liInterval2 = 0;

    if (mEditTake.GetNumIntervals(liChannel2) == 0)
    {
        mTimeBar2.AddMarker(0.0f);
        if (liChannel2 == KI_ICE_ASSEMBLY_CHANNEL)
        {
            mTimeBar2.SetMarkerColour(0, 2, BAR_ASSEMBLY_OUTLINE_COLOR);
            mTimeBar2.SetMarkerColour(0, 3, BAR_ASSEMBLY_OUTLINE_COLOR);
            mTimeBar2.SetMarkerColour(0, 0, BAR_ASSEMBLY_NO_TAKE_COLOR);
            mTimeBar2.SetMarkerColour(0, 1, BAR_ASSEMBLY_NO_TAKE_COLOR);
        }
    }
    else
    {
        for (s32 li = 0; li < mEditTake.GetNumIntervals(liChannel2); ++li)
        {
            mTimeBar2.AddMarker(mEditTake.GetIntervalStart(liChannel2, (u16)li));

            const u8 lu8Selected = (liState >= E_ICE_AUTHOR_STATE_SCRUBBER && li == mEditTake.GetCurrentInterval(liChannel2)) ? 1 : 0;
            if (liChannel2 == 0)
            {
                const Vector4* lpFillTop    = SpaceBarColors[mEditTake.GetValueInt(30, (u16)li)][lu8Selected ? 1 : 0];
                const Vector4* lpFillBottom = SpaceBarColors[mEditTake.GetValueInt(31, (u16)li)][lu8Selected ? 1 : 0];
                mTimeBar2.SetMarkerColour(li, 0, *lpFillTop);
                mTimeBar2.SetMarkerColour(li, 1, *lpFillBottom);
                if (mEditTake.IsHardCut(0, (u16)li, 1))
                    mTimeBar2.SetMarkerKeyframe(li);
            }
            else if (liChannel2 == KI_ICE_ASSEMBLY_CHANNEL)
            {
                mTimeBar2.SetMarkerColour(li, 2, BAR_ASSEMBLY_OUTLINE_COLOR);
                mTimeBar2.SetMarkerColour(li, 3, BAR_ASSEMBLY_OUTLINE_COLOR);
                if (mEditTake.GetValueInt(KI_ICE_ELEMENT_CONTAINS_SUBTAKE, (u16)li))
                {
                    mTimeBar2.SetMarkerColour(li, 0, BAR_ASSEMBLY_HAS_TAKE_COLOR);
                    mTimeBar2.SetMarkerColour(li, 1, BAR_ASSEMBLY_HAS_TAKE_COLOR);
                }
                else
                {
                    mTimeBar2.SetMarkerColour(li, 0, BAR_ASSEMBLY_NO_TAKE_COLOR);
                    mTimeBar2.SetMarkerColour(li, 1, BAR_ASSEMBLY_NO_TAKE_COLOR);
                }
            }
        }
    }

    lfParameter = mEditTake.GetParameter();
    lfRangeLo = mfRangeLo;
    lfRangeHi = mfRangeHi;
    mTimeBar2.mfScreenLeft = lfParameter;
    mTimeBar2.SetDomain(lfRangeLo, lfRangeHi);
    lfIntervalStart = mEditTake.GetIntervalStart(liChannel2, (u16)liInterval2);
    lfIntervalEnd   = mEditTake.GetIntervalEnd(liChannel2, (u16)liInterval2);
    liCurrentFrame = (s32)(mEditTake.GetLength() * lfParameter * 30.0f + 0.00050000002f);
    liFirstFrame   = (s32)(mEditTake.GetLength() * lfRangeLo * 30.0f + 0.00050000002f);
    liLastFrame    = (s32)(mEditTake.GetLength() * lfRangeHi * 30.0f + 0.00050000002f);
    liStartFrame   = (s32)(mEditTake.GetLength() * lfIntervalStart * 30.0f + 0.00050000002f);
    liEndFrame     = (s32)(mEditTake.GetLength() * lfIntervalEnd * 30.0f + 0.00050000002f);
    mTimeBar2.SetFrameNums(liInterval2, liStartFrame, liEndFrame, liFirstFrame, liLastFrame, liCurrentFrame);

    if (miState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT)
    {
        mTimeBar.mfAuxValueB = mEditTake.GetLength() * ((lfParameter - mfCursorParam) / mpMenuB->GetTimestep());
        mTimeBar.SetTimeInfo(lfParameter, mEditTake.GetLength(), 30);
    }

    RefreshInfoList();

    // What each editor state shows.
    switch (liState)
    {
    case E_ICE_AUTHOR_STATE_PLAYING_ANIMATION:
    case E_ICE_AUTHOR_STATE_SCRUBBER:
        mTimeBar.mfTrackFlagA = 1.0f;
        mTimeBar.ShowFrameNums();
        mTimeBar.mbShowTimeInfo = 1;
        if (liState == E_ICE_AUTHOR_STATE_SCRUBBER)
            mTimeBar.mbShowAux = 1;
        else
            mTimeBar.mbReserved2F18 = 1;
        mTimeBar2.mfTrackFlagA = 1.0f;
        mTimeBar2.ShowFrameNums();
        mInfoList.Render(&mRenderContext);
        break;

    case E_ICE_AUTHOR_STATE_START_KEY_SELECTED:
    case E_ICE_AUTHOR_STATE_END_KEY_SELECTED:
    {
        mTimeBar.mfTrackFlagA = 1.0f;
        mTimeBar.mbReserved2F44 = 1;
        mTimeBar2.mfTrackFlagA = 1.0f;
        mTimeBar.mbShowTimeInfo = 1;
        mTimeBar2.ShowFrameNums();
        const s32 liEditChannel = miCurrentChannel;
        const s32 liEnd = IsEndKeyState(-1);
        // The tangent element of the channel, found the same way (ARTIST 0x82539CCC..0x82539D38).
        s32 liTangentScale = -1;
        const ICEElementChannel& lrChannel = gaICEElementChannels[liEditChannel];
        for (s32 liKeyElement = 0; liKeyElement < lrChannel.miNumKeyElements; ++liKeyElement)
        {
            const s32 liElement = lrChannel.maiKeyElements[liKeyElement];
            if (IsElementValid(ICEElementDescriptions[liElement].miTangentScale))
            {
                liTangentScale = ICEElementDescriptions[liElement].miTangentScale;
                break;
            }
        }
        if (liTangentScale != -1)
        {
            // The two tangent lengths of the eye and of the look-at point (elements 7 and 8), or the channel's one.
            if (liEditChannel == 0)
                mTimeBar.SetTangentLengths(liInterval2, liEnd, ElementValueCache()[8], ElementValueCache()[7]);
            else
                mTimeBar.SetTangentLengths(liInterval2, liEnd, -1.0f, ElementValueCache()[liTangentScale]);
        }
        mInfoList.Render(&mRenderContext);
        break;
    }

    case E_ICE_AUTHOR_STATE_EDIT_START_KEY:
    case E_ICE_AUTHOR_STATE_EDIT_END_KEY:
        mTimeBar.SetLoopActive(1.0f, liState != E_ICE_AUTHOR_STATE_EDIT_START_KEY);
        mTimeBar.mbReserved2F44 = 1;
        mTimeBar.mbShowTimeInfo = 1;
        mTimeBar2.ShowFrameNums();
        mInfoList.Render(&mRenderContext);
        break;

    case E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS:
        mTimeBar.mbShowTimeInfo = 1;
        mInfoList.Render(&mRenderContext);
        break;

    case E_ICE_AUTHOR_STATE_ASSEMBLY_MARK:
        mTimeBar.mfTrackFlagA = 1.0f;
        mTimeBar.ShowFrameNums();
        mTimeBar.mbShowAux = 1;
        mTimeBar.mbShowTimeInfo = 1;
        mTimeBar2.ShowFrameNums();
        mTimeBar2.mbHasSelection = 1;
        mInfoList.Render(&mRenderContext);
        break;

    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT:
    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING:
        mTimeBar2.mfBarLength = (mfMarkOut - mfMarkIn) * GetSubAssemRatio();
        mTimeBar.ShowFrameNums();
        if (mEditTake.GetValueInt(KI_ICE_ELEMENT_CONTAINS_SUBTAKE))
            mTimeBar.mfTrackFlagA = 1.0f;
        else
            mTimeBar.mbReserved2F44 = 0;
        mTimeBar.mbShowTimeInfo = 1;
        if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT)
            mTimeBar.mbShowAux = 1;
        else
            mTimeBar.mbReserved2F18 = 1;
        mTimeBar2.mfTrackFlagA = 1.0f;
        mTimeBar2.ShowFrameNums();
        mTimeBar2.mbHasSelection = 1;
        mInfoList.Render(&mRenderContext);
        break;

    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_START:
    case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_END:
        mTimeBar.mfTrackFlagA = 1.0f;
        mTimeBar.mbReserved2F44 = 1;
        mTimeBar2.mfTrackFlagA = 1.0f;
        mTimeBar.mbShowTimeInfo = 1;
        mTimeBar2.ShowFrameNums();
        mTimeBar2.mbHasSelection = 1;
        mInfoList.Render(&mRenderContext);
        break;
    }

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
    // The look-at reference space is the take's decoded element 31.
    Matrix4 lTransform;
    mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lTransform, (u8)mEditTake.GetValueInt(KI_ICE_ELEM_LOOKAT_SPACE));

    // The key the state edits: the current interval's first, or its last in the END-key states.
    const u16 lu16Key = GetIntervalKey(mEditTake.GetCurrentInterval(miCurrentChannel));
    const u16 lu16SampleKey = (u16)(lu16Key + IsEndKeyState(-1));

    // Sample the look-at target offset (elements 3/4/5) at the resolved key.
    const f32 lfLookAtX = mEditTake.GetValueFloat(KI_ICE_ELEM_LOOKAT_X, lu16SampleKey);
    const f32 lfLookAtY = mEditTake.GetValueFloat(KI_ICE_ELEM_LOOKAT_Y, lu16SampleKey);
    const f32 lfLookAtZ = mEditTake.GetValueFloat(KI_ICE_ELEM_LOOKAT_Z, lu16SampleKey);
    const Vector3 lLookAt(lfLookAtX, lfLookAtY, lfLookAtZ);

    // Fill the box widget's transform: the reference-space rotation rows verbatim and the transformed look-at
    // point as the translation row (0x8253A164..0x8253A190: the three rows stored from v127..v125, then
    // vmulfp / vmaddfp / vmaddfp over the splatted look-at lanes and a vaddfp of wAxis).
    lTransform.wAxis = lTransform.wAxis + rw::math::vpu::TransformVector(lLookAt, lTransform);
    mTargetBox.mTransform = lTransform;

    // The editor's draw context rides along in r4 (this + 0xF6C, 0x8253A154).
    mTargetBox.Render(&mRenderContext);
}

} // namespace ICE
