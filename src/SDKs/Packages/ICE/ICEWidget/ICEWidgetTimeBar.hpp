#ifndef SDKS_PACKAGES_ICE_ICEWIDGET_ICEWIDGETTIMEBAR_HPP
#define SDKS_PACKAGES_ICE_ICEWIDGET_ICEWIDGETTIMEBAR_HPP

#include "types.hpp"
#include "SDKs/Packages/ICE/ICEMath.hpp"
#include <cstddef>                                       // offsetof
#include "SDKs/Packages/ICE/ICEWidget/ICEWidget.hpp"     // ICE::ICEWidget base
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.hpp" // ICE::ICEWidgetIcon (the embedded play-head icon)

// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.hpp
//
// ICE::ICEWidgetTimeBar -- the dev-only ICE camera-take editor's timeline-bar
// widget. It draws the editor's horizontal "time bar": the track background, a
// row of segment/marker boxes (one per take element), the current-time play head,
// an optional selection span, loop/in-out markers, and the numeric time read-outs.
// ICEController::ConstructMenus builds it; ICEController::RenderBars draws it and
// (re)Resets it; SetTimeInfo formats the "min:sec.ms / min:sec" caption.
//
// Built like its widget siblings (ICEWidgetIcon / ICEWidgetMenu / ICEWidgetLogo)
// as a flat, NON-polymorphic struct: the empty ICEWidget base contributes no
// layout (EBO), so the first field sits at offset 0. The struct is large (the
// bodies reach past +0x2F98) and made of a leading per-element marker array, an
// embedded play-head icon, a block of time/geometry floats, and the numeric
// read-out fields.
//
// LAYOUT (offsets DERIVED from the four function bodies' field accesses; the ones
// the bodies actually touch are pinned with static_assert):
//
//   maMarkers[150]  @0x00   -- the per-take marker array: 150 elements of an
//                              80-byte stride (ICEWidgetTimeBarMarker). Construct
//                              initialises all 150 (the loop runs 15 times, each
//                              pass filling a 800-byte = 10-element group); Reset
//                              clears miNumMarkers of them; Render walks element `e`
//                              at this+e*80, reading the four embedded colour
//                              lanes (+0x00/+0x10/+0x20/+0x30), an "is-keyframe"
//                              flag (+0x40) and the element's normalised time
//                              (+0x44). 150*80 == 12000 == miNumMarkers's offset.
//   miNumMarkers    @0x2EE0 -- number of live marker elements (12000).
//   mIcon          @0x2EE4 -- the embedded play-head ICEWidgetIcon (drawn when the
//                              "compact" flag is clear); Render calls
//                              mIcon.Render(this+12004) i.e. &mIcon.
//   mbShowIcon      @0x2EF4 -- non-zero enables the embedded play-head icon draw (12020).
//   mfScreenLeft    @0x2EF8 -- screen-space left of the bar / cursor time (12024).
//   mfTrackFlagA    @0x2EFC -- a track-state flag/time (12028) gating the read-outs.
//   mbHasSelection  @0x2F00 -- selection-present flag (12032).
//   mfSelFlagB      @0x2F04 -- a second selection/loop flag-time (12036).
//   mbLoopActive    @0x2F08 -- loop-marker active flag (12040).
//   mbShowAux       @0x2F0C -- auxiliary read-out flag (12044).
//   mfAuxValueA .. mfTangentLengthBottom @0x2F10..0x2F67 -- the read-outs (see the members).
//   miMarkerSelA    @0x2F68 -- selection/edit marker index (12136; -1 == unset).
//   miMarkerSelB    @0x2F6C -- a second marker step/index (12140).
//   mfLoopStart     @0x2F70 -- loop in-marker normalised time (12144; -1 == unset).
//   mfLoopEnd       @0x2F74 -- loop out-marker normalised time (12148; -1 == unset).
//   (12152/12156 @0x2F78/0x2F7C -- two more read-out values; modelled reserved.)
//   mfBarLength     @0x2F80 -- bar width lane (12160).
//   mfTimeMin       @0x2F84 -- window time min (12164).
//   mfDomainLo      @0x2F88 -- time->screen domain low (12168).
//   mfDomainHi      @0x2F8C -- time->screen domain high (12172).
//   mfBarX          @0x2F90 -- screen X origin of the bar (12176; +35.5 in Render).
//   mfBarY          @0x2F94 -- screen Y origin / centre line (12180).
//   mbCompact       @0x2F98 -- "compact"/minimised layout flag (12184); when set
//                              the bar collapses (no icon, single-line caption).
//
// FLAG: there is no DWARF for this widget. The member names, types and offsets are derived from
//       the field accesses of ARTIST's Construct / Reset / SetTimeInfo / Render and of the
//       controller; the offsets the bodies touch are pinned below.
// ============================================================================

namespace ICE
{
    // Native marker: four colour vectors, byte keyframe flag and float time.
    // Its alignment bytes are untouched by Construct and Reset.
    struct ICEWidgetTimeBarMarker
    {
        // ARTIST Render passes +0x20 and +0x30 as colour arguments, separately
        // from its stack Poly. Four vector stores establish native alignment.
        Vector4 maColours[4];   // +0x00..+0x30
        u8 mbIsKeyframe;        // +0x40 (stb/lbz)
        f32 mfTime;             // +0x44
    };

    // Marker array capacity: 150 elements (Construct's loop runs 15 passes, each
    // filling a 800-byte == 10-element group; 150*80 == 12000).
    static const s32 KI_ICE_TIMEBAR_MARKER_GROUPS = 15;
    static const s32 KI_ICE_TIMEBAR_GROUP_MARKERS = 10;
    static const s32 KI_ICE_TIMEBAR_MAX_MARKERS   = KI_ICE_TIMEBAR_MARKER_GROUPS * KI_ICE_TIMEBAR_GROUP_MARKERS;

    struct ICEWidgetTimeBar : public ICEWidget
    {
        // ------------------------------------------------------------------
        // ARTIST82531088 receives compact in r7 after the three float args.
        void Construct(f32 lfX, f32 lfY, f32 lfStart,
                       u8 lbCompact);

        // ------------------------------------------------------------------
        // Draw the whole bar: track background, the per-marker segment boxes, the
        // play head, optional selection span + loop markers, and the numeric time
        // read-outs. `liRenderContext` is the editor-render context the static
        // draw path threads to RenderPoly/ScrPrintf. OWNED here.
        // ------------------------------------------------------------------
        void Render(ICERender* lpRender);

        // ------------------------------------------------------------------
        // Clear the bar back to its empty state: zero each live marker element,
        // reset the time window/domain to the unit defaults, clear every read-out
        // and loop/selection flag, and re-seat the embedded icon geometry. OWNED
        // here.
        // ------------------------------------------------------------------
        void Reset();

        // ARTIST expands both in ICEController::JoyHandler
        // (0x8253F0A0..0x8253F0A4, 0x8253F0D0..0x8253F10C). A mark before the first one replaces it.
        // Both loop marks back to unset, as ARTIST's JoyHandler does three times; the stores at 0x8253F170 stay ahead of the load that
        // follows the call site, which an expanded member gives. PROVISIONAL NAME: no DWARF/PS3/SDK name found.
        void ClearMarks()
        {
            mfLoopStart = -0.1f;   // 0x8200D530
            mfLoopEnd   = -0.1f;
        }
        void SetMarkIn(f32 lfParameter, s32 liFrame)
        {
            mfLoopStart = lfParameter;
            miLoopStartFrame = liFrame;
        }
        void SetMarkOut(f32 lfParameter, s32 liFrame)
        {
            if (mfLoopStart < lfParameter)
            {
                mfLoopEnd = lfParameter;
                miLoopEndFrame = liFrame;
            }
            else
            {
                mfLoopStart = lfParameter;
                miLoopStartFrame = liFrame;
            }
        }

        // The setters ICEController::RenderBars expands. Every one that writes two or more members addresses them from the bar's
        // own pointer (r26 / r22 / r30), the guard on the marker count and on the marker index is repeated per call, and each
        // colour is loaded again for its second store. PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
        void AddMarker(f32 lfTime)   // ARTIST 0x82539020, 0x8253916C, 0x8253973C, 0x82539868
        {
            if (miNumMarkers < KI_ICE_TIMEBAR_MAX_MARKERS)
            {
                maMarkers[miNumMarkers].mfTime = lfTime;
                ++miNumMarkers;
            }
        }
        void SetMarkerColour(s32 liMarker, s32 liColour, const Vector4& lrColour)   // ARTIST 0x82539310, 0x82539904, 0x8253995C
        {
            if (liMarker < KI_ICE_TIMEBAR_MAX_MARKERS)
                maMarkers[liMarker].maColours[liColour] = lrColour;
        }
        void SetMarkerKeyframe(s32 liMarker)   // ARTIST 0x82539354, 0x82539944
        {
            if (liMarker < KI_ICE_TIMEBAR_MAX_MARKERS)
                maMarkers[liMarker].mbIsKeyframe = 1;
        }
        void SetDomain(f32 lfLo, f32 lfHi)   // ARTIST 0x82539654, 0x825397CC
        {
            mfDomainLo = lfLo;
            mfDomainHi = lfHi;
        }
        void SetFrameNums(s32 liElement, s32 liStart, s32 liEnd, s32 liFirst, s32 liLast, s32 liCurrent)   // ARTIST 0x8253965C, 0x82539B4C
        {
            miFrameNumFirst        = liFirst;
            miFrameNumLast         = liLast;
            miFrameNumElementStart = liStart;
            miFrameNumElementEnd   = liEnd;
            miFrameNumCurrent      = liCurrent;
            miFrameNumElement      = liElement;
        }
        void ShowFrameNums()   // ARTIST 0x82539C38, 0x82539C54, 0x82539EA0
        {
            mbShowFrameNum = 1;
            mbReserved2F44 = 1;
        }
        void SetLoopActive(f32 lfFlag, s32 liActive)   // ARTIST 0x82539D94
        {
            mfSelFlagB   = lfFlag;
            mbLoopActive = liActive;
        }
        void SetTangentLengths(s32 liMarker, s32 liEnd, f32 lfBottom, f32 lfTop)   // ARTIST 0x82539D54, 0x82539D7C
        {
            miMarkerSelA          = liMarker;
            miMarkerSelB          = liEnd;
            mfTangentLengthTop    = lfTop;
            mfTangentLengthBottom = lfBottom;
        }

        // ------------------------------------------------------------------
        // Format the "min:sec.ms / min:sec" caption from a (time, totalTime) pair
        // into the read-out text buffer. `lfTime` is the current time and
        // `lfTotal` the take length (both in seconds); the ICE frame rate (30) maps
        // them to frames/ms. ARTIST's two calls pass 30 as a third argument (0x825396D0, 0x82539BC4), which
        // the body leaves alone. OWNED here.
        // ------------------------------------------------------------------
        void SetTimeInfo(f32 lfTime, f32 lfTotal, s32 liFrameRate);

        // ------------------------------------------------------------------
        // The number of decimal digits of `liNumber` (1 for zero); PS3 symbol table: ICEWidgetTimeBar::GetNumDigits(int).
        // ARTIST expands it at every frame number Render places (0x82536260..0x82536380, 0x825365E4..0x82536684).
        // ------------------------------------------------------------------
        s32 GetNumDigits(s32 liNumber);

        // The loop in / out marker is set. ARTIST builds the comparison into a byte and tests that (li 1 ; bge ; li 0 ; clrlwi ;
        // cmplwi, 0x825365C4..0x825365E0 and five more), the shape of an expanded bool member.
        // PROVISIONAL NAMES: no DWARF/PS3/SDK name found; ARTIST 0x825365C4, 0x82536828.
        bool IsMarkInSet() const  { return mfLoopStart >= 0.0f; }
        bool IsMarkOutSet() const { return mfLoopEnd >= 0.0f; }

        // --- layout (offsets the bodies touch are pinned below) -----------
        ICEWidgetTimeBarMarker  maMarkers[KI_ICE_TIMEBAR_MAX_MARKERS];    // +0x0000  per-take marker array (80B stride)
        s32                     miNumMarkers;                             // +0x2EE0  live marker count (12000)
        ICEWidgetIcon           mIcon;                                   // +0x2EE4  embedded play-head icon (12004)
        u8                      mbShowIcon;                               // +0x2EF4  enable the play-head icon (12020)
        f32                     mfScreenLeft;                             // +0x2EF8  bar screen left / cursor time (12024)
        f32                     mfTrackFlagA;                             // +0x2EFC  read-out gate flag/time (12028)
        u8                      mbHasSelection;                           // +0x2F00  selection-present flag (12032)
        f32                     mfSelFlagB;                               // +0x2F04  second selection/loop flag (12036)
        s32                     mbLoopActive;                             // +0x2F08  loop-marker active flag (12040)
        u8                      mbShowAux;                                // +0x2F0C  auxiliary read-out flag (12044)
        f32                     mfAuxValueA;                              // +0x2F10  "(x%.1f)" read-out (ARTIST 0x82537A6C)
        f32                     mfAuxValueB;                              // +0x2F14  "%.1f x" read-out (ARTIST 0x82537AA8)
        u8                      mbReserved2F18;                           // +0x2F18  cleared by Reset (0x8252D458)
        f32                     mfReserved2F1C;                           // +0x2F1C  cleared by Reset (0x8252D47C)
        u8                      mbShowTimeInfo;                           // +0x2F20  enable the time caption (ARTIST 0x82537AD4)
        char                    macTimeInfo[31];                          // +0x2F21  the caption SetTimeInfo formats
        s32                     miTimeInfoTicker;                         // +0x2F40  the "--" ticker under the caption, 0..18
        u8                      mbReserved2F44;                           // +0x2F44  cleared by Reset (0x8252D484)
        u8                      mbShowFrameNum;                           // +0x2F45  enable the frame numbers (ARTIST 0x82536200)
        s32                     miFrameNumElement;                        // +0x2F48  the element whose start / end frames are shown
        s32                     miFrameNumElementStart;                   // +0x2F4C
        s32                     miFrameNumElementEnd;                     // +0x2F50
        s32                     miFrameNumFirst;                          // +0x2F54  at the bar's left end
        s32                     miFrameNumLast;                           // +0x2F58  at the bar's right end
        s32                     miFrameNumCurrent;                        // +0x2F5C  at the current time
        f32                     mfTangentLengthTop;                       // +0x2F60  the tangent mark above the bar
        f32                     mfTangentLengthBottom;                    // +0x2F64  the tangent mark below the bar (-1 == same as top)
        s32                     miMarkerSelA;                             // +0x2F68  selection/edit marker index (12136; -1 == unset)
        s32                     miMarkerSelB;                             // +0x2F6C  second marker step/index (12140)
        f32                     mfLoopStart;                              // +0x2F70  loop in-marker time (12144; -1 == unset)
        f32                     mfLoopEnd;                                // +0x2F74  loop out-marker time (12148; -1 == unset)
        s32                     miLoopStartFrame;                         // +0x2F78  integer frame index (JoyHandler stw / Render lwz)
        s32                     miLoopEndFrame;                           // +0x2F7C  integer frame index
        f32                     mfBarLength;                              // +0x2F80  bar length lane (12160)
        f32                     mfTimeMin;                                // +0x2F84  window time min (12164)
        f32                     mfDomainLo;                               // +0x2F88  time->screen domain low (12168)
        f32                     mfDomainHi;                               // +0x2F8C  time->screen domain high (12172)
        f32                     mfBarX;                                   // +0x2F90  screen X origin (12176)
        f32                     mfBarY;                                   // +0x2F94  screen Y origin / centre line (12180)
        u8                      mbCompact;                                // +0x2F98  compact/minimised layout flag (12184)
    };

    // Pin the offsets the four bodies read/write. The base is empty (EBO), so the
    // leading reserved bytes start at offset 0. sizeof is NOT asserted -- only the
    // fields below are proven; trailing/interleaved members are reserved bytes.
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, maMarkers)     == 0x0000), "ICEWidgetTimeBar::maMarkers offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miNumMarkers)  == 0x2EE0), "ICEWidgetTimeBar::miNumMarkers offset (12000)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mIcon)        == 0x2EE4), "ICEWidgetTimeBar::mIcon offset (12004)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mbShowIcon)    == 0x2EF4), "ICEWidgetTimeBar::mbShowIcon offset (12020)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfScreenLeft)  == 0x2EF8), "ICEWidgetTimeBar::mfScreenLeft offset (12024)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfTrackFlagA)  == 0x2EFC), "ICEWidgetTimeBar::mfTrackFlagA offset (12028)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mbHasSelection)== 0x2F00), "ICEWidgetTimeBar::mbHasSelection offset (12032)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfSelFlagB)    == 0x2F04), "ICEWidgetTimeBar::mfSelFlagB offset (12036)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mbLoopActive)  == 0x2F08), "ICEWidgetTimeBar::mbLoopActive offset (12040)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mbShowAux)     == 0x2F0C), "ICEWidgetTimeBar::mbShowAux offset (12044)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, macTimeInfo)   == 0x2F21), "ICEWidgetTimeBar::macTimeInfo offset (12065)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miTimeInfoTicker) == 0x2F40), "ICEWidgetTimeBar::miTimeInfoTicker offset (12096)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mbShowFrameNum) == 0x2F45), "ICEWidgetTimeBar::mbShowFrameNum offset (12101)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miFrameNumElement) == 0x2F48), "ICEWidgetTimeBar::miFrameNumElement offset (12104)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miMarkerSelA)  == 0x2F68), "ICEWidgetTimeBar::miMarkerSelA offset (12136)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miMarkerSelB)  == 0x2F6C), "ICEWidgetTimeBar::miMarkerSelB offset (12140)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfLoopStart)   == 0x2F70), "ICEWidgetTimeBar::mfLoopStart offset (12144)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfLoopEnd)     == 0x2F74), "ICEWidgetTimeBar::mfLoopEnd offset (12148)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfBarLength)   == 0x2F80), "ICEWidgetTimeBar::mfBarLength offset (12160)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfTimeMin)     == 0x2F84), "ICEWidgetTimeBar::mfTimeMin offset (12164)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfDomainLo)    == 0x2F88), "ICEWidgetTimeBar::mfDomainLo offset (12168)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfDomainHi)    == 0x2F8C), "ICEWidgetTimeBar::mfDomainHi offset (12172)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfBarX)        == 0x2F90), "ICEWidgetTimeBar::mfBarX offset (12176)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mfBarY)        == 0x2F94), "ICEWidgetTimeBar::mfBarY offset (12180)");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, mbCompact)     == 0x2F98), "ICEWidgetTimeBar::mbCompact offset (12184)");

    // The marker element is 80 bytes (the +80 stride the bodies walk); the two fields
    // the bodies read by offset are pinned.
    CGS_STATIC_ASSERT((__alignof(ICEWidgetTimeBarMarker) == 16), "ICEWidgetTimeBarMarker native vector alignment");
    CGS_STATIC_ASSERT((sizeof(ICEWidgetTimeBar) == 0x2FA0), "ICEWidgetTimeBar native extent");
    CGS_STATIC_ASSERT((sizeof(((ICEWidgetTimeBarMarker*)0)->mbIsKeyframe) == 1), "timebar marker flag is a byte");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miLoopStartFrame) == 0x2F78), "timebar start frame offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBar, miLoopEndFrame) == 0x2F7C), "timebar end frame offset");
    CGS_STATIC_ASSERT((sizeof(ICEWidgetTimeBarMarker) == 80), "ICEWidgetTimeBarMarker stride must be 80");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBarMarker, mbIsKeyframe) == 0x40), "ICEWidgetTimeBarMarker::mbIsKeyframe offset");
    CGS_STATIC_ASSERT((offsetof(ICEWidgetTimeBarMarker, mfTime)       == 0x44), "ICEWidgetTimeBarMarker::mfTime offset");
}

#endif // SDKS_PACKAGES_ICE_ICEWIDGET_ICEWIDGETTIMEBAR_HPP
