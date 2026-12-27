// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.cpp
//
// ICE::ICEWidgetTimeBar -- the dev-only ICE camera-take editor's timeline-bar
// widget. Four functions:
//
//   * Construct   -- the compact flag, the origin and length, the markers' defaults, then Reset.
//   * Reset       -- the marker defaults, the time window and every read-out field, the play-head icon.
//   * Render      -- the segment boxes, the visible-window strip, the frame numbers, the loop markers,
//                    the current-time cursor with its arrows or tangent marks, and the read-outs.
//   * SetTimeInfo -- format the "sec:frame.ms / sec:frame" caption.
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
// constant is read from ARTIST's RenderPoly calls.
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.hpp"
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.hpp"   // ICE::ICEWidgetIcon (the play head)
#include "SDKs/Packages/ICE/ICEMath.hpp"                   // ICE::Matrix4 / ICEMath::Identity / StringPrintf
#include "SDKs/Packages/ICE/ICERender.hpp"                 // ICE::ICERender::RenderPoly / ScrPrintf / ScrShadowPrintf
#include "rw/math/fpu/scalar_operation.h"                  // rw::math::fpu::Clamp

namespace ICE
{
    // ----- bar geometry constants ----------------------------------------------
    // 0x8207ACD0..0x8207ACE4, after the controller's and the menu's constants. The icon has a width and a height of one value
    // and the current-time arrow a width whose half is its height: ARTIST holds one word each (240 and 320 at 0x8207ACE8 belong
    // to a later file).
    // PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
    static const f32 KF_ICE_TIMEBAR_MARK_SMALL     = 3.5f;    // 0x8207ACD0
    static const f32 KF_ICE_TIMEBAR_HEIGHT_COMPACT = 14.0f;   // 0x8207ACD4
    static const f32 KF_ICE_TIMEBAR_ARROW_WIDTH    = 12.0f;   // 0x8207ACD8
    static const f32 KF_ICE_TIMEBAR_ICON_WIDTH     = 32.0f;   // 0x8207ACDC
    static const f32 KF_ICE_TIMEBAR_ICON_HEIGHT    = 32.0f;   // 0x8207ACE0
    static const f32 KF_ICE_TIMEBAR_ARROW_HEIGHT   = 6.0f;    // 0x8207ACE4

    // The full bar's height: ARTIST reads it from .data (0x82F298D0 == 0x41A40000) in Reset and Render, so it is not const.
    static f32 KF_ICE_TIMEBAR_HEIGHT_DEFAULT = 20.5f;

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

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::Construct
    // ------------------------------------------------------------------------
    void ICEWidgetTimeBar::Construct(f32 lfX, f32 lfBarY, f32 lfStart,
                                     u8 lbCompact)
    {
        // Store the compact flag and the screen origin + window start times. lfStart
        // is written into both the bar-length lane and the time-min lane, and
        // lfX/lfBarY into the screen origin lanes.
        mbCompact   = lbCompact;
        mfBarLength = lfStart;
        mfTimeMin   = lfStart;
        mfBarX      = lfX;
        mfBarY      = lfBarY;

        mfLoopStart      = -1.0f;   // unset
        miNumMarkers     = 0;
        mfLoopEnd        = -1.0f;
        mbLoopActive     = 0;
        miTimeInfoTicker = 0;
        miMarkerSelB     = 0;
        miLoopStartFrame = 0;
        miLoopEndFrame   = 0;

        // The marker defaults, group by group: ARTIST runs 15 passes over ten markers each, the ten written out
        // (0x825310D8, 0x8253113C..0x82531324).
        for (s32 liGroup = 0; liGroup < KI_ICE_TIMEBAR_MARKER_GROUPS; ++liGroup)
        {
            for (s32 liIndex = 0; liIndex < KI_ICE_TIMEBAR_GROUP_MARKERS; ++liIndex)
            {
                ICEWidgetTimeBarMarker& lMarker = maMarkers[liGroup * KI_ICE_TIMEBAR_GROUP_MARKERS + liIndex];
                lMarker.mfTime       = 0.0f;
                lMarker.mbIsKeyframe = 0;
                lMarker.maColours[1] = BAR_DEFAULT_FILL_COLOR;
                lMarker.maColours[0] = BAR_DEFAULT_FILL_COLOR;
                lMarker.maColours[3] = BAR_DEFAULT_LINE_COLOR;
                lMarker.maColours[2] = BAR_DEFAULT_LINE_COLOR;
            }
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
        // Each live marker element back to its defaults, before the count itself is cleared.
        for (s32 liMarker = 0; liMarker < miNumMarkers; ++liMarker)
        {
            maMarkers[liMarker].mfTime       = 0.0f;
            maMarkers[liMarker].mbIsKeyframe = 0;
            maMarkers[liMarker].maColours[1] = BAR_DEFAULT_FILL_COLOR;
            maMarkers[liMarker].maColours[0] = BAR_DEFAULT_FILL_COLOR;
            maMarkers[liMarker].maColours[3] = BAR_DEFAULT_LINE_COLOR;
            maMarkers[liMarker].maColours[2] = BAR_DEFAULT_LINE_COLOR;
        }

        mfDomainLo     = 0.0f;
        mfScreenLeft   = 0.0f;
        miNumMarkers   = 0;
        mfTrackFlagA   = 0.0f;
        mbHasSelection = 0;
        mfDomainHi     = 1.0f;
        mfSelFlagB     = 0.0f;
        mbShowAux      = 0;
        mfBarLength    = 0.0f;
        mbShowIcon     = 1;
        mfTangentLengthTop    = 0.0f;
        mfTangentLengthBottom = 0.0f;

        // Construct seeds the loop markers; Reset leaves them (and the caption's ticker) alone.
        mbReserved2F18 = 0;
        mbShowTimeInfo = 0;
        macTimeInfo[0] = 0;
        mfAuxValueA    = 0.0f;
        mfAuxValueB    = 0.0f;
        mfReserved2F1C = 0.0f;

        mbShowFrameNum         = 0;
        mbReserved2F44         = 0;
        miFrameNumElement      = 0;
        miFrameNumElementStart = 0;
        miFrameNumElementEnd   = 0;
        miFrameNumFirst        = 0;
        miFrameNumLast         = 0;
        miFrameNumCurrent      = 0;
        miMarkerSelA           = -1;   // unset

        // The play-head icon: 32 x 32 at the bar's left end, centred on the full bar's height.
        mIcon.Prepare(mfBarX, mfBarY - ((KF_ICE_TIMEBAR_ICON_HEIGHT - KF_ICE_TIMEBAR_HEIGHT_DEFAULT) * 0.5f),
                      KF_ICE_TIMEBAR_ICON_WIDTH, KF_ICE_TIMEBAR_ICON_HEIGHT);
    }

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::GetNumDigits
    // ------------------------------------------------------------------------
    s32 ICEWidgetTimeBar::GetNumDigits(s32 liNumber)
    {
        if (liNumber == 0)
        {
            return 1;
        }
        s32 liNumDigits = 0;
        while (liNumber != 0)
        {
            liNumber /= 10;
            ++liNumDigits;
        }
        return liNumDigits;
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

        // The time -> screen affine: x = time * lfScale + lfBias.
        const f32 lfLeft   = mfBarX + (KF_ICE_TIMEBAR_ICON_WIDTH + KF_ICE_TIMEBAR_MARK_SMALL);
        const f32 lfScale  = (1.0f / (mfDomainHi - mfDomainLo)) * mfTimeMin;
        const f32 lfBias   = lfLeft - (mfDomainLo * lfScale);
        const f32 lfHeight = mbCompact ? KF_ICE_TIMEBAR_HEIGHT_COMPACT : KF_ICE_TIMEBAR_HEIGHT_DEFAULT;

        if (!mbCompact && mbShowIcon)
        {
            mIcon.Render(lpRender);
        }

        Poly lPoly;
        s32 liTextX;
        s32 liTextY;

        if (miNumMarkers < KI_ICE_TIMEBAR_MAX_MARKERS)
        {
            // Every marker's outline, from its time to the next marker's (or the bar end for the last): the upper half in colour 2,
            // the lower half in colour 3 (ARTIST 0x825353E8..0x825356EC).
            for (s32 liMarker = 0; liMarker < miNumMarkers; ++liMarker)
            {
                lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 8.0f;
                const f32 lfStartX = ICEMath::Clamp(maMarkers[liMarker].mfTime * lfScale + lfBias, lfLeft, (lfLeft + mfTimeMin));
                const f32 lfEndX   = (liMarker == miNumMarkers - 1) ? (lfLeft + mfTimeMin) :
                    ICEMath::Clamp(maMarkers[liMarker + 1].mfTime * lfScale + lfBias, lfLeft, (lfLeft + mfTimeMin));

                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfStartX - 1.75f;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX + 1.75f;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - (mbCompact ? 0.0f : 1.75f);
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + (lfHeight * 0.5f);
                lpRender->RenderPoly(&lPoly, &maMarkers[liMarker].maColours[2], &maMarkers[liMarker].maColours[2], &maMarkers[liMarker].maColours[2], &maMarkers[liMarker].maColours[2]);

                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfStartX - 1.75f;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX + 1.75f;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY + (lfHeight * 0.5f);
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = ((mbCompact ? 0.0f : 1.75f) + mfBarY) + lfHeight;
                lpRender->RenderPoly(&lPoly, &maMarkers[liMarker].maColours[3], &maMarkers[liMarker].maColours[3], &maMarkers[liMarker].maColours[3], &maMarkers[liMarker].maColours[3]);
            }

            // The fills inside them, colours 0 and 1, and the cut at the end of each segment but the last: fused when the segment is
            // narrower than 3, hard when the marker is flagged (ARTIST 0x8253571C..0x82535CFC).
            for (s32 liMarker = 0; liMarker < miNumMarkers; ++liMarker)
            {
                const f32 lfStartX = ICEMath::Clamp(maMarkers[liMarker].mfTime * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin);
                const f32 lfEndX   = (liMarker == miNumMarkers - 1) ? lfLeft + mfTimeMin :
                    ICEMath::Clamp(maMarkers[liMarker + 1].mfTime * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin);

                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfStartX + 1.75f;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX - 1.75f;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY + (mbCompact ? 0.0f : 1.75f);
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + (lfHeight * 0.5f);
                lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 7.0f;
                lpRender->RenderPoly(&lPoly, &maMarkers[liMarker].maColours[0], &maMarkers[liMarker].maColours[0], &maMarkers[liMarker].maColours[0], &maMarkers[liMarker].maColours[0]);

                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfStartX + 1.75f;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX - 1.75f;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY + (lfHeight * 0.5f);
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (mfBarY + lfHeight) - (mbCompact ? 0.0f : 1.75f);
                lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 7.0f;
                lpRender->RenderPoly(&lPoly, &maMarkers[liMarker].maColours[1], &maMarkers[liMarker].maColours[1], &maMarkers[liMarker].maColours[1], &maMarkers[liMarker].maColours[1]);

                if (liMarker + 1 < miNumMarkers && lfEndX == maMarkers[liMarker + 1].mfTime * lfScale + lfBias)
                {
                    if (lfEndX - lfStartX < 3.0f)
                    {
                        lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfEndX - 1.75f;
                        lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX + 1.75f;
                        lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - 1.75f;
                        lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (mfBarY + lfHeight) + 1.75f;
                        lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 5.0f;
                        lpRender->RenderPoly(&lPoly, &BAR_FUSED_CUT_COLOR, &BAR_FUSED_CUT_COLOR, &BAR_FUSED_CUT_COLOR, &BAR_FUSED_CUT_COLOR);
                    }
                    else if (maMarkers[liMarker].mbIsKeyframe)
                    {
                        lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfEndX - 1.75f;
                        lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX + 1.75f;
                        lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - 1.75f;
                        lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (mfBarY + lfHeight) + 1.75f;
                        lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = KF_ICE_TIMEBAR_ARROW_HEIGHT;
                        lpRender->RenderPoly(&lPoly, &BAR_HARD_CUT_COLOR, &BAR_HARD_CUT_COLOR, &BAR_HARD_CUT_COLOR, &BAR_HARD_CUT_COLOR);
                    }
                }
            }
        }
        else
        {
            // A full marker array: one box over the whole range; its Z is not written (ARTIST 0x82535D04..0x82535E88).
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = ICEMath::Clamp(0.0f * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin) - 1.75f;
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = ICEMath::Clamp(1.0f * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin) + 1.75f;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - (mbCompact ? 0.0f : 1.75f);
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + lfHeight;
            lpRender->RenderPoly(&lPoly, &BAR_FUSED_CUT_COLOR, &BAR_FUSED_CUT_COLOR, &BAR_FUSED_CUT_COLOR, &BAR_FUSED_CUT_COLOR);
        }

        // Below the bar: the whole range, and the visible domain inside it (ARTIST 0x82535E8C..0x825361FC).
        if (!mbCompact || mbHasSelection)
        {
            const f32 lfTop    = (mfBarY + lfHeight) + KF_ICE_TIMEBAR_MARK_SMALL;
            const f32 lfBottom = lfTop + KF_ICE_TIMEBAR_ARROW_HEIGHT;
            {
                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfLeft - 1.75f;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = (lfLeft + mfTimeMin) + 1.75f;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = lfTop;
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = lfBottom;
                lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 8.0f;
                const Vector4 lColour(0.0f, 0.0f, 0.0f, 220.0f);
                lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
            }
            {
                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = mfDomainLo * mfTimeMin + lfLeft;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = mfTimeMin * mfDomainHi + lfLeft;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = lfTop + 2.0f;
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = lfBottom - 2.0f;
                lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 7.0f;
                const Vector4 lColour(255.0f, 255.0f, 100.0f, 0.0f);
                lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
            }
        }

        // The width of one digit of a frame number, in time.
        const f32 lfDigitTime = 11.0f / lfScale;

        // The frame numbers at the ends of the bar and of the shown element, each left out where the current time's number would
        // cover it (ARTIST 0x82536200..0x825365A4).
        if (mbShowFrameNum)
        {
            liTextY = mbCompact ? ICEMath::FloatToInt(mfBarY - 1.0f) : ICEMath::FloatToInt(mfBarY + 2.5f);
            const f32 lfCurrentDigits = (f32)GetNumDigits(miFrameNumCurrent);
            const f32 lfFirstDigits   = (f32)GetNumDigits(miFrameNumFirst);
            const f32 lfLastDigits    = (f32)GetNumDigits(miFrameNumLast);
            const f32 lfStartDigits   = (f32)GetNumDigits(miFrameNumElementStart);
            const f32 lfEndDigits     = (f32)GetNumDigits(miFrameNumElementEnd);

            if (!mbCompact)
            {
                const f32 lfStart  = maMarkers[miFrameNumElement].mfTime;
                const f32 lfEnd    = (miFrameNumElement + 1 < miNumMarkers) ? maMarkers[miFrameNumElement + 1].mfTime : 1.0f;
                const f32 lfStartX = lfStart * lfScale + lfBias;
                const f32 lfEndX   = lfEnd * lfScale + lfBias;

                if (lfEnd - lfStart > (lfEndDigits + lfStartDigits) * lfDigitTime &&
                    (mfScreenLeft + lfCurrentDigits * lfDigitTime < lfStart || mfScreenLeft > lfStart + lfStartDigits * lfDigitTime) &&
                    lfStart > mfDomainLo + lfFirstDigits * lfDigitTime)
                {
                    lpRender->ScrPrintf(ICEMath::FloatToInt(ICEMath::Clamp(lfStartX, lfLeft, lfLeft + mfTimeMin) + 3.0f), liTextY, 16.0f, "%d", miFrameNumElementStart);
                }
                if (lfEnd - lfStart > (lfEndDigits + lfStartDigits) * lfDigitTime &&
                    (mfScreenLeft + lfCurrentDigits * lfDigitTime < lfEnd - lfEndDigits * lfDigitTime || mfScreenLeft > lfEnd) &&
                    lfEnd < mfDomainHi - lfLastDigits * lfDigitTime)
                {
                    lpRender->ScrPrintf(ICEMath::FloatToInt(ICEMath::Clamp(lfEndX, lfLeft, lfLeft + mfTimeMin) - lfEndDigits * 11.0f), liTextY, 16.0f, "%d", miFrameNumElementEnd);
                }
            }

            if (mfScreenLeft - mfDomainLo > lfFirstDigits * lfDigitTime || mfTrackFlagA == 0.0f)
            {
                lpRender->ScrPrintf(ICEMath::FloatToInt(lfLeft + 3.0f), liTextY, 16.0f, "%d", miFrameNumFirst);
            }
            if (mfDomainHi - mfScreenLeft > (lfLastDigits + lfCurrentDigits) * lfDigitTime || mfTrackFlagA == 0.0f)
            {
                lpRender->ScrPrintf(ICEMath::FloatToInt((lfLeft + mfTimeMin) - lfLastDigits * 11.0f), liTextY, 16.0f, "%d", miFrameNumLast);
            }
        }

        // The loop in / out markers: a cursor line at each end inside the bar, the marking box between them (up to the current time
        // while there is no out marker), and their frame numbers (ARTIST 0x825365A8..0x82536D0C).
        if (!mbCompact && IsMarkInSet())
        {
            const f32 lfMarkInDigits  = (f32)GetNumDigits(miLoopStartFrame);
            const f32 lfMarkOutDigits = (f32)GetNumDigits(miLoopEndFrame);
            const f32 lfCurrentDigits = (f32)GetNumDigits(miFrameNumCurrent);
            const f32 lfMarkInX       = mfLoopStart * lfScale + lfBias;
            const f32 lfMarkOutX      = mfLoopEnd * lfScale + lfBias;
            const f32 lfStartX        = ICEMath::Clamp(lfMarkInX, lfLeft, lfLeft + mfTimeMin);

            if (lfMarkInX == lfStartX)
            {
                lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfStartX - 1.75f;
                lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfStartX + 1.75f;
                lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - 1.75f;
                lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (mfBarY + lfHeight) + 1.75f;
                lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 4.0f;
                lpRender->RenderPoly(&lPoly, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR);
            }

            const f32 lfBoxEndX = IsMarkOutSet() ? ICEMath::Clamp(lfMarkOutX, lfLeft, lfLeft + mfTimeMin) :
                ICEMath::Clamp(mfScreenLeft * lfScale + lfBias, lfMarkInX + KF_ICE_TIMEBAR_MARK_SMALL, lfLeft + mfTimeMin);
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfStartX + 1.75f;
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfBoxEndX - 1.75f;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - 1.75f;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + lfHeight;
            lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 4.0f;
            lpRender->RenderPoly(&lPoly, &BAR_MARKING_COLOR, &BAR_MARKING_COLOR, &BAR_MARKING_COLOR, &BAR_MARKING_COLOR);

            if (IsMarkOutSet())
            {
                const f32 lfEndX = ICEMath::Clamp(lfMarkOutX, lfLeft, lfLeft + mfTimeMin);
                if (lfMarkOutX == lfEndX)
                {
                    lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfEndX - 1.75f;
                    lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfEndX + 1.75f;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - 1.75f;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (mfBarY + lfHeight) + 1.75f;
                    lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 4.0f;
                    lpRender->RenderPoly(&lPoly, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR);
                }
                if (mfLoopEnd <= mfDomainHi && mfLoopEnd - lfMarkOutDigits * lfDigitTime > mfDomainLo &&
                    mfLoopEnd - mfLoopStart > (lfMarkOutDigits + lfMarkInDigits) * lfDigitTime &&
                    (mfScreenLeft + lfCurrentDigits * lfDigitTime < mfLoopEnd - lfMarkOutDigits * lfDigitTime || mfScreenLeft > mfLoopEnd))
                {
                    lpRender->ScrPrintf(ICEMath::FloatToInt(lfEndX - lfMarkOutDigits * 11.0f), ICEMath::FloatToInt(mfBarY + 2.5f), 16.0f,
                                        &MARKING_FRAME_NUM_COLOR, "%d", miLoopEndFrame);
                }
            }

            if (mfLoopStart >= mfDomainLo && mfLoopStart + lfMarkInDigits * lfDigitTime < mfDomainHi &&
                ((IsMarkOutSet() && mfLoopEnd - mfLoopStart > (lfMarkOutDigits + lfMarkInDigits) * lfDigitTime) || !IsMarkOutSet()) &&
                (mfScreenLeft + lfCurrentDigits * lfDigitTime < mfLoopStart || mfScreenLeft > mfLoopStart + lfMarkInDigits * lfDigitTime))
            {
                lpRender->ScrPrintf(ICEMath::FloatToInt(lfStartX + 3.0f), ICEMath::FloatToInt(mfBarY + 2.5f), 16.0f,
                                    &MARKING_FRAME_NUM_COLOR, "%d", miLoopStartFrame);
            }
        }

        // The compact bar draws the take segment from the current time over the bar length (ARTIST 0x82536D10..0x82536EB4).
        if (mbCompact && mfBarLength > 0.0f)
        {
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = ICEMath::Clamp(mfScreenLeft * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin) + 1.75f;
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = ICEMath::Clamp((mfScreenLeft + mfBarLength) * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin) - 1.75f;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY + 1.75f;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + lfHeight;
            lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 4.0f;
            lpRender->RenderPoly(&lPoly, &BAR_TAKE_SEGMENT_COLOR, &BAR_TAKE_SEGMENT_COLOR, &BAR_TAKE_SEGMENT_COLOR, &BAR_TAKE_SEGMENT_COLOR);
        }

        if (mfTrackFlagA != 0.0f)
        {
            // The current time: its frame number and the cursor line, in both layouts (ARTIST 0x82536ECC..0x825370E4).
            liTextX = ICEMath::FloatToInt(ICEMath::Clamp(mfScreenLeft * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin) + 3.0f);
            liTextY = mbCompact ? ICEMath::FloatToInt(mfBarY - 1.0f) : ICEMath::FloatToInt(mfBarY + 2.5f);
            lpRender->ScrPrintf(liTextX, liTextY, 16.0f, "%d", miFrameNumCurrent);

            const f32 lfCurrentX = ICEMath::Clamp(mfScreenLeft * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin);
            lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 3.0f;
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfCurrentX - 1.75f;
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = lfCurrentX + 1.75f;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - 1.75f;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (mfBarY + lfHeight) + 1.75f;
            lpRender->RenderPoly(&lPoly, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR, &BAR_CURSOR_COLOR);

            if (!mbCompact)
            {
                if (miMarkerSelA == -1)
                {
                    // An arrow above and one below the bar.
                    lPoly.Vertices[1].X() = lfCurrentX + (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f);
                    lPoly.Vertices[0].X() = lfCurrentX - (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f);
                    lPoly.Vertices[2].X() = lPoly.Vertices[3].X() = lfCurrentX;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - KF_ICE_TIMEBAR_ARROW_HEIGHT;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY;
                    lpRender->RenderPoly(&lPoly, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR);

                    // The bar's bottom is added up twice here and below the half arrow (0x8253726C / 0x82537284, 0x82537858 / 0x82537860).
                    const f32 lfBarY = mfBarY;
                    lPoly.Vertices[0].X() = lfCurrentX - (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f);
                    lPoly.Vertices[1].X() = lfCurrentX + (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f);
                    lPoly.Vertices[2].X() = lPoly.Vertices[3].X() = lfCurrentX;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = (lfBarY + lfHeight) + KF_ICE_TIMEBAR_ARROW_HEIGHT;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + lfHeight;
                    lpRender->RenderPoly(&lPoly, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR);
                }
                else
                {
                    // A tangent of the selected key: a bar on the side it belongs to, above and below, as long as the tangent.
                    f32 lfLength = mfTangentLengthTop * 20.0f + 1.75f;
                    lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfCurrentX - ICEMath::IntToFloat(miMarkerSelB) * lfLength;
                    lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = ICEMath::IntToFloat(1 - miMarkerSelB) * lfLength + lfCurrentX;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - KF_ICE_TIMEBAR_ARROW_HEIGHT;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY - 3.0f;
                    lpRender->RenderPoly(&lPoly, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR);

                    if (mfTangentLengthBottom != -1.0f)
                    {
                        lfLength = mfTangentLengthBottom * 20.0f + 1.75f;
                    }
                    lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfCurrentX - ICEMath::IntToFloat(miMarkerSelB) * lfLength;
                    lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = ICEMath::IntToFloat(1 - miMarkerSelB) * lfLength + lfCurrentX;
                    lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = (lfHeight + mfBarY) + KF_ICE_TIMEBAR_ARROW_HEIGHT;
                    lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = (lfHeight + mfBarY) + 3.0f;
                    lpRender->RenderPoly(&lPoly, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR);
                }
            }
        }
        else if (mfSelFlagB != 0.0f && !mbCompact)
        {
            // Half an arrow above and below, on the side the edited edge belongs to (ARTIST 0x82537670..0x82537968).
            const s32 liSide     = (mbLoopActive != 0);
            lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 3.0f;
            const f32 lfCurrentX = ICEMath::Clamp(mfScreenLeft * lfScale + lfBias, lfLeft, lfLeft + mfTimeMin);
            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfCurrentX - ICEMath::IntToFloat(liSide) * (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f);
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = ICEMath::IntToFloat(1 - liSide) * (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f) + lfCurrentX;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = mfBarY - KF_ICE_TIMEBAR_ARROW_HEIGHT;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY;
            lpRender->RenderPoly(&lPoly, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR);

            lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = lfCurrentX - ICEMath::IntToFloat(liSide) * (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f);
            lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = ICEMath::IntToFloat(1 - liSide) * (KF_ICE_TIMEBAR_ARROW_WIDTH * 0.5f) + lfCurrentX;
            const f32 lfBarY = mfBarY;
            lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = (lfBarY + lfHeight) + KF_ICE_TIMEBAR_ARROW_HEIGHT;
            lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = mfBarY + lfHeight;
            lpRender->RenderPoly(&lPoly, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR, &BAR_ARROW_COLOR);
        }

        // The read-outs above the bar (ARTIST 0x8253797C..0x82537B74).
        liTextY = ICEMath::FloatToInt(mfBarY - 25.0f);
        if (!mbCompact)
        {
            if (miMarkerSelA != -1)
            {
                liTextX = ICEMath::FloatToInt(mfBarX + 200.0f);
                lpRender->ScrShadowPrintf(liTextX, (mfTangentLengthBottom != -1.0f) ? liTextY - 18 : liTextY, 16.0f,
                                          "<%.1f>", mfTangentLengthTop);
                if (mfTangentLengthBottom != -1.0f)
                {
                    lpRender->ScrShadowPrintf(liTextX, liTextY, 16.0f, "<%.1f>", mfTangentLengthBottom);
                }
            }
            if (mbShowAux)
            {
                liTextX = ICEMath::FloatToInt(mfBarX + 100.0f);
                lpRender->ScrShadowPrintf(liTextX, liTextY, 16.0f, "(x%.1f)", mfAuxValueA);
                lpRender->ScrShadowPrintf(liTextX + 90, liTextY, 16.0f, "%.1f x", mfAuxValueB);
            }
            if (mbShowTimeInfo && macTimeInfo[0] != 0)
            {
                liTextX = ICEMath::FloatToInt(mfBarX + 260.0f);
                lpRender->ScrShadowPrintf(liTextX, liTextY, 16.0f, macTimeInfo);
                lpRender->ScrShadowPrintf(liTextX + miTimeInfoTicker * 6, liTextY + 8, 16.0f, "--");
                if (++miTimeInfoTicker > 18)
                {
                    miTimeInfoTicker = 0;
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // ICEWidgetTimeBar::SetTimeInfo
    //
    // Format the caption from the time parameter and the take length: both in frames at 30 a second with a
    // 0.0005 bias, split into seconds and frames, plus the current time's remainder below one frame.
    // ------------------------------------------------------------------------
    void ICEWidgetTimeBar::SetTimeInfo(f32 lfTime, f32 lfTotal, s32 /*liFrameRate*/)
    {
        // Frames, rounded: the current time (the parameter times the length) and the whole take.
        const s32 liCurFrames = (s32)((lfTime * lfTotal) * 30.0f + 0.00050000002f);
        const s32 liTotFrames = (s32)(lfTotal * 30.0f + 0.00050000002f);

        ICEMath::StringPrintf(macTimeInfo, "%d:%2.2d.%3.3d / %d:%2.2d",
                              liCurFrames / 30, liCurFrames % 30,
                              (s32)(((lfTime * lfTotal) - (f32)liCurFrames * 0.033333335f) * 30000.0f),
                              liTotFrames / 30, liTotFrames % 30);
    }
}
