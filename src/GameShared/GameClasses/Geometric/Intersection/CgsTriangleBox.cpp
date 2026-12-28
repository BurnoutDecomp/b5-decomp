#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleBox.h"

#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle.h"
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/include/rw/math/vpu/mask3_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/vpu/vector3_operation.h"

// ============================================================================
// Triangle against box clipping, ARTIST 0x82839D30, 0x82839EC0, 0x8283FF90, 0x82840210 and 0x828406D0.
// Locals, helpers and statement order are DWARF's (CgsTriangleBox.cpp:43-1040) and the PS3 line table's.
// The two members of the BT structs and AddIfValid are expanded where they are used, except TriangleData::Construct.
// ============================================================================

namespace CgsGeometric
{
    namespace
    {
        const char* const klpTriangleBoxOriginalFile =
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\Intersection/CgsTriangleBox.cpp";
    }

    const s32 KI_MAX_CLIPPED_TRI_POINTS = 32;            // DWARF :39
    const s32 KI_MAX_INTERMEDIATE_CLIPPED_POINTS = 18;   // DWARF :40

    namespace BT
    {
        // ARTIST 0x82839D30; DWARF :64, in the struct: ClipTriWithAABB keeps its vertices in v125..v127 over the call (0x82840238..0x82840250).
        inline void TriangleData::Construct(Vector3 lVert0, Vector3 lVert1, Vector3 lVert2)
        {
            mVertex0 = lVert0;
            mVertex1 = lVert1;
            mVertex2 = lVert2;
            mEdge01 = lVert1 - lVert0;
            mEdge12 = lVert2 - lVert1;
            mEdge20 = lVert0 - lVert2;
            mNormal = Normalize(Cross(mEdge01, mEdge12));
            mOuter01 = Normalize(Cross(mEdge01, mNormal));
            mOuter12 = Normalize(Cross(mEdge12, mNormal));
            mOuter20 = Normalize(Cross(mEdge20, mNormal));
            mPlaneOffset = Dot(mVertex0, mNormal);
        }
    }

    // ARTIST 0x82839EC0; DWARF :621.
    rw::math::vpu::MaskScalar ClipBoxEdgeAgainstTriangle(const BT::TriangleData&  lTriangleData,
                                                         const BT::BoxVertexData& lLineStartVertex,
                                                         const BT::BoxVertexData& lLineEndVertex,
                                                         Vector3&                 lPoint)
    {
        using rw::math::vpu::MaskScalar;
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::GetVecFloat_One;

        const Vector3 lVert0 = lTriangleData.mVertex0;
        const Vector3 lVert1 = lTriangleData.mVertex1;
        const Vector3 lVert2 = lTriangleData.mVertex2;
        const Vector3 lEdge0 = lTriangleData.mEdge01;
        const Vector3 lEdge1 = lTriangleData.mEdge12;
        const Vector3 lEdge2 = lTriangleData.mEdge20;
        const Vector3 lNormal = lTriangleData.mNormal;
        const Vector3 lOut0 = lTriangleData.mOuter01;
        const Vector3 lOut1 = lTriangleData.mOuter12;
        const Vector3 lOut2 = lTriangleData.mOuter20;
        const VecFloat lTriPlaneOffset = lTriangleData.mPlaneOffset;

        const Vector3 lLineStart = lLineStartVertex.mPosition;
        const Vector3 lLineEnd = lLineEndVertex.mPosition;
        const VecFloat lStartPlaneOffset = lLineStartVertex.mPlaneOffset;
        const VecFloat lEndPlaneOffset = lLineEndVertex.mPlaneOffset;
        const VecFloat lStartTriOffset = lLineStartVertex.mPlaneOffsetFromTriangle;

        const VecFloat lPlaneLength = lEndPlaneOffset - lStartPlaneOffset;
        const VecFloat lParam = lStartTriOffset / lPlaneLength;
        const Vector3 lPosition = lLineStart + (lLineEnd - lLineStart) * lParam;

        const VecFloat lrU = Dot(lPosition - lVert0, lOut0);
        const VecFloat lrV = Dot(lPosition - lVert1, lOut1);
        const VecFloat lrW = Dot(lPosition - lVert2, lOut2);

        const MaskScalar lAllPositive = And(And(CompLessThan(GetVecFloat_Zero(), lrU), CompLessThan(GetVecFloat_Zero(), lrV)), CompLessThan(GetVecFloat_Zero(), lrW));
        const MaskScalar lAllNegative = And(And(CompGreaterEqual(GetVecFloat_Zero(), lrU), CompGreaterEqual(GetVecFloat_Zero(), lrV)), CompGreaterEqual(GetVecFloat_Zero(), lrW));
        // DWARF's call list has operator+ twice, so the point is the interpolation again and not lPosition; the compiler joins
        // the two (ARTIST 0x82839EC0 computes it once).
        lPoint = lLineStart + (lLineEnd - lLineStart) * lParam;
        const MaskScalar lRayIntersects = Or(lAllPositive, lAllNegative);
        const MaskScalar lNoneParallel = CompNotEqual(lPlaneLength, GetVecFloat_Zero());
        const MaskScalar lLinePlaneIntersects = And(CompGreaterEqual(lParam, GetVecFloat_Zero()),
                                                    CompLessEqual(lParam, GetVecFloat_One()));
        const MaskScalar lResult = And(And(lRayIntersects, lNoneParallel), lLinePlaneIntersects);
        return lResult;
    }

    // DWARF :706, expanded at each of ClipTriEdgeAgainstBox's six candidates: the new point goes to the first free result.
    inline void AddIfValid(rw::math::vpu::MaskScalar& lResult0Valid, rw::math::vpu::MaskScalar& lResult1Valid,
                           Vector3& lResult0, Vector3& lResult1,
                           rw::math::vpu::MaskScalar lNewResultValid, Vector3 lNewResult)
    {
        using rw::math::vpu::MaskScalar;

        const MaskScalar lSelect0 = And(Not(lResult0Valid), lNewResultValid);
        const MaskScalar lSelect1 = And(And(Not(lSelect0), Not(lResult1Valid)), lNewResultValid);
        lResult0 = Select(lSelect0, lNewResult, lResult0);
        lResult1 = Select(lSelect1, lNewResult, lResult1);
        lResult0Valid = Or(lResult0Valid, lSelect0);
        lResult1Valid = Or(lResult1Valid, lSelect1);
    }

    // ARTIST 0x8283FF90; DWARF :754.
    void ClipTriEdgeAgainstBox(Vector3* const                  lpaDest,
                               rw::math::vpu::MaskScalar* const lpaDestValid,
                               const AxisAlignedBox&            lBox,
                               Vector3                          lLineStart,
                               Vector3                          lLineEnd)
    {
        using rw::math::vpu::MaskScalar;
        using rw::math::vpu::Mask3;
        using rw::math::vpu::GetVector3_Zero;
        using rw::math::vpu::GetVector3_One;

        Mask3 lLE, lGE, lSourceParam0InRange, lSourceParam1InRange;
        Mask3 lX0InRange, lX1InRange, lY0InRange, lY1InRange, lZ0InRange, lZ1InRange;
        MaskScalar lValid;

        MaskScalar lGotResult0 = MaskScalar(false);
        MaskScalar lGotResult1 = MaskScalar(false);
        Vector3 lResult0, lResult1;
        lResult0.SetZero();
        lResult1.SetZero();

        const Vector3 lLineReciprocal = CgsNumeric::NewtonRaphsonReciprocal3(lLineEnd - lLineStart);

        const Vector3 lInf = lBox.GetMin();
        const Vector3 lSup = lBox.GetMax();
        const Vector3 lDisplacement = lLineEnd - lLineStart;

        const Vector3 lSourceParam0 = lLineReciprocal * (lSup - lLineStart);
        const Vector3 lSourceParam1 = lLineReciprocal * (lInf - lLineStart);

        lGE = CompGreaterEqual(GetVector3_One(), lSourceParam0);
        lLE = CompLessEqual(GetVector3_Zero(), lSourceParam0);
        lSourceParam0InRange = And(lGE, lLE);
        lGE = CompGreaterEqual(GetVector3_One(), lSourceParam1);
        lLE = CompLessEqual(GetVector3_Zero(), lSourceParam1);
        lSourceParam1InRange = And(lGE, lLE);

        const Vector3 lX0Pos = lLineStart + lDisplacement * lSourceParam0.GetX();
        const Vector3 lX1Pos = lLineStart + lDisplacement * lSourceParam1.GetX();
        const Vector3 lY0Pos = lLineStart + lDisplacement * lSourceParam0.GetY();
        const Vector3 lY1Pos = lLineStart + lDisplacement * lSourceParam1.GetY();
        const Vector3 lZ0Pos = lLineStart + lDisplacement * lSourceParam0.GetZ();
        const Vector3 lZ1Pos = lLineStart + lDisplacement * lSourceParam1.GetZ();

        lGE = CompGreaterEqual(lX0Pos, lInf);
        lLE = CompLessEqual(lX0Pos, lSup);
        lX0InRange = And(lGE, lLE);
        lValid = And(lSourceParam0InRange.GetX(), And(lX0InRange.GetY(), lX0InRange.GetZ()));
        AddIfValid(lGotResult0, lGotResult1, lResult0, lResult1, lValid, lX0Pos);

        lGE = CompGreaterEqual(lX1Pos, lInf);
        lLE = CompLessEqual(lX1Pos, lSup);
        lX1InRange = And(lGE, lLE);
        lValid = And(lSourceParam1InRange.GetX(), And(lX1InRange.GetY(), lX1InRange.GetZ()));
        AddIfValid(lGotResult0, lGotResult1, lResult0, lResult1, lValid, lX1Pos);

        lGE = CompGreaterEqual(lY0Pos, lInf);
        lLE = CompLessEqual(lY0Pos, lSup);
        lY0InRange = And(lGE, lLE);
        lValid = And(lSourceParam0InRange.GetY(), And(lY0InRange.GetX(), lY0InRange.GetZ()));
        AddIfValid(lGotResult0, lGotResult1, lResult0, lResult1, lValid, lY0Pos);

        lGE = CompGreaterEqual(lY1Pos, lInf);
        lLE = CompLessEqual(lY1Pos, lSup);
        lY1InRange = And(lGE, lLE);
        lValid = And(lSourceParam1InRange.GetY(), And(lY1InRange.GetX(), lY1InRange.GetZ()));
        AddIfValid(lGotResult0, lGotResult1, lResult0, lResult1, lValid, lY1Pos);

        lGE = CompGreaterEqual(lZ0Pos, lInf);
        lLE = CompLessEqual(lZ0Pos, lSup);
        lZ0InRange = And(lGE, lLE);
        lValid = And(lSourceParam0InRange.GetZ(), And(lZ0InRange.GetX(), lZ0InRange.GetY()));
        AddIfValid(lGotResult0, lGotResult1, lResult0, lResult1, lValid, lZ0Pos);

        lGE = CompGreaterEqual(lZ1Pos, lInf);
        lLE = CompLessEqual(lZ1Pos, lSup);
        lZ1InRange = And(lGE, lLE);
        lValid = And(lSourceParam1InRange.GetZ(), And(lZ1InRange.GetX(), lZ1InRange.GetY()));
        AddIfValid(lGotResult0, lGotResult1, lResult0, lResult1, lValid, lZ1Pos);

        lpaDest[0] = lResult0;
        lpaDest[1] = lResult1;
        lpaDestValid[0] = lGotResult0;
        lpaDestValid[1] = lGotResult1;
    }

    // ARTIST 0x82840210; DWARF :886. Twelve box edges against the triangle, then its three edges against the box.
    void ClipTriWithAABB(Vector3* const                  lpaDest,
                         rw::math::vpu::MaskScalar* const lpaDestValid,
                         const AxisAlignedBox&            lAABox,
                         Vector3                          lTriangleV0,
                         Vector3                          lTriangleV1,
                         Vector3                          lTriangleV2)
    {
        BT::TriangleData lTriangleData;
        lTriangleData.Construct(lTriangleV0, lTriangleV1, lTriangleV2);

        BT::BoxVertexData laBoxVertMinMinMin, laBoxVertMinMinMax, laBoxVertMinMaxMin, laBoxVertMinMaxMax;
        BT::BoxVertexData laBoxVertMaxMinMin, laBoxVertMaxMinMax, laBoxVertMaxMaxMin, laBoxVertMaxMaxMax;
        laBoxVertMinMinMin.Construct(lAABox.GetMin().X(), lAABox.GetMin().Y(), lAABox.GetMin().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMinMinMax.Construct(lAABox.GetMin().X(), lAABox.GetMin().Y(), lAABox.GetMax().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMinMaxMin.Construct(lAABox.GetMin().X(), lAABox.GetMax().Y(), lAABox.GetMin().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMinMaxMax.Construct(lAABox.GetMin().X(), lAABox.GetMax().Y(), lAABox.GetMax().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMaxMinMin.Construct(lAABox.GetMax().X(), lAABox.GetMin().Y(), lAABox.GetMin().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMaxMinMax.Construct(lAABox.GetMax().X(), lAABox.GetMin().Y(), lAABox.GetMax().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMaxMaxMin.Construct(lAABox.GetMax().X(), lAABox.GetMax().Y(), lAABox.GetMin().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);
        laBoxVertMaxMaxMax.Construct(lAABox.GetMax().X(), lAABox.GetMax().Y(), lAABox.GetMax().Z(), lTriangleData.mNormal, lTriangleData.mPlaneOffset);

        Vector3 lNewPoint;                                           // :905, never read

        lpaDestValid[0] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMinMin, laBoxVertMinMaxMin, lpaDest[0]);
        lpaDestValid[1] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMaxMinMin, laBoxVertMaxMaxMin, lpaDest[1]);
        lpaDestValid[2] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMinMax, laBoxVertMinMaxMax, lpaDest[2]);
        lpaDestValid[3] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMaxMinMax, laBoxVertMaxMaxMax, lpaDest[3]);
        lpaDestValid[4] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMinMin, laBoxVertMinMinMax, lpaDest[4]);
        lpaDestValid[5] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMaxMinMin, laBoxVertMaxMinMax, lpaDest[5]);
        lpaDestValid[6] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMinMin, laBoxVertMaxMinMin, lpaDest[6]);
        lpaDestValid[7] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMinMax, laBoxVertMaxMinMax, lpaDest[7]);
        lpaDestValid[8] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMaxMin, laBoxVertMinMaxMax, lpaDest[8]);
        lpaDestValid[9] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMaxMaxMin, laBoxVertMaxMaxMax, lpaDest[9]);
        lpaDestValid[10] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMaxMin, laBoxVertMaxMaxMin, lpaDest[10]);
        lpaDestValid[11] = ClipBoxEdgeAgainstTriangle(lTriangleData, laBoxVertMinMaxMax, laBoxVertMaxMaxMax, lpaDest[11]);

        ClipTriEdgeAgainstBox(&lpaDest[12], &lpaDestValid[12], lAABox, lTriangleV0, lTriangleV1);
        ClipTriEdgeAgainstBox(&lpaDest[14], &lpaDestValid[14], lAABox, lTriangleV1, lTriangleV2);
        ClipTriEdgeAgainstBox(&lpaDest[16], &lpaDestValid[16], lAABox, lTriangleV2, lTriangleV0);
    }

    // ARTIST 0x828406D0; DWARF :953.
    const rw::math::vpu::MaskScalar IntersectTriangleBox(
        const Box& lBox, const Triangle& lTriangle, VecFloat lPadding,
        rw::math::vpu::MaskScalar lbClampPenetration,
        Vector3* lpOutTriangleNormals, Vector3* lpOutContactNormals,
        Vector3* lpOutTrianglePoints, Vector3* lpOutContactPoints,
        s32* lpOutNumContacts, s32 liMaxContacts)
    {
        using rw::math::vpu::MaskScalar;
        using rw::math::vpu::Mask3;
        using rw::math::vpu::GetVector3_Zero;
        using rw::math::vpu::GetVector3_One;

        CGS_ASSERT_AT(lPadding >= 0.0f, "lPadding >= 0.0f", klpTriangleBoxOriginalFile, 955);

        static const VecFloat lfMaxMovement = 0.001f;   // 0x82013F90; the guarded static at 0x830390D0

        const Matrix44Affine lBoxInvTransform = InverseOfMatrixWithOrthonormal3x3(lBox.GetTransform());
        const Vector3 lBoxDimensions = lBox.GetDimensions();
        AxisAlignedBox lAABox;
        lAABox.Set(-lBoxDimensions, lBoxDimensions);

        Vector3 lTriangleV0 = TransformPoint(lTriangle.Get(0), lBoxInvTransform);
        Vector3 lTriangleV1 = TransformPoint(lTriangle.Get(1), lBoxInvTransform);
        Vector3 lTriangleV2 = TransformPoint(lTriangle.Get(2), lBoxInvTransform);

        const Vector3 lTriangleNormal = Normalize(Cross(lTriangleV1 - lTriangleV0, lTriangleV2 - lTriangleV1));

        lTriangleV0 += lTriangleNormal * lPadding;
        lTriangleV1 += lTriangleNormal * lPadding;
        lTriangleV2 += lTriangleNormal * lPadding;

        Vector3 laClippedPoints[KI_MAX_INTERMEDIATE_CLIPPED_POINTS];
        MaskScalar laClippedPointsValid[KI_MAX_INTERMEDIATE_CLIPPED_POINTS];
        ClipTriWithAABB(laClippedPoints, laClippedPointsValid, lAABox, lTriangleV0, lTriangleV1, lTriangleV2);

        CGS_ASSERT_AT(IsValid(lTriangleNormal), "rw::math::IsValid(lTriangleNormal)", klpTriangleBoxOriginalFile, 986);

        Vector3 lDirDivisor;                                         // :985, never read
        const Matrix44Affine lBoxTransform = lBox.GetTransform();
        const Vector3 lNormalWorldSpace = TransformVector(lTriangleNormal, lBoxTransform);

        s32 liContactIndex;                                          // :995
        s32 liNumPoints = 0;
        for (liContactIndex = 0; liContactIndex < KI_MAX_INTERMEDIATE_CLIPPED_POINTS; ++liContactIndex)
        {
            if (laClippedPointsValid[liContactIndex].GetBool())
            {
                CGS_ASSERT_STREAM_AT(liNumPoints < liMaxContacts, "Overrun contacts buffer - pass in a larger buffer\n",
                                     klpTriangleBoxOriginalFile, 1004);

                const Vector3 lClippedPoint = laClippedPoints[liContactIndex] - lTriangleNormal * lPadding;
                const Mask3 lNormalDir = CompGreaterEqual(lTriangleNormal, GetVector3_Zero());
                const Vector3 lBoxExtent = lBoxDimensions * Select(lNormalDir, -GetVector3_One(), GetVector3_One());
                const VecFloat lPlaneOffset = Dot(lClippedPoint, lTriangleNormal) - Dot(lBoxExtent, lTriangleNormal);
                const VecFloat lClampedOffset = Select(lbClampPenetration, Min(lPlaneOffset, lfMaxMovement), lPlaneOffset);
                const Vector3 lBoxPoint = lClippedPoint - lTriangleNormal * lClampedOffset;

                lpOutContactPoints[liNumPoints] = TransformPoint(lBoxPoint, lBoxTransform);
                lpOutTrianglePoints[liNumPoints] = TransformPoint(lClippedPoint, lBoxTransform);
                lpOutContactNormals[liNumPoints] = lNormalWorldSpace;
                lpOutTriangleNormals[liNumPoints] = lNormalWorldSpace;

                CGS_ASSERT_AT(IsValid(lpOutContactPoints[liNumPoints]), "Box point is invalid", klpTriangleBoxOriginalFile, 1031);
                CGS_ASSERT_AT(IsValid(lpOutTrianglePoints[liNumPoints]), "Triangle point is invalid", klpTriangleBoxOriginalFile, 1032);
                CGS_ASSERT_AT(IsValid(lpOutContactNormals[liNumPoints]), "Box normal is invalid", klpTriangleBoxOriginalFile, 1033);
                CGS_ASSERT_AT(IsValid(lpOutTriangleNormals[liNumPoints]), "Triangle normal is invalid", klpTriangleBoxOriginalFile, 1034);

                ++liNumPoints;
            }
        }

        *lpOutNumContacts = liNumPoints;
        return MaskScalar(liNumPoints > 0);
    }
}
