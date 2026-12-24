#include "types.hpp"
#include "GameSource/Effects/BrnCrashTriangleCache.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // CgsGeometric::Triangle4 (the incoming batches)
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"                    // rw::math::vpu::Transpose
#include "rw/math/vpu/vector3_operation.h"                              // rw::math::vpu::Select
#include "rw/math/vpu/vector4_operation.h"                              // rw::math::vpu::GetVector4_One
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"          // rw::collision::TriangleLineSegIntersect
#include "SharedClasses/World/BrnCollisionTag.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnEffects::BrnCrashTriangleCache::Construct                  @ 0x8227B240
//   BrnEffects::BrnCrashTriangleCache::InsertTriangleIntoCache     @ 0x8227B2D0
//   BrnEffects::BrnCrashTriangleCache::CheckForDuplicateTriangles  @ 0x822847B0   (PS3 0xEECD0)
//   BrnEffects::BrnCrashTriangleCache::CollideWithTriangleCache    @ 0x822849B8   (PS3 0xE0ADC)
//   BrnEffects::BrnCrashTriangleCache::AddTriangles                @ 0x8228CDA8   (PS3 0xEF58C;
//       CalculateHashForPackedTriangle, DWARF .cpp:117, is inlined into it on both consoles)

namespace BrnEffects
{
    // DWARF .cpp:35.
    void BrnCrashTriangleCache::Construct()
    {
        mnNextPackedTriangleToFill = 0;
        mnNextComponentToFill      = 0;
        mnNumberOfPackedTriangles  = 0;

        for (u32 lnCacheLoop = 0; lnCacheLoop < KU_MAX_NUMBER_PACKED_TRIANGLES; ++lnCacheLoop)
        {
            maPackedTriangles[lnCacheLoop].Clear();
        }
    }

    // DWARF .cpp:63: empties the counters and leaves the packed triangles. Inlined in EffectsModule::HandleGameActions
    // (0x822972D0..0x822972D8) and EffectsModule::HandlePlayerTriangleCache (0x82296FBC).
    void BrnCrashTriangleCache::Reset()
    {
        mnNextPackedTriangleToFill = 0;
        mnNextComponentToFill      = 0;
        mnNumberOfPackedTriangles  = 0;
    }

    // DWARF .cpp:87. Inlined in EffectsModule::HandlePlayerTriangleCache (0x82296F30..0x82296F3C, stores +0x1E04, +0x1E00, +0x1E08).
    void BrnCrashTriangleCache::ResetAndPrimeCache(const CgsGeometric::Triangle4* const lpInTriangles, const u32 lnNum4Triangles)
    {
        mnNextPackedTriangleToFill = 0;
        mnNumberOfPackedTriangles  = 0;
        mnNextComponentToFill      = 0;
        AddTriangles(lpInTriangles, lnNum4Triangles);
    }

    // DWARF .cpp:117 (inlined into AddTriangles on X360 and PS3):
    //     (V2X + V2Y) * (V1Y * V1Z + (V2X + V2Y)) + V2Z, lane by lane (0x8228CF2C, 0x8228CF70, 0x8228D060).
    // The values of lVec4AddResult1, 2 and 5 reach no result: neither console keeps code for them.
    inline void BrnCrashTriangleCache::CalculateHashForPackedTriangle(BrnCrashTrianglePackedFormat* lpPackedTriangle)
    {
        Vector4 lVec4AddResult1;    // DWARF :119
        Vector4 lVec4AddResult2;
        Vector4 lVec4AddResult3;
        Vector4 lVec4AddResult4;

        Vector4 lVec4AddResult5;    // :124
        Vector4 lVec4AddResult6;

        Vector4 lVecFinalResult;    // :127

        lVec4AddResult3 = Mult(lpPackedTriangle->mVertex1Y, lpPackedTriangle->mVertex1Z);
        lVec4AddResult4 = Add(lpPackedTriangle->mVertex2X, lpPackedTriangle->mVertex2Y);

        lVec4AddResult6 = Add(lVec4AddResult3, lVec4AddResult4);

        lVecFinalResult = Add(Mult(lVec4AddResult4, lVec4AddResult6), lpPackedTriangle->mVertex2Z);

        lpPackedTriangle->mVertexHash = lVecFinalResult;
    }

    // DWARF .cpp:163. One pass per Triangle4 batch: each lane becomes a packed triangle with the lane splatted across
    // every member, then the four go to CheckForDuplicateTriangles with a flag that keeps invisible surfaces and invalid lanes out.
    void BrnCrashTriangleCache::AddTriangles(const CgsGeometric::Triangle4* lpInTriangles, u32 lnNum4Triangles)
    {
        const CgsGeometric::Triangle4* lpIncomingTriangles = lpInTriangles;
        BrnCrashTrianglePackedFormat laPackedTriangles[4];
        bool labMaskValues[4];

        for (u32 lnTriangleLoop = 0; lnTriangleLoop < lnNum4Triangles; ++lnTriangleLoop)
        {
            laPackedTriangles[0].mVertex0X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0X.GetComponent(0)));
            laPackedTriangles[0].mVertex0Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Y.GetComponent(0)));
            laPackedTriangles[0].mVertex0Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Z.GetComponent(0)));
            laPackedTriangles[0].mVertex1X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1X.GetComponent(0)));
            laPackedTriangles[0].mVertex1Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Y.GetComponent(0)));
            laPackedTriangles[0].mVertex1Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Z.GetComponent(0)));
            laPackedTriangles[0].mVertex2X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2X.GetComponent(0)));
            laPackedTriangles[0].mVertex2Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Y.GetComponent(0)));
            laPackedTriangles[0].mVertex2Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Z.GetComponent(0)));
            CalculateHashForPackedTriangle(&laPackedTriangles[0]);

            laPackedTriangles[1].mVertex0X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0X.GetComponent(1)));
            laPackedTriangles[1].mVertex0Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Y.GetComponent(1)));
            laPackedTriangles[1].mVertex0Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Z.GetComponent(1)));
            laPackedTriangles[1].mVertex1X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1X.GetComponent(1)));
            laPackedTriangles[1].mVertex1Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Y.GetComponent(1)));
            laPackedTriangles[1].mVertex1Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Z.GetComponent(1)));
            laPackedTriangles[1].mVertex2X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2X.GetComponent(1)));
            laPackedTriangles[1].mVertex2Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Y.GetComponent(1)));
            laPackedTriangles[1].mVertex2Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Z.GetComponent(1)));
            CalculateHashForPackedTriangle(&laPackedTriangles[1]);

            laPackedTriangles[2].mVertex0X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0X.GetComponent(2)));
            laPackedTriangles[2].mVertex0Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Y.GetComponent(2)));
            laPackedTriangles[2].mVertex0Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Z.GetComponent(2)));
            laPackedTriangles[2].mVertex1X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1X.GetComponent(2)));
            laPackedTriangles[2].mVertex1Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Y.GetComponent(2)));
            laPackedTriangles[2].mVertex1Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Z.GetComponent(2)));
            laPackedTriangles[2].mVertex2X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2X.GetComponent(2)));
            laPackedTriangles[2].mVertex2Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Y.GetComponent(2)));
            laPackedTriangles[2].mVertex2Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Z.GetComponent(2)));
            CalculateHashForPackedTriangle(&laPackedTriangles[2]);

            laPackedTriangles[3].mVertex0X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0X.GetComponent(3)));
            laPackedTriangles[3].mVertex0Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Y.GetComponent(3)));
            laPackedTriangles[3].mVertex0Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex0Z.GetComponent(3)));
            laPackedTriangles[3].mVertex1X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1X.GetComponent(3)));
            laPackedTriangles[3].mVertex1Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Y.GetComponent(3)));
            laPackedTriangles[3].mVertex1Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex1Z.GetComponent(3)));
            laPackedTriangles[3].mVertex2X = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2X.GetComponent(3)));
            laPackedTriangles[3].mVertex2Y = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Y.GetComponent(3)));
            laPackedTriangles[3].mVertex2Z = Vector4(rw::math::vpu::VecFloat(lpIncomingTriangles->mVertex2Z.GetComponent(3)));
            CalculateHashForPackedTriangle(&laPackedTriangles[3]);

            {
                rw::math::vpu::detail::VectorIntrinsicUnion lSurfaceTagsIntrinsic;
                BrnWorld::CollisionTag lCollisionTag;
                u32 luSurfaceTag;
                u16 luMaterialId;
                u16 luGroupId;
                u8  lu8SurfaceId;

                lSurfaceTagsIntrinsic.vector = lpIncomingTriangles->mSurfaceTags.GetVector();

                // Surface 17 is the invisible surface (`cmplwi 0x11` 0x8228D0C4, 0x8228D118, 0x8228D160, 0x8228D1A8).
                luSurfaceTag  = lSurfaceTagsIntrinsic.scalarUInt[0];
                luMaterialId  = static_cast<u16>(luSurfaceTag >> 16);
                luGroupId     = static_cast<u16>(luSurfaceTag);
                lCollisionTag.Construct(luMaterialId, luGroupId);
                lu8SurfaceId  = static_cast<u8>(luMaterialId >> 4) & 0x3F;
                labMaskValues[0] = (lu8SurfaceId == 17) || !lpIncomingTriangles->mValidMasks.GetX().GetBool();

                luSurfaceTag  = lSurfaceTagsIntrinsic.scalarUInt[1];
                luMaterialId  = static_cast<u16>(luSurfaceTag >> 16);
                luGroupId     = static_cast<u16>(luSurfaceTag);
                lCollisionTag.Construct(luMaterialId, luGroupId);
                lu8SurfaceId  = static_cast<u8>(luMaterialId >> 4) & 0x3F;
                labMaskValues[1] = (lu8SurfaceId == 17) || !lpIncomingTriangles->mValidMasks.GetY().GetBool();

                luSurfaceTag  = lSurfaceTagsIntrinsic.scalarUInt[2];
                luMaterialId  = static_cast<u16>(luSurfaceTag >> 16);
                luGroupId     = static_cast<u16>(luSurfaceTag);
                lCollisionTag.Construct(luMaterialId, luGroupId);
                lu8SurfaceId  = static_cast<u8>(luMaterialId >> 4) & 0x3F;
                labMaskValues[2] = (lu8SurfaceId == 17) || !lpIncomingTriangles->mValidMasks.GetZ().GetBool();

                luSurfaceTag  = lSurfaceTagsIntrinsic.scalarUInt[3];
                luMaterialId  = static_cast<u16>(luSurfaceTag >> 16);
                luGroupId     = static_cast<u16>(luSurfaceTag);
                lCollisionTag.Construct(luMaterialId, luGroupId);
                lu8SurfaceId  = static_cast<u8>(luMaterialId >> 4) & 0x3F;
                labMaskValues[3] = (lu8SurfaceId == 17) || !lpIncomingTriangles->mValidMasks.GetW().GetBool();
            }

            CheckForDuplicateTriangles(laPackedTriangles, labMaskValues);
            ++lpIncomingTriangles;
        }
    }

    // DWARF .cpp:343. lpbAddTriangleBool[i] true keeps triangle i out (all lanes of its mask start set). Every triangle is compared
    // with the cache as it stands before this batch goes in; the search runs from the pack being filled down to pack 0.
    void BrnCrashTriangleCache::CheckForDuplicateTriangles(
        BrnCrashTrianglePackedFormat* lpaPackedTriangles,
        bool* lpbAddTriangleBool)
    {
        rw::math::vpu::Mask4 laResultsMask[4];
        laResultsMask[0] = rw::math::vpu::Mask4(lpbAddTriangleBool[0], lpbAddTriangleBool[0], lpbAddTriangleBool[0], lpbAddTriangleBool[0]);
        laResultsMask[1] = rw::math::vpu::Mask4(lpbAddTriangleBool[1], lpbAddTriangleBool[1], lpbAddTriangleBool[1], lpbAddTriangleBool[1]);
        laResultsMask[2] = rw::math::vpu::Mask4(lpbAddTriangleBool[2], lpbAddTriangleBool[2], lpbAddTriangleBool[2], lpbAddTriangleBool[2]);
        laResultsMask[3] = rw::math::vpu::Mask4(lpbAddTriangleBool[3], lpbAddTriangleBool[3], lpbAddTriangleBool[3], lpbAddTriangleBool[3]);

        const s32 lnNumberPackedTriangles =
            (mnNumberOfPackedTriangles == KU_MAX_NUMBER_PACKED_TRIANGLES) ? KU_MAX_NUMBER_PACKED_TRIANGLES : mnNumberOfPackedTriangles + 1;

        for (s32 lnCacheLoop = lnNumberPackedTriangles; lnCacheLoop >= 0; --lnCacheLoop)
        {
            laResultsMask[0] = Or(laResultsMask[0], CompEqual(maPackedTriangles[lnCacheLoop].mVertexHash, lpaPackedTriangles[0].mVertexHash));
            laResultsMask[1] = Or(laResultsMask[1], CompEqual(maPackedTriangles[lnCacheLoop].mVertexHash, lpaPackedTriangles[1].mVertexHash));
            laResultsMask[2] = Or(laResultsMask[2], CompEqual(maPackedTriangles[lnCacheLoop].mVertexHash, lpaPackedTriangles[2].mVertexHash));
            laResultsMask[3] = Or(laResultsMask[3], CompEqual(maPackedTriangles[lnCacheLoop].mVertexHash, lpaPackedTriangles[3].mVertexHash));
        }

        if (!CompAnyTrue(laResultsMask[0]).GetBool())
        {
            InsertTriangleIntoCache(&lpaPackedTriangles[0]);
        }
        if (!CompAnyTrue(laResultsMask[1]).GetBool())
        {
            InsertTriangleIntoCache(&lpaPackedTriangles[1]);
        }
        if (!CompAnyTrue(laResultsMask[2]).GetBool())
        {
            InsertTriangleIntoCache(&lpaPackedTriangles[2]);
        }
        if (!CompAnyTrue(laResultsMask[3]).GetBool())
        {
            InsertTriangleIntoCache(&lpaPackedTriangles[3]);
        }
    }

    // DWARF .cpp:411. Puts the triangle into lane mnNextComponentToFill of the pack being filled and moves the fill cursors on.
    inline void BrnCrashTriangleCache::InsertTriangleIntoCache(BrnCrashTrianglePackedFormat* lpPackedTriangle)
    {
        BrnCrashTrianglePackedFormat* lpNextTriangleToAdd = &maPackedTriangles[mnNextPackedTriangleToFill];

        const rw::math::vpu::Mask4 lMask(mnNextComponentToFill == 0, mnNextComponentToFill == 1, mnNextComponentToFill == 2, mnNextComponentToFill == 3);

        lpNextTriangleToAdd->mVertex0X = Select(lMask, lpPackedTriangle->mVertex0X, lpNextTriangleToAdd->mVertex0X);
        lpNextTriangleToAdd->mVertex0Y = Select(lMask, lpPackedTriangle->mVertex0Y, lpNextTriangleToAdd->mVertex0Y);
        lpNextTriangleToAdd->mVertex0Z = Select(lMask, lpPackedTriangle->mVertex0Z, lpNextTriangleToAdd->mVertex0Z);

        lpNextTriangleToAdd->mVertex1X = Select(lMask, lpPackedTriangle->mVertex1X, lpNextTriangleToAdd->mVertex1X);
        lpNextTriangleToAdd->mVertex1Y = Select(lMask, lpPackedTriangle->mVertex1Y, lpNextTriangleToAdd->mVertex1Y);
        lpNextTriangleToAdd->mVertex1Z = Select(lMask, lpPackedTriangle->mVertex1Z, lpNextTriangleToAdd->mVertex1Z);

        lpNextTriangleToAdd->mVertex2X = Select(lMask, lpPackedTriangle->mVertex2X, lpNextTriangleToAdd->mVertex2X);
        lpNextTriangleToAdd->mVertex2Y = Select(lMask, lpPackedTriangle->mVertex2Y, lpNextTriangleToAdd->mVertex2Y);
        lpNextTriangleToAdd->mVertex2Z = Select(lMask, lpPackedTriangle->mVertex2Z, lpNextTriangleToAdd->mVertex2Z);

        lpNextTriangleToAdd->mVertexHash = Select(lMask, lpPackedTriangle->mVertexHash, lpNextTriangleToAdd->mVertexHash);

        mnNextComponentToFill = (mnNextComponentToFill + 1) % 4;

        if (mnNextComponentToFill == 0)
        {
            mnNextPackedTriangleToFill = (mnNextPackedTriangleToFill + 1) % KU_MAX_NUMBER_PACKED_TRIANGLES;

            mnNumberOfPackedTriangles =
                (mnNumberOfPackedTriangles == KU_MAX_NUMBER_PACKED_TRIANGLES) ? KU_MAX_NUMBER_PACKED_TRIANGLES : mnNumberOfPackedTriangles + 1;
        }
    }

    // DWARF .cpp:467. Runs every line against every pack in use (the one being filled included) and keeps, per line, the unit normal
    // and the line parameter of the nearest hit nearer than the one it already holds. Called by
    // BrnParticle::Native::BrnDebrisArrayLite::UpdateBucket (0x82C08884).
    void BrnCrashTriangleCache::CollideWithTriangleCache(
        BrnCrashLineTriangleCacheFormat* lpLinesToTest,
        u32 luNumberLines) const
    {
        BrnCrashLineTriangleCacheFormat* lpCurrentLine;

        const s32 lnNumPackedTris =
            (mnNumberOfPackedTriangles == KU_MAX_NUMBER_PACKED_TRIANGLES) ? KU_MAX_NUMBER_PACKED_TRIANGLES : mnNumberOfPackedTriangles + 1;

        for (s32 liTriBatch = 0; liTriBatch < lnNumPackedTris; ++liTriBatch)
        {
            const BrnCrashTrianglePackedFormat* lpTriBatch = &maPackedTriangles[liTriBatch];

            Vector4 lOutDeterminant;
            Vector4 lOutBarycentricParams1;
            Vector4 lOutBarycentricParams2;
            Vector4 lOutLineParams;

            lpCurrentLine = lpLinesToTest;
            for (u32 luLineTest = 0; luLineTest < luNumberLines; ++luLineTest, ++lpCurrentLine)
            {
                const rw::math::vpu::Mask4 lIntersectMask = rw::collision::TriangleLineSegIntersect(
                    lpTriBatch->mVertex0X, lpTriBatch->mVertex0Y, lpTriBatch->mVertex0Z,
                    lpTriBatch->mVertex1X - lpTriBatch->mVertex0X, lpTriBatch->mVertex1Y - lpTriBatch->mVertex0Y, lpTriBatch->mVertex1Z - lpTriBatch->mVertex0Z,
                    lpTriBatch->mVertex2X - lpTriBatch->mVertex0X, lpTriBatch->mVertex2Y - lpTriBatch->mVertex0Y, lpTriBatch->mVertex2Z - lpTriBatch->mVertex0Z,
                    lpCurrentLine->mLineStartPosition, lpCurrentLine->mLineEndPos - lpCurrentLine->mLineStartPosition,
                    lOutDeterminant, lOutBarycentricParams1, lOutBarycentricParams2, lOutLineParams);

                if (CompAnyTrue(lIntersectMask).GetBool())
                {
                    const Matrix44 lVertices1Matrix = Transpose(Matrix44(lpTriBatch->mVertex0X, lpTriBatch->mVertex0Y, lpTriBatch->mVertex0Z, rw::math::vpu::GetVector4_One()));
                    const Matrix44 lVertices2Matrix = Transpose(Matrix44(lpTriBatch->mVertex1X, lpTriBatch->mVertex1Y, lpTriBatch->mVertex1Z, rw::math::vpu::GetVector4_One()));
                    const Matrix44 lVertices3Matrix = Transpose(Matrix44(lpTriBatch->mVertex2X, lpTriBatch->mVertex2Y, lpTriBatch->mVertex2Z, rw::math::vpu::GetVector4_One()));

                    lOutLineParams /= lOutDeterminant;

                    const Vector4 lTri1Normal = Normalize(CrossXYZ(lVertices1Matrix.xAxis - lVertices2Matrix.xAxis, lVertices1Matrix.xAxis - lVertices3Matrix.xAxis));
                    const Vector4 lTri2Normal = Normalize(CrossXYZ(lVertices1Matrix.yAxis - lVertices2Matrix.yAxis, lVertices1Matrix.yAxis - lVertices3Matrix.yAxis));
                    const Vector4 lTri3Normal = Normalize(CrossXYZ(lVertices1Matrix.zAxis - lVertices2Matrix.zAxis, lVertices1Matrix.zAxis - lVertices3Matrix.zAxis));
                    const Vector4 lTri4Normal = Normalize(CrossXYZ(lVertices1Matrix.wAxis - lVertices2Matrix.wAxis, lVertices1Matrix.wAxis - lVertices3Matrix.wAxis));

                    {
                        const rw::math::vpu::MaskScalar lIsTri1Nearest =
                            And(CompLessThan(lOutLineParams.GetX(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()), lIntersectMask.GetX());
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetVector3(
                            Select(lIsTri1Nearest, GetXYZ(lTri1Normal), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetVector3()));
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetPlus(
                            Select(lIsTri1Nearest, lOutLineParams.GetX(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()));
                    }
                    {
                        const rw::math::vpu::MaskScalar lIsTri2Nearest =
                            And(CompLessThan(lOutLineParams.GetY(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()), lIntersectMask.GetY());
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetVector3(
                            Select(lIsTri2Nearest, GetXYZ(lTri2Normal), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetVector3()));
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetPlus(
                            Select(lIsTri2Nearest, lOutLineParams.GetY(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()));
                    }
                    {
                        const rw::math::vpu::MaskScalar lIsTri3Nearest =
                            And(CompLessThan(lOutLineParams.GetZ(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()), lIntersectMask.GetZ());
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetVector3(
                            Select(lIsTri3Nearest, GetXYZ(lTri3Normal), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetVector3()));
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetPlus(
                            Select(lIsTri3Nearest, lOutLineParams.GetZ(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()));
                    }
                    {
                        const rw::math::vpu::MaskScalar lIsTri4Nearest =
                            And(CompLessThan(lOutLineParams.GetW(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()), lIntersectMask.GetW());
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetVector3(
                            Select(lIsTri4Nearest, GetXYZ(lTri4Normal), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetVector3()));
                        lpCurrentLine->mLineIntersectNormalPlusLineParms.SetPlus(
                            Select(lIsTri4Nearest, lOutLineParams.GetW(), lpCurrentLine->mLineIntersectNormalPlusLineParms.GetPlus()));
                    }
                }
            }
        }
    }
}
