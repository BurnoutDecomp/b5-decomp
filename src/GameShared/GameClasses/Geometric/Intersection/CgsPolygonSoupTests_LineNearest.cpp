// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests_LineNearest.cpp
//
// The two single-sided line walkers of CgsPolygonSoupTests.cpp (DWARF :1661 .. :2650). PROVISIONAL SPLIT of that file.
// ============================================================================

#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"

#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupPoly.h"
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"   // CgsNumeric::NewtonRaphsonReciprocal
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4.h"
#include "rw/math/vpu/vector3_operation.h"
#include "BrnCommonTypes.h"   // Vector3 / Vector4

namespace CgsGeometric
{
    // ARTIST 0x8283B520, DWARF :967.
    inline rw::math::vpu::Mask4 IntersectLinePolySoupTriangleSingleSided4(
        Vector3 lT0Vert0, Vector3 lT0Vert1, Vector3 lT0Vert2, Vector3 lT1Vert0, Vector3 lT1Vert1, Vector3 lT1Vert2,
        Vector3 lT2Vert0, Vector3 lT2Vert1, Vector3 lT2Vert2, Vector3 lT3Vert0, Vector3 lT3Vert1, Vector3 lT3Vert2,
        Vector3 lLineStart, Vector3 lLineEnd,
        VecFloat& lOutT0Result, VecFloat& lOutT1Result, VecFloat& lOutT2Result, VecFloat& lOutT3Result)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lVert0X, lVert0Y, lVert0Z, lVert0W;
        VectorIntrinsic lVert1X, lVert1Y, lVert1Z, lVert1W;
        VectorIntrinsic lVert2X, lVert2Y, lVert2Z, lVert2W;
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lT0Vert0.mV, lT2Vert0.mV);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lT1Vert0.mV, lT3Vert0.mV);
            VectorIntrinsic temp2 = VecMergeLow_Word(lT0Vert0.mV, lT2Vert0.mV);
            VectorIntrinsic temp3 = VecMergeLow_Word(lT1Vert0.mV, lT3Vert0.mV);
            lVert0X = VecMergeHigh_Word(temp0, temp1);
            lVert0Y = VecMergeLow_Word(temp0, temp1);
            lVert0Z = VecMergeHigh_Word(temp2, temp3);
            lVert0W = VecMergeLow_Word(temp2, temp3);
        }
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lT0Vert1.mV, lT2Vert1.mV);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lT1Vert1.mV, lT3Vert1.mV);
            VectorIntrinsic temp2 = VecMergeLow_Word(lT0Vert1.mV, lT2Vert1.mV);
            VectorIntrinsic temp3 = VecMergeLow_Word(lT1Vert1.mV, lT3Vert1.mV);
            lVert1X = VecMergeHigh_Word(temp0, temp1);
            lVert1Y = VecMergeLow_Word(temp0, temp1);
            lVert1Z = VecMergeHigh_Word(temp2, temp3);
            lVert1W = VecMergeLow_Word(temp2, temp3);
        }
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lT0Vert2.mV, lT2Vert2.mV);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lT1Vert2.mV, lT3Vert2.mV);
            VectorIntrinsic temp2 = VecMergeLow_Word(lT0Vert2.mV, lT2Vert2.mV);
            VectorIntrinsic temp3 = VecMergeLow_Word(lT1Vert2.mV, lT3Vert2.mV);
            lVert2X = VecMergeHigh_Word(temp0, temp1);
            lVert2Y = VecMergeLow_Word(temp0, temp1);
            lVert2Z = VecMergeHigh_Word(temp2, temp3);
            lVert2W = VecMergeLow_Word(temp2, temp3);
        }

        VectorIntrinsic lLineStartX = VecSplat_Word<0>(lLineStart.mV);
        VectorIntrinsic lLineStartY = VecSplat_Word<1>(lLineStart.mV);
        VectorIntrinsic lLineStartZ = VecSplat_Word<2>(lLineStart.mV);
        VectorIntrinsic lLineEndX = VecSplat_Word<0>(lLineEnd.mV);
        VectorIntrinsic lLineEndY = VecSplat_Word<1>(lLineEnd.mV);
        VectorIntrinsic lLineEndZ = VecSplat_Word<2>(lLineEnd.mV);

        VectorIntrinsic lLineDirX = VecSub(lLineEndX, lLineStartX);
        VectorIntrinsic lLineDirY = VecSub(lLineEndY, lLineStartY);
        VectorIntrinsic lLineDirZ = VecSub(lLineEndZ, lLineStartZ);

        VectorIntrinsic lEdge0X, lEdge0Y, lEdge0Z, lEdge1X, lEdge1Y, lEdge1Z, lEdge2X, lEdge2Y, lEdge2Z;
        lEdge0X = VecSub(lVert1X, lVert0X);
        lEdge0Y = VecSub(lVert1Y, lVert0Y);
        lEdge0Z = VecSub(lVert1Z, lVert0Z);
        lEdge1X = VecSub(lVert2X, lVert1X);
        lEdge1Y = VecSub(lVert2Y, lVert1Y);
        lEdge1Z = VecSub(lVert2Z, lVert1Z);
        lEdge2X = VecSub(lVert0X, lVert2X);
        lEdge2Y = VecSub(lVert0Y, lVert2Y);
        lEdge2Z = VecSub(lVert0Z, lVert2Z);

        VectorIntrinsic lNormalX, lNormalY, lNormalZ;
        VectorIntrinsic lOut0X, lOut0Y, lOut0Z, lOut1X, lOut1Y, lOut1Z, lOut2X, lOut2Y, lOut2Z;
        {
            VectorIntrinsic lCrossX0 = VecMult(lEdge0Y, lEdge1Z);
            VectorIntrinsic lCrossY0 = VecMult(lEdge0Z, lEdge1X);
            VectorIntrinsic lCrossZ0 = VecMult(lEdge0X, lEdge1Y);
            lNormalX = VecNegMultSub(lEdge0Z, lEdge1Y, lCrossX0);
            lNormalY = VecNegMultSub(lEdge0X, lEdge1Z, lCrossY0);
            lNormalZ = VecNegMultSub(lEdge0Y, lEdge1X, lCrossZ0);
        }
        {
            VectorIntrinsic lCrossX0 = VecMult(lEdge0Y, lNormalZ);
            VectorIntrinsic lCrossY0 = VecMult(lEdge0Z, lNormalX);
            VectorIntrinsic lCrossZ0 = VecMult(lEdge0X, lNormalY);
            lOut0X = VecNegMultSub(lEdge0Z, lNormalY, lCrossX0);
            lOut0Y = VecNegMultSub(lEdge0X, lNormalZ, lCrossY0);
            lOut0Z = VecNegMultSub(lEdge0Y, lNormalX, lCrossZ0);
        }
        {
            VectorIntrinsic lCrossX0 = VecMult(lEdge1Y, lNormalZ);
            VectorIntrinsic lCrossY0 = VecMult(lEdge1Z, lNormalX);
            VectorIntrinsic lCrossZ0 = VecMult(lEdge1X, lNormalY);
            lOut1X = VecNegMultSub(lEdge1Z, lNormalY, lCrossX0);
            lOut1Y = VecNegMultSub(lEdge1X, lNormalZ, lCrossY0);
            lOut1Z = VecNegMultSub(lEdge1Y, lNormalX, lCrossZ0);
        }
        {
            VectorIntrinsic lCrossX0 = VecMult(lEdge2Y, lNormalZ);
            VectorIntrinsic lCrossY0 = VecMult(lEdge2Z, lNormalX);
            VectorIntrinsic lCrossZ0 = VecMult(lEdge2X, lNormalY);
            lOut2X = VecNegMultSub(lEdge2Z, lNormalY, lCrossX0);
            lOut2Y = VecNegMultSub(lEdge2X, lNormalZ, lCrossY0);
            lOut2Z = VecNegMultSub(lEdge2Y, lNormalX, lCrossZ0);
        }

        VectorIntrinsic lTriPlaneOffset, lStartPlaneOffset, lEndPlaneOffset, lPlaneLength, lParam, lFaceProduct;
        {
            VectorIntrinsic lDP0 = VecMult(lLineDirX, lNormalX);
            VectorIntrinsic lDP1 = VecMultAdd(lLineDirY, lNormalY, lDP0);
            lFaceProduct = VecMultAdd(lLineDirZ, lNormalZ, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lLineEndX, lNormalX);
            VectorIntrinsic lDP1 = VecMultAdd(lLineEndY, lNormalY, lDP0);
            lEndPlaneOffset = VecMultAdd(lLineEndZ, lNormalZ, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lLineStartX, lNormalX);
            VectorIntrinsic lDP1 = VecMultAdd(lLineStartY, lNormalY, lDP0);
            lStartPlaneOffset = VecMultAdd(lLineStartZ, lNormalZ, lDP1);
        }
        {
            VectorIntrinsic lDP0 = VecMult(lVert0X, lNormalX);
            VectorIntrinsic lDP1 = VecMultAdd(lVert0Y, lNormalY, lDP0);
            lTriPlaneOffset = VecMultAdd(lVert0Z, lNormalZ, lDP1);
        }

        lPlaneLength = VecSub(lEndPlaneOffset, lStartPlaneOffset);
        lParam = VecMult(VecSub(lTriPlaneOffset, lStartPlaneOffset), CgsNumeric::NewtonRaphsonReciprocal(lPlaneLength));

        VectorIntrinsic lLineX, lLineY, lLineZ;
        VectorIntrinsic lPositionX, lPositionY, lPositionZ;
        lLineX = VecMult(lLineDirX, lParam);
        lLineY = VecMult(lLineDirY, lParam);
        lLineZ = VecMult(lLineDirZ, lParam);
        lPositionX = VecAdd(lLineStartX, lLineX);
        lPositionY = VecAdd(lLineStartY, lLineY);
        lPositionZ = VecAdd(lLineStartZ, lLineZ);

        VectorIntrinsic lVert0OffsetX, lVert0OffsetY, lVert0OffsetZ, lrU;
        lVert0OffsetX = VecSub(lPositionX, lVert0X);
        lVert0OffsetY = VecSub(lPositionY, lVert0Y);
        lVert0OffsetZ = VecSub(lPositionZ, lVert0Z);
        {
            VectorIntrinsic lDP0 = VecMult(lVert0OffsetX, lOut0X);
            VectorIntrinsic lDP1 = VecMultAdd(lVert0OffsetY, lOut0Y, lDP0);
            lrU = VecMultAdd(lVert0OffsetZ, lOut0Z, lDP1);
        }

        VectorIntrinsic lVert1OffsetX, lVert1OffsetY, lVert1OffsetZ, lrV;
        lVert1OffsetX = VecSub(lPositionX, lVert1X);
        lVert1OffsetY = VecSub(lPositionY, lVert1Y);
        lVert1OffsetZ = VecSub(lPositionZ, lVert1Z);
        {
            VectorIntrinsic lDP0 = VecMult(lVert1OffsetX, lOut1X);
            VectorIntrinsic lDP1 = VecMultAdd(lVert1OffsetY, lOut1Y, lDP0);
            lrV = VecMultAdd(lVert1OffsetZ, lOut1Z, lDP1);
        }

        VectorIntrinsic lVert2OffsetX, lVert2OffsetY, lVert2OffsetZ, lrW;
        lVert2OffsetX = VecSub(lPositionX, lVert2X);
        lVert2OffsetY = VecSub(lPositionY, lVert2Y);
        lVert2OffsetZ = VecSub(lPositionZ, lVert2Z);
        {
            VectorIntrinsic lDP0 = VecMult(lVert2OffsetX, lOut2X);
            VectorIntrinsic lDP1 = VecMultAdd(lVert2OffsetY, lOut2Y, lDP0);
            lrW = VecMultAdd(lVert2OffsetZ, lOut2Z, lDP1);
        }

        lOutT0Result = VecFloat(VecSplat_Word<0>(lParam));
        lOutT1Result = VecFloat(VecSplat_Word<1>(lParam));
        lOutT2Result = VecFloat(VecSplat_Word<2>(lParam));
        lOutT3Result = VecFloat(VecSplat_Word<3>(lParam));

        VectorIntrinsic lUNegative = VecCompLessEqual(lrU, VecGetZero());
        VectorIntrinsic lVNegative = VecCompLessEqual(lrV, VecGetZero());
        VectorIntrinsic lWNegative = VecCompLessEqual(lrW, VecGetZero());
        VectorIntrinsic lAllNegative = VecAnd(lUNegative, VecAnd(lVNegative, lWNegative));
        VectorIntrinsic lAnyNegative = VecOr(lUNegative, VecOr(lVNegative, lWNegative));
        VectorIntrinsic lAllPositive = VecNor(lAnyNegative, lAnyNegative);
        VectorIntrinsic lCorrectSide = VecCompLessEqual(lFaceProduct, VecGetZero());
        VectorIntrinsic lRayIntersects = VecAnd(VecOr(lAllNegative, lAllPositive), lCorrectSide);

        VectorIntrinsic lParallel = VecCompEqual(lPlaneLength, VecGetZero());
        VectorIntrinsic lNoneParallel = VecNor(lParallel, lParallel);

        VectorIntrinsic lLinePlaneIntersects = VecAnd(VecCompGreaterEqual(lParam, VecGetZero()), VecCompLessEqual(lParam, VecGetOne()));

        rw::math::vpu::Mask4 lResult(VecAnd(VecAnd(lRayIntersects, lNoneParallel), lLinePlaneIntersects));
        return lResult;
    }

    // DWARF :1183: each quad is the triangles 0-1-2 and 3-2-1.
    inline rw::math::vpu::Mask4 IntersectLinePolySoupQuadSingleSided2(
        Vector3 lQuad0Vertex0, Vector3 lQuad0Vertex1, Vector3 lQuad0Vertex2, Vector3 lQuad0Vertex3,
        Vector3 lQuad1Vertex0, Vector3 lQuad1Vertex1, Vector3 lQuad1Vertex2, Vector3 lQuad1Vertex3,
        Vector3 lLineStart, Vector3 lLineEnd,
        VecFloat& lOutT0Result, VecFloat& lOutT1Result, VecFloat& lOutT2Result, VecFloat& lOutT3Result)
    {
        return IntersectLinePolySoupTriangleSingleSided4(lQuad0Vertex0, lQuad0Vertex1, lQuad0Vertex2,
                                                         lQuad0Vertex3, lQuad0Vertex2, lQuad0Vertex1,
                                                         lQuad1Vertex0, lQuad1Vertex1, lQuad1Vertex2,
                                                         lQuad1Vertex3, lQuad1Vertex2, lQuad1Vertex1,
                                                         lLineStart, lLineEnd,
                                                         lOutT0Result, lOutT1Result, lOutT2Result, lOutT3Result);
    }

    // DWARF :1661: keeps the nearer of the current hit and the new one.
    inline void IntersectLinePolygonSoupNearestUpdateOutputValues(rw::math::vpu::VectorIntrinsicInParam lNewTriangleVertex0,
                                                                  rw::math::vpu::VectorIntrinsicInParam lNewTriangleVertex1,
                                                                  rw::math::vpu::VectorIntrinsicInParam lNewTriangleVertex2,
                                                                  rw::math::vpu::VectorIntrinsicInParam lNewParam,
                                                                  rw::math::vpu::VectorIntrinsicInParam lNewSurfaceTag,
                                                                  rw::math::vpu::VectorIntrinsic& lCurrentTriangleVertex0,
                                                                  rw::math::vpu::VectorIntrinsic& lCurrentTriangleVertex1,
                                                                  rw::math::vpu::VectorIntrinsic& lCurrentTriangleVertex2,
                                                                  rw::math::vpu::VectorIntrinsic& lCurrentParam,
                                                                  rw::math::vpu::VectorIntrinsic& lCurrentSurfaceTag)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lUseNewValue = VecAnd(VecCompGreaterEqual(lNewParam, VecGetZero()), VecCompLessEqual(lNewParam, lCurrentParam));

        lCurrentTriangleVertex0 = VecSelect(lCurrentTriangleVertex0, lNewTriangleVertex0, lUseNewValue);
        lCurrentTriangleVertex1 = VecSelect(lCurrentTriangleVertex1, lNewTriangleVertex1, lUseNewValue);
        lCurrentTriangleVertex2 = VecSelect(lCurrentTriangleVertex2, lNewTriangleVertex2, lUseNewValue);
        lCurrentParam = VecSelect(lCurrentParam, lNewParam, lUseNewValue);
        lCurrentSurfaceTag = VecSelect(lCurrentSurfaceTag, lNewSurfaceTag, lUseNewValue);
    }

    // ARTIST 0x8283BC98, DWARF :1691. The result is filled whether or not the line hits (a miss leaves the parameter at 2).
    rw::math::vpu::MaskScalar IntersectLinePolygonSoupNearestSingleSided(const PolygonSoup& lPolygonSoup, Vector3 lLineStart, Vector3 lLineEnd,
                                                                         IntersectLinePolygonSoupResult* lpResult)
    {
        using rw::math::vpu::GetVecFloat_Two;
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::Mask4;
        using rw::math::vpu::MaskScalar;
        using rw::math::vpu::VectorIntrinsic;
        using rw::math::vpl::VecCompLessEqual;
        using rw::math::vpl::VecGetOne;
        using rw::math::vpl::VecGetTwo;
        using rw::math::vpl::VecGetZero;
        using rw::math::vpl::VecSelect;
        using rw::math::vpl::VecSplat_Word;
        using rw::math::vpl::VecStoreLeftAligned;

        u16 luTriIndex, luQuad2Index, luTri4Index;

        VecFloat lT0Result;
        VecFloat lT1Result;
        VecFloat lT2Result;
        VecFloat lT3Result;

        Vector3 lOutTriangleVertex0(GetVecFloat_Zero().mV);
        Vector3 lOutTriangleVertex1(GetVecFloat_Zero().mV);
        Vector3 lOutTriangleVertex2(GetVecFloat_Zero().mV);
        Vector3 lOutPosition;
        VecFloat lOutParam = GetVecFloat_Two();
        VectorIntrinsic lOutSurfaceTag = VecGetZero();

        // DWARF :1714: neither is read; the result is the comparison at the end.
        MaskScalar lTrueResult(rw::math::vpl::VecNor(VecGetZero(), VecGetZero()));
        MaskScalar lFalseResult(VecGetZero());

        u16 luQuadCount = lPolygonSoup.GetNumQuads();
        u16 luTriCount = lPolygonSoup.GetNumTriangles();
        u16 luQuad2Count = luQuadCount / 2;
        u16 luTri4Count = luTriCount / 4;
        u16 luQuadRemaining = luQuadCount - luQuad2Count * 2;
        u16 luTriRemaining = luTriCount - luTri4Count * 4;

        Vector3 laVectors[256];
        UnpackPolygonSoupVertices(laVectors, lPolygonSoup);

        const PolygonSoupPoly* lpPoly = reinterpret_cast<const PolygonSoupPoly*>(lPolygonSoup.GetPolygon(0));

        for (luQuad2Index = 0; luQuad2Index < luQuad2Count; luQuad2Index++)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lQ0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lQ0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            Vector3 lQ0V3 = laVectors[lpPoly->GetVertexIndex(3)];
            VectorIntrinsic luQ0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lQ1V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lQ1V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lQ1V2 = laVectors[lpPoly->GetVertexIndex(2)];
            Vector3 lQ1V3 = laVectors[lpPoly->GetVertexIndex(3)];
            VectorIntrinsic luQ1Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask;
            lMask = IntersectLinePolySoupQuadSingleSided2(lQ0V0, lQ0V1, lQ0V2, lQ0V3, lQ1V0, lQ1V1, lQ1V2, lQ1V3,
                                                                lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            VectorIntrinsic lNewParam, lNewPassed;
            lNewPassed = VecSplat_Word<0>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT0Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lNewParam, luQ0Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<1>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT1Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lQ0V3.mV, lQ0V2.mV, lQ0V1.mV, lNewParam, luQ0Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<2>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT2Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lQ1V0.mV, lQ1V1.mV, lQ1V2.mV, lNewParam, luQ1Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<3>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT3Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lQ1V3.mV, lQ1V2.mV, lQ1V1.mV, lNewParam, luQ1Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
        }

        if (luQuadRemaining)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lQ0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lQ0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            Vector3 lQ0V3 = laVectors[lpPoly->GetVertexIndex(3)];
            VectorIntrinsic luQ0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask;
            lMask = IntersectLinePolySoupQuadSingleSided2(lQ0V0, lQ0V1, lQ0V2, lQ0V3, lQ0V0, lQ0V1, lQ0V2, lQ0V3,
                                                                lLineStart, lLineEnd, lT0Result, lT1Result, lT1Result, lT1Result);

            VectorIntrinsic lNewParam, lNewPassed;
            lNewPassed = VecSplat_Word<0>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT0Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lNewParam, luQ0Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<1>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT1Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lQ0V3.mV, lQ0V2.mV, lQ0V1.mV, lNewParam, luQ0Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
        }

        for (luTri4Index = 0; luTri4Index < luTri4Count; luTri4Index++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lT1V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT1V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT1V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT1Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lT2V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT2V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT2V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT2Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lT3V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT3V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT3V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT3Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask;
            lMask = IntersectLinePolySoupTriangleSingleSided4(lT0V0, lT0V1, lT0V2, lT1V0, lT1V1, lT1V2, lT2V0, lT2V1, lT2V2, lT3V0, lT3V1, lT3V2,
                                                                    lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            VectorIntrinsic lNewParam, lNewPassed;
            lNewPassed = VecSplat_Word<0>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT0Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lT0V0.mV, lT0V1.mV, lT0V2.mV, lNewParam, luT0Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<1>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT1Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lT1V0.mV, lT1V1.mV, lT1V2.mV, lNewParam, luT1Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<2>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT2Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lT2V0.mV, lT2V1.mV, lT2V2.mV, lNewParam, luT2Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
            lNewPassed = VecSplat_Word<3>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT3Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lT3V0.mV, lT3V1.mV, lT3V2.mV, lNewParam, luT3Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
        }

        for (luTriIndex = 0; luTriIndex < luTriRemaining; luTriIndex++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask;
            lMask = IntersectLinePolySoupTriangleSingleSided4(lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2,
                                                                    lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            VectorIntrinsic lNewParam, lNewPassed;
            lNewPassed = VecSplat_Word<0>(lMask.mV);
            lNewParam = VecSelect(VecGetTwo(), lT0Result.mV, lNewPassed);
            IntersectLinePolygonSoupNearestUpdateOutputValues(lT0V0.mV, lT0V1.mV, lT0V2.mV, lNewParam, luT0Flags,
                                                              lOutTriangleVertex0.mV, lOutTriangleVertex1.mV, lOutTriangleVertex2.mV, lOutParam.mV, lOutSurfaceTag);
        }

        lOutPosition = lLineStart + (lLineEnd - lLineStart) * lOutParam;

        lpResult->mTriangleVertices[0] = lOutTriangleVertex0;
        lpResult->mTriangleVertices[1] = lOutTriangleVertex1;
        lpResult->mTriangleVertices[2] = lOutTriangleVertex2;
        lpResult->mTriangleNormal = Normalize(Cross(lOutTriangleVertex1 - lOutTriangleVertex0, lOutTriangleVertex2 - lOutTriangleVertex1));
        lpResult->mParam = lOutParam;
        lpResult->mPosition = lOutPosition;
        VecStoreLeftAligned(lOutSurfaceTag, &lpResult->muSurfaceTag, 0);

        MaskScalar lResult(VecSplat_Word<0>(VecCompLessEqual(lOutParam.mV, VecGetOne())));
        return lResult;
    }

    // ARTIST 0x8283C598, DWARF :2238: every triangle the line hits, up to liMaxResults.
    s32 IntersectLinePolygonSoupSingleSided(const PolygonSoup& lPolygonSoup, Vector3 lLineStart, Vector3 lLineEnd,
                                            IntersectLinePolygonSoupResult* lpResultBuffer, s32 liMaxResults)
    {
        using rw::math::vpu::Mask4;
        using rw::math::vpu::VectorIntrinsic;
        using rw::math::vpl::VecStoreLeftAligned;

        u16 luTriIndex, luQuad2Index, luTri4Index;
        s32 liNumResults = 0;
        IntersectLinePolygonSoupResult* lpResult = lpResultBuffer;

        VecFloat lT0Result;
        VecFloat lT1Result;
        VecFloat lT2Result;
        VecFloat lT3Result;

        u16 luQuadCount = lPolygonSoup.GetNumQuads();
        u16 luTriCount = lPolygonSoup.GetNumTriangles();
        u16 luQuad2Count = luQuadCount / 2;
        u16 luTri4Count = luTriCount / 4;
        u16 luQuadRemaining = luQuadCount - luQuad2Count * 2;
        u16 luTriRemaining = luTriCount - luTri4Count * 4;

        Vector3 laVectors[256];
        UnpackPolygonSoupVertices(laVectors, lPolygonSoup);

        const PolygonSoupPoly* lpPoly = reinterpret_cast<const PolygonSoupPoly*>(lPolygonSoup.GetPolygon(0));

        for (luQuad2Index = 0; luQuad2Index < luQuad2Count; luQuad2Index++)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lQ0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lQ0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            Vector3 lQ0V3 = laVectors[lpPoly->GetVertexIndex(3)];
            VectorIntrinsic luQ0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lQ1V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lQ1V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lQ1V2 = laVectors[lpPoly->GetVertexIndex(2)];
            Vector3 lQ1V3 = laVectors[lpPoly->GetVertexIndex(3)];
            VectorIntrinsic luQ1Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupQuadSingleSided2(lQ0V0, lQ0V1, lQ0V2, lQ0V3, lQ1V0, lQ1V1, lQ1V2, lQ1V3,
                                                                lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            if (lMask.GetX().GetBool())
            {
                lpResult->mTriangleVertices[0] = lQ0V0;
                lpResult->mTriangleVertices[1] = lQ0V1;
                lpResult->mTriangleVertices[2] = lQ0V2;
                lpResult->mTriangleNormal = Normalize(Cross(lQ0V1 - lQ0V0, lQ0V2 - lQ0V1));
                lpResult->mParam = lT0Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT0Result;
                VecStoreLeftAligned(luQ0Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetY().GetBool())
            {
                lpResult->mTriangleVertices[0] = lQ0V3;
                lpResult->mTriangleVertices[1] = lQ0V2;
                lpResult->mTriangleVertices[2] = lQ0V1;
                lpResult->mTriangleNormal = Normalize(Cross(lQ0V2 - lQ0V3, lQ0V1 - lQ0V2));
                lpResult->mParam = lT1Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT1Result;
                VecStoreLeftAligned(luQ0Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetZ().GetBool())
            {
                lpResult->mTriangleVertices[0] = lQ1V0;
                lpResult->mTriangleVertices[1] = lQ1V1;
                lpResult->mTriangleVertices[2] = lQ1V2;
                lpResult->mTriangleNormal = Normalize(Cross(lQ1V1 - lQ1V0, lQ1V2 - lQ1V1));
                lpResult->mParam = lT2Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT2Result;
                VecStoreLeftAligned(luQ1Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetW().GetBool())
            {
                lpResult->mTriangleVertices[0] = lQ1V3;
                lpResult->mTriangleVertices[1] = lQ1V2;
                lpResult->mTriangleVertices[2] = lQ1V1;
                lpResult->mTriangleNormal = Normalize(Cross(lQ1V2 - lQ1V3, lQ1V1 - lQ1V2));
                lpResult->mParam = lT3Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT3Result;
                VecStoreLeftAligned(luQ1Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
        }

        if (luQuadRemaining)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lQ0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lQ0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            Vector3 lQ0V3 = laVectors[lpPoly->GetVertexIndex(3)];
            VectorIntrinsic luQ0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupQuadSingleSided2(lQ0V0, lQ0V1, lQ0V2, lQ0V3, lQ0V0, lQ0V1, lQ0V2, lQ0V3,
                                                                lLineStart, lLineEnd, lT0Result, lT1Result, lT1Result, lT1Result);

            if (lMask.GetX().GetBool())
            {
                lpResult->mTriangleVertices[0] = lQ0V0;
                lpResult->mTriangleVertices[1] = lQ0V1;
                lpResult->mTriangleVertices[2] = lQ0V2;
                lpResult->mTriangleNormal = Normalize(Cross(lQ0V1 - lQ0V0, lQ0V2 - lQ0V1));
                lpResult->mParam = lT0Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT0Result;
                VecStoreLeftAligned(luQ0Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetY().GetBool())
            {
                lpResult->mTriangleVertices[0] = lQ0V3;
                lpResult->mTriangleVertices[1] = lQ0V2;
                lpResult->mTriangleVertices[2] = lQ0V1;
                lpResult->mTriangleNormal = Normalize(Cross(lQ0V2 - lQ0V3, lQ0V1 - lQ0V2));
                lpResult->mParam = lT1Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT1Result;
                VecStoreLeftAligned(luQ0Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
        }

        for (luTri4Index = 0; luTri4Index < luTri4Count; luTri4Index++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lT1V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT1V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT1V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT1Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lT2V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT2V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT2V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT2Flags = lpPoly->LoadTag();
            ++lpPoly;

            Vector3 lT3V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT3V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT3V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT3Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupTriangleSingleSided4(lT0V0, lT0V1, lT0V2, lT1V0, lT1V1, lT1V2, lT2V0, lT2V1, lT2V2, lT3V0, lT3V1, lT3V2,
                                                                    lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            if (lMask.GetX().GetBool())
            {
                lpResult->mTriangleVertices[0] = lT0V0;
                lpResult->mTriangleVertices[1] = lT0V1;
                lpResult->mTriangleVertices[2] = lT0V2;
                lpResult->mTriangleNormal = Normalize(Cross(lT0V1 - lT0V0, lT0V2 - lT0V1));
                lpResult->mParam = lT0Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT0Result;
                VecStoreLeftAligned(luT0Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetY().GetBool())
            {
                lpResult->mTriangleVertices[0] = lT1V0;
                lpResult->mTriangleVertices[1] = lT1V1;
                lpResult->mTriangleVertices[2] = lT1V2;
                lpResult->mTriangleNormal = Normalize(Cross(lT1V1 - lT1V0, lT1V2 - lT1V1));
                lpResult->mParam = lT1Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT1Result;
                VecStoreLeftAligned(luT1Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetZ().GetBool())
            {
                lpResult->mTriangleVertices[0] = lT2V0;
                lpResult->mTriangleVertices[1] = lT2V1;
                lpResult->mTriangleVertices[2] = lT2V2;
                lpResult->mTriangleNormal = Normalize(Cross(lT2V1 - lT2V0, lT2V2 - lT2V1));
                lpResult->mParam = lT2Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT2Result;
                VecStoreLeftAligned(luT2Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
            if (lMask.GetW().GetBool())
            {
                lpResult->mTriangleVertices[0] = lT3V0;
                lpResult->mTriangleVertices[1] = lT3V1;
                lpResult->mTriangleVertices[2] = lT3V2;
                lpResult->mTriangleNormal = Normalize(Cross(lT3V1 - lT3V0, lT3V2 - lT3V1));
                lpResult->mParam = lT3Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT3Result;
                VecStoreLeftAligned(luT3Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
        }

        for (luTriIndex = 0; luTriIndex < luTriRemaining; luTriIndex++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->GetVertexIndex(0)];
            Vector3 lT0V1 = laVectors[lpPoly->GetVertexIndex(1)];
            Vector3 lT0V2 = laVectors[lpPoly->GetVertexIndex(2)];
            VectorIntrinsic luT0Flags = lpPoly->LoadTag();
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupTriangleSingleSided4(lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2,
                                                                    lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            if (lMask.GetX().GetBool())
            {
                lpResult->mTriangleVertices[0] = lT0V0;
                lpResult->mTriangleVertices[1] = lT0V1;
                lpResult->mTriangleVertices[2] = lT0V2;
                lpResult->mTriangleNormal = Normalize(Cross(lT0V1 - lT0V0, lT0V2 - lT0V1));
                lpResult->mParam = lT0Result;
                lpResult->mPosition = lLineStart + (lLineEnd - lLineStart) * lT0Result;
                VecStoreLeftAligned(luT0Flags, &lpResult->muSurfaceTag, 0);

                ++lpResult;
                ++liNumResults;

                if (liNumResults >= liMaxResults)
                {
                    return liNumResults;
                }
            }
        }

        return liNumResults;
    }
}
