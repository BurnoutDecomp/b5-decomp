#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector2 (rw::math::vpu::Vector2)
#include "rw/math/vpu/vector2_operation.h"   // Magnitude, Cross, Dot
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed asserts

// ARTIST's spelling of this header's path (0x820C4CD8), as its asserts record it.
#define CGS_ARTIST_BRNAIUTILS_H_FILE "..\\..\\..\\GameSource\\World/AI/BrnAIUtils.h"

// BrnAI utility free-functions (GameSource/World/AI/BrnAIUtils.{h,cpp}). Decompiled from the
// X360 build. This home owns the two functions reconstructed here:
//   StepTo                          @ 0x82766BA8 (BrnAIUtils.cpp:172)
//   Calc2DIntersectionEquationData  @ 0x82771800 (BrnAIUtils.cpp:211)
// The DWARF for this source path also declares the 2D geometry helpers DistancePointToLine (both
// overloads are bodied in BrnAIUtils.cpp and declared below), GetInterpOnLine, IsPointOnLine, DistancePosVelToOrigin, Convert3DVectorTo2D (declared below) / Convert2DVectorTo3D,
// Rotate2DVectorByAngle and Find{Signed,Unsigned}AngleBetween2DVectors. The two angle helpers are
// bodied in the partfile BrnAIUtils_Angles.cpp (AIDriver steering wave 2026-09-03) and declared
// below; the rest are reconstructed by their own recon passes and intentionally NOT declared here.

namespace BrnAI
{
    // 0x82766BA8 - move lfCurrent toward lfTarget by at most lfStep. Asserts on a negative step.
    // If the step overshoots the gap, snaps to the target; otherwise steps up or down by lfStep.
    f32 StepTo(f32 lfCurrent, f32 lfTarget, f32 lfStep);

    // DWARF BrnAIUtils.cpp:138 `void Convert3DVectorTo2D(Vector3, Vector2&)` (SetX<VectorAxisX> / SetY<VectorAxisZ>):
    // the XZ ground plane of a 3D vector written into lanes x / y of l2DVector. Bodied in BrnAIUtils.cpp.
    void Convert3DVectorTo2D(Vector3 l3DVector, Vector2& l2DVector);

    // DWARF BrnAIUtils.cpp:154: a ground position with its height, x / height / y into lanes x / y / z.
    void Convert2DVectorTo3D(Vector2 l2DVector, f32 lfYValue, Vector3& l3DVector);

    // 0x82771800 - solve the 2D line-line intersection parameters for segments (lP1->lP2) and
    // (lQ1->lQ2). Writes the two scalar intersection parameters to *lpfParamA / *lpfParamB and
    // returns true; if the lines are parallel (zero determinant) writes 0 to both and returns false.
    bool Calc2DIntersectionEquationData(Vector2 lP1,
                                        Vector2 lP2,
                                        Vector2 lQ1,
                                        Vector2 lQ2,
                                        f32*    lpfParamA,
                                        f32*    lpfParamB);

    // The three helpers below are header-inline (DWARF BrnAIUtils.h:94 / :125 / :180; their asserts carry this header's
    // path); ARTIST keeps one out-of-line copy of each in the world AI unity.

    // 0x8276DDB8 - signed perpendicular distance from lPoint to the infinite line through lStart and lEnd; a zero-length
    // line gives the distance to lStart.
    inline f32 DistancePointToLine(Vector2 lPoint, Vector2 lStart, Vector2 lEnd)
    {
        const Vector2 lA = lEnd - lStart;
        const Vector2 lB = lPoint - lStart;

        const f32 lfLineLength = rw::math::vpu::Magnitude(lA);

        f32 lfResult;

        if (lfLineLength == 0.0f)
        {
            lfResult = rw::math::vpu::Magnitude(lB);
        }
        else
        {
            lfResult = rw::math::vpu::Cross(lA, lB) / lfLineLength;
        }

        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lfResult),
                             "Bad maths! Point = " << static_cast<f32>(lPoint.X()) << ", " << static_cast<f32>(lPoint.Y())
                             << "Start = " << static_cast<f32>(lStart.X()) << ", " << static_cast<f32>(lStart.Y())
                             << "End = " << static_cast<f32>(lEnd.X()) << ", " << static_cast<f32>(lEnd.Y()) << "\n",
                             CGS_ARTIST_BRNAIUTILS_H_FILE, 117);

        return lfResult;
    }

    // 0x827651F0 - signed perpendicular distance from the origin to the line through lStart along lVel; |lStart| when
    // lVel is zero.
    inline f32 DistancePosVelToOrigin(Vector2 lStart, Vector2 lVel)
    {
        const f32 lfLineLength = rw::math::vpu::Magnitude(lVel);

        f32 lfResult;

        if (lfLineLength == 0.0f)
        {
            lfResult = rw::math::vpu::Magnitude(lStart);
        }
        else
        {
            lfResult = rw::math::vpu::Cross(lStart, lVel) / lfLineLength;
        }

        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lfResult), "Bad maths!", CGS_ARTIST_BRNAIUTILS_H_FILE, 141);

        return lfResult;
    }

    // 0x827653C0 - the overload that also returns the closest point of the line. The distance is signed (positive to the
    // left of start -> end); a zero-length line gives its start and the distance to it.
    inline f32 DistancePointToLine(Vector2 l2DPoint, Vector2 l2DStartLine, Vector2 l2DEndLine,
                                   Vector2& l2DPointOnLine)
    {
        const Vector2 lB = l2DEndLine - l2DStartLine;
        const Vector2 lA = l2DPoint - l2DStartLine;

        const VecFloat lfSelfDot = rw::math::vpu::Dot(lB, lB);

        if (lfSelfDot == rw::math::vpu::GetVecFloat_Zero())
        {
            l2DPointOnLine = l2DStartLine;
            return rw::math::vpu::Magnitude(lA);
        }

        const VecFloat lfLineLength = rw::math::vpu::Magnitude(lB);
        const VecFloat lfDot = rw::math::vpu::Dot(lB, lA);
        const VecFloat lfParam = lfDot / lfSelfDot;

        l2DPointOnLine = l2DStartLine + lB * lfParam;

        return rw::math::vpu::Cross(lB, lA) / lfLineLength;
    }

    // 0x82768680 - SIMD 'fast' point-in-section test against a precomputed 4-edge convex
    // section (SoA edge coefficients). Returns true iff (lfX,lfY) is on the inside half-plane
    // of all four edges. lpSectionEdges points at four attested 4-lane vectors (edgeX0 @+0x00,
    // edgeY0 @+0x10, coefA @+0x20, coefB @+0x30).
    bool IsInsideSectionFast(const void* lpSectionEdges, f32 lfX, f32 lfY);

    // 0x82766B20 - unsigned planar angle between two 2D unit vectors: acos(a.x*b.x + a.y*b.y)
    // ONLY when |dot| < 1.0; ANYTHING ELSE returns 0.0 (the X360 does not clamp the acos).
    // ⛔ "anything else" INCLUDES a NaN dot: the console's gate is `fcmpu ; blt` @0x82766B58/5C, and
    // an unordered compare leaves LT clear, so `blt` is not taken. Spelling this as `|dot| >= 1.0`
    // is NOT equivalent and was the whole of issue #31 -- see the body's banner.
    // Bodied in BrnAIUtils_Angles.cpp (partfile of this TU).
    f32 FindUnsignedAngleBetween2DVectors(Vector2 lA, Vector2 lB);

    // 0x827716A8 - signed planar angle from lA to lB: the unsigned angle carrying the sign of the
    // 2D cross product +(a.x*b.y - a.y*b.x) -- POSITIVE when that cross is positive -- asserting
    // the cross product and the result are finite ("NAN error in
    // AIDriver::FindSignedAngleBetween2DVectors"). No IDA export exists for this address; the sign
    // was re-read word-by-word from the image bytes 0x8277176C..0x827717B0 (aiwave R7; the earlier
    // banner had the vcmpgtfp/vcmpgefp operands transposed and documented the opposite sign).
    f32 FindSignedAngleBetween2DVectors(Vector2 lA, Vector2 lB);
}
