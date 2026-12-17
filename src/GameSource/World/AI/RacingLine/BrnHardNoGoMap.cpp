#define CGS_ARTIST_BRNHARDNOGOMAP_H_FILE "..\\..\\..\\GameSource\\World/AI/RacingLine/BrnHardNoGoMap.h"
#define CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/RacingLine/BrnHardNoGoMap.cpp"
#define CGS_ARTIST_FILE_AISECTIONSDATA_H "..\\..\\..\\SharedClasses\\AI/AISectionsData.h"
#include <xtl.h>
// BrnAI::HardNoGoMap -- the whole class, reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The map is a 32 x 8 bit grid laid over one AI section as a bilinear patch between the
// section's entry portal edge ("previous" left/right) and its exit portal edge ("current"
// left/right); see the header banner for the packing and the pinned offsets.
//
// EXPORTED BODIES RECONSTRUCTED HERE
//   0x82777840 SetCorners            0x82782F80 MakeMap            0x82782E08 SpreadHNGAlongTrack
//   0x82777958 SpreadHNGIntoPreviousSection    0x82777E58 SectionLength
//   0x82783AA8 FindMaximalEdges      0x82783C28 GetEstimatedRoadWidth
//   0x82777D60 DistanceToHardNoGoEdge          0x82768858 MapSquareOccupied(s32,s32)
//   0x82783088 GetSquareTopLeft      0x82783228 GetSquareTopRight  0x827833D0 GetSquareCentre
//   0x82782BC0 WriteIntoMap          0x82777BA0 GetHNGInterpXY     0x827687D0 ConvertInterpToIndex
//   0x82764898 MapSquareOccupiedFast 0x82764A80 SetMapSquare(s32,s32)
// RECOVERED FROM AN INLINED BLOCK (no export of their own)
//   Prepare / ClearMap  -- RacingLineGenerator::SetUpHardNoGoMap @0x82780574..0x8278062C
//   IsReady             -- inlined at RacingLineGenerator::SpreadHNGBackOneStep @0x8278F79C
//                          (`lbz 0x98(sectionData)` == map+0x48); bodied in the header.
//   the Get/Set trivial accessors -- bodied in the header.
//
// DEBUG RENDER
//   Render and RenderHNGSquare (the latter has no export of its own; its body was read out of
//   the image). Render's only caller is RacingLineGenerator::RenderHardNoGoMap.
//
//
// THE PSEUDOCODE LIES IN THREE PLACES (all resolved against the asm):
//   * 0x82768858 is MapSquareOccupied(int32_t, int32_t), NOT the (f32, f32) overload: its two
//     arguments arrive in r4/r5 and are compared with `cmplwi`, not in f1/f2.
//   * ConvertInterpToIndex / GetSquareTop* / SectionLength take their float arguments in
//     f1(/f2) while the following integer/pointer arguments still start at r6 -- the PPC
//     float-arg GPR skip. Hex-Rays renders that as a long tail of phantom int parameters.
//   * every `vmaddfp vD, vA, vB, vC` is vD = vA*vC + vB (encoding order A, B, C), which is
//     what turns the lerps below into (b - a) * t + a rather than the pseudocode's shape.

#include "GameSource/World/AI/RacingLine/BrnHardNoGoMap.h"

#include "SharedClasses/AI/AISectionsResourceType.h"   // BrnAI::AISection (mpaNoGoLines, muNumNoGoLines)
#include "GameSource/World/AI/BrnAIBoundaryLine.h"     // BrnAI::BoundaryLine (16-byte packed 2D segment)
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed index asserts (MapSquareOccupiedFast, SetMapSquare)
#include "rw/math/vpu/vector2_operation.h"             // rw::math::vpu::Magnitude (2-lane)
#include "rw/math/vpu/vector3_operation.h"             // rw::math::vpu::Magnitude / operator- (Render)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"   // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"         // CgsDev::DebugRender

#include <cmath>                                       // fabsf

namespace BrnAI
{
namespace
{
    namespace vpu = rw::math::vpu;

    // ---- rodata constants, read out of the image (VA -> value -> how) -------------------
    // flt_82013FA8 = 32.0f        == (f32)KI_HNG_MAP_WIDTH        ConvertInterpToIndex/WriteIntoMap
    // flt_820C41E0 =  8.0f        == (f32)KI_HNG_MAP_HEIGHT       ditto
    // flt_820323F4 = 31.0f        == KI_HNG_MAP_WIDTH  - 1        WriteIntoMap high clamp
    // flt_820054D0 =  7.0f        == KI_HNG_MAP_HEIGHT - 1        ditto
    // flt_820C665C = 0.03125f     == 1 / KI_HNG_MAP_WIDTH         square width / ring distance
    // flt_82004010 = 0.125f       == 1 / KI_HNG_MAP_HEIGHT        square height
    // flt_82013AB4 = 0.14285715f  == 1 / (KI_HNG_MAP_HEIGHT - 1)  spread row step
    // flt_820C6658 = 0.032258064f == 1 / (KI_HNG_MAP_WIDTH  - 1)  spread column step
    // flt_820C4168 = 0.5f   flt_82001C98 = 1.0f   flt_82001CC0 = 0.0f
    // flt_820C3B70 = 1.1920929e-07f == FLT_EPSILON (GetHNGInterpXY degenerate-section guard)
    const f32 KF_HNG_SQUARE_WIDTH  = 0.03125f;      // flt_820C665C
    const f32 KF_HNG_SQUARE_HEIGHT = 0.125f;        // flt_82004010
    const f32 KF_HNG_ROW_STEP      = 0.14285715f;   // flt_82013AB4
    const f32 KF_HNG_COLUMN_STEP   = 0.032258064f;  // flt_820C6658
    const f32 KF_EPSILON           = 1.1920929e-07f;// flt_820C3B70

    // Render's two range gates (rodata 60.0f and 30.0f): nothing is drawn for a section whose
    // centre square is further than the first from the viewer, nor a square run whose top-left
    // corner is further than the second.
    const f32 KF_HNG_RENDER_SECTION_RANGE = 60.0f;
    const f32 KF_HNG_RENDER_SQUARE_RANGE  = 30.0f;

    // Render's colours (0xAARRGGBB): each square run is black with its start row * 15 in blue;
    // the square under the viewer is green.
    // KRGBA_HNG_SQUARE_BASE retired (no DWARF name): its 0 use(s) spell rw::RGBA(0, 0, 0, 255), the immediate the u32 constant gave
    const s32          KI_HNG_ROW_BLUE_STEP   = 15;
    // KRGBA_HNG_VIEWER_SQUARE retired (no DWARF name): its 1 use(s) spell rw::RGBA(0, 255, 0, 255), the immediate the u32 constant gave

    // RenderHNGSquare's edge colours: the section's right edge blue, its left edge green.
    // KRGBA_HNG_RIGHT_EDGE retired (no DWARF name): its 1 use(s) spell rw::RGBA(255, 0, 0, 255), the immediate the u32 constant gave
    // KRGBA_HNG_LEFT_EDGE retired (no DWARF name): its 1 use(s) spell rw::RGBA(0, 255, 0, 255), the immediate the u32 constant gave

    // GetHNGInterpXY's binary search: `li r11, 5` @0x82777BAC, seeded at t = 0.5 with a
    // 0.25 step (vcfsx v13, 1, 1 == 0.5; v12 = 0.5 * 0.5) that halves every pass.
    const s32 KI_HNG_INTERP_ITERATIONS = 5;

    // ClearMap's fill word: `lis r10, -0x8000 ; ori r10, r10, 1` @0x82780608/0x82780610 --
    // the two outermost columns of every row start occupied (the road's own edges).
    const MapData KI_HNG_MAP_OUTER_COLUMNS = static_cast<MapData>(0x80000001u);

    // The X360 forms every 2D length in this TU as the SDK pair `Magnitude(lA - lB)` over the
    // x/y lanes only -- vmulfp128 (square) / vspltw 1 / vspltw 0 / vaddfp (x^2 + y^2), then
    // vrsqrtefp + two Newton-Raphson steps * the dot, with a vcmpeqfp-vs-zero vsel guard that
    // falls out of sqrt(0) == 0. The vendor Vector2 header carries Magnitude but no
    // operator-, so the subtraction is spelled here rather than growing a shared vendor
    // header another lane may also be growing this wave.
    inline f32 Distance2D(Vector2 lA, Vector2 lB)
    {
        const XMVECTOR delta = __vsubfp(__lvx(&lA, 0), __lvx(&lB, 0));
        const XMVECTOR squared = __vmulfp(delta, delta);
        const XMVECTOR sum = __vaddfp(__vspltw(squared, 0), __vspltw(squared, 1));
        const XMVECTOR zero = XMVectorZero();
        const XMVECTOR one = XMVectorReplicate(1.0f);
        const XMVECTOR half = XMVectorReplicate(0.5f);
        XMVECTOR estimate = __vrsqrtefp(sum);
        for (s32 i = 0; i < 2; ++i)
        {
            const XMVECTOR squaredEstimate = __vmulfp(estimate, estimate);
            const XMVECTOR scaledEstimate = __vmulfp(estimate, half);
            const XMVECTOR residual = __vnmsubfp(sum, squaredEstimate, one);
            estimate = __vmaddfp(scaledEstimate, residual, estimate);
        }
        return __vsel(__vmulfp(sum, estimate), zero, __vcmpeqfp(sum, zero)).x;
    }

    inline f32 Divide2D(f32 numerator, f32 denominator)
    {
        const XMVECTOR value = XMVectorReplicate(denominator);
        const XMVECTOR one = XMVectorReplicate(1.0f);
        XMVECTOR estimate = __vrefp(value);
        for (s32 i = 0; i < 2; ++i)
            estimate = __vmaddfp(estimate, __vnmsubfp(estimate, value, one), estimate);
        return __vmulfp(XMVectorReplicate(numerator), estimate).x;
    }

}

// ================================================================================================
// Section lifecycle
// ================================================================================================

// No export of its own -- inlined by RacingLineGenerator::SetUpHardNoGoMap:
//   0x82780574  stw  r31, 0x40(r28)   -> miSectionIndex = liSectionIndex
//   0x82780578  stb  r11(0), 0x48(r28)-> mbReady = false
// (r28 == sectionData + 0x50 == the embedded HardNoGoMap.)
void HardNoGoMap::Prepare(s32 liSectionIndex)
{
    miSectionIndex = liSectionIndex;
    mbReady        = false;
}

// @0x82777840
// Four vrlimi128 pairs pack the corners two-per-Vector4 (mask 8 = lane x, 4 = lane y,
// 2 = lane z with a 2-word rotate, 1 = lane w with a 2-word rotate), then the average
// portal width is accumulated into mfAverageWidth with three separate stfs to 0x44 --
// i.e. the source assigns, adds and halves in three statements.
void HardNoGoMap::SetCorners(Vector2 lCurrentLeft, Vector2 lCurrentRight,
                             Vector2 lPreviousLeft, Vector2 lPreviousRight)
{
    mCurrentAndPreviousLeft.mV = __vrlimi(mCurrentAndPreviousLeft.mV, lCurrentLeft.mV, 8, 0);
    mCurrentAndPreviousLeft.mV = __vrlimi(mCurrentAndPreviousLeft.mV, lCurrentLeft.mV, 4, 0);
    mCurrentAndPreviousLeft.mV = __vrlimi(mCurrentAndPreviousLeft.mV, lPreviousLeft.mV, 2, 2);
    mCurrentAndPreviousLeft.mV = __vrlimi(mCurrentAndPreviousLeft.mV, lPreviousLeft.mV, 1, 2);
    mCurrentAndPreviousRight.mV = __vrlimi(mCurrentAndPreviousRight.mV, lCurrentRight.mV, 8, 0);
    mCurrentAndPreviousRight.mV = __vrlimi(mCurrentAndPreviousRight.mV, lCurrentRight.mV, 4, 0);
    mCurrentAndPreviousRight.mV = __vrlimi(mCurrentAndPreviousRight.mV, lPreviousRight.mV, 2, 2);
    mCurrentAndPreviousRight.mV = __vrlimi(mCurrentAndPreviousRight.mV, lPreviousRight.mV, 1, 2);

    mfAverageWidth  = Distance2D(lCurrentLeft, lCurrentRight);    // stfs 0x44 @0x827778F0
    mfAverageWidth += Distance2D(lPreviousLeft, lPreviousRight);  // stfs 0x44 @0x82777940
    mfAverageWidth *= 0.5f;                                       // stfs 0x44 @0x82777950 (flt_820C4168)
}

// @0x82782F80
// Rasterise the section's no-go lines [liStart, liEnd) into the grid, one WriteIntoMap per
// line. liEnd is clamped to the section's line count (`cmpw r27, r23 ; blt ; mr r27, r23`);
// the return value is that clamp -- true means the caller has now placed the WHOLE section.
// The per-iteration bounds assert is the inlined AISection::GetHNGLine guard, which the
// retail build still emits here (FireAssert with the literal expression string, no stream).
bool HardNoGoMap::MakeMap(const AISection* lpSection, s32 liStart, s32 liEnd)
{
    const s32 liNumNoGoLines = lpSection->muNumNoGoLines;   // lhz 0x12(section)

    if (liEnd >= liNumNoGoLines)
    {
        liEnd = liNumNoGoLines;
    }

    for (s32 liLine = liStart; liLine < liEnd; ++liLine)
    {
        // clrlwi r30, r31, 16 -- the index is narrowed to the u16 GetHNGLine takes.
        const u16 luHNGLineIndex = static_cast<u16>(liLine);

        CGS_ASSERT_AT(luHNGLineIndex < lpSection->muNumNoGoLines,
                   "luHNGLineIndex < muNumNoGoLines", CGS_ARTIST_FILE_AISECTIONSDATA_H, 894);

        const BoundaryLine& lrLine = lpSection->mpaNoGoLines[luHNGLineIndex];

        // The whole 16-byte line is loaded once (lvx128) and re-lane-selected into the two
        // Vector2 arguments, whose z/w lanes are explicitly zeroed (the two `std r29, 0(rN)`).
        Vector2 lStartPos;
        lrLine.GetVert(0, lStartPos);
        Vector2 lEndPos;
        lrLine.GetVert(1, lEndPos);

        WriteIntoMap(lStartPos, lEndPos);
    }

    return liEnd == liNumNoGoLines;   // subf/cntlzw/extrwi of (liNumNoGoLines - liEnd)
}

// No export of its own -- inlined by RacingLineGenerator::SetUpHardNoGoMap
// @0x82780608..0x8278062C: `li 0x80000001` stored over 8 consecutive words from map+0x20
// (mtctr 8 loop), then `li r11, 1 ; stb r11, 0x48` marking the map ready.
void HardNoGoMap::ClearMap()
{
    for (s32 liHeight = 0; liHeight < KI_HNG_MAP_HEIGHT; ++liHeight)
    {
        mHNGMap[liHeight] = KI_HNG_MAP_OUTER_COLUMNS;
    }

    mbReady = true;
}

// ================================================================================================
// Spreading
// ================================================================================================

// @0x82782E08
// Flood the spread budget down the grid. Each row is walked left to right; an occupied square
// re-seeds its column's budget to lfSpreadDistance, a free column with budget left is marked
// occupied and pays the row's step out of its budget. A column that runs out inherits from a
// neighbour that still has some, so the no-go region widens as it travels back along the track.
//
// The per-column step grows linearly across the row from the left edge's row height to the
// right edge's: SectionLength(0) / 7 at column 0, SectionLength(1) / 7 at column 31.
void HardNoGoMap::SpreadHNGAlongTrack(f32* lpafStretchDistance, f32 lfSpreadDistance)
{
    // mtctr 32 ; stw 0 -- the caller's RacingLine::maStretchDistanceForHNG[32] is reset.
    for (s32 liColumn = 0; liColumn < KI_HNG_MAP_WIDTH; ++liColumn)
    {
        lpafStretchDistance[liColumn] = 0.0f;
    }

    const f32 lfLeftRowStep  = SectionLength(0.0f) * KF_HNG_ROW_STEP;   // bl SectionLength, f1 = 0.0
    const f32 lfRightRowStep = SectionLength(1.0f) * KF_HNG_ROW_STEP;   // bl SectionLength, f1 = 1.0
    const f32 lfRowStepDelta = (lfRightRowStep - lfLeftRowStep) * KF_HNG_COLUMN_STEP;

    for (s32 liHeight = KI_HNG_MAP_HEIGHT - 1; liHeight >= 0; --liHeight)
    {
        f32 lfRowStep = lfLeftRowStep;   // fmr f30, f28 at the top of every row

        for (s32 liWidth = 0; liWidth < KI_HNG_MAP_WIDTH; ++liWidth)
        {
            if (MapSquareOccupiedFast(liWidth, liHeight))
            {
                lpafStretchDistance[liWidth] = lfSpreadDistance;
            }
            else if (lpafStretchDistance[liWidth] > 0.0f)
            {
                SetMapSquare(liWidth, liHeight);

                lpafStretchDistance[liWidth] -= lfRowStep;

                // NaN polarity (FX-AINAN2): `fcmpu budget, 0.0 ; bgt -> next column` @0x82782EE8/
                // 0x82782EEC -- a NaN budget falls into the neighbour fill; `<= 0` skipped it.
                if (!(lpafStretchDistance[liWidth] > 0.0f))
                {
                    // Exhausted: inherit whichever neighbouring column still has budget.
                    if (liWidth == 0)
                    {
                        if (lpafStretchDistance[1] > 0.0f)
                        {
                            lpafStretchDistance[0] = lpafStretchDistance[1];
                        }
                    }
                    else if (liWidth == KI_HNG_MAP_WIDTH - 1)
                    {
                        if (lpafStretchDistance[KI_HNG_MAP_WIDTH - 2] > 0.0f)
                        {
                            lpafStretchDistance[KI_HNG_MAP_WIDTH - 1] =
                                lpafStretchDistance[KI_HNG_MAP_WIDTH - 2];
                        }
                    }
                    else
                    {
                        const f32 lfBelow = lpafStretchDistance[liWidth - 1];
                        const f32 lfAbove = lpafStretchDistance[liWidth + 1];

                        if (lfBelow > 0.0f && lfAbove > 0.0f)
                        {
                            lpafStretchDistance[liWidth] =
                                (lfBelow >= lfAbove) ? lfAbove : lfBelow;
                        }
                    }
                }
            }

            lfRowStep += lfRowStepDelta;
        }
    }
}

// @0x82777958
// The mirror of SpreadHNGAlongTrack for the section BEHIND the one the spread started in: the
// budget array arrives already populated, an occupied square KILLS that column's budget (the
// no-go region it would have spread into is already solid), and -- unlike SpreadHNGAlongTrack
// -- a column with no budget left does not advance the row step at all (the `fadds f30, f30,
// f29` at 0x82777B74 sits inside the `> 0.0f` arm, not after it).
//
// The two row steps are computed OPEN-CODED here (0x8277798C..0x82777A8C), not through a call
// to SectionLength -- there is no `bl` and no ready-assert in this body, so the source did the
// two magnitudes directly rather than calling SectionLength(0) / SectionLength(1).
void HardNoGoMap::SpreadHNGIntoPreviousSection(f32* lpafStretchDistance)
{
    const f32 lfLeftRowStep  = Distance2D(GetCurrentLeft(),  GetPreviousLeft())  * KF_HNG_ROW_STEP;
    const f32 lfRightRowStep = Distance2D(GetCurrentRight(), GetPreviousRight()) * KF_HNG_ROW_STEP;
    const f32 lfRowStepDelta = (lfRightRowStep - lfLeftRowStep) * KF_HNG_COLUMN_STEP;

    for (s32 liHeight = KI_HNG_MAP_HEIGHT - 1; liHeight >= 0; --liHeight)
    {
        f32 lfRowStep = lfLeftRowStep;

        for (s32 liWidth = 0; liWidth < KI_HNG_MAP_WIDTH; ++liWidth)
        {
            // NaN polarity (FX-AINAN2): `fcmpu budget, 0.0 ; ble` @0x82777AC0/0x82777AC4 is taken on
            // an unordered compare -- a NaN budget skips the column as an exhausted one does.
            if (!(lpafStretchDistance[liWidth] > 0.0f))
            {
                continue;   // ble -> the loop increment, skipping the step advance
            }

            if (MapSquareOccupiedFast(liWidth, liHeight))
            {
                lpafStretchDistance[liWidth] = 0.0f;
            }
            else
            {
                SetMapSquare(liWidth, liHeight);

                lpafStretchDistance[liWidth] -= lfRowStep;

                // NaN polarity (FX-AINAN2): `bgt -> next column` @0x82777B08/0x82777B0C -- a NaN
                // budget falls into the neighbour fill; `<= 0` skipped it.
                if (!(lpafStretchDistance[liWidth] > 0.0f))
                {
                    if (liWidth == 0)
                    {
                        if (lpafStretchDistance[1] > 0.0f)
                        {
                            lpafStretchDistance[0] = lpafStretchDistance[1];
                        }
                    }
                    else if (liWidth == KI_HNG_MAP_WIDTH - 1)
                    {
                        if (lpafStretchDistance[KI_HNG_MAP_WIDTH - 2] > 0.0f)
                        {
                            lpafStretchDistance[KI_HNG_MAP_WIDTH - 1] =
                                lpafStretchDistance[KI_HNG_MAP_WIDTH - 2];
                        }
                    }
                    else
                    {
                        const f32 lfBelow = lpafStretchDistance[liWidth - 1];
                        const f32 lfAbove = lpafStretchDistance[liWidth + 1];

                        if (lfBelow > 0.0f && lfAbove > 0.0f)
                        {
                            lpafStretchDistance[liWidth] =
                                (lfBelow >= lfAbove) ? lfAbove : lfBelow;
                        }
                    }
                }
            }

            lfRowStep += lfRowStepDelta;
        }
    }
}

// ================================================================================================
// Queries
// ================================================================================================

// @0x82777E58
// Distance travelled through the section along the line at lfInterp across it: the left edge's
// length at interp 0, the right edge's at interp 1, lerped. The X360 spells the lerp
// `vmaddfp v0, (right - left), left, interp` == (right - left) * interp + left.
f32 HardNoGoMap::SectionLength(f32 lfInterp)
{
    CGS_ASSERT_AT(mbReady, "Section cannot give length\n", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 1493);   // BrnHardNoGoMap.cpp:1493

    const f32 lfLeftLength  = Distance2D(GetCurrentLeft(),  GetPreviousLeft());
    const f32 lfRightLength = Distance2D(GetCurrentRight(), GetPreviousRight());

    return (lfRightLength - lfLeftLength) * lfInterp + lfLeftLength;
}

// @0x82783AA8
// Walk the row at lfHeightInterp in from both ends and report the boundary of the free span:
// scanning UP from column 0 the first free square's TOP-RIGHT corner is the lRightEdge, and
// scanning DOWN from column 31 the first free square's TOP-LEFT corner is the lLeftEdge (so
// column 0 is the world-right side of the road). When a side finds no free square at all it
// falls back to the extreme column, which is what keeps the pair usable on a fully-occupied row.
//
// MapSquareOccupied (not ...Fast) is deliberate: it reports OUT OF RANGE as occupied, so the
// two scans terminate on their own bounds.
//
// The two Vector2 outs take lane 0 and lane 2 of the returned Vector3 (`vrlimi128 v13, v0, 8, 0`
// then `vrlimi128 v13, v0, 4, 1`) -- i.e. world (x, z), because the map plane IS world (x, z).
// Lanes z/w of each out are left untouched, exactly as the asm leaves them.
void HardNoGoMap::FindMaximalEdges(Vector2& lLeftEdge, Vector2& lRightEdge, f32 lfHeightInterp)
{
    s32 liWidthIndex  = 0;
    s32 liHeightIndex = 0;
    ConvertInterpToIndex(0.0f, lfHeightInterp, liWidthIndex, liHeightIndex);

    bool lbFoundRight = false;
    for (s32 liWidth = 0; liWidth < KI_HNG_MAP_WIDTH; ++liWidth)
    {
        if (MapSquareOccupied(liWidth, liHeightIndex))
        {
            continue;
        }

        const Vector3 lTopRight =
            GetSquareTopRight(static_cast<u32>(liWidth), static_cast<u32>(liHeightIndex), 0.0f);
        lRightEdge.mV = __vrlimi(lRightEdge.mV, lTopRight.mV, 8, 0);
        lRightEdge.mV = __vrlimi(lRightEdge.mV, lTopRight.mV, 4, 1);
        lbFoundRight = true;
        break;
    }

    if (!lbFoundRight)
    {
        const Vector3 lTopRight = GetSquareTopRight(0u, static_cast<u32>(liHeightIndex), 0.0f);
        lRightEdge.mV = __vrlimi(lRightEdge.mV, lTopRight.mV, 8, 0);
        lRightEdge.mV = __vrlimi(lRightEdge.mV, lTopRight.mV, 4, 1);
    }

    bool lbFoundLeft = false;
    for (s32 liWidth = KI_HNG_MAP_WIDTH - 1; liWidth >= 0; --liWidth)
    {
        if (MapSquareOccupied(liWidth, liHeightIndex))
        {
            continue;
        }

        const Vector3 lTopLeft =
            GetSquareTopLeft(static_cast<u32>(liWidth), static_cast<u32>(liHeightIndex), 0.0f);
        lLeftEdge.mV = __vrlimi(lLeftEdge.mV, lTopLeft.mV, 8, 0);
        lLeftEdge.mV = __vrlimi(lLeftEdge.mV, lTopLeft.mV, 4, 1);
        lbFoundLeft = true;
        break;
    }

    if (!lbFoundLeft)
    {
        const Vector3 lTopLeft = GetSquareTopLeft(static_cast<u32>(KI_HNG_MAP_WIDTH - 1),
                                                  static_cast<u32>(liHeightIndex), 0.0f);
        lLeftEdge.mV = __vrlimi(lLeftEdge.mV, lTopLeft.mV, 8, 0);
        lLeftEdge.mV = __vrlimi(lLeftEdge.mV, lTopLeft.mV, 4, 1);
    }
}

// @0x82783C28
// Width of the free span FindMaximalEdges reports on the row at lfHeightInterp. Both out
// vectors are zeroed first (vspltisw128 v127, 0 into each), so the trailing lanes contribute
// nothing to the magnitude.
f32 HardNoGoMap::GetEstimatedRoadWidth(f32 lfHeightInterp)
{
    Vector2 lLeftEdge;
    Vector2 lRightEdge;
    lLeftEdge.SetZero();
    lRightEdge.SetZero();

    FindMaximalEdges(lLeftEdge, lRightEdge, lfHeightInterp);

    return vpu::Magnitude(lRightEdge - lLeftEdge);   // ARTIST 0x82783C7C..0x82783CC8.
}

// @0x82777D60
// Occupancy of the square lPos falls in, plus how far (in map-width units) the nearest square
// of the OPPOSITE occupancy is. The row word is INVERTED when the query square is occupied, so
// one search finds "nearest free" and "nearest occupied" alike; a mask that starts as the two
// immediate neighbours of the query bit is then grown one ring per step until it hits a set
// bit. A row with nothing to find (all bits set after the optional inversion) reports 1.0.
//
// This is where the row word's SIGNEDNESS bites: the mask grows with `srawi r11, r11, 1`, an
// ARITHMETIC right shift, so a mask that has reached bit 31 keeps its sign bit filling in from
// the top. MapData is int32_t (DWARF BrnHardNoGoMap.h:24) precisely for this.
bool HardNoGoMap::DistanceToHardNoGoEdge(Vector2 lPos, f32& lfDistance)
{
    f32 lfInterpX;   // out of GetHNGInterpXY: ARTIST 0x82777D70..78 stores no initial value
    f32 lfInterpY;
    GetHNGInterpXY(lPos, lfInterpX, lfInterpY);

    s32 liWidth;     // out of ConvertInterpToIndex: ARTIST 0x82777D7C..8C stores no initial value
    s32 liHeight;
    ConvertInterpToIndex(lfInterpX, lfInterpY, liWidth, liHeight);

    const MapData lMapBit  = static_cast<MapData>(1u << liWidth);   // li 1 ; slw
    MapData       lMapRow  = mHNGMap[liHeight];                     // lwzx @ 4*(height+8)
    const bool    lbOccupied = ((lMapRow & lMapBit) == lMapBit);

    if (lbOccupied)
    {
        lMapRow = ~lMapRow;   // not r10, r10 -- now search for the nearest FREE square
    }

    if (lMapRow == -1)
    {
        lfDistance = 1.0f;    // flt_82001C98
        return lbOccupied;
    }

    f32     lfRings = 1.0f;
    MapData lMapMask = (lMapBit >> 1) | static_cast<MapData>(static_cast<u32>(lMapBit) << 1);

    while ((lMapMask & lMapRow) == 0)
    {
        if (lMapMask == -1)
        {
            break;            // the mask has saturated the whole row
        }

        lfRings += 1.0f;
        lMapMask |= (lMapMask >> 1) | static_cast<MapData>(static_cast<u32>(lMapMask) << 1);
    }

    lfDistance = lfRings * KF_HNG_SQUARE_WIDTH;   // flt_820C665C == 1/32
    return lbOccupied;
}

// ================================================================================================
// Square access
// ================================================================================================

// @0x82764898 (inline body at BrnHardNoGoMap.h:255..270 on the console; the three asserts are
// the header's lines 264/265/266, and the file/line pair the retail build bakes in is replaced
// by CGS_ASSERT's own __FILE__/__LINE__).
// The range checks are SIGNED (`cmpwi ..,0 ; blt` then `cmpwi ..,0x20 ; blt`), which is what
// pins the parameters to int32_t rather than the pseudocode's unsigned.
bool HardNoGoMap::MapSquareOccupiedFast(s32 liWidth, s32 liHeight)
{
    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready\n", CGS_ARTIST_BRNHARDNOGOMAP_H_FILE, 264);
    CGS_ASSERT_STREAM_AT(liWidth  >= 0 && liWidth  < KI_HNG_MAP_WIDTH,  "Bad width index " << liWidth << "\n", CGS_ARTIST_BRNHARDNOGOMAP_H_FILE, 265);
    CGS_ASSERT_STREAM_AT(liHeight >= 0 && liHeight < KI_HNG_MAP_HEIGHT, "Bad height index " << liHeight << "\n", CGS_ARTIST_BRNHARDNOGOMAP_H_FILE, 266);

    // DWARF local BrnHardNoGoMap.h:270. The asm's subf/cntlzw/extrwi tail is the compiler's
    // way of yielding the == comparison as a BOOL.
    const MapData lMapMask = static_cast<MapData>(1u << liWidth);
    return (mHNGMap[liHeight] & lMapMask) == lMapMask;
}

// @0x82768858 (out of line, BrnHardNoGoMap.cpp:868).
// The range-tolerant sibling: OUT OF RANGE READS AS OCCUPIED, and the ready assert only runs
// once the indices are known good. The asm folds the four signed bounds into two unsigned
// compares (`cmplwi ..,0x1F ; bgt` / `cmplwi ..,7 ; bgt`), which is exactly the pair of
// `< 0 || >= N` tests below.
bool HardNoGoMap::MapSquareOccupied(s32 liWidth, s32 liHeight)
{
    if (liWidth  < 0 || liWidth  >= KI_HNG_MAP_WIDTH ||
        liHeight < 0 || liHeight >= KI_HNG_MAP_HEIGHT)
    {
        return true;
    }

    // ARTIST 0x8276888C streams this message and reports BrnHardNoGoMap.cpp:868.
    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready\n", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 868);

    const MapData lMapMask = static_cast<MapData>(1u << liWidth);
    return (mHNGMap[liHeight] & lMapMask) == lMapMask;
}

// @0x82764A80 (inline body at BrnHardNoGoMap.h:280..291; asserts at the header's 287/288/289 --
// note the range asserts run BEFORE the ready assert here, the opposite order to
// MapSquareOccupiedFast, and the bit set afterwards is unconditional).
void HardNoGoMap::SetMapSquare(s32 liWidth, s32 liHeight)
{
    CGS_ASSERT_STREAM_AT(liWidth  >= 0 && liWidth  < KI_HNG_MAP_WIDTH,  "Bad Width of " << liWidth, CGS_ARTIST_BRNHARDNOGOMAP_H_FILE, 287);
    CGS_ASSERT_STREAM_AT(liHeight >= 0 && liHeight < KI_HNG_MAP_HEIGHT, "Bad Height of " << liHeight, CGS_ARTIST_BRNHARDNOGOMAP_H_FILE, 288);
    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready\n", CGS_ARTIST_BRNHARDNOGOMAP_H_FILE, 289);

    const MapData lMapBit = static_cast<MapData>(1u << liWidth);   // DWARF local, h:291
    mHNGMap[liHeight] |= lMapBit;
}

// ================================================================================================
// Grid <-> world
// ================================================================================================

// @0x82783088 (assert at BrnHardNoGoMap.cpp:896)
// The world point at the square's TOP-LEFT corner: interpolate the section's two side edges to
// the row's top (luHeight / 8), then interpolate across between them at the column's left edge
// (luWidth / 32). The result is assembled as (x, lfHeight, y) because the map plane is world
// (x, z): `vrlimi128 v12, v0, 2, 3` drops the 2D y into lane 2 after lane 1 was set to lfHeight.
Vector3 HardNoGoMap::GetSquareTopLeft(u32 luWidth, u32 luHeight, f32 lfHeight)
{
    CGS_ASSERT_AT(mbReady, "Hard No Go Secton not ready", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 896);

    const f32 lfHeightInterp = static_cast<f32>(luHeight) * KF_HNG_SQUARE_HEIGHT;
    const f32 lfWidthInterp  = static_cast<f32>(luWidth)  * KF_HNG_SQUARE_WIDTH;

    const Vector2 lCurrentLeft   = GetCurrentLeft();
    const Vector2 lPreviousLeft  = GetPreviousLeft();
    const Vector2 lCurrentRight  = GetCurrentRight();
    const Vector2 lPreviousRight = GetPreviousRight();

    const Vector3 lLeft(
        (lCurrentLeft.mV.x - lPreviousLeft.mV.x) * lfHeightInterp + lPreviousLeft.mV.x,
        lfHeight,
        (lCurrentLeft.mV.y - lPreviousLeft.mV.y) * lfHeightInterp + lPreviousLeft.mV.y);
    const Vector3 lRight(
        (lCurrentRight.mV.x - lPreviousRight.mV.x) * lfHeightInterp + lPreviousRight.mV.x,
        lfHeight,
        (lCurrentRight.mV.y - lPreviousRight.mV.y) * lfHeightInterp + lPreviousRight.mV.y);

    { const Vector3 lResult( (lRight.mV.x - lLeft.mV.x) * lfWidthInterp + lLeft.mV.x,
                    (lRight.mV.y - lLeft.mV.y) * lfWidthInterp + lLeft.mV.y,
                    (lRight.mV.z - lLeft.mV.z) * lfWidthInterp + lLeft.mV.z); return lResult; }
}

// @0x82783228 (assert at BrnHardNoGoMap.cpp:918)
// Identical to GetSquareTopLeft but for the column's RIGHT edge: the only difference in the two
// bodies is the `addi r8, r26, 1` at 0x827832F0, i.e. (luWidth + 1) / 32.
Vector3 HardNoGoMap::GetSquareTopRight(u32 luWidth, u32 luHeight, f32 lfHeight)
{
    CGS_ASSERT_AT(mbReady, "Hard No Go Secton not ready", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 918);

    const f32 lfHeightInterp = static_cast<f32>(luHeight)     * KF_HNG_SQUARE_HEIGHT;
    const f32 lfWidthInterp  = static_cast<f32>(luWidth + 1u) * KF_HNG_SQUARE_WIDTH;

    const Vector2 lCurrentLeft   = GetCurrentLeft();
    const Vector2 lPreviousLeft  = GetPreviousLeft();
    const Vector2 lCurrentRight  = GetCurrentRight();
    const Vector2 lPreviousRight = GetPreviousRight();

    const Vector3 lLeft(
        (lCurrentLeft.mV.x - lPreviousLeft.mV.x) * lfHeightInterp + lPreviousLeft.mV.x,
        lfHeight,
        (lCurrentLeft.mV.y - lPreviousLeft.mV.y) * lfHeightInterp + lPreviousLeft.mV.y);
    const Vector3 lRight(
        (lCurrentRight.mV.x - lPreviousRight.mV.x) * lfHeightInterp + lPreviousRight.mV.x,
        lfHeight,
        (lCurrentRight.mV.y - lPreviousRight.mV.y) * lfHeightInterp + lPreviousRight.mV.y);

    { const Vector3 lResult( (lRight.mV.x - lLeft.mV.x) * lfWidthInterp + lLeft.mV.x,
                    (lRight.mV.y - lLeft.mV.y) * lfWidthInterp + lLeft.mV.y,
                    (lRight.mV.z - lLeft.mV.z) * lfWidthInterp + lLeft.mV.z); return lResult; }
}

// @0x827833D0 (assert at BrnHardNoGoMap.cpp:939)
// Same again for the square's centre: both indices gain the 0.5f at flt_820C4168 before the
// scale (`fadds f12, f12, f0` / `fadds f13, f13, f0` at 0x827834E8/0x827834EC).
Vector3 HardNoGoMap::GetSquareCentre(u32 luWidth, u32 luHeight, f32 lfHeight)
{
    CGS_ASSERT_AT(mbReady, "Hard No Go Secton not ready", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 939);

    const f32 lfHeightInterp = (static_cast<f32>(luHeight) + 0.5f) * KF_HNG_SQUARE_HEIGHT;
    const f32 lfWidthInterp  = (static_cast<f32>(luWidth)  + 0.5f) * KF_HNG_SQUARE_WIDTH;

    const Vector2 lCurrentLeft   = GetCurrentLeft();
    const Vector2 lPreviousLeft  = GetPreviousLeft();
    const Vector2 lCurrentRight  = GetCurrentRight();
    const Vector2 lPreviousRight = GetPreviousRight();

    const Vector3 lLeft(
        (lCurrentLeft.mV.x - lPreviousLeft.mV.x) * lfHeightInterp + lPreviousLeft.mV.x,
        lfHeight,
        (lCurrentLeft.mV.y - lPreviousLeft.mV.y) * lfHeightInterp + lPreviousLeft.mV.y);
    const Vector3 lRight(
        (lCurrentRight.mV.x - lPreviousRight.mV.x) * lfHeightInterp + lPreviousRight.mV.x,
        lfHeight,
        (lCurrentRight.mV.y - lPreviousRight.mV.y) * lfHeightInterp + lPreviousRight.mV.y);

    { const Vector3 lResult( (lRight.mV.x - lLeft.mV.x) * lfWidthInterp + lLeft.mV.x,
                    (lRight.mV.y - lLeft.mV.y) * lfWidthInterp + lLeft.mV.y,
                    (lRight.mV.z - lLeft.mV.z) * lfWidthInterp + lLeft.mV.z); return lResult; }
}

// @0x82782BC0
// Rasterise one 2D segment into the grid with a DDA: map both endpoints to (column, row) in
// float square space, clamped to [0, 31] x [0, 7] (the clamps are float, and 31.0f / 7.0f, not
// the 32 / 8 the interp scale uses -- flt_820323F4 / flt_820054D0), then step from one to the
// other in max(|dx|, |dy|) + 1 whole steps, marking the square under the cursor each time.
//
// The degenerate case is explicit in the asm: if |dx| <= |dy| AND dy == 0 the step count is 1
// and the increment scale stays 0.0f (f0 is never divided), so exactly one square is marked.
void HardNoGoMap::WriteIntoMap(Vector2 lStart, Vector2 lEnd)
{
    f32 lfStartInterpX = 0.0f;
    f32 lfStartInterpY = 0.0f;
    GetHNGInterpXY(lStart, lfStartInterpX, lfStartInterpY);

    f32 lfEndInterpX = 0.0f;
    f32 lfEndInterpY = 0.0f;
    GetHNGInterpXY(lEnd, lfEndInterpX, lfEndInterpY);

    const f32 lfMaxWidth  = static_cast<f32>(KI_HNG_MAP_WIDTH  - 1);   // flt_820323F4 == 31.0f
    const f32 lfMaxHeight = static_cast<f32>(KI_HNG_MAP_HEIGHT - 1);   // flt_820054D0 ==  7.0f

    // fsel(-v, 0, v) then fsel(C - v, v, C) -- clamp low to 0, then high to C.
    f32 lfStartSquareX = lfStartInterpX * static_cast<f32>(KI_HNG_MAP_WIDTH);
    f32 lfStartSquareY = lfStartInterpY * static_cast<f32>(KI_HNG_MAP_HEIGHT);
    f32 lfEndSquareX   = lfEndInterpX   * static_cast<f32>(KI_HNG_MAP_WIDTH);
    f32 lfEndSquareY   = lfEndInterpY   * static_cast<f32>(KI_HNG_MAP_HEIGHT);

    // NaN polarity (FX-AINAN2): spelt as the fsels (0x82782C48..0x82782C58..0x82782CA4). fsel
    // takes its THIRD operand on an unordered test, so a NaN survives the low clamp (-> v) and
    // becomes the MAXIMUM at the high one (-> 31 / 7): the console always rasterises an in-grid
    // square. The old if/if kept the NaN, and (s32)NaN indexed SetMapSquare out of the grid.
    lfStartSquareX = (-lfStartSquareX >= 0.0f) ? 0.0f : lfStartSquareX;   // fneg ; fsel
    lfStartSquareY = (-lfStartSquareY >= 0.0f) ? 0.0f : lfStartSquareY;
    lfEndSquareX   = (-lfEndSquareX   >= 0.0f) ? 0.0f : lfEndSquareX;
    lfEndSquareY   = (-lfEndSquareY   >= 0.0f) ? 0.0f : lfEndSquareY;

    lfStartSquareX = ((lfMaxWidth  - lfStartSquareX) >= 0.0f) ? lfStartSquareX : lfMaxWidth;   // fsubs ; fsel
    lfEndSquareX   = ((lfMaxWidth  - lfEndSquareX)   >= 0.0f) ? lfEndSquareX   : lfMaxWidth;
    lfStartSquareY = ((lfMaxHeight - lfStartSquareY) >= 0.0f) ? lfStartSquareY : lfMaxHeight;
    lfEndSquareY   = ((lfMaxHeight - lfEndSquareY)   >= 0.0f) ? lfEndSquareY   : lfMaxHeight;

    const f32 lfDeltaX = lfEndSquareX - lfStartSquareX;
    const f32 lfDeltaY = lfEndSquareY - lfStartSquareY;

    s32 liSteps     = 1;
    f32 lfStepScale = 0.0f;

    if (fabsf(lfDeltaX) > fabsf(lfDeltaY))
    {
        liSteps     = static_cast<s32>(fabsf(lfDeltaX)) + 1;   // fctiwz truncates toward zero
        lfStepScale = 1.0f / fabsf(lfDeltaX);
    }
    else if (lfDeltaY != 0.0f)
    {
        liSteps     = static_cast<s32>(fabsf(lfDeltaY)) + 1;
        lfStepScale = 1.0f / fabsf(lfDeltaY);
    }

    const f32 lfStepX = lfDeltaX * lfStepScale;
    const f32 lfStepY = lfDeltaY * lfStepScale;

    f32 lfSquareX = lfStartSquareX;
    f32 lfSquareY = lfStartSquareY;

    for (s32 liStep = 0; liStep < liSteps; ++liStep)
    {
        SetMapSquare(static_cast<s32>(lfSquareX), static_cast<s32>(lfSquareY));

        lfSquareX += lfStepX;
        lfSquareY += lfStepY;
    }
}

// @0x82777BA0
// World position -> the map's two interpolants.
//
// lfInterpX (across the road) is solved by a FIVE-STEP BINARY SEARCH, not a projection: for a
// candidate t, lerp the exit edge and the entry edge to t and ask which side of the segment
// joining those two points lPos lies on (the 2D cross product), then step t half as far again
// toward the answer. That is the only way to invert the bilinear patch cheaply, and it is why
// the body is one unrolled-looking VMX block with `li r11, 5`.
//
// lfInterpY (along the road) is then just how far lPos is from the entry-edge point as a
// fraction of the distance between the two lerped points. A degenerate section -- the two
// points coincident to within FLT_EPSILON -- reports 0.0 rather than dividing.
void HardNoGoMap::GetHNGInterpXY(Vector2 lPos, f32& lfInterpX, f32& lfInterpY)
{
    // ARTIST 82777BA0..C20: retain all packed lanes through the five-step search.
    const __vector4 lLeft = mCurrentAndPreviousLeft.mV;
    const __vector4 lRight = mCurrentAndPreviousRight.mV;
    const __vector4 lPreviousLeft = __vpermwi(lLeft, 0xBF);
    const __vector4 lPreviousRight = __vpermwi(lRight, 0xBF);
    const __vector4 lCurrentDelta = __vsubfp(lRight, lLeft);
    const __vector4 lPreviousDelta = __vsubfp(lPreviousRight, lPreviousLeft);
    const __vector4 lHalf = __vcfsx(__vspltisw(1), 1);
    const __vector4 lZero = __vspltisw(0);
    __vector4 lInterp = lHalf;
    __vector4 lStep = __vmulfp(lHalf, lHalf);
    __vector4 lCurrent;
    __vector4 lPrevious;
    for (s32 liIteration = 0; liIteration < KI_HNG_INTERP_ITERATIONS; ++liIteration)
    {
        lCurrent = __vmaddfp(lCurrentDelta, lInterp, lLeft);
        lPrevious = __vmaddfp(lPreviousDelta, lInterp, lPreviousLeft);
        const __vector4 lUp = __vaddfp(lInterp, lStep);
        const __vector4 lDown = __vsubfp(lInterp, lStep);
        lStep = __vmulfp(lStep, lHalf);
        const __vector4 lA = __vsubfp(lPos.mV, lCurrent);
        const __vector4 lB = __vsubfp(lPrevious, lCurrent);
        const __vector4 lCross = __vsubfp(__vmulfp(__vspltw(lB, 0), __vspltw(lA, 1)),
                                          __vmulfp(__vspltw(lB, 1), __vspltw(lA, 0)));
        lInterp = __vsel(lDown, lUp, __vcmpgtfp(lCross, lZero));
    }
    lfInterpX = lInterp.x;
    Vector2 lPreviousPoint;
    lPreviousPoint.mV = lPrevious;
    Vector2 lCurrentPoint;
    lCurrentPoint.mV = lCurrent;
    const f32 lfSectionLength = Distance2D(lPreviousPoint, lCurrentPoint);

    if (fabsf(lfSectionLength) > KF_EPSILON)   // vandc (fabs) then vcmpgtfp vs flt_820C3B70
    {
        const f32 lfAlong = Distance2D(lPos, lPreviousPoint);

        lfInterpY = Divide2D(lfAlong, lfSectionLength);   // vrefp + 2x Newton-Raphson == the divide
    }
    else
    {
        lfInterpY = 0.0f;   // flt_82001CC0
    }
}

// @0x827687D0
// Interpolants -> integer grid indices, each scaled by its axis' square count and clamped to
// the last valid index. fctiwz truncates toward zero, which is a plain C cast. The asm stores
// the unclamped value first and overwrites it in the two clamp arms -- one assignment here.
void HardNoGoMap::ConvertInterpToIndex(f32 lfInterpX, f32 lfInterpY, s32& liWidth, s32& liHeight)
{
    liWidth = static_cast<s32>(lfInterpX * static_cast<f32>(KI_HNG_MAP_WIDTH));  // flt_82013FA8
    if (liWidth > KI_HNG_MAP_WIDTH - 1)
    {
        liWidth = KI_HNG_MAP_WIDTH - 1;
    }
    else if (liWidth < 0)
    {
        liWidth = 0;
    }

    liHeight = static_cast<s32>(lfInterpY * static_cast<f32>(KI_HNG_MAP_HEIGHT)); // flt_820C41E0
    if (liHeight > KI_HNG_MAP_HEIGHT - 1)
    {
        liHeight = KI_HNG_MAP_HEIGHT - 1;
    }
    else if (liHeight < 0)
    {
        liHeight = 0;
    }
}

// ================================================================================================
// Debug render
// ================================================================================================

// The grid around lPosition (its y is the height everything is drawn at). Each column is walked
// from row 0: an occupied square whose top-left corner is in range starts a run, the run extends
// over the occupied squares after it, and the whole run is drawn as one RenderHNGSquare tinted by
// its start row. Then, when lPosition maps inside the patch, the square it falls in is drawn green.
// A NaN interpolant counts as inside, as the console's compares do.
void HardNoGoMap::Render(Vector3 lPosition)
{
    CGS_ASSERT_AT(mbReady, "Hard No Go Secton not ready for rendering\n", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 1033);

    const f32 lfHeight = lPosition.mV.y;

    const Vector3 lCentre = GetSquareCentre(static_cast<u32>(KI_HNG_MAP_WIDTH / 2),
                                            static_cast<u32>(KI_HNG_MAP_HEIGHT / 2), lfHeight);
    if (vpu::Magnitude(lCentre - lPosition) > KF_HNG_RENDER_SECTION_RANGE)
    {
        return;
    }

    for (s32 liWidth = 0; liWidth < KI_HNG_MAP_WIDTH; ++liWidth)
    {
        for (s32 liHeight = 0; liHeight < KI_HNG_MAP_HEIGHT; ++liHeight)
        {
            if (!MapSquareOccupiedFast(liWidth, liHeight))
            {
                continue;
            }

            const Vector3 lTopLeft =
                GetSquareTopLeft(static_cast<u32>(liWidth), static_cast<u32>(liHeight), lfHeight);
            if (vpu::Magnitude(lTopLeft - lPosition) > KF_HNG_RENDER_SQUARE_RANGE)
            {
                continue;
            }

            s32 liEndHeight = liHeight + 1;
            while (liEndHeight < KI_HNG_MAP_HEIGHT && MapSquareOccupiedFast(liWidth, liEndHeight))
            {
                ++liEndHeight;
            }

            const CgsDev::RGBA lColour =
                rw::RGBA(static_cast<u8>(liHeight * KI_HNG_ROW_BLUE_STEP), 0, 0, 255);   // black, the row in the low byte
            RenderHNGSquare(liWidth, liHeight, liEndHeight, lfHeight, lColour);

            liHeight = liEndHeight - 1;
        }
    }

    // The map plane is world (x, z).
    f32 lfInterpX = 0.0f;
    f32 lfInterpY = 0.0f;
    const Vector2 lMapPosition(lPosition.mV.x, lPosition.mV.z);
    GetHNGInterpXY(lMapPosition, lfInterpX, lfInterpY);

    const bool lbInsideMap = !(lfInterpX < 0.0f) && !(lfInterpX > 1.0f)
                          && !(lfInterpY < 0.0f) && !(lfInterpY > 1.0f);
    if (lbInsideMap)
    {
        s32 liWidth  = 0;
        s32 liHeight = 0;
        ConvertInterpToIndex(lfInterpX, lfInterpY, liWidth, liHeight);
        RenderHNGSquare(liWidth, liHeight, liHeight + 1, lfHeight, rw::RGBA(0, 255, 0, 255));
    }
}

// One solid quad over the squares [liStartHeight, liEndHeight) of column liWidth (its corners are
// the top-left corners of the bounding columns and rows), then the section's right edge (current
// to previous right corner) and left edge, all at world height lfHeight.
void HardNoGoMap::RenderHNGSquare(s32 liWidth, s32 liStartHeight, s32 liEndHeight, f32 lfHeight,
                                  CgsDev::RGBA lColour)
{
    const u32 luLeft  = static_cast<u32>(liWidth);
    const u32 luRight = static_cast<u32>(liWidth + 1);

    const Vector3 lEndLeft    = GetSquareTopLeft(luLeft,  static_cast<u32>(liEndHeight),   lfHeight);
    const Vector3 lEndRight   = GetSquareTopLeft(luRight, static_cast<u32>(liEndHeight),   lfHeight);
    const Vector3 lStartRight = GetSquareTopLeft(luRight, static_cast<u32>(liStartHeight), lfHeight);
    const Vector3 lStartLeft  = GetSquareTopLeft(luLeft,  static_cast<u32>(liStartHeight), lfHeight);

    CgsDev::DebugInterface lDebugInterface;
    lDebugInterface.GetRender().DrawSolidQuad(lEndLeft, lEndRight, lStartRight, lStartLeft, lColour);

    const Vector2 lCurrentLeft   = GetCurrentLeft();
    const Vector2 lCurrentRight  = GetCurrentRight();
    const Vector2 lPreviousLeft  = GetPreviousLeft();
    const Vector2 lPreviousRight = GetPreviousRight();

    const Vector3 lCurrentRight3( lCurrentRight.mV.x, lfHeight, lCurrentRight.mV.y);
    const Vector3 lPreviousRight3( lPreviousRight.mV.x, lfHeight, lPreviousRight.mV.y);
    const Vector3 lCurrentLeft3( lCurrentLeft.mV.x, lfHeight, lCurrentLeft.mV.y);
    const Vector3 lPreviousLeft3( lPreviousLeft.mV.x, lfHeight, lPreviousLeft.mV.y);
    lDebugInterface.GetRender().DrawLine(lCurrentRight3, lPreviousRight3, rw::RGBA(255, 0, 0, 255));
    lDebugInterface.GetRender().DrawLine(lCurrentLeft3, lPreviousLeft3, rw::RGBA(0, 255, 0, 255));
}
}

#undef CGS_ARTIST_FILE_AISECTIONSDATA_H
