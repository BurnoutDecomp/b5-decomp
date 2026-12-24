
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
#include "GameSource/World/AI/BrnAIUtils.h"             // BrnAI::Convert3DVectorTo2D (DWARF BrnAIUtils.cpp:138)
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed index asserts (MapSquareOccupiedFast, SetMapSquare)
#include "rw/math/vpu/vector2_operation.h"             // rw::math::vpu::Magnitude (2-lane)
#include "rw/math/vpu/vector3_operation.h"             // rw::math::vpu::Magnitude / operator- (Render)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"   // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"         // CgsDev::DebugRender

#include <cmath>                                       // fabsf

namespace BrnAI
{
// DWARF BrnHardNoGoMap.cpp:30 / :31. Render reads 60.0f (0x820C4158) for the whole map and 30.0f (0x820C3FA8) for one square.
const f32 KF_DISTANCE_TO_DRAW_SQUARES = 30.0f;
const f32 KF_HNG_MAP_APROX_RADIUS = 60.0f;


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


    // Render's colours (0xAARRGGBB): each square run is black with its start row * 15 in blue;
    // the square under the viewer is green.
    // KRGBA_HNG_SQUARE_BASE retired (no DWARF name): its 0 use(s) spell rw::RGBA(0, 0, 0, 255), the immediate the u32 constant gave
    // KRGBA_HNG_VIEWER_SQUARE retired (no DWARF name): its 1 use(s) spell rw::RGBA(0, 255, 0, 255), the immediate the u32 constant gave

    // RenderHNGSquare's edge colours: the section's right edge blue, its left edge green.
    // KRGBA_HNG_RIGHT_EDGE retired (no DWARF name): its 1 use(s) spell rw::RGBA(255, 0, 0, 255), the immediate the u32 constant gave
    // KRGBA_HNG_LEFT_EDGE retired (no DWARF name): its 1 use(s) spell rw::RGBA(0, 255, 0, 255), the immediate the u32 constant gave

    // ClearMap's fill word: `lis r10, -0x8000 ; ori r10, r10, 1` @0x82780608/0x82780610 --
    // the two outermost columns of every row start occupied (the road's own edges).
    const MapData KI_HNG_MAP_OUTER_COLUMNS = static_cast<MapData>(0x80000001u);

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
// DWARF BrnHardNoGoMap.cpp:87 lists SetX<VectorAxisX>, SetY<VectorAxisY>, SetZ<VectorAxisX> and
// SetW<VectorAxisY> twice: the corners are packed two-per-Vector4 with the Vector4 lane setters
// (the four vrlimi128 of each pair: mask 8 = lane x, 4 = lane y, 2 = lane z and 1 = lane w with a
// 2-word rotate; the right vector is stored after every lane), then the average
// portal width is accumulated into mfAverageWidth with three separate stfs to 0x44 --
// i.e. the source assigns, adds and halves in three statements.
void HardNoGoMap::SetCorners(Vector2 lCurrentLeft, Vector2 lCurrentRight,
                             Vector2 lPreviousLeft, Vector2 lPreviousRight)
{
    mCurrentAndPreviousLeft.SetX(lCurrentLeft.X());
    mCurrentAndPreviousLeft.SetY(lCurrentLeft.Y());
    mCurrentAndPreviousLeft.SetZ(lPreviousLeft.X());
    mCurrentAndPreviousLeft.SetW(lPreviousLeft.Y());

    mCurrentAndPreviousRight.SetX(lCurrentRight.X());
    mCurrentAndPreviousRight.SetY(lCurrentRight.Y());
    mCurrentAndPreviousRight.SetZ(lPreviousRight.X());
    mCurrentAndPreviousRight.SetW(lPreviousRight.Y());

    mfAverageWidth = rw::math::vpu::Magnitude(lCurrentLeft - lCurrentRight);
    mfAverageWidth += rw::math::vpu::Magnitude(lPreviousLeft - lPreviousRight);
    mfAverageWidth *= 0.5f;
}

// @0x82782BC0
// Rasterise one 2D segment into the grid with a DDA: map both endpoints to (column, row) in
// float square space, clamped to [0, 31] x [0, 7] (the clamps are float, and 31.0f / 7.0f, not
// the 32 / 8 the interp scale uses -- flt_820323F4 / flt_820054D0), then step from one to the
// other in max(|dx|, |dy|) + 1 whole steps, marking the square under the cursor each time.
//
// The degenerate case is explicit in the asm: if |dx| <= |dy| AND dy == 0 the step count is 1
// and the increment scale stays 0.0f (f0 is never divided), so exactly one square is marked.
void HardNoGoMap::WriteIntoMap(Vector2 lStartPos, Vector2 lEndPos)
{
    f32 lfStartX;
    f32 lfStartY;
    GetHNGInterpXY(lStartPos, lfStartX, lfStartY);

    f32 lfEndX;
    f32 lfEndY;
    GetHNGInterpXY(lEndPos, lfEndX, lfEndY);

    Vector2 lStart(rw::math::vpu::Clamp(lfStartX * KI_HNG_MAP_WIDTH, 0.0f, KI_HNG_MAP_WIDTH - 1.0f),
                   rw::math::vpu::Clamp(lfStartY * KI_HNG_MAP_HEIGHT, 0.0f, KI_HNG_MAP_HEIGHT - 1.0f));
    Vector2 lEnd(rw::math::vpu::Clamp(lfEndX * KI_HNG_MAP_WIDTH, 0.0f, KI_HNG_MAP_WIDTH - 1.0f),
                 rw::math::vpu::Clamp(lfEndY * KI_HNG_MAP_HEIGHT, 0.0f, KI_HNG_MAP_HEIGHT - 1.0f));

    const f32 lfDX = lEnd.X() - lStart.X();
    const f32 lfDY = lEnd.Y() - lStart.Y();

    f32 lfStep;
    s32 liCount;

    // One square per step along the longer side.
    if (rw::math::vpu::Abs(lfDX) > rw::math::vpu::Abs(lfDY))
    {
        lfStep = 1.0f / rw::math::vpu::Abs(lfDX);
        liCount = static_cast<s32>(rw::math::vpu::Abs(lfDX)) + 1;
    }
    else if (lfDY == 0.0f)
    {
        lfStep = 0.0f;
        liCount = 1;
    }
    else
    {
        lfStep = 1.0f / rw::math::vpu::Abs(lfDY);
        liCount = static_cast<s32>(rw::math::vpu::Abs(lfDY)) + 1;
    }

    Vector2 lStep = (lEnd - lStart) * lfStep;
    Vector2 lPosition = lStart;

    while (liCount--)
    {
        const s32 liMapX = static_cast<s32>(lPosition.X());
        const s32 liMapY = static_cast<s32>(lPosition.Y());

        SetMapSquare(liMapX, liMapY);

        lPosition = lPosition + lStep;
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
void HardNoGoMap::SpreadHNGIntoPreviousSection(f32* laDistanceFromHNG)
{
    const f32 lfLeftLength = rw::math::vpu::Magnitude(GetCurrentLeft() - GetPreviousLeft()) / (KI_HNG_MAP_HEIGHT - 1.0f);
    const f32 lfRightLength = rw::math::vpu::Magnitude(GetCurrentRight() - GetPreviousRight()) / (KI_HNG_MAP_HEIGHT - 1.0f);

    const f32 lfStep = (lfRightLength - lfLeftLength) / (KI_HNG_MAP_WIDTH - 1.0f);

    s32 liX;
    s32 liY;

    for (liY = KI_HNG_MAP_HEIGHT - 1; liY >= 0; --liY)
    {
        f32 lfLength = lfLeftLength;

        for (liX = 0; liX < KI_HNG_MAP_WIDTH; ++liX)
        {
            // A column with nothing left to spread also skips the length step (ARTIST 0x82777AC4 branches past the
            // fadds at 0x82777B74).
            if (laDistanceFromHNG[liX] <= 0.0f)
            {
                continue;
            }

            if (MapSquareOccupiedFast(liX, liY))
            {
                laDistanceFromHNG[liX] = 0.0f;
            }
            else
            {
                SetMapSquare(liX, liY);
                laDistanceFromHNG[liX] -= lfLength;
                CheckForContinuedSpreading(laDistanceFromHNG, liX);
            }

            lfLength += lfStep;
        }
    }
}

// DWARF BrnHardNoGoMap.cpp:283; inlined in both callers in ARTIST (0x82777B08..0x82777B70, 0x82782EE8..0x82782F50).
// A column whose spread has just run out takes over what its neighbours have left.
void HardNoGoMap::CheckForContinuedSpreading(f32* laDistanceFromHNG, s32 liX)
{
    if (laDistanceFromHNG[liX] <= 0.0f)
    {
        if (liX == 0)
        {
            if (laDistanceFromHNG[1] > 0.0f)
            {
                laDistanceFromHNG[0] = laDistanceFromHNG[1];
            }
        }
        else if (liX == KI_HNG_MAP_WIDTH - 1)
        {
            if (laDistanceFromHNG[KI_HNG_MAP_WIDTH - 2] > 0.0f)
            {
                laDistanceFromHNG[KI_HNG_MAP_WIDTH - 1] = laDistanceFromHNG[KI_HNG_MAP_WIDTH - 2];
            }
        }
        else
        {
            if (laDistanceFromHNG[liX - 1] > 0.0f && laDistanceFromHNG[liX + 1] > 0.0f)
            {
                if (laDistanceFromHNG[liX - 1] < laDistanceFromHNG[liX + 1])
                {
                    laDistanceFromHNG[liX] = laDistanceFromHNG[liX - 1];
                }
                else
                {
                    laDistanceFromHNG[liX] = laDistanceFromHNG[liX + 1];
                }
            }
        }
    }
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
void HardNoGoMap::SpreadHNGAlongTrack(f32* laDistanceFromHNG, f32 lfSpreadDistance)
{
    s32 liX;

    for (liX = 0; liX < KI_HNG_MAP_WIDTH; ++liX)
    {
        laDistanceFromHNG[liX] = 0.0f;
    }

    const f32 lfLeftLength = SectionLength(0.0f) / (KI_HNG_MAP_HEIGHT - 1.0f);
    const f32 lfRightLength = SectionLength(1.0f) / (KI_HNG_MAP_HEIGHT - 1.0f);

    const f32 lfStep = (lfRightLength - lfLeftLength) / (KI_HNG_MAP_WIDTH - 1.0f);

    s32 liY;

    for (liY = KI_HNG_MAP_HEIGHT - 1; liY >= 0; --liY)
    {
        f32 lfLength = lfLeftLength;

        for (liX = 0; liX < KI_HNG_MAP_WIDTH; ++liX)
        {
            if (MapSquareOccupiedFast(liX, liY))
            {
                laDistanceFromHNG[liX] = lfSpreadDistance;
            }
            else if (laDistanceFromHNG[liX] > 0.0f)
            {
                SetMapSquare(liX, liY);
                laDistanceFromHNG[liX] -= lfLength;
                CheckForContinuedSpreading(laDistanceFromHNG, liX);
            }

            lfLength += lfStep;
        }
    }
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
void HardNoGoMap::GetHNGInterpXY(Vector2 lPoint, f32& lfXInterp, f32& lfYInterp)
{
    VecFloat lfGuess = rw::math::vpu::GetVecFloat_Half();
    VecFloat lfStep = rw::math::vpu::GetVecFloat_Half() * rw::math::vpu::GetVecFloat_Half();

    Vector2 lTopPoint;
    Vector2 lBottomPoint;

    s32 liLoopCount;

    const Vector2 lCurrentLeft = GetCurrentLeft();
    const Vector2 lCurrentRight = GetCurrentRight();
    const Vector2 lPreviousLeft = GetPreviousLeft();
    const Vector2 lPreviousRight = GetPreviousRight();

    // Binary search for the line across the track that runs through the point.
    for (liLoopCount = 5; liLoopCount != 0; --liLoopCount)
    {
        lTopPoint = rw::math::vpu::Lerp(lCurrentLeft, lCurrentRight, lfGuess);
        lBottomPoint = rw::math::vpu::Lerp(lPreviousLeft, lPreviousRight, lfGuess);

        const Vector2 lA = lBottomPoint - lTopPoint;
        const Vector2 lB = lPoint - lTopPoint;

        const VecFloat lSide = rw::math::vpu::Cross(lA, lB);

        lfGuess = rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(lSide, rw::math::vpu::GetVecFloat_Zero()),
                                        lfGuess + lfStep, lfGuess - lfStep);
        lfStep = lfStep * rw::math::vpu::GetVecFloat_Half();
    }

    lfXInterp = lfGuess;

    const VecFloat lfLineLength = rw::math::vpu::Magnitude(lBottomPoint - lTopPoint);

    if (rw::math::vpu::IsZero(lfLineLength))
    {
        lfYInterp = 0.0f;
    }
    else
    {
        const VecFloat lfDistanceToPointFromPrevious = rw::math::vpu::Magnitude(lPoint - lBottomPoint);

        lfYInterp = lfDistanceToPointFromPrevious / lfLineLength;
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

// ================================================================================================
// Grid <-> world
// ================================================================================================

// @0x82783088 (assert at BrnHardNoGoMap.cpp:896)
// The world point at the square's TOP-LEFT corner: interpolate the section's two side edges to
// the row's top (luHeight / 8), then interpolate across between them at the column's left edge
// (luWidth / 32). The result is assembled as (x, lfHeight, y) because the map plane is world
// (x, z): `vrlimi128 v12, v0, 2, 3` drops the 2D y into lane 2 after lane 1 was set to lfHeight.
// DWARF BrnHardNoGoMap.cpp:958; inlined in the three square getters below in ARTIST (0x827831C0..0x82783218).
Vector3 HardNoGoMap::ConvertInterpToPosition(f32 lfWidth, f32 lfHeight, f32 lfCarHeight)
{
    Vector2 lLeftEdge = rw::math::vpu::Lerp(GetPreviousLeft(), GetCurrentLeft(), VecFloat(lfHeight));
    Vector2 lRightEdge = rw::math::vpu::Lerp(GetPreviousRight(), GetCurrentRight(), VecFloat(lfHeight));

    Vector3 lLeft3D;
    Vector3 lRight3D;

    Convert2DVectorTo3D(lLeftEdge, lfCarHeight, lLeft3D);
    Convert2DVectorTo3D(lRightEdge, lfCarHeight, lRight3D);

    Vector3 lResult;

    lResult = rw::math::vpu::Lerp(lLeft3D, lRight3D, VecFloat(lfWidth));

    return lResult;
}

Vector3 HardNoGoMap::GetSquareTopLeft(u32 liWidth, u32 liHeight, f32 lfCarHeight)
{
    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 896);

    const f32 lfHeight = liHeight / static_cast<f32>(KI_HNG_MAP_HEIGHT);
    const f32 lfWidth = liWidth / static_cast<f32>(KI_HNG_MAP_WIDTH);

    return ConvertInterpToPosition(lfWidth, lfHeight, lfCarHeight);
}

// @0x82783228 (assert at BrnHardNoGoMap.cpp:918)
// Identical to GetSquareTopLeft but for the column's RIGHT edge: the only difference in the two
// bodies is the `addi r8, r26, 1` at 0x827832F0, i.e. (luWidth + 1) / 32.
Vector3 HardNoGoMap::GetSquareTopRight(u32 liWidth, u32 liHeight, f32 lfCarHeight)
{
    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 918);

    const f32 lfHeight = liHeight / static_cast<f32>(KI_HNG_MAP_HEIGHT);
    const f32 lfWidth = (liWidth + 1) / static_cast<f32>(KI_HNG_MAP_WIDTH);

    return ConvertInterpToPosition(lfWidth, lfHeight, lfCarHeight);
}

// @0x827833D0 (assert at BrnHardNoGoMap.cpp:939)
// Same again for the square's centre: both indices gain the 0.5f at flt_820C4168 before the
// scale (`fadds f12, f12, f0` / `fadds f13, f13, f0` at 0x827834E8/0x827834EC).
Vector3 HardNoGoMap::GetSquareCentre(u32 liWidth, u32 liHeight, f32 lfCarHeight)
{
    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 939);

    const f32 lfHeight = (liHeight + 0.5f) / KI_HNG_MAP_HEIGHT;
    const f32 lfWidth = (liWidth + 0.5f) / KI_HNG_MAP_WIDTH;

    return ConvertInterpToPosition(lfWidth, lfHeight, lfCarHeight);
}

// One solid quad over the squares [liStartHeight, liEndHeight) of column liWidth (its corners are
// the top-left corners of the bounding columns and rows), then the section's right edge (current
// to previous right corner) and left edge, all at world height lfHeight.
void HardNoGoMap::RenderHNGSquare(s32 liWidth, s32 liHeight, s32 liEndHeight, f32 lfYPos, CgsDev::RGBA lColour)
{
    Vector3 lA = GetSquareTopLeft(liWidth, liEndHeight, lfYPos);
    Vector3 lB = GetSquareTopLeft(liWidth + 1, liEndHeight, lfYPos);
    Vector3 lC = GetSquareTopLeft(liWidth + 1, liHeight, lfYPos);
    Vector3 lD = GetSquareTopLeft(liWidth, liHeight, lfYPos);

    CgsDev::DebugInterface lDebugInterface;

    lDebugInterface.GetRender().DrawSolidQuad(lA, lB, lC, lD, lColour);

    // The right side of the section, then its left side.
    Convert2DVectorTo3D(GetCurrentRight(), lfYPos, lA);
    Convert2DVectorTo3D(GetPreviousRight(), lfYPos, lB);
    Convert2DVectorTo3D(GetCurrentLeft(), lfYPos, lC);
    Convert2DVectorTo3D(GetPreviousLeft(), lfYPos, lD);

    lDebugInterface.GetRender().DrawLine(lA, lB, rw::RGBA(255, 0, 0, 255));
    lDebugInterface.GetRender().DrawLine(lC, lD, rw::RGBA(0, 255, 0, 255));
}

// ================================================================================================
// Debug render
// ================================================================================================

// The grid around lPosition (its y is the height everything is drawn at). Each column is walked
// from row 0: an occupied square whose top-left corner is in range starts a run, the run extends
// over the occupied squares after it, and the whole run is drawn as one RenderHNGSquare tinted by
// its start row. Then, when lPosition maps inside the patch, the square it falls in is drawn green.
// A NaN interpolant counts as inside, as the console's compares do.
void HardNoGoMap::Render(Vector3 lCarPosition)
{
    s32 liHeight;
    s32 liWidth;

    CGS_ASSERT_STREAM_AT(mbReady, "Hard No Go Secton not ready for rendering\n", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 1033);

    const Vector3 lCentreOfMap = GetSquareCentre(KI_HNG_MAP_WIDTH / 2, KI_HNG_MAP_HEIGHT / 2, lCarPosition.Y());

    if (rw::math::vpu::Magnitude(lCentreOfMap - lCarPosition) > KF_HNG_MAP_APROX_RADIUS)
    {
        return;
    }

    for (liWidth = 0; liWidth < KI_HNG_MAP_WIDTH; ++liWidth)
    {
        for (liHeight = 0; liHeight < KI_HNG_MAP_HEIGHT; ++liHeight)
        {
            if (MapSquareOccupiedFast(liWidth, liHeight))
            {
                const Vector3 lA = GetSquareTopLeft(liWidth, liHeight, lCarPosition.Y());

                if (rw::math::vpu::Magnitude(lA - lCarPosition) > KF_DISTANCE_TO_DRAW_SQUARES)
                {
                    continue;
                }

                // One quad for a run of occupied squares.
                s32 liEndHeight;

                for (liEndHeight = liHeight + 1; liEndHeight < KI_HNG_MAP_HEIGHT; ++liEndHeight)
                {
                    if (!MapSquareOccupiedFast(liWidth, liEndHeight))
                    {
                        break;
                    }
                }

                RenderHNGSquare(liWidth, liHeight, liEndHeight, lCarPosition.Y(), rw::RGBA(static_cast<u8>(liHeight * 15), 0, 0, 255));

                liHeight = liEndHeight - 1;
            }
        }
    }

    Vector2 lPosition;
    Convert3DVectorTo2D(lCarPosition, lPosition);

    f32 lfX;
    f32 lfY;
    GetHNGInterpXY(lPosition, lfX, lfY);

    if (IsInRange(lfX, lfY))
    {
        ConvertInterpToIndex(lfX, lfY, liWidth, liHeight);
        RenderHNGSquare(liWidth, liHeight, liHeight + 1, lCarPosition.Y(), rw::RGBA(0, 255, 0, 255));
    }
}

// DWARF BrnHardNoGoMap.cpp:56; inlined in ARTIST (0x82783A1C..0x82783A54): inside the map in both directions.
bool HardNoGoMap::IsInRange(f32 lfX, f32 lfY)
{
    return lfX >= 0.0f && lfX <= 1.0f && lfY >= 0.0f && lfY <= 1.0f;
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
    f32 lfX;         // out of GetHNGInterpXY: ARTIST 0x82777D70..78 stores no initial value
    f32 lfY;
    GetHNGInterpXY(lPos, lfX, lfY);

    s32 liWidth;     // out of ConvertInterpToIndex: ARTIST 0x82777D7C..8C stores no initial value
    s32 liHeight;
    ConvertInterpToIndex(lfX, lfY, liWidth, liHeight);

    MapData lRoadData = mHNGMap[liHeight];                                  // lwzx @ 4*(height+8)
    MapData lMapMask  = static_cast<MapData>(1u << liWidth);                // li 1 ; slw
    const bool lbOccupied = ((lRoadData & lMapMask) == lMapMask);

    if (lbOccupied)
    {
        lRoadData = ~lRoadData;   // not r10, r10 -- now search for the nearest FREE square
    }

    if (lRoadData == -1)
    {
        lfDistance = 1.0f;    // flt_82001C98
        return lbOccupied;
    }

    f32 lfSpreadCount = 1.0f;
    lMapMask = (lMapMask >> 1) | static_cast<MapData>(static_cast<u32>(lMapMask) << 1);

    while ((lMapMask & lRoadData) == 0)
    {
        if (lMapMask == -1)
        {
            break;            // the mask has saturated the whole row
        }

        lfSpreadCount += 1.0f;
        lMapMask |= (lMapMask >> 1) | static_cast<MapData>(static_cast<u32>(lMapMask) << 1);
    }

    lfDistance = lfSpreadCount * KF_HNG_SQUARE_WIDTH;   // flt_820C665C == 1/32
    return lbOccupied;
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
    CGS_ASSERT_STREAM_AT(mbReady, "Section cannot give length\n", CGS_ARTIST_UNITY_BRNHARDNOGOMAP_CPP_FILE, 1493);   // BrnHardNoGoMap.cpp:1493; ARTIST 0x82777E78..EEC streams the message

    const f32 lfLeftLength  = rw::math::vpu::Magnitude(GetCurrentLeft() - GetPreviousLeft());
    const f32 lfRightLength = rw::math::vpu::Magnitude(GetCurrentRight() - GetPreviousRight());

    return rw::math::vpu::Lerp(lfLeftLength, lfRightLength, lfInterp);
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
    s32 liIndex;    // DWARF BrnHardNoGoMap.cpp:1515 (ConvertInterpToIndex's width out; ARTIST 0x82783AD8..E0 stores no initial value)
    bool lbFoundEdge = false;   // :1519
    s32 liHeight;   // :1521
    ConvertInterpToIndex(0.0f, lfHeightInterp, liIndex, liHeight);

    s32  liWidth;               // :1522
    for (liWidth = 0; liWidth < KI_HNG_MAP_WIDTH; ++liWidth)
    {
        if (MapSquareOccupied(liWidth, liHeight))
        {
            continue;
        }

        Convert3DVectorTo2D(GetSquareTopRight(static_cast<u32>(liWidth), static_cast<u32>(liHeight), 0.0f), lRightEdge);
        lbFoundEdge = true;
        break;
    }

    if (!lbFoundEdge)
    {
        Convert3DVectorTo2D(GetSquareTopRight(0u, static_cast<u32>(liHeight), 0.0f), lRightEdge);
    }

    lbFoundEdge = false;
    for (liWidth = KI_HNG_MAP_WIDTH - 1; liWidth >= 0; --liWidth)
    {
        if (MapSquareOccupied(liWidth, liHeight))
        {
            continue;
        }

        Convert3DVectorTo2D(GetSquareTopLeft(static_cast<u32>(liWidth), static_cast<u32>(liHeight), 0.0f), lLeftEdge);
        lbFoundEdge = true;
        break;
    }

    if (!lbFoundEdge)
    {
        Convert3DVectorTo2D(GetSquareTopLeft(static_cast<u32>(KI_HNG_MAP_WIDTH - 1), static_cast<u32>(liHeight), 0.0f), lLeftEdge);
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

}

#undef CGS_ARTIST_FILE_AISECTIONSDATA_H
