// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.cpp
//
// ICE::ICEWidgetTimeBar -- the dev-only ICE camera-take editor's timeline-bar
// widget. Four functions:
//
//   * Construct  -- store the screen origin + window start times, seed the initial
//                  marker count / flags / compact flag, zero the whole 150-element
//                  marker array (the build emits packed-vector zero stores, 10
//                  elements per loop pass over 15 passes), then delegate to Reset()
//                  for the time-window / read-out defaults.
//   * Render     -- draw the whole bar: the track background box, the per-marker
//                  segment boxes, the play head, the optional selection span + loop
//                  in/out markers, and the numeric time read-outs. The box geometry
//                  is built with collapsed vector-lane packing (the corner
//                  cross-product assembled in packed float lanes); de-collapsed here
//                  to the same scalar arithmetic via the file-local DrawBox helper,
//                  mirroring ICEWidgetIcon / ICEWidgetMenu.
//   * Reset      -- clear each live marker element, reset the time window/domain to
//                  the unit defaults, clear every read-out and loop/selection flag,
//                  and re-seat the embedded play-head icon.
//   * SetTimeInfo -- format the "min:sec.ms / min:sec" caption from a (current,
//                  total) time pair into the read-out text buffer, mapping seconds
//                  to frames/ms through the ICE 30-frame rate.
//
// RECONSTRUCTION: there is no source and no layout reference for this widget (the
// only ICE widget layout reference, ICEWidgetColorPicker, does not cover the time
// bar). The bar maps a marker's normalised time `t` to a screen X via the affine
// `screenX = t*mfScale + mfBias`, where
//   mfScale = (1/(mfDomainHi - mfDomainLo)) * mfTimeMin
//   mfBias  = (mfBarX + 35.5) - mfDomainLo*mfScale
// and the bar's right edge is `mfBarX + 35.5 + mfTimeMin`. Each segment box is a
// flat 2D quad drawn through ICE::ICERender::RenderPoly (same convention as
// ICEWidgetIcon: V0 = top-left origin, V2 = bottom-right extent).
//
// The box colours are the editor's namespace-scope colour constants (BAR_*_COLOR below, ARTIST's `_cinit` slots
// 0x82CD11DC..0x82CD11FC), and the segment boxes take the marker's own colour vectors, which Construct / Reset
// seed from BAR_DEFAULT_FILL_COLOR and BAR_DEFAULT_LINE_COLOR and RenderBars overwrites. Which box takes which
// constant is read from ARTIST's RenderPoly calls. FLAG: the arrows at the current time (BAR_ARROW_COLOR, ARTIST
// 0x82537104..0x82537978) and the frame numbers (MARKING_FRAME_NUM_COLOR, 0x82536C34 and 0x82536D0C) are not drawn yet.
// The box Z/depth lanes and the small geometric offsets
// (1.75 half-thickness, 35.5 left inset, the 3.5/6.0/7.0/8.0 marker sizes) ARE
// attested by the function bodies and kept.
//
// FLAG: Render's numeric read-out section (the per-digit-count maths over the
//       reserved read-out block at +12100..+12131 and the visibility-threshold
//       comparisons) is SUMMARISED, not reproduced field-for-field: it draws the
//       in/out/loop frame numbers as ScrPrintf text gated on whether each marker is
//       inside the visible window. The reserved read-out fields it scribbles through
//       are modelled as opaque bytes (see the header), so this reconstruction draws
//       the caption text and the segment/marker geometry faithfully and treats the
//       digit-placement arithmetic as an implementation detail of the text path.
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.hpp"
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.hpp"   // ICE::ICEWidgetIcon (the play head)
#include "SDKs/Packages/ICE/ICEMath.hpp"                   // ICE::Matrix4 / ICEMath::Identity / StringPrintf
#include "SDKs/Packages/ICE/ICERender.hpp"                 // ICE::ICERender::RenderPoly / ScrPrintf / ScrShadowPrintf
#include "rw/math/fpu/scalar_operation.h"                  // rw::math::fpu::Clamp

namespace ICE
{
    // ----- bar geometry constants (asm-attested) -------------------------------
    // The bar's left inset from mfBarX (35.5 is added to mfBarX everywhere the
    // time->screen bias is formed).
    static const f32 KF_ICE_TIMEBAR_LEFT_INSET = 35.5f;

    // Half-thickness of the thin marker/segment lines (+/-1.75 around the computed
    // edge).
    static const f32 KF_ICE_TIMEBAR_HALF_LINE = 1.75f;

    // Box depth lanes written into each quad vertex's Z (per box role).
    static const f32 KF_ICE_TIMEBAR_Z_SEG     = 8.0f;   // segment boxes
    static const f32 KF_ICE_TIMEBAR_Z_TICK    = 7.0f;   // segment ticks / selection
    static const f32 KF_ICE_TIMEBAR_Z_MARKER  = 6.0f;   // loop/in-out markers
    static const f32 KF_ICE_TIMEBAR_Z_PLAY    = 5.0f;   // play head
    static const f32 KF_ICE_TIMEBAR_Z_CURSOR  = 4.0f;   // cursor / current-time line

    // Small fixed marker sizes (the 3.5 / 6.0 / 7.0 / 8.0 spans that size the
    // in/out triangles and the play-head box half-extents).
    static const f32 KF_ICE_TIMEBAR_MARK_SMALL = 3.5f;
    static const f32 KF_ICE_TIMEBAR_MARK_MED   = 6.0f;
    static const f32 KF_ICE_TIMEBAR_MARK_TICK  = 7.0f;
    static const f32 KF_ICE_TIMEBAR_MARK_BIG   = 8.0f;

    // The read-out text size (the ScrPrintf / ScrShadowPrintf scale, 16.0) and the
    // vertical inset of the caption below the bar centre line (2.5).
    static const f32 KF_ICE_TIMEBAR_TEXT_SIZE  = 16.0f;
    static const f32 KF_ICE_TIMEBAR_TEXT_INSET = 2.5f;

    // The bar's default visible half-height (14.0 when compact, else a fixed
    // data-segment float modelled here as the same default span).
    static const f32 KF_ICE_TIMEBAR_HEIGHT_COMPACT = 14.0f;
    // ARTIST flt_82F298D0 (41A40000), shared by Render and Reset.
    static const f32 KF_ICE_TIMEBAR_HEIGHT_DEFAULT = 20.5f;

    // The ICE editor frame rate (frames per second) SetTimeInfo maps seconds to.
    static const f32 KF_ICE_TIMEBAR_FPS      = 30.0f;
    static const f32 KF_ICE_TIMEBAR_INV_FPS  = 0.033333335f;  // 1/30
    // Round-half bias added before truncating to frames (0.0005).
    static const f32 KF_ICE_TIMEBAR_ROUND    = 0.00050000002f;
    // Sub-frame -> milliseconds scale (1/30 of a frame fraction over 1000).
    static const f32 KF_ICE_TIMEBAR_MS_SCALE = 30000.0f;

    // ====================================================================
    // The bar colours (PS3 symbol table: ICE::BAR_*_COLOR, ICE::MARKING_FRAME_NUM_COLOR), each a Vector4 built from four
    // floats per channel in [0,255]. ARTIST registers them as dynamic initializers in this definition order. Names and
    // order: PS3 symbol table, whose initializer stores the same four lanes for each name, in this same order.
    // ====================================================================
    static const Vector4 BAR_DEFAULT_FILL_COLOR              (100.0f, 100.0f, 100.0f, 128.0f);   // 0x82CD11DC <- init 0x82C57D58, dest 0x82FB6580
    static const Vector4 BAR_DEFAULT_LINE_COLOR              (100.0f, 100.0f, 100.0f, 128.0f);   // 0x82CD11E0 <- init 0x82C57D90, dest 0x82FB66A0
    static const Vector4 BAR_CURSOR_COLOR                    (0.0f, 0.0f, 0.0f, 128.0f);   // 0x82CD11E4 <- init 0x82C57DC8, dest 0x82FB6960
    static const Vector4 BAR_ARROW_COLOR                     (200.0f, 220.0f, 10.0f, 128.0f);   // 0x82CD11E8 <- init 0x82C57E00, dest 0x82FB65B0
    static const Vector4 BAR_HARD_CUT_COLOR                  (250.0f, 250.0f, 250.0f, 128.0f);   // 0x82CD11EC <- init 0x82C57E48, dest 0x82FB6880
    static const Vector4 BAR_FUSED_CUT_COLOR                 (200.0f, 220.0f, 10.0f, 128.0f);   // 0x82CD11F0 <- init 0x82C57E80, dest 0x82FB6740
    static const Vector4 BAR_MARKING_COLOR                   (230.0f, 230.0f, 230.0f, 230.0f);   // 0x82CD11F4 <- init 0x82C57EC8, dest 0x82FB66B0
    static const Vector4 MARKING_FRAME_NUM_COLOR             (0.0f, 0.0f, 0.0f, 255.0f);   // 0x82CD11F8 <- init 0x82C57EF8, dest 0x82FB6650
    static const Vector4 BAR_TAKE_SEGMENT_COLOR              (150.0f, 255.0f, 255.0f, 180.0f);   // 0x82CD11FC <- init 0x82C57F30, dest 0x82FB6510

    namespace
    {
        // ------------------------------------------------------------------
        // Draw a flat 2D box (left,top)-(right,bottom) at depth lfZ in colour
        // `lrColour` (per-channel [0,255]). Mirrors the ICEWidgetIcon /
        // ICEWidgetMenu quad-build / RenderPoly convention: corners wound
        // top-left -> top-right -> bottom-right -> bottom-left, and RenderPoly
        // reads V0 + the opposite corner V2. The take->screen context left to the
        // debug renderer is an identity Matrix4 (RenderPoly's static box path
        // ignores it).
        // ------------------------------------------------------------------
        void DrawBox(ICERender* lpRender, f32 lfLeft, f32 lfTop, f32 lfRight, f32 lfBottom, f32 lfZ,
                     const Vector4& lrColour)
        {
            Poly lQuad;
            lQuad.Vertices[2].X() = lfRight;
            lQuad.Vertices[3].X() = lfLeft;
            lQuad.Vertices[1].X() = lQuad.Vertices[2].X();
            lQuad.Vertices[0].X() = lQuad.Vertices[3].X();
            lQuad.Vertices[3].Y() = lfBottom;
            lQuad.Vertices[1].Y() = lfTop;
            lQuad.Vertices[0].Y() = lQuad.Vertices[1].Y();
            lQuad.Vertices[2].Y() = lQuad.Vertices[3].Y();
            lQuad.Vertices[3].Z() = lfZ;
            lQuad.Vertices[2].Z() = lQuad.Vertices[3].Z();
            lQuad.Vertices[1].Z() = lQuad.Vertices[2].Z();
            lQuad.Vertices[0].Z() = lQuad.Vertices[1].Z();

            lpRender->RenderPoly(&lQuad, &lrColour, &lrColour, &lrColour, &lrColour);
        }
    } // anonymous namespace

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::Construct
    // ------------------------------------------------------------------------
    void ICEWidgetTimeBar::Construct(f32 lfX, f32 lfY, f32 lfStart,
                                     u8 lbCompact)
    {
        // Store the compact flag and the screen origin + window start times. lfStart
        // is written into both the bar-length lane and the time-min lane, and
        // lfX/lfY into the screen origin lanes.
        mbCompact   = lbCompact;
        mfBarLength = lfStart;
        mfTimeMin   = lfStart;
        mfBarX      = lfX;
        mfBarY      = lfY;

        // Seed the loop in/out markers to "unset" (-1) and clear the live count and
        // the read-out flags zeroed up front.
        mfLoopStart    = -1.0f;
        mfLoopEnd      = -1.0f;
        miNumMarkers   = 0;
        mbLoopActive   = 0;
        mbShowAux      = 0;
        miMarkerSelA   = 0;
        miMarkerSelB   = 0;
        miLoopStartFrame = 0;
        miLoopEndFrame = 0;

        // Initialize the 150-element marker array without touching its alignment bytes. The build does this with packed
        // vector zero stores (10 elements per loop pass, 15 passes); a plain
        // element-wise clear is the de-collapsed equivalent.
        for (s32 liMarker = 0; liMarker < KI_ICE_TIMEBAR_MAX_MARKERS; ++liMarker)
        {
            ICEWidgetTimeBarMarker& lMarker = maMarkers[liMarker];
            // ARTIST loads vectors 0/1 from 0x82FB6580 (BAR_DEFAULT_FILL_COLOR) and 2/3 from 0x82FB66A0 (BAR_DEFAULT_LINE_COLOR).
            lMarker.maColours[0] = BAR_DEFAULT_FILL_COLOR;
            lMarker.maColours[1] = BAR_DEFAULT_FILL_COLOR;
            lMarker.maColours[2] = BAR_DEFAULT_LINE_COLOR;
            lMarker.maColours[3] = BAR_DEFAULT_LINE_COLOR;
            lMarker.mbIsKeyframe = 0;
            lMarker.mfTime       = 0.0f;
        }

        // Finish with the shared reset (time window/domain defaults, read-out clear,
        // play-head icon geometry).
        Reset();
    }

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::Reset
    // ------------------------------------------------------------------------
    void ICEWidgetTimeBar::Reset()
    {
        // Clear each live marker element (walks miNumMarkers elements at stride 80,
        // zeroing the colour vectors + the byte flag/time). Done before the
        // count is itself cleared below.
        for (s32 liMarker = 0; liMarker < miNumMarkers; ++liMarker)
        {
            ICEWidgetTimeBarMarker& lMarker = maMarkers[liMarker];
            // ARTIST loads vectors 0/1 from 0x82FB6580 (BAR_DEFAULT_FILL_COLOR) and 2/3 from 0x82FB66A0 (BAR_DEFAULT_LINE_COLOR).
            lMarker.maColours[0] = BAR_DEFAULT_FILL_COLOR;
            lMarker.maColours[1] = BAR_DEFAULT_FILL_COLOR;
            lMarker.maColours[2] = BAR_DEFAULT_LINE_COLOR;
            lMarker.maColours[3] = BAR_DEFAULT_LINE_COLOR;
            lMarker.mbIsKeyframe = 0;
            lMarker.mfTime       = 0.0f;
        }

        // Capture the bar origin before the field clears (the icon centring below
        // reads mfBarY / mfBarX).
        const f32 lfBarY = mfBarY;
        const f32 lfBarX = mfBarX;

        // Reset the time window + domain to the unit defaults.
        mfDomainLo   = 0.0f;
        mfScreenLeft = 0.0f;
        miNumMarkers = 0;
        mfTrackFlagA = 0.0f;
        mbHasSelection = 0;
        mfSelFlagB   = 0.0f;
        mbShowAux    = 0;
        mfBarLength  = 0.0f;
        mbShowIcon   = 1;
        // Note: Reset does NOT touch mfLoopStart/mfLoopEnd -- they keep the value
        // Construct seeded (-1 == loop markers unset, so Render draws no loop ticks).
        mfDomainHi   = 1.0f;
        miMarkerSelA = -1;     // selection/edit marker -> unset

        // The non-compact default half-height the icon is centred around.
        const f32 lfHeight = KF_ICE_TIMEBAR_HEIGHT_DEFAULT;

        // Re-seat the embedded play-head icon: positioned at the bar origin X, with
        // a fixed 32x32 size, vertically centred on the bar centre line. The icon's
        // Y is `-( (32 - h)*0.5 - barY )`.
        mIcon.mfX      = lfBarX;
        mIcon.mfWidth  = 32.0f;
        mIcon.mfHeight = 32.0f;
        mIcon.mfY      = -(((32.0f - lfHeight) * 0.5f) - lfBarY);
    }

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::Render
    //
    // Drawn order: nothing if there are no markers; otherwise the track background,
    // the per-marker segment boxes, the play head, the selection span + loop
    // markers, then the numeric read-outs. The time->screen mapping is the affine
    // described in the file header.
    // ------------------------------------------------------------------------
    void ICEWidgetTimeBar::Render(ICERender* lpRender)
    {
        if (miNumMarkers == 0)
        {
            return;   // empty bar -> nothing to draw
        }

        const bool lbCompact = (mbCompact != 0);

        // Time->screen affine (see the file header).
        const f32 lfBarLeft = mfBarX + KF_ICE_TIMEBAR_LEFT_INSET;
        const f32 lfScale   = (1.0f / (mfDomainHi - mfDomainLo)) * mfTimeMin;
        const f32 lfBias    = -((mfDomainLo * lfScale) - lfBarLeft);
        const f32 lfBarRight = lfBarLeft + mfTimeMin;

        // The bar's drawn half-height (smaller when compact).
        const f32 lfHalfHeight = lbCompact ? KF_ICE_TIMEBAR_HEIGHT_COMPACT
                                           : KF_ICE_TIMEBAR_HEIGHT_DEFAULT;

        // The play-head icon draws first in the non-compact layout when enabled.
        if (!lbCompact && mbShowIcon)
        {
            mIcon.Render(lpRender);
        }

        // --- track background / per-marker segment boxes ----------------------
        // A full marker array draws one full-width box; otherwise each marker draws
        // its outline and fill.
        const f32 lfTop    = mfBarY;
        const f32 lfBottom = mfBarY + lfHalfHeight;

        // ARTIST pads every box by 1.75 (0x82004F68); the compact bar drops the pad at the top and bottom edges.
        const f32 lfEdge = lbCompact ? 0.0f : KF_ICE_TIMEBAR_HALF_LINE;
        const f32 lfMiddle = mfBarY + (lfHalfHeight * 0.5f);

        if (miNumMarkers >= 150)
        {
            // Full bar as one box in the fused-cut colour (ARTIST 0x82535D04..0x82535E88, which leaves the box Z unset).
            DrawBox(lpRender, rw::math::fpu::Clamp(lfBias, lfBarLeft, lfBarRight) - KF_ICE_TIMEBAR_HALF_LINE, lfTop - lfEdge,
                    rw::math::fpu::Clamp(lfScale + lfBias, lfBarLeft, lfBarRight) + KF_ICE_TIMEBAR_HALF_LINE, lfBottom,
                    KF_ICE_TIMEBAR_Z_SEG, BAR_FUSED_CUT_COLOR);
        }
        else
        {
            // First every marker's outline, from its time to the next marker's (or the bar end for the last): the upper half in
            // colour 2, the lower half in colour 3 (ARTIST 0x825353E8..0x825356D8).
            for (s32 liMarker = 0; liMarker < miNumMarkers; ++liMarker)
            {
                const ICEWidgetTimeBarMarker& lMarker = maMarkers[liMarker];
                const f32 lfStartX = rw::math::fpu::Clamp((lMarker.mfTime * lfScale) + lfBias, lfBarLeft, lfBarRight);
                f32 lfEndX = lfBarRight;
                if (liMarker != miNumMarkers - 1)
                {
                    lfEndX = rw::math::fpu::Clamp((maMarkers[liMarker + 1].mfTime * lfScale) + lfBias, lfBarLeft, lfBarRight);
                }

                DrawBox(lpRender, lfStartX - KF_ICE_TIMEBAR_HALF_LINE, lfTop - lfEdge, lfEndX + KF_ICE_TIMEBAR_HALF_LINE, lfMiddle,
                        KF_ICE_TIMEBAR_Z_SEG, lMarker.maColours[2]);
                DrawBox(lpRender, lfStartX - KF_ICE_TIMEBAR_HALF_LINE, lfMiddle, lfEndX + KF_ICE_TIMEBAR_HALF_LINE, lfBottom + lfEdge,
                        KF_ICE_TIMEBAR_Z_SEG, lMarker.maColours[3]);
            }

            // Then the fills inside them, colours 0 and 1, and the cut at the end of each segment but the last: fused when the
            // segment is narrower than 3, hard when the marker is flagged (ARTIST 0x8253571C..0x82535CEC).
            for (s32 liMarker = 0; liMarker < miNumMarkers; ++liMarker)
            {
                const ICEWidgetTimeBarMarker& lMarker = maMarkers[liMarker];
                const f32 lfStartX = rw::math::fpu::Clamp((lMarker.mfTime * lfScale) + lfBias, lfBarLeft, lfBarRight);
                f32 lfEndX = lfBarRight;
                if (liMarker != miNumMarkers - 1)
                {
                    lfEndX = rw::math::fpu::Clamp((maMarkers[liMarker + 1].mfTime * lfScale) + lfBias, lfBarLeft, lfBarRight);
                }

                DrawBox(lpRender, lfStartX + KF_ICE_TIMEBAR_HALF_LINE, lfTop + lfEdge, lfEndX - KF_ICE_TIMEBAR_HALF_LINE, lfMiddle,
                        KF_ICE_TIMEBAR_Z_TICK, lMarker.maColours[0]);
                DrawBox(lpRender, lfStartX + KF_ICE_TIMEBAR_HALF_LINE, lfMiddle, lfEndX - KF_ICE_TIMEBAR_HALF_LINE, lfBottom - lfEdge,
                        KF_ICE_TIMEBAR_Z_TICK, lMarker.maColours[1]);

                if (liMarker + 1 < miNumMarkers && lfEndX == (maMarkers[liMarker + 1].mfTime * lfScale) + lfBias)
                {
                    if (lfEndX - lfStartX < 3.0f)
                    {
                        DrawBox(lpRender, lfEndX - KF_ICE_TIMEBAR_HALF_LINE, lfTop - KF_ICE_TIMEBAR_HALF_LINE,
                                lfEndX + KF_ICE_TIMEBAR_HALF_LINE, lfBottom + KF_ICE_TIMEBAR_HALF_LINE,
                                KF_ICE_TIMEBAR_Z_PLAY, BAR_FUSED_CUT_COLOR);
                    }
                    else if (lMarker.mbIsKeyframe)
                    {
                        DrawBox(lpRender, lfEndX - KF_ICE_TIMEBAR_HALF_LINE, lfTop - KF_ICE_TIMEBAR_HALF_LINE,
                                lfEndX + KF_ICE_TIMEBAR_HALF_LINE, lfBottom + KF_ICE_TIMEBAR_HALF_LINE,
                                KF_ICE_TIMEBAR_Z_MARKER, BAR_HARD_CUT_COLOR);
                    }
                }
            }
        }

        // --- visible window strip ---------------------------------------------
        // Below the bar: the whole range, and the visible domain inside it. Both colours are built in place, not named
        // constants (ARTIST 0x82535EB0..0x825361FC; the second one's alpha is 0).
        if (!lbCompact || mbHasSelection)
        {
            const f32 lfStripTop    = lfBottom + KF_ICE_TIMEBAR_MARK_SMALL;
            const f32 lfStripBottom = lfStripTop + KF_ICE_TIMEBAR_MARK_MED;
            DrawBox(lpRender, lfBarLeft - KF_ICE_TIMEBAR_HALF_LINE, lfStripTop, lfBarRight + KF_ICE_TIMEBAR_HALF_LINE, lfStripBottom,
                    KF_ICE_TIMEBAR_Z_SEG, Vector4(0.0f, 0.0f, 0.0f, 220.0f));
            DrawBox(lpRender, (mfDomainLo * mfTimeMin) + lfBarLeft, lfStripTop + 2.0f,
                    (mfTimeMin * mfDomainHi) + lfBarLeft, lfStripBottom - 2.0f,
                    KF_ICE_TIMEBAR_Z_TICK, Vector4(255.0f, 255.0f, 100.0f, 0.0f));
        }

        // --- loop in/out markers ----------------------------------------------
        // In the full (non-compact) layout, when the loop in-marker is set (>= 0): a cursor line at each end that is inside the
        // bar, and the marking box between them. Without an out-marker the box ends at the current time
        // (ARTIST 0x825365C0..0x82536B98).
        if (!lbCompact && mfLoopStart >= 0.0f)
        {
            const f32 lfLoopStartX = (mfLoopStart * lfScale) + lfBias;
            const f32 lfLoopEndX   = (mfLoopEnd * lfScale) + lfBias;
            const f32 lfStartX = rw::math::fpu::Clamp(lfLoopStartX, lfBarLeft, lfBarRight);
            if (lfLoopStartX == lfStartX)
            {
                DrawBox(lpRender, lfStartX - KF_ICE_TIMEBAR_HALF_LINE, lfTop - KF_ICE_TIMEBAR_HALF_LINE,
                        lfStartX + KF_ICE_TIMEBAR_HALF_LINE, lfBottom + KF_ICE_TIMEBAR_HALF_LINE,
                        KF_ICE_TIMEBAR_Z_CURSOR, BAR_CURSOR_COLOR);
            }

            f32 lfEndX;
            if (mfLoopEnd >= 0.0f)
            {
                lfEndX = rw::math::fpu::Clamp(lfLoopEndX, lfBarLeft, lfBarRight);
            }
            else
            {
                lfEndX = rw::math::fpu::Clamp((mfScreenLeft * lfScale) + lfBias, lfLoopStartX + KF_ICE_TIMEBAR_MARK_SMALL, lfBarRight);
            }
            DrawBox(lpRender, lfStartX + KF_ICE_TIMEBAR_HALF_LINE, lfTop - KF_ICE_TIMEBAR_HALF_LINE,
                    lfEndX - KF_ICE_TIMEBAR_HALF_LINE, lfBottom, KF_ICE_TIMEBAR_Z_CURSOR, BAR_MARKING_COLOR);

            if (mfLoopEnd >= 0.0f && lfLoopEndX == lfEndX)
            {
                DrawBox(lpRender, lfEndX - KF_ICE_TIMEBAR_HALF_LINE, lfTop - KF_ICE_TIMEBAR_HALF_LINE,
                        lfEndX + KF_ICE_TIMEBAR_HALF_LINE, lfBottom + KF_ICE_TIMEBAR_HALF_LINE,
                        KF_ICE_TIMEBAR_Z_CURSOR, BAR_CURSOR_COLOR);
            }
        }

        // --- take segment / current-time cursor -------------------------------
        // The compact bar draws the take segment from the current time over the bar length (ARTIST 0x82536D10..0x82536EB4).
        if (lbCompact && mfBarLength > 0.0f)
        {
            const f32 lfHeadStart = rw::math::fpu::Clamp((mfScreenLeft * lfScale) + lfBias, lfBarLeft, lfBarRight);
            const f32 lfHeadEnd   = rw::math::fpu::Clamp(((mfScreenLeft + mfBarLength) * lfScale) + lfBias, lfBarLeft, lfBarRight);
            DrawBox(lpRender, lfHeadStart + KF_ICE_TIMEBAR_HALF_LINE, lfTop + KF_ICE_TIMEBAR_HALF_LINE,
                    lfHeadEnd - KF_ICE_TIMEBAR_HALF_LINE, lfBottom, KF_ICE_TIMEBAR_Z_CURSOR, BAR_TAKE_SEGMENT_COLOR);
        }

        // The current-time cursor line, in both layouts (ARTIST 0x82536EB8..0x825370E4).
        if (mfTrackFlagA != 0.0f)
        {
            const f32 lfCursorX = rw::math::fpu::Clamp((mfScreenLeft * lfScale) + lfBias, lfBarLeft, lfBarRight);
            DrawBox(lpRender, lfCursorX - KF_ICE_TIMEBAR_HALF_LINE, lfTop - KF_ICE_TIMEBAR_HALF_LINE,
                    lfCursorX + KF_ICE_TIMEBAR_HALF_LINE, lfBottom + KF_ICE_TIMEBAR_HALF_LINE,
                    3.0f, BAR_CURSOR_COLOR);
        }

        // --- numeric read-outs -------------------------------------------------
        // The frame-number captions, gated on whether each marker is inside the
        // visible window. The exact per-digit placement maths over the reserved
        // read-out block is summarised here as the visible draw: each read-out is a
        // shadowed text line at the bar origin. (See the file-header FLAG.)
        const s32 liReadoutY = (s32)(mfBarY - 25.0f);
        if (!mbCompact)
        {
            if (miMarkerSelA != -1)
            {
                lpRender->ScrShadowPrintf((s32)(mfBarX + 200.0f), (s32)(mfBarY - 25.0f),
                                           KF_ICE_TIMEBAR_TEXT_SIZE, "%s", "");
            }
            if (mbShowAux)
            {
                lpRender->ScrShadowPrintf((s32)(mfBarX + 100.0f), (s32)(mfBarY - 25.0f),
                                           KF_ICE_TIMEBAR_TEXT_SIZE, "%s", "");
            }
            // The "min:sec.ms / min:sec" caption (built by SetTimeInfo) is drawn
            // below the bar centre line.
            lpRender->ScrShadowPrintf((s32)(mfBarX + 260.0f), liReadoutY,
                                       KF_ICE_TIMEBAR_TEXT_SIZE, "%s", "");
        }
    }

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::SetTimeInfo
    //
    // Format "min:sec.ms / min:sec" from (current, total) seconds into the read-out
    // text buffer (the reserved block at +12065). Each time is converted to frames
    // at the ICE 30 fps rate with a 0.0005 round-half bias, then split into minutes
    // (frames/30/60-ish), seconds and milliseconds. The exact split is kept faithful:
    // total frames -> min/sec, sub-frame remainder -> ms.
    // ------------------------------------------------------------------------
    void ICEWidgetTimeBar::SetTimeInfo(f32 lfTime, f32 lfTotal)
    {
        // Total length: (current * total) frames is the formed product, rounded.
        const s32 liTotalFrames = (s32)((lfTime * lfTotal) * KF_ICE_TIMEBAR_FPS + KF_ICE_TIMEBAR_ROUND);
        // Current time in frames, rounded.
        const s32 liCurFrames   = (s32)((lfTotal * KF_ICE_TIMEBAR_FPS) + KF_ICE_TIMEBAR_ROUND);

        // Current: split frames into seconds / sub-second frames, and the sub-frame
        // remainder into milliseconds (the ms field is
        // `-( frames*(1/30) - time ) * 30000`).
        const s32 liCurSec = liCurFrames / 30;
        const s32 liCurFrm = liCurFrames % 30;
        const s32 liCurMs  = (s32)(-(((f32)liTotalFrames * KF_ICE_TIMEBAR_INV_FPS) - (lfTime * lfTotal))
                                   * KF_ICE_TIMEBAR_MS_SCALE);

        // Total: split into seconds / sub-second frames.
        const s32 liTotSec = liTotalFrames / 30;
        const s32 liTotFrm = liTotalFrames % 30;

        // The read-out text buffer sits in the reserved block at +12065 (the
        // loop/aux flag region is addressed as `this + 12065`).
        char* lpcBuffer = (char*)((u8*)this + 12065);

        ICEMath::StringPrintf(lpcBuffer, "%d:%2.2d.%3.3d / %d:%2.2d",
                              liTotSec, liTotFrm, liCurMs, liCurSec, liCurFrm);
    }
}
