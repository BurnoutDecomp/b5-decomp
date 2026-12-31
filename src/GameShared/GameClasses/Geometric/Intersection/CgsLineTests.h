#ifndef CGS_LINE_TESTS_H
#define CGS_LINE_TESTS_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert messages
#include "BrnCommonTypes.h"   // Vector4 alias (rw::math::vpu::Vector4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"   // Sphere (TestLineSphere4)
#include "GameShared/GameClasses/Geometric/Primitives/CgsEllipsoid.h"   // TestInfiniteLineEllipsoid's argument; ARTIST: 0x82CD2D1C
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"   // NewtonRaphsonReciprocal3 (TestInfiniteLineEllipsoid)
#include "rw/math/vpu/matrix44affine_operation.h"           // IsOrthogonal3x3 / InverseOfMatrixWithOrthonormal3x3
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // ARTIST: 0x82CD2D20
#include "rw/math/vpu/vector3_operation.h"                               // GetVector3_Zero / GetVector3_One
#include "SDKs/EATech/include/rw/math/vpu/mask3_operation.h"           // CompLessEqual / CompGreaterEqual / And
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"   // Transpose (TestLinesAgainstTriangle4)
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"   // ARTIST: 0x82CD2D24
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"   // Transpose(Matrix44)
#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"         // VecAnd / VecCompGreaterEqual

// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h
//
// CgsGeometric line/box intersection free functions. This X360 TU is
// d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\geometric\intersection\
// CgsLineTests.cpp -- proven by the FireAssert file-path rodata inside
// TestLineStartEndAxisAlignedBox. Free functions in the CgsGeometric namespace
// (no class shape / no members).
// ============================================================================

#define CGS_ARTIST_CGSLINETESTS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\intersection\\CgsLineTests.cpp"

namespace CgsGeometric
{
    // DWARF CgsLineTests.cpp:48 (locals :53..:74). ARTIST has no out-of-line copy: VehicleCollisionPredictor::Update expands it
    // at 0x82223238..0x82223720, its only call, so it is __forceinline. The line is taken into the space where the ellipsoid is the unit sphere.
    __forceinline const rw::math::vpu::MaskScalar TestInfiniteLineEllipsoid(EllipsoidArg lEllipsoid, const Vector3 lLineStart, const Vector3 lLineDirection)
    {
        CGS_ASSERT_AT(IsOrthogonal3x3(lEllipsoid.GetTransform()), "IsOrthogonal3x3(lEllipsoid.GetTransform())", CGS_ARTIST_CGSLINETESTS_FILE, 51);
        CGS_ASSERT_AT(!IsZero(MagnitudeSquared(lEllipsoid.GetHalfExtents())), "!IsZero(MagnitudeSquared(lEllipsoid.GetHalfExtents()))", CGS_ARTIST_CGSLINETESTS_FILE, 52);
        const Matrix44Affine lInverseEllipsoidToWorldScaled = Mult(InverseOfMatrixWithOrthonormal3x3(lEllipsoid.GetTransform()),
                                                             Matrix44AffineFromScale(CgsNumeric::NewtonRaphsonReciprocal3(lEllipsoid.GetHalfExtents())));
        CGS_ASSERT_AT(IsValid(lInverseEllipsoidToWorldScaled), "IsValid(lInverseEllipsoidToWorldScaled)", CGS_ARTIST_CGSLINETESTS_FILE, 54);

        const Vector3 lLocalLineStart     = TransformPoint(lLineStart, lInverseEllipsoidToWorldScaled);
        const Vector3 lLocalLineDirection = TransformVector(lLineDirection, lInverseEllipsoidToWorldScaled);

        const VecFloat lParamAlongLine = Dot(-lLocalLineStart, lLocalLineDirection);
        const VecFloat lLocalLineDirectionMagSqReciprocal(CgsNumeric::NewtonRaphsonReciprocal3(MagnitudeSquared(lLocalLineDirection).mV));
        const Vector3  lDisplacementAlongLine   = lLocalLineDirection * lParamAlongLine * lLocalLineDirectionMagSqReciprocal;
        const Vector3  lLocalNearestPointOnLine = lLocalLineStart + lDisplacementAlongLine;

        const rw::math::vpu::MaskScalar lStartIsInsideSpheroid          = CompLessEqual(MagnitudeSquared(lLocalLineStart), rw::math::vpu::GetVecFloat_One());
        const rw::math::vpu::MaskScalar lNearestPointIsInsideSpheroid   = CompLessEqual(MagnitudeSquared(lLocalNearestPointOnLine), rw::math::vpu::GetVecFloat_One());
        const rw::math::vpu::MaskScalar lNearestPointIsForwardsAlongLine = CompGreaterThan(lParamAlongLine, rw::math::vpu::GetVecFloat_Zero());
        const rw::math::vpu::MaskScalar lNearestPointIsValidIntersection = And(lNearestPointIsForwardsAlongLine, lNearestPointIsInsideSpheroid);
        return Or(lNearestPointIsValidIntersection, lStartIsInsideSpheroid);
    }

    // TestAxisAlignedBoxAxisAlignedBox @ 0x82812460 -- separating-axis
    // AABB/AABB overlap test (non-strict edges; touching counts as overlap).
    // DWARF CgsAxisAlignedBoxTests.cpp:39 (locals :44..:58). The scene manager's debug tests expand it (0x828B3948..0x828B397C,
    // 0x828C069C..0x828C06D0), so the body is visible to every unit.
    inline const rw::math::vpu::MaskScalar TestAxisAlignedBoxAxisAlignedBox(const AxisAlignedBox& lBox0, const AxisAlignedBox& lBox1)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lLE = VecCompLessEqual(lBox0.GetMin().mV, lBox1.GetMax().mV);
        VectorIntrinsic lGE = VecCompGreaterEqual(lBox0.GetMax().mV, lBox1.GetMin().mV);

        VectorIntrinsic lBothX = VecAnd(lLE, lGE);
        VectorIntrinsic lBothY = __vpermwi(lBothX, 0x4B);
        VectorIntrinsic lBothZ = __vpermwi(lBothX, 0x87);

        VectorIntrinsic lIntersects = VecAnd(VecAnd(lBothX, lBothY), lBothZ);

        rw::math::vpu::MaskScalar lResult(VecSplat_Word<0>(lIntersects));
        return lResult;
    }

    // ------------------------------------------------------------------------
    // InternalTestPointAxisAlignedBox -- DWARF CgsLineTests.cpp:401 (locals lLE :406, lGE :407, lResult :410).
    // No out-of-line copy in ARTIST: inlined twice into TestLineStartEndAxisAlignedBox 0x82812498 (the start at
    // 0x82812720 / 0x82812730, the end at 0x82812724 / 0x82812734: vcmpgefp against the minimum, vcmpgtfp against
    // the maximum and its complement, then the three lanes and-ed as MaskScalars).
    // ------------------------------------------------------------------------
    inline const rw::math::vpu::MaskScalar InternalTestPointAxisAlignedBox(Vector3 lBoxMin, Vector3 lBoxMax, Vector3 lPoint)
    {
        rw::math::vpu::Mask3 lLE = CompLessEqual(lPoint, lBoxMax);
        rw::math::vpu::Mask3 lGE = CompGreaterEqual(lPoint, lBoxMin);

        rw::math::vpu::Mask3 lResult = And(lLE, lGE);
        return And(And(lResult.GetX(), lResult.GetY()), lResult.GetZ());
    }

    // ------------------------------------------------------------------------
    // TestLineAxisAlignedBox -- DWARF CgsLineTests.cpp:431 (the PS3 keeps it out of line, DecFIGS 0xB13058; ARTIST
    // expands it in every user and keeps no copy, so it is __forceinline). Locals from
    // _compile/CgsCollisionUnity.cpp:1187: lResult :435, the Mask3s :437 / :438, lInf :446, lSup :447,
    // lDisplacement :448, lStartInBox :451, lEndInBox :452, lEitherInBox :453, lSourceParam0 :456,
    // lSourceParam1 :457, the six crossing points :468..:473, the six face tests :481..:511 and the three axis
    // tests :546..:548. The three streamed asserts are ARTIST's (0x82812578 / 0x82812614 / 0x828126B0, lines
    // 441..443, operator!=<VectorAxisX/Y/Z>(VecFloatRef, const float&) against 0.0f from 0x82001CC0).
    // ------------------------------------------------------------------------
    __forceinline const rw::math::vpu::MaskScalar TestLineAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart, Vector3 lLineEnd,
                                                           Vector3 lLineReciprocal)
    {
        rw::math::vpu::MaskScalar lResult;

        rw::math::vpu::Mask3 lLE, lGE, lSourceParam0InRange, lSourceParam1InRange;
        rw::math::vpu::Mask3 lX0InRange, lX1InRange, lY0InRange, lY1InRange, lZ0InRange, lZ1InRange;

        CGS_ASSERT_STREAM_AT(lLineReciprocal.X() != 0.0f, "Line reciprocal X is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 441);
        CGS_ASSERT_STREAM_AT(lLineReciprocal.Y() != 0.0f, "Line reciprocal Y is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 442);
        CGS_ASSERT_STREAM_AT(lLineReciprocal.Z() != 0.0f, "Line reciprocal Z is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 443);

        Vector3 lInf = lBox.GetMin();
        Vector3 lSup = lBox.GetMax();
        Vector3 lDisplacement = lLineEnd - lLineStart;

        rw::math::vpu::MaskScalar lStartInBox = InternalTestPointAxisAlignedBox(lInf, lSup, lLineStart);
        rw::math::vpu::MaskScalar lEndInBox = InternalTestPointAxisAlignedBox(lInf, lSup, lLineEnd);
        rw::math::vpu::MaskScalar lEitherInBox = Or(lStartInBox, lEndInBox);

        Vector3 lSourceParam0 = lLineReciprocal * (lSup - lLineStart);
        Vector3 lSourceParam1 = lLineReciprocal * (lInf - lLineStart);

        lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lSourceParam0);
        lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lSourceParam0);
        lSourceParam0InRange = And(lGE, lLE);
        lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lSourceParam1);
        lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lSourceParam1);
        lSourceParam1InRange = And(lGE, lLE);

        Vector3 lX0Pos = lLineStart + lDisplacement * lSourceParam0.X();
        Vector3 lX1Pos = lLineStart + lDisplacement * lSourceParam1.X();
        Vector3 lY0Pos = lLineStart + lDisplacement * lSourceParam0.Y();
        Vector3 lY1Pos = lLineStart + lDisplacement * lSourceParam1.Y();
        Vector3 lZ0Pos = lLineStart + lDisplacement * lSourceParam0.Z();
        Vector3 lZ1Pos = lLineStart + lDisplacement * lSourceParam1.Z();

        lLE = CompLessEqual(lX0Pos, lSup);
        lGE = CompGreaterEqual(lX0Pos, lInf);
        lX0InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lX0Intersect = And(lSourceParam0InRange.GetX(), And(lX0InRange.GetY(), lX0InRange.GetZ()));

        lLE = CompLessEqual(lX1Pos, lSup);
        lGE = CompGreaterEqual(lX1Pos, lInf);
        lX1InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lX1Intersect = And(lSourceParam1InRange.GetX(), And(lX1InRange.GetY(), lX1InRange.GetZ()));

        lLE = CompLessEqual(lY0Pos, lSup);
        lGE = CompGreaterEqual(lY0Pos, lInf);
        lY0InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lY0Intersect = And(lSourceParam0InRange.GetY(), And(lY0InRange.GetX(), lY0InRange.GetZ()));

        lLE = CompLessEqual(lY1Pos, lSup);
        lGE = CompGreaterEqual(lY1Pos, lInf);
        lY1InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lY1Intersect = And(lSourceParam1InRange.GetY(), And(lY1InRange.GetX(), lY1InRange.GetZ()));

        lLE = CompLessEqual(lZ0Pos, lSup);
        lGE = CompGreaterEqual(lZ0Pos, lInf);
        lZ0InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lZ0Intersect = And(lSourceParam0InRange.GetZ(), And(lZ0InRange.GetX(), lZ0InRange.GetY()));

        lLE = CompLessEqual(lZ1Pos, lSup);
        lGE = CompGreaterEqual(lZ1Pos, lInf);
        lZ1InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lZ1Intersect = And(lSourceParam1InRange.GetZ(), And(lZ1InRange.GetX(), lZ1InRange.GetY()));

        rw::math::vpu::MaskScalar lXIntersect = Or(lX0Intersect, lX1Intersect);
        rw::math::vpu::MaskScalar lYIntersect = Or(lY0Intersect, lY1Intersect);
        rw::math::vpu::MaskScalar lZIntersect = Or(lZ0Intersect, lZ1Intersect);

        lResult = Or(lEitherInBox, Or(lXIntersect, Or(lYIntersect, lZIntersect)));
        return lResult;
    }

    // ------------------------------------------------------------------------
    // TestLineStartEndAxisAlignedBox @ 0x82812498 -- DWARF CgsLineTests.cpp:567 (no locals): the slab test of
    // TestLineAxisAlignedBox with the reciprocal of the displacement, CgsNumeric::NewtonRaphsonReciprocal3
    // (CgsReciprocal.h:152; ARTIST 0x828124FC..0x82812538). r3 = the box, v1 = start, v2 = end; the result is
    // returned in v1. X360 callers: PolygonSoupTesterJob::LineTestNearestSS @0x829165D8 out of line, and the same
    // body inlined in PolygonSoupListSpatialMap::RunQuery(const Line&) @0x82843E98 and in the long arm of the three
    // BaseCollisionGenerator line generators.
    // __forceinline: ARTIST expands it in every optimised unit, where a plain inline stays a call; the one call of the copy
    // (0x829167CC) is in the polygon soup tester job, a unit compiled without optimisation, which expands nothing.
    // ------------------------------------------------------------------------
    __forceinline const rw::math::vpu::MaskScalar TestLineStartEndAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart, Vector3 lLineEnd)
    {
        return TestLineAxisAlignedBox(lBox, lLineStart, lLineEnd, CgsNumeric::NewtonRaphsonReciprocal3(lLineEnd - lLineStart));
    }

    // TestLineBoundingBoxAgainstAxisAlignedBox (DWARF CgsLineTests.cpp:688; locals lInf :688, lSup :689, lSourceParam1 :692,
    // lSourceParam2 :693, lParamMin / lParamMax :694, Mask3 lLE :701, lGE :702, lResult :705): the segment's bounding box against
    // one box, each axis on its own. ARTIST has no out-of-line copy: LooseOctree::TestLineAgainstNodeBoundingBox 0x828B0FC8
    // is its only X360 user and inlines it (the vsubfp / vmulfp128 / vmaxfp / vminfp / vcmpgtfp / vcmpgefp chain, 0x828B1020..
    // 0x828B1064), so the body is visible to that unit.
    // The middle vector (the segment's end) is not read.
    inline const rw::math::vpu::MaskScalar TestLineBoundingBoxAgainstAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart,
                                                                             Vector3 lLineEnd, Vector3 lLineReciprocal)
    {
        Vector3 lInf = lBox.GetMin();                                                // :688
        Vector3 lSup = lBox.GetMax();                                                // :689

        Vector3 lSourceParam1 = lLineReciprocal * (lSup - lLineStart);               // :692
        Vector3 lSourceParam2 = lLineReciprocal * (lInf - lLineStart);               // :693
        Vector3 lParamMin = Min(lSourceParam1, lSourceParam2);                       // :694
        Vector3 lParamMax = Max(lSourceParam1, lSourceParam2);

        rw::math::vpu::Mask3 lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lParamMax);     // :701
        rw::math::vpu::Mask3 lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lParamMin);   // :702

        rw::math::vpu::Mask3 lResult = And(lLE, lGE);                                // :705
        return And(And(lResult.GetX(), lResult.GetY()), lResult.GetZ());
    }

    // TestLineSphere (DWARF CgsLineTests.cpp:93, its locals :96-:122; emitted in the traffic unit's own compile unit): does the
    // segment lLineStart + t * lLineDirection, t in [0, lfLineLength], touch the sphere? ARTIST has no out-of-line copy: Traffic
    // DebugComponent::DrawPickedVehicle 0x8275551C..0x82755588 inlines it.
    inline const rw::math::vpu::MaskScalar TestLineSphere(const Sphere& lSphere, Vector3 lLineStart,
                                                          Vector3 lLineDirection, VecFloat lfLineLength)
    {
        const Vector3 lP0ToSphere = lSphere.GetPosition() - lLineStart;
        const Vector3 lP1ToSphere = lSphere.GetPosition() - (lLineStart + lLineDirection * lfLineLength);

        const VecFloat lfLineParam = rw::math::vpu::Dot(lLineDirection, lP0ToSphere);

        const rw::math::vpu::MaskScalar lParamGT0 = rw::math::vpu::CompGreaterEqual(lfLineParam, rw::math::vpu::GetVecFloat_Zero());
        const rw::math::vpu::MaskScalar lParamLT1 = rw::math::vpu::CompLessEqual(lfLineParam, lfLineLength);

        const Vector3 lParallel = lLineDirection * lfLineParam;
        const Vector3 lOrth = lP0ToSphere - lParallel;
        const VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lOrth);

        const VecFloat lfRadSq = lSphere.GetRadius() * lSphere.GetRadius();

        const rw::math::vpu::MaskScalar lDistLT = rw::math::vpu::CompLessEqual(lfDistSq, lfRadSq);

        const rw::math::vpu::MaskScalar lLineInSphere = rw::math::vpu::And(rw::math::vpu::And(lParamGT0, lParamLT1), lDistLT);

        const rw::math::vpu::MaskScalar lP0InSphere = rw::math::vpu::CompLessEqual(rw::math::vpu::MagnitudeSquared(lP0ToSphere), lfRadSq);
        const rw::math::vpu::MaskScalar lP1InSphere = rw::math::vpu::CompLessEqual(rw::math::vpu::MagnitudeSquared(lP1ToSphere), lfRadSq);

        return rw::math::vpu::Or(rw::math::vpu::Or(lLineInSphere, lP0InSphere), lP1InSphere);
    }

    // TestLinesAgainstTriangle4 (DWARF CgsLineTests.cpp:846, emitted in the physics unit's own compile unit; its locals :856-:987):
    // every line against every batch of four triangles, keeping per line the nearest hit's parameter, unit normal and surface tag.
    // `__forceinline`: ARTIST expands it at both callers, VehicleManager::DoPlayerTractionLineTestsPostSimulation
    // 0x8261878C..0x82618D98 and DoPlayerStuckLineTests 0x825C3A70, and holds no copy.
    __forceinline void TestLinesAgainstTriangle4(const Triangle4* lpCachedTriangles, int32_t liNumCachedTriangles, int32_t liNumLines,
                                                 const Vector3* lpaLinesStart, const Vector3* lpaLinesEnd, VecFloat* lpavfOutMinLineParams,
                                                 Vector4* lpaOutNormals, VecFloat* lpavfOutSurfaceTags, bool* lpabOutIntersections)
    {
        int32_t liTriBatch;                                                          // :856

        for (liTriBatch = 0; liTriBatch < liNumLines; ++liTriBatch)                  // :859
        {
            lpavfOutMinLineParams[liTriBatch] = rw::math::fpu::MAX_FLOAT;
            lpavfOutSurfaceTags[liTriBatch] = rw::math::vpu::GetVecFloat_Zero();
            lpaOutNormals[liTriBatch] = rw::math::vpu::GetVector4_Zero();
            lpabOutIntersections[liTriBatch] = false;
        }

        for (liTriBatch = 0; liTriBatch < liNumCachedTriangles; ++liTriBatch)        // :867
        {
            const Triangle4* lpTriBatch = &lpCachedTriangles[liTriBatch];

            Vector4 lOutDeterminant;                                                 // :872
            Vector4 lOutBarycentricParams1;
            Vector4 lOutBarycentricParams2;
            Vector4 lOutLineParams;

            Matrix44 lVertex1Matrix(lpTriBatch->mVertex0X, lpTriBatch->mVertex0Y, lpTriBatch->mVertex0Z, rw::math::vpu::GetVector4_One());   // :879
            Matrix44 lVertex2Matrix(lpTriBatch->mVertex1X, lpTriBatch->mVertex1Y, lpTriBatch->mVertex1Z, rw::math::vpu::GetVector4_One());   // :885
            Matrix44 lVertex3Matrix(lpTriBatch->mVertex2X, lpTriBatch->mVertex2Y, lpTriBatch->mVertex2Z, rw::math::vpu::GetVector4_One());   // :891
            lVertex1Matrix = Transpose(lVertex1Matrix);
            lVertex2Matrix = Transpose(lVertex2Matrix);
            lVertex3Matrix = Transpose(lVertex3Matrix);

            Vector4 lTri1Normal = Normalize(CrossXYZ(lVertex1Matrix.xAxis - lVertex2Matrix.xAxis, lVertex1Matrix.xAxis - lVertex3Matrix.xAxis));   // :901
            Vector4 lTri2Normal = Normalize(CrossXYZ(lVertex1Matrix.yAxis - lVertex2Matrix.yAxis, lVertex1Matrix.yAxis - lVertex3Matrix.yAxis));
            Vector4 lTri3Normal = Normalize(CrossXYZ(lVertex1Matrix.zAxis - lVertex2Matrix.zAxis, lVertex1Matrix.zAxis - lVertex3Matrix.zAxis));
            Vector4 lTri4Normal = Normalize(CrossXYZ(lVertex1Matrix.wAxis - lVertex2Matrix.wAxis, lVertex1Matrix.wAxis - lVertex3Matrix.wAxis));

            for (int32_t liLineIndex = 0; liLineIndex < liNumLines; ++liLineIndex)   // :907
            {
                rw::math::vpu::Mask4 lIntersectMask = rw::collision::TriangleLineSegIntersect(   // :913
                    lpTriBatch->mVertex0X, lpTriBatch->mVertex0Y, lpTriBatch->mVertex0Z,
                    lpTriBatch->mVertex1X - lpTriBatch->mVertex0X, lpTriBatch->mVertex1Y - lpTriBatch->mVertex0Y, lpTriBatch->mVertex1Z - lpTriBatch->mVertex0Z,
                    lpTriBatch->mVertex2X - lpTriBatch->mVertex0X, lpTriBatch->mVertex2Y - lpTriBatch->mVertex0Y, lpTriBatch->mVertex2Z - lpTriBatch->mVertex0Z,
                    lpaLinesStart[liLineIndex], lpaLinesEnd[liLineIndex] - lpaLinesStart[liLineIndex],
                    lOutDeterminant, lOutBarycentricParams1, lOutBarycentricParams2, lOutLineParams);

                lIntersectMask = And(lIntersectMask, lpTriBatch->mValidMasks);

                bool lbIntersection = lIntersectMask.GetX().GetBool() || lIntersectMask.GetY().GetBool()   // :935
                                      || lIntersectMask.GetZ().GetBool() || lIntersectMask.GetW().GetBool();

                if (lbIntersection)                                                  // :939
                {
                    lpabOutIntersections[liLineIndex] = true;
                    lOutLineParams /= lOutDeterminant;                               // :947

                    {
                        rw::math::vpu::MaskScalar lIsTri1Nearest =
                            And(CompLessThan(lOutLineParams.GetX(), lpavfOutMinLineParams[liLineIndex]), lIntersectMask.GetX());
                        lpavfOutMinLineParams[liLineIndex] = Select(lIsTri1Nearest, lOutLineParams.GetX(), lpavfOutMinLineParams[liLineIndex]);
                        lpavfOutSurfaceTags[liLineIndex] = Select(lIsTri1Nearest, lpTriBatch->mSurfaceTags.GetX(), lpavfOutSurfaceTags[liLineIndex]);
                        lpaOutNormals[liLineIndex] = Select(lIsTri1Nearest, lTri1Normal, lpaOutNormals[liLineIndex]);
                    }
                    {
                        rw::math::vpu::MaskScalar lIsTri2Nearest =
                            And(CompLessThan(lOutLineParams.GetY(), lpavfOutMinLineParams[liLineIndex]), lIntersectMask.GetY());
                        lpavfOutMinLineParams[liLineIndex] = Select(lIsTri2Nearest, lOutLineParams.GetY(), lpavfOutMinLineParams[liLineIndex]);
                        lpavfOutSurfaceTags[liLineIndex] = Select(lIsTri2Nearest, lpTriBatch->mSurfaceTags.GetY(), lpavfOutSurfaceTags[liLineIndex]);
                        lpaOutNormals[liLineIndex] = Select(lIsTri2Nearest, lTri2Normal, lpaOutNormals[liLineIndex]);
                    }
                    {
                        rw::math::vpu::MaskScalar lIsTri3Nearest =
                            And(CompLessThan(lOutLineParams.GetZ(), lpavfOutMinLineParams[liLineIndex]), lIntersectMask.GetZ());
                        lpavfOutMinLineParams[liLineIndex] = Select(lIsTri3Nearest, lOutLineParams.GetZ(), lpavfOutMinLineParams[liLineIndex]);
                        lpavfOutSurfaceTags[liLineIndex] = Select(lIsTri3Nearest, lpTriBatch->mSurfaceTags.GetZ(), lpavfOutSurfaceTags[liLineIndex]);
                        lpaOutNormals[liLineIndex] = Select(lIsTri3Nearest, lTri3Normal, lpaOutNormals[liLineIndex]);
                    }
                    {
                        rw::math::vpu::MaskScalar lIsTri4Nearest =
                            And(CompLessThan(lOutLineParams.GetW(), lpavfOutMinLineParams[liLineIndex]), lIntersectMask.GetW());
                        lpavfOutMinLineParams[liLineIndex] = Select(lIsTri4Nearest, lOutLineParams.GetW(), lpavfOutMinLineParams[liLineIndex]);
                        lpavfOutSurfaceTags[liLineIndex] = Select(lIsTri4Nearest, lpTriBatch->mSurfaceTags.GetW(), lpavfOutSurfaceTags[liLineIndex]);
                        lpaOutNormals[liLineIndex] = Select(lIsTri4Nearest, lTri4Normal, lpaOutNormals[liLineIndex]);
                    }
                }
            }
        }
    }

    // The loose octree's four-lane line tests. ARTIST has no copy of any of the three: LooseOctree::LineTestRecursive 0x828BCF50 expands each call,
    // so they are header inlines, forced where plain inline leaves the call.

    // TestLineSphere4 (DWARF CgsLineTests.cpp:172, locals :175..:249; ARTIST 0x828BD114..0x828BD238). Lane k: does the segment from
    // lLineStartIn along the unit vector lLineDirectionIn, lfLineLengthIn long, touch sphere k?
    __forceinline const rw::math::vpu::Mask4 TestLineSphere4(const Sphere& lSphere0, const Sphere& lSphere1, const Sphere& lSphere2, const Sphere& lSphere3,
                                                             Vector3 lLineStartIn, Vector3 lLineDirectionIn, VecFloat lfLineLengthIn)
    {
        rw::math::vpu::Matrix44 lAOSSpheres(rw::math::vpu::Vector4(lSphere0.mData.mV), rw::math::vpu::Vector4(lSphere1.mData.mV), rw::math::vpu::Vector4(lSphere2.mData.mV), rw::math::vpu::Vector4(lSphere3.mData.mV));
        rw::math::vpu::Matrix44 lSpheres = Transpose(lAOSSpheres);
        rw::math::vpu::Matrix44 lAOSLineStart(rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV));
        rw::math::vpu::Matrix44 lLineStart = Transpose(lAOSLineStart);
        rw::math::vpu::Matrix44 lAOSLineDir(rw::math::vpu::Vector4(lLineDirectionIn.mV), rw::math::vpu::Vector4(lLineDirectionIn.mV), rw::math::vpu::Vector4(lLineDirectionIn.mV), rw::math::vpu::Vector4(lLineDirectionIn.mV));
        rw::math::vpu::Matrix44 lLineDirection = Transpose(lAOSLineDir);
        rw::math::vpu::Vector4 lfLineLength(lfLineLengthIn, lfLineLengthIn, lfLineLengthIn, lfLineLengthIn);

        // From each end of the segment to the centres.
        rw::math::vpu::Matrix44 lP0ToSphere;
        lP0ToSphere.xAxis = lSpheres.xAxis - lLineStart.xAxis;
        lP0ToSphere.yAxis = lSpheres.yAxis - lLineStart.yAxis;
        lP0ToSphere.zAxis = lSpheres.zAxis - lLineStart.zAxis;

        rw::math::vpu::Matrix44 lP1ToSphere;
        lP1ToSphere.xAxis = lSpheres.xAxis - (lLineStart.xAxis + lfLineLength * lLineDirection.xAxis);
        lP1ToSphere.yAxis = lSpheres.yAxis - (lLineStart.yAxis + lfLineLength * lLineDirection.yAxis);
        lP1ToSphere.zAxis = lSpheres.zAxis - (lLineStart.zAxis + lfLineLength * lLineDirection.zAxis);

        // The nearest point of the line lies on the segment, within the radius.
        rw::math::vpu::Vector4 lfLineParam = lLineDirection.xAxis * lP0ToSphere.xAxis + lLineDirection.yAxis * lP0ToSphere.yAxis + lLineDirection.zAxis * lP0ToSphere.zAxis;

        rw::math::vpu::Mask4 lParamGT0 = CompGreaterEqual(lfLineParam, rw::math::vpu::GetVector4_Zero());
        rw::math::vpu::Mask4 lParamLT1 = CompLessEqual(lfLineParam, lfLineLength);

        rw::math::vpu::Matrix44 lParallel;
        lParallel.xAxis = lfLineParam * lLineDirection.xAxis;
        lParallel.yAxis = lfLineParam * lLineDirection.yAxis;
        lParallel.zAxis = lfLineParam * lLineDirection.zAxis;

        rw::math::vpu::Matrix44 lOrth;
        lOrth.xAxis = lP0ToSphere.xAxis - lParallel.xAxis;
        lOrth.yAxis = lP0ToSphere.yAxis - lParallel.yAxis;
        lOrth.zAxis = lP0ToSphere.zAxis - lParallel.zAxis;

        rw::math::vpu::Vector4 lfDistSq = lOrth.xAxis * lOrth.xAxis + lOrth.yAxis * lOrth.yAxis + lOrth.zAxis * lOrth.zAxis;
        rw::math::vpu::Vector4 lfRadSq = lSpheres.wAxis * lSpheres.wAxis;

        rw::math::vpu::Mask4 lDistLT = CompLessEqual(lfDistSq, lfRadSq);
        rw::math::vpu::Mask4 lLineInSphere = And(And(lParamGT0, lParamLT1), lDistLT);

        // Or one of the ends lies in the sphere.
        rw::math::vpu::Vector4 lfP0ToSphereLen = lP0ToSphere.xAxis * lP0ToSphere.xAxis + lP0ToSphere.yAxis * lP0ToSphere.yAxis + lP0ToSphere.zAxis * lP0ToSphere.zAxis;
        rw::math::vpu::Vector4 lfP1ToSphereLen = lP1ToSphere.xAxis * lP1ToSphere.xAxis + lP1ToSphere.yAxis * lP1ToSphere.yAxis + lP1ToSphere.zAxis * lP1ToSphere.zAxis;
        rw::math::vpu::Mask4 lP0InSphere = CompLessEqual(lfP0ToSphereLen, lfRadSq);
        rw::math::vpu::Mask4 lP1InSphere = CompLessEqual(lfP1ToSphereLen, lfRadSq);

        rw::math::vpu::Mask4 l4WayResult = Or(Or(lLineInSphere, lP0InSphere), lP1InSphere);
        return l4WayResult;
    }

    // TestLineSphere4 (DWARF CgsLineTests.cpp:305; ARTIST 0x828BD334..0x828BD4B8). The same test, its four masks stored into lpiResults.
    __forceinline void TestLineSphere4(const Sphere& lSphere0, const Sphere& lSphere1, const Sphere& lSphere2, const Sphere& lSphere3,
                                       Vector3 lLineStartIn, Vector3 lLineDirectionIn, VecFloat lfLineLengthIn, s32* lpiResults)
    {
        // reinterpret_cast: the address as a number, for its alignment.
        CGS_ASSERT_STREAM_AT((reinterpret_cast<s32>(lpiResults) % 16) == 0, "Results must be 16 byte aligned\n", CGS_ARTIST_CGSLINETESTS_FILE, 308);

        rw::math::vpu::Mask4 lResult = TestLineSphere4(lSphere0, lSphere1, lSphere2, lSphere3, lLineStartIn, lLineDirectionIn, lfLineLengthIn);
        __stvx(lResult.mV, lpiResults, 0);
    }

    // TestLineBoundingBoxAgainstAxisAlignedBox4 (DWARF CgsLineTests.cpp:766, locals :774..:820; ARTIST 0x828BD700..0x828BD9E8). Lane k: does the
    // segment's bounding box meet box k, each axis on its own? The segment's end is not read.
    __forceinline const rw::math::vpu::Mask4 TestLineBoundingBoxAgainstAxisAlignedBox4(const AxisAlignedBox& lBox0, const AxisAlignedBox& lBox1,
                                                                                       const AxisAlignedBox& lBox2, const AxisAlignedBox& lBox3,
                                                                                       Vector3 lLineStartIn, Vector3 lLineEndIn, Vector3 lLineReciprocalIn)
    {
        CGS_ASSERT_STREAM_AT(lLineReciprocalIn.X() != 0.0f, "Line reciprocal X is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 769);
        CGS_ASSERT_STREAM_AT(lLineReciprocalIn.Y() != 0.0f, "Line reciprocal Y is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 770);
        CGS_ASSERT_STREAM_AT(lLineReciprocalIn.Z() != 0.0f, "Line reciprocal Z is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 771);

        rw::math::vpu::Matrix44 lAOSLineStart(rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV), rw::math::vpu::Vector4(lLineStartIn.mV));
        rw::math::vpu::Matrix44 lLineStart = Transpose(lAOSLineStart);
        rw::math::vpu::Matrix44 lAOSLineReciprocal(rw::math::vpu::Vector4(lLineReciprocalIn.mV), rw::math::vpu::Vector4(lLineReciprocalIn.mV), rw::math::vpu::Vector4(lLineReciprocalIn.mV), rw::math::vpu::Vector4(lLineReciprocalIn.mV));
        rw::math::vpu::Matrix44 lLineReciprocal = Transpose(lAOSLineReciprocal);

        rw::math::vpu::Matrix44 lAOSInf(rw::math::vpu::Vector4(lBox0.GetMin().mV), rw::math::vpu::Vector4(lBox1.GetMin().mV), rw::math::vpu::Vector4(lBox2.GetMin().mV), rw::math::vpu::Vector4(lBox3.GetMin().mV));
        rw::math::vpu::Matrix44 lAOSSup(rw::math::vpu::Vector4(lBox0.GetMax().mV), rw::math::vpu::Vector4(lBox1.GetMax().mV), rw::math::vpu::Vector4(lBox2.GetMax().mV), rw::math::vpu::Vector4(lBox3.GetMax().mV));
        rw::math::vpu::Matrix44 lSup = Transpose(lAOSSup);
        rw::math::vpu::Matrix44 lInf = Transpose(lAOSInf);

        // DWARF :788..:793: the three of one side, then the three of the other (ARTIST 0x828BD908 begins with their z).
        rw::math::vpu::Vector4 lSourceParam1X = lLineReciprocal.xAxis * (lSup.xAxis - lLineStart.xAxis);
        rw::math::vpu::Vector4 lSourceParam1Y = lLineReciprocal.yAxis * (lSup.yAxis - lLineStart.yAxis);
        rw::math::vpu::Vector4 lSourceParam1Z = lLineReciprocal.zAxis * (lSup.zAxis - lLineStart.zAxis);
        rw::math::vpu::Vector4 lSourceParam2X = lLineReciprocal.xAxis * (lInf.xAxis - lLineStart.xAxis);
        rw::math::vpu::Vector4 lSourceParam2Y = lLineReciprocal.yAxis * (lInf.yAxis - lLineStart.yAxis);
        rw::math::vpu::Vector4 lSourceParam2Z = lLineReciprocal.zAxis * (lInf.zAxis - lLineStart.zAxis);

        rw::math::vpu::Vector4 lParamMinX = Min(lSourceParam1X, lSourceParam2X);
        rw::math::vpu::Vector4 lParamMaxX = Max(lSourceParam1X, lSourceParam2X);
        rw::math::vpu::Vector4 lParamMinY = Min(lSourceParam1Y, lSourceParam2Y);
        rw::math::vpu::Vector4 lParamMaxY = Max(lSourceParam1Y, lSourceParam2Y);
        rw::math::vpu::Vector4 lParamMinZ = Min(lSourceParam1Z, lSourceParam2Z);
        rw::math::vpu::Vector4 lParamMaxZ = Max(lSourceParam1Z, lSourceParam2Z);

        rw::math::vpu::Mask4 lXLE = CompLessEqual(rw::math::vpu::GetVector4_Zero(), lParamMaxX);
        rw::math::vpu::Mask4 lYLE = CompLessEqual(rw::math::vpu::GetVector4_Zero(), lParamMaxY);
        rw::math::vpu::Mask4 lZLE = CompLessEqual(rw::math::vpu::GetVector4_Zero(), lParamMaxZ);
        rw::math::vpu::Mask4 lXGE = CompGreaterEqual(rw::math::vpu::GetVector4_One(), lParamMinX);
        rw::math::vpu::Mask4 lYGE = CompGreaterEqual(rw::math::vpu::GetVector4_One(), lParamMinY);
        rw::math::vpu::Mask4 lZGE = CompGreaterEqual(rw::math::vpu::GetVector4_One(), lParamMinZ);

        rw::math::vpu::VectorIntrinsic lXTrue = rw::math::vpl::VecAnd(lXLE.mV, lXGE.mV);
        rw::math::vpu::VectorIntrinsic lYTrue = rw::math::vpl::VecAnd(lYLE.mV, lYGE.mV);
        rw::math::vpu::VectorIntrinsic lZTrue = rw::math::vpl::VecAnd(lZLE.mV, lZGE.mV);

        rw::math::vpu::Mask4 lResult(rw::math::vpl::VecAnd(rw::math::vpl::VecAnd(lXTrue, lYTrue), lZTrue));
        return lResult;
    }
}

#endif // CGS_LINE_TESTS_H
