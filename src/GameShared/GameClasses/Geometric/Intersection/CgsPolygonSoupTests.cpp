// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.cpp
//
// The polygon-soup intersection functions of CgsGeometric, on ARTIST's vector code with DWARF's locals (statement order from the
// PS3 line table). PROVISIONAL SPLIT: the two IntersectLinePolygonSoup* walkers live in CgsPolygonSoupTests_LineNearest.cpp.
//
// The SOA steps DWARF nests with their own locals (temp0..temp3, lCrossX0.., lDP0 / lDP1) are macros in the original; their names
// are in no build, so each stands here as the block it expands to.
// ============================================================================

#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"

#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleSphere.h"   // TestSphereTriangle4
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"  // CgsGeometric::Triangle4
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"     // CgsGeometric::Sphere
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupPoly.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"   // rw::math::vpl::VecSplat_Word
#include "BrnCommonTypes.h"                                            // Vector3 / Vector4 / VecFloat

#include <cstring>   // std::memcpy

namespace CgsGeometric
{
    // DWARF CgsPolygonSoupTests.cpp:46: four triangles on their way into a Triangle4 (400 bytes: ARTIST 0x82844B8C..0x82844BF4
    // stores at 0x00 / 0x40 / 0x80 / 0xC0 / 0x100 / 0x140 / 0x180).
    struct IntermediateTriangles
    {
        Vector3  maV0[4];
        Vector3  maV1[4];
        Vector3  maV2[4];
        VecFloat maEC0[4];
        VecFloat maEC1[4];
        VecFloat maEC2[4];
        rw::math::vpu::detail::VectorIntrinsicUnion mSurfaceTags;
    };

    // DWARF :81 (the call :88): each quad is the triangles 0-1-2 and 3-2-1.
    inline rw::math::vpu::VectorIntrinsic PolySoupTestSphereQuad2(const Sphere& lSphere,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad0Vertex0,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad0Vertex1,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad0Vertex2,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad0Vertex3,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad1Vertex0,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad1Vertex1,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad1Vertex2,
                                                                  rw::math::vpu::VectorIntrinsicInParam lQuad1Vertex3)
    {
        return TestSphereTriangle4(lSphere,
                                   lQuad0Vertex0, lQuad0Vertex1, lQuad0Vertex2,
                                   lQuad0Vertex3, lQuad0Vertex2, lQuad0Vertex1,
                                   lQuad1Vertex0, lQuad1Vertex1, lQuad1Vertex2,
                                   lQuad1Vertex3, lQuad1Vertex2, lQuad1Vertex1);
    }

    // DWARF :106: the x lanes of four registers.
    inline rw::math::vpu::VectorIntrinsic MergeFloatVectors(rw::math::vpu::VectorIntrinsic lV0, rw::math::vpu::VectorIntrinsic lV1,
                                                            rw::math::vpu::VectorIntrinsic lV2, rw::math::vpu::VectorIntrinsic lV3)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic l02Merged = VecMergeHigh_Word(lV0, lV2);
        VectorIntrinsic l13Merged = VecMergeHigh_Word(lV1, lV3);
        return VecMergeHigh_Word(l02Merged, l13Merged);
    }

    // ARTIST 0x82839690, DWARF :127.
    void PolySoupCopyTriangleBufferIntoTriangle4(Triangle4* lpBuffer, IntermediateTriangles* lpTemp, s32 liBufferEntry)
    {
        using rw::math::vpu::VectorIntrinsic;
        using rw::math::vpl::VecMergeHigh_Word;
        using rw::math::vpl::VecMergeLow_Word;

        VectorIntrinsic lWTemp;

        Triangle4* lpTriangle4 = &lpBuffer[liBufferEntry];

        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lpTemp->maV0[0].mV, lpTemp->maV0[2].mV);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lpTemp->maV0[1].mV, lpTemp->maV0[3].mV);
            VectorIntrinsic temp2 = VecMergeLow_Word(lpTemp->maV0[0].mV, lpTemp->maV0[2].mV);
            VectorIntrinsic temp3 = VecMergeLow_Word(lpTemp->maV0[1].mV, lpTemp->maV0[3].mV);
            lpTriangle4->mVertex0X.mV = VecMergeHigh_Word(temp0, temp1);
            lpTriangle4->mVertex0Y.mV = VecMergeLow_Word(temp0, temp1);
            lpTriangle4->mVertex0Z.mV = VecMergeHigh_Word(temp2, temp3);
            lWTemp = VecMergeLow_Word(temp2, temp3);
        }
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lpTemp->maV1[0].mV, lpTemp->maV1[2].mV);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lpTemp->maV1[1].mV, lpTemp->maV1[3].mV);
            VectorIntrinsic temp2 = VecMergeLow_Word(lpTemp->maV1[0].mV, lpTemp->maV1[2].mV);
            VectorIntrinsic temp3 = VecMergeLow_Word(lpTemp->maV1[1].mV, lpTemp->maV1[3].mV);
            lpTriangle4->mVertex1X.mV = VecMergeHigh_Word(temp0, temp1);
            lpTriangle4->mVertex1Y.mV = VecMergeLow_Word(temp0, temp1);
            lpTriangle4->mVertex1Z.mV = VecMergeHigh_Word(temp2, temp3);
            lWTemp = VecMergeLow_Word(temp2, temp3);
        }
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lpTemp->maV2[0].mV, lpTemp->maV2[2].mV);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lpTemp->maV2[1].mV, lpTemp->maV2[3].mV);
            VectorIntrinsic temp2 = VecMergeLow_Word(lpTemp->maV2[0].mV, lpTemp->maV2[2].mV);
            VectorIntrinsic temp3 = VecMergeLow_Word(lpTemp->maV2[1].mV, lpTemp->maV2[3].mV);
            lpTriangle4->mVertex2X.mV = VecMergeHigh_Word(temp0, temp1);
            lpTriangle4->mVertex2Y.mV = VecMergeLow_Word(temp0, temp1);
            lpTriangle4->mVertex2Z.mV = VecMergeHigh_Word(temp2, temp3);
            lWTemp = VecMergeLow_Word(temp2, temp3);
        }

        lpTriangle4->mEdge0Cosigns = MergeFloatVectors(lpTemp->maEC0[0].mV, lpTemp->maEC0[1].mV, lpTemp->maEC0[2].mV, lpTemp->maEC0[3].mV);
        lpTriangle4->mEdge1Cosigns = MergeFloatVectors(lpTemp->maEC1[0].mV, lpTemp->maEC1[1].mV, lpTemp->maEC1[2].mV, lpTemp->maEC1[3].mV);
        lpTriangle4->mEdge2Cosigns = MergeFloatVectors(lpTemp->maEC2[0].mV, lpTemp->maEC2[1].mV, lpTemp->maEC2[2].mV, lpTemp->maEC2[3].mV);

        lpTriangle4->mSurfaceTags = lpTemp->mSurfaceTags.vector;
    }

    // ARTIST 0x82844B70, DWARF :172. Returns 1 when the output buffer had no room left and its last entry was overwritten.
    s32 PolySoupAddToTriangleBuffer(Triangle4* lpBuffer, s32 liBufferLength, IntermediateTriangles* lpTemp,
                                    Vector3 lV0, Vector3 lV1, Vector3 lV2,
                                    VecFloat lEC0, VecFloat lEC1, VecFloat lEC2,
                                    u32 luSurfaceTag, s32& liInOutNextBufferEntry, s32& liInOutNextTempEntry)
    {
        using namespace rw::math::vpl;

        s32 liResult = 0;

        lpTemp->maV0[liInOutNextTempEntry] = lV0;
        lpTemp->maV1[liInOutNextTempEntry] = lV1;
        lpTemp->maV2[liInOutNextTempEntry] = lV2;
        lpTemp->maEC0[liInOutNextTempEntry] = lEC0;
        lpTemp->maEC1[liInOutNextTempEntry] = lEC1;
        lpTemp->maEC2[liInOutNextTempEntry] = lEC2;
        lpTemp->mSurfaceTags.scalarUInt[liInOutNextTempEntry] = luSurfaceTag;
        ++liInOutNextTempEntry;

        if (liInOutNextTempEntry == 4)
        {
            if (liInOutNextBufferEntry >= liBufferLength)
            {
                --liInOutNextBufferEntry;
                liResult = 1;
            }

            PolySoupCopyTriangleBufferIntoTriangle4(lpBuffer, lpTemp, liInOutNextBufferEntry);

            lpBuffer[liInOutNextBufferEntry].mValidMasks = Triangle4::Mask4(VecNor(VecGetZero(), VecGetZero()));
            lpBuffer[liInOutNextBufferEntry].AssertIsValid();

            liInOutNextTempEntry = 0;
            ++liInOutNextBufferEntry;
        }

        return liResult;
    }

    // ARTIST 0x8283B3B8, DWARF :224: writes the triangles still in the intermediate buffer.
    s32 PolySoupFinishTriangleBuffer(Triangle4* lpBuffer, s32 liBufferSize, IntermediateTriangles* lpTemp,
                                     s32& liMainBufferPos, s32& liTempBufferPos)
    {
        using namespace rw::math::vpl;

        s32 liResult = 0;

        if (liTempBufferPos != 0)
        {
            if (liMainBufferPos >= liBufferSize)
            {
                --liMainBufferPos;
                liResult = 1;
            }

            PolySoupCopyTriangleBufferIntoTriangle4(lpBuffer, lpTemp, liMainBufferPos);

            VectorIntrinsic lTrue = VecNor(VecGetZero(), VecGetZero());
            VectorIntrinsic lResultMask = VecGetZero();

            s32 liRemaining = liTempBufferPos;

            lResultMask = VecRotateLeftWithMaskedInsertionImm<8, 0>(VecGetZero(), lTrue);
            --liRemaining;
            if (liRemaining > 0)
            {
                lResultMask = VecRotateLeftWithMaskedInsertionImm<12, 0>(VecGetZero(), lTrue);
                --liRemaining;
            }
            if (liRemaining > 0)
            {
                lResultMask = VecRotateLeftWithMaskedInsertionImm<14, 0>(VecGetZero(), lTrue);
            }

            lpBuffer[liMainBufferPos].mValidMasks = Triangle4::Mask4(lResultMask);

            liTempBufferPos = 0;
            ++liMainBufferPos;
        }

        return liResult;
    }

    // ------------------------------------------------------------------------
    // UnpackPolygonSoupVertices @0x8283B480 (40)
    //
    //   lvlx v12, soup            -> the soup's first 16 bytes, i.e. the raw
    //                                words {miPosX, miPosY, miPosZ, bits(mfScale)}
    //   vspltw v11, v12, 3        -> splat(mfScale)
    //   per vertex (6-byte stride, GetVertex(0) supplies the base):
    //     lvlx/lvrx/vor           -> the 16 bytes at &vertex[i] (unaligned)
    //     vperm  by unk_830393D0  -> bytes {00 00 00 01 | 00 00 02 03 |
    //                                       00 00 04 05 | 00 00 00 00}
    //     vand   by unk_830391F0  -> {0x0000FFFF, 0x0000FFFF, 0x0000FFFF, 0}
    //     vadduwm v12             -> integer add of the soup origin
    //     vcfsx  (SIGNED, UIMM 0) -> float
    //     vmulfp v11              -> * mfScale
    //     stvx128 -> out[i]       (16-byte stride)
    //
    // The two constants (CgsPolygonSoupVertex.cpp) make the packed components
    // zero-extended big-endian u16; the signed part of the sum is the soup's origin.
    //
    // ⚠️⚠️ AND THE w LANE IS JUNK, ON PURPOSE-BY-ACCIDENT, AND IS REPRODUCED.
    // The addend's lane 3 is the RAW BIT PATTERN of mfScale (it came in with the
    // `lvlx` of the soup header) and the mask's lane 3 is zero, so every unpacked
    // vertex gets `w = (f32)(s32)bits(mfScale) * mfScale` -- a large meaningless
    // float. It never reaches TestSphereTriangle4SOA (the extractor's transposes
    // take only the z lanes out of the merges that carry it), but it DOES travel
    // into Triangle4 through PolySoupAddToTriangleBuffer. Not "cleaned" to zero:
    // that would be a silent divergence from the console for no stated reason.
    //
    void UnpackPolygonSoupVertices(Vector3* lpOutVertexPositions,
                                   const PolygonSoup& lPolygonSoup)
    {
        u8 luVertIndex;                                            // DWARF :295
        const u8 luNumVerts = lPolygonSoup.GetNumVertices();       // :298
        const PolygonSoupVertex* lpInVertex = lPolygonSoup.GetVertex(0);
        Vector3* lpOutPosition = lpOutVertexPositions;
        const rw::math::vpu::VectorIntrinsic lSoupOffsets = lPolygonSoup.LoadVertexOffsetsAndCompressionGranularity();
        const rw::math::vpu::VectorIntrinsic lSoupCompression = rw::math::vpl::VecSplat_Word<3>(lSoupOffsets);

        for (luVertIndex = 0; luVertIndex < luNumVerts; luVertIndex++)
        {
            const rw::math::vpu::VectorIntrinsic lCompressedPosition = lpInVertex->LoadCompressedPosition();
            *lpOutPosition = PolygonSoupVertex::Decompress16BitVertexPositionWith32BitOffset(lCompressedPosition, lSoupOffsets, lSoupCompression);
            ++lpInVertex;
            ++lpOutPosition;
        }
    }

    // ARTIST 0x82844C80, DWARF :332: the soup's triangles that touch the sphere, four to a Triangle4. Returns the number of batches
    // written; *lpiOutOverun counts the triangles batches the buffer had no room for.
    s32 ExtractTriangle4ListIntersectingSphere(const PolygonSoup& lPolygonSoup,
                                               const Sphere&      lSphere,
                                               Triangle4*         lpTriangle4Buffer,
                                               s32                liBufferSize,
                                               s32*               lpiOutOverun)
    {
        using rw::math::vpu::GetVecFloat_Two;
        using rw::math::vpu::Mask4;

        IntermediateTriangles laTriangleBuffer[4];
        s32 liMainBufferPos = 0;
        s32 liTempBufferPos = 0;

        u16 luTriIndex, luQuad2Index, luTri4Index;

        u16 luQuadCount = lPolygonSoup.GetNumQuads();
        u16 luTriCount = lPolygonSoup.GetNumTriangles();
        u16 luQuad2Count = luQuadCount / 2;
        u16 luTri4Count = luTriCount / 4;
        u16 luQuadRemaining = luQuadCount - luQuad2Count * 2;
        u16 luTriRemaining = luTriCount - luTri4Count * 4;

        s32 liOverrun = 0;

        Vector3 laVectors[256];
        UnpackPolygonSoupVertices(laVectors, lPolygonSoup);

        const PolygonSoupPoly* lpPoly = reinterpret_cast<const PolygonSoupPoly*>(lPolygonSoup.GetPolygon(0));

        for (luQuad2Index = 0; luQuad2Index < luQuad2Count; luQuad2Index++)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ0V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            u32 luQ0Flags = lpPoly->GetCollisionTag();

            VecFloat lQ0EC0, lQ0EC1, lQ0EC2, lQ0EC3;
            lpPoly->LoadEdgeCosines(lQ0EC0, lQ0EC1, lQ0EC2, lQ0EC3);
            ++lpPoly;

            Vector3 lQ1V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ1V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ1V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ1V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            u32 luQ1Flags = lpPoly->GetCollisionTag();

            VecFloat lQ1EC0, lQ1EC1, lQ1EC2, lQ1EC3;
            lpPoly->LoadEdgeCosines(lQ1EC0, lQ1EC1, lQ1EC2, lQ1EC3);
            ++lpPoly;

            Mask4 lMask(PolySoupTestSphereQuad2(lSphere, lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lQ0V3.mV, lQ1V0.mV, lQ1V1.mV, lQ1V2.mV, lQ1V3.mV));

            if (lMask.GetX().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lQ0V0, lQ0V1, lQ0V2, lQ0EC0, GetVecFloat_Two(), lQ0EC2,
                                                         luQ0Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetY().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lQ0V3, lQ0V2, lQ0V1, lQ0EC3, GetVecFloat_Two(), lQ0EC1,
                                                         luQ0Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetZ().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lQ1V0, lQ1V1, lQ1V2, lQ1EC0, GetVecFloat_Two(), lQ1EC2,
                                                         luQ1Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetW().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lQ1V3, lQ1V2, lQ1V1, lQ1EC3, GetVecFloat_Two(), lQ1EC1,
                                                         luQ1Flags, liMainBufferPos, liTempBufferPos);
            }
        }

        if (luQuadRemaining)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ0V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            u32 luQ0Flags = lpPoly->GetCollisionTag();

            VecFloat lQ0EC0, lQ0EC1, lQ0EC2, lQ0EC3;
            lpPoly->LoadEdgeCosines(lQ0EC0, lQ0EC1, lQ0EC2, lQ0EC3);
            ++lpPoly;

            Mask4 lMask(PolySoupTestSphereQuad2(lSphere, lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lQ0V3.mV, lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lQ0V3.mV));

            if (lMask.GetX().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lQ0V0, lQ0V1, lQ0V2, lQ0EC0, GetVecFloat_Two(), lQ0EC2,
                                                         luQ0Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetY().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lQ0V3, lQ0V2, lQ0V1, lQ0EC3, GetVecFloat_Two(), lQ0EC1,
                                                         luQ0Flags, liMainBufferPos, liTempBufferPos);
            }
        }

        for (luTri4Index = 0; luTri4Index < luTri4Count; luTri4Index++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            u32 luT0Flags = lpPoly->GetCollisionTag();

            VecFloat lT0EC0, lT0EC1, lT0EC2, lT0EC3;
            lpPoly->LoadEdgeCosines(lT0EC0, lT0EC1, lT0EC2, lT0EC3);
            ++lpPoly;

            Vector3 lT1V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT1V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT1V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            u32 luT1Flags = lpPoly->GetCollisionTag();

            VecFloat lT1EC0, lT1EC1, lT1EC2, lT1EC3;
            lpPoly->LoadEdgeCosines(lT1EC0, lT1EC1, lT1EC2, lT1EC3);
            ++lpPoly;

            Vector3 lT2V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT2V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT2V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            u32 luT2Flags = lpPoly->GetCollisionTag();

            VecFloat lT2EC0, lT2EC1, lT2EC2, lT2EC3;
            lpPoly->LoadEdgeCosines(lT2EC0, lT2EC1, lT2EC2, lT2EC3);
            ++lpPoly;

            Vector3 lT3V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT3V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT3V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            u32 luT3Flags = lpPoly->GetCollisionTag();

            VecFloat lT3EC0, lT3EC1, lT3EC2, lT3EC3;
            lpPoly->LoadEdgeCosines(lT3EC0, lT3EC1, lT3EC2, lT3EC3);
            ++lpPoly;

            Mask4 lMask(TestSphereTriangle4(lSphere, lT0V0.mV, lT0V1.mV, lT0V2.mV, lT1V0.mV, lT1V1.mV, lT1V2.mV,
                                            lT2V0.mV, lT2V1.mV, lT2V2.mV, lT3V0.mV, lT3V1.mV, lT3V2.mV));

            if (lMask.GetX().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lT0V0, lT0V1, lT0V2, lT0EC0, lT0EC1, lT0EC2,
                                                         luT0Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetY().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lT1V0, lT1V1, lT1V2, lT1EC0, lT1EC1, lT1EC2,
                                                         luT1Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetZ().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lT2V0, lT2V1, lT2V2, lT2EC0, lT2EC1, lT2EC2,
                                                         luT2Flags, liMainBufferPos, liTempBufferPos);
            }
            if (lMask.GetW().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lT3V0, lT3V1, lT3V2, lT3EC0, lT3EC1, lT3EC2,
                                                         luT3Flags, liMainBufferPos, liTempBufferPos);
            }
        }

        for (luTriIndex = 0; luTriIndex < luTriRemaining; luTriIndex++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            u32 luT0Flags = lpPoly->GetCollisionTag();

            VecFloat lT0EC0, lT0EC1, lT0EC2, lT0EC3;
            lpPoly->LoadEdgeCosines(lT0EC0, lT0EC1, lT0EC2, lT0EC3);
            ++lpPoly;

            Mask4 lMask(TestSphereTriangle4(lSphere, lT0V0.mV, lT0V1.mV, lT0V2.mV, lT0V0.mV, lT0V1.mV, lT0V2.mV,
                                            lT0V0.mV, lT0V1.mV, lT0V2.mV, lT0V0.mV, lT0V1.mV, lT0V2.mV));

            if (lMask.GetX().GetBool())
            {
                liOverrun += PolySoupAddToTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, lT0V0, lT0V1, lT0V2, lT0EC0, lT0EC1, lT0EC2,
                                                         luT0Flags, liMainBufferPos, liTempBufferPos);
            }
        }

        liOverrun += PolySoupFinishTriangleBuffer(lpTriangle4Buffer, liBufferSize, laTriangleBuffer, liMainBufferPos, liTempBufferPos);

        if (lpiOutOverun)
        {
            *lpiOutOverun = liOverrun;
        }

        return liMainBufferPos;
    }

    // ARTIST 0x828455E8, DWARF :629.
    rw::math::vpu::MaskScalar TestSpherePolygonSoup(const PolygonSoup& lPolygonSoup,
                                                    const Sphere&      lSphere)
    {
        using rw::math::vpu::Mask4;
        using rw::math::vpu::MaskScalar;
        using rw::math::vpl::VecGetZero;
        using rw::math::vpl::VecNor;

        u16 luTriIndex, luQuad2Index, luTri4Index;

        u16 luQuadCount = lPolygonSoup.GetNumQuads();
        u16 luTriCount = lPolygonSoup.GetNumTriangles();
        u16 luQuad2Count = luQuadCount / 2;
        u16 luTri4Count = luTriCount / 4;
        u16 luQuadRemaining = luQuadCount - luQuad2Count * 2;
        u16 luTriRemaining = luTriCount - luTri4Count * 4;

        MaskScalar lTrueResult(VecNor(VecGetZero(), VecGetZero()));
        MaskScalar lFalseResult(VecGetZero());

        Vector3 laVectors[256];
        UnpackPolygonSoupVertices(laVectors, lPolygonSoup);

        const PolygonSoupPoly* lpPoly = reinterpret_cast<const PolygonSoupPoly*>(lPolygonSoup.GetPolygon(0));

        for (luQuad2Index = 0; luQuad2Index < luQuad2Count; luQuad2Index++)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ0V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            ++lpPoly;

            Vector3 lQ1V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ1V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ1V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ1V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            ++lpPoly;

            Mask4 lMask(PolySoupTestSphereQuad2(lSphere, lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lQ0V3.mV, lQ1V0.mV, lQ1V1.mV, lQ1V2.mV, lQ1V3.mV));

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetY().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetZ().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetW().GetBool())
            {
                return lTrueResult;
            }
        }

        if (luQuadRemaining)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ0V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            ++lpPoly;

            Mask4 lMask(PolySoupTestSphereQuad2(lSphere, lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lQ0V3.mV, lQ0V0.mV, lQ0V1.mV, lQ0V2.mV, lQ0V3.mV));

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetY().GetBool())
            {
                return lTrueResult;
            }
        }

        for (luTri4Index = 0; luTri4Index < luTri4Count; luTri4Index++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Vector3 lT1V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT1V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT1V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Vector3 lT2V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT2V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT2V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Vector3 lT3V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT3V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT3V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Mask4 lMask(TestSphereTriangle4(lSphere, lT0V0.mV, lT0V1.mV, lT0V2.mV, lT1V0.mV, lT1V1.mV, lT1V2.mV,
                                            lT2V0.mV, lT2V1.mV, lT2V2.mV, lT3V0.mV, lT3V1.mV, lT3V2.mV));

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetY().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetZ().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetW().GetBool())
            {
                return lTrueResult;
            }
        }

        for (luTriIndex = 0; luTriIndex < luTriRemaining; luTriIndex++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Mask4 lMask(TestSphereTriangle4(lSphere, lT0V0.mV, lT0V1.mV, lT0V2.mV, lT0V0.mV, lT0V1.mV, lT0V2.mV,
                                            lT0V0.mV, lT0V1.mV, lT0V2.mV, lT0V0.mV, lT0V1.mV, lT0V2.mV));

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
        }

        return lFalseResult;
    }

    // ARTIST 0x82839818, DWARF :890.
    inline rw::math::vpu::MaskScalar IntersectLinePolySoupTriangleDoubleSided(Vector3 lVert0, Vector3 lVert1, Vector3 lVert2,
                                                                       Vector3 lLineStart, Vector3 lLineEnd, VecFloat& lOutParam)
    {
        using rw::math::vpu::GetVecFloat_One;
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::MaskScalar;

        Vector3 lEdge0 = lVert1 - lVert0;
        Vector3 lEdge1 = lVert2 - lVert1;
        Vector3 lEdge2 = lVert0 - lVert2;
        Vector3 lNormal = Normalize(Cross(lEdge0, lEdge1));
        Vector3 lOut0 = Normalize(Cross(lEdge0, lNormal));
        Vector3 lOut1 = Normalize(Cross(lEdge1, lNormal));
        Vector3 lOut2 = Normalize(Cross(lEdge2, lNormal));

        VecFloat lTriPlaneOffset = Dot(lVert0, lNormal);
        VecFloat lStartPlaneOffset = Dot(lLineStart, lNormal);
        VecFloat lEndPlaneOffset = Dot(lLineEnd, lNormal);
        VecFloat lPlaneLength = lEndPlaneOffset - lStartPlaneOffset;
        VecFloat lParam = (lTriPlaneOffset - lStartPlaneOffset) / lPlaneLength;
        Vector3 lPosition = lLineStart + (lLineEnd - lLineStart) * lParam;

        VecFloat lrU = Dot(lPosition - lVert0, lOut0);
        VecFloat lrV = Dot(lPosition - lVert1, lOut1);
        VecFloat lrW = Dot(lPosition - lVert2, lOut2);

        MaskScalar lAllPositive = And(And(CompLessThan(GetVecFloat_Zero(), lrU), CompLessThan(GetVecFloat_Zero(), lrV)),
                                      CompLessThan(GetVecFloat_Zero(), lrW));
        MaskScalar lAllNegative = And(And(CompGreaterEqual(GetVecFloat_Zero(), lrU), CompGreaterEqual(GetVecFloat_Zero(), lrV)),
                                      CompGreaterEqual(GetVecFloat_Zero(), lrW));

        lOutParam = lParam;

        MaskScalar lRayIntersects = Or(lAllPositive, lAllNegative);
        MaskScalar lNoneParallel = CompNotEqual(lPlaneLength, GetVecFloat_Zero());
        MaskScalar lLinePlaneIntersects = And(CompGreaterEqual(lParam, GetVecFloat_Zero()), CompLessEqual(lParam, GetVecFloat_One()));

        return And(And(lRayIntersects, lNoneParallel), lLinePlaneIntersects);
    }

    // ARTIST 0x828399D8, DWARF :1148.
    inline rw::math::vpu::Mask4 IntersectLinePolySoupTriangleDoubleSided4(
        Vector3 lT0Vert0, Vector3 lT0Vert1, Vector3 lT0Vert2, Vector3 lT1Vert0, Vector3 lT1Vert1, Vector3 lT1Vert2,
        Vector3 lT2Vert0, Vector3 lT2Vert1, Vector3 lT2Vert2, Vector3 lT3Vert0, Vector3 lT3Vert1, Vector3 lT3Vert2,
        Vector3 lLineStart, Vector3 lLineEnd,
        VecFloat& lOutT0Result, VecFloat& lOutT1Result, VecFloat& lOutT2Result, VecFloat& lOutT3Result)
    {
        rw::math::vpu::Mask4 lResult;

        lResult.SetX(IntersectLinePolySoupTriangleDoubleSided(lT0Vert0, lT0Vert1, lT0Vert2, lLineStart, lLineEnd, lOutT0Result));
        lResult.SetY(IntersectLinePolySoupTriangleDoubleSided(lT1Vert0, lT1Vert1, lT1Vert2, lLineStart, lLineEnd, lOutT1Result));
        lResult.SetZ(IntersectLinePolySoupTriangleDoubleSided(lT2Vert0, lT2Vert1, lT2Vert2, lLineStart, lLineEnd, lOutT2Result));
        lResult.SetW(IntersectLinePolySoupTriangleDoubleSided(lT3Vert0, lT3Vert1, lT3Vert2, lLineStart, lLineEnd, lOutT3Result));

        return lResult;
    }

    // DWARF :1220: each quad is the triangles 0-1-2 and 3-2-1.
    inline rw::math::vpu::Mask4 IntersectLinePolySoupQuadDoubleSided2(
        Vector3 lQuad0Vertex0, Vector3 lQuad0Vertex1, Vector3 lQuad0Vertex2, Vector3 lQuad0Vertex3,
        Vector3 lQuad1Vertex0, Vector3 lQuad1Vertex1, Vector3 lQuad1Vertex2, Vector3 lQuad1Vertex3,
        Vector3 lLineStart, Vector3 lLineEnd,
        VecFloat& lOutT0Result, VecFloat& lOutT1Result, VecFloat& lOutT2Result, VecFloat& lOutT3Result)
    {
        return IntersectLinePolySoupTriangleDoubleSided4(lQuad0Vertex0, lQuad0Vertex1, lQuad0Vertex2,
                                                         lQuad0Vertex3, lQuad0Vertex2, lQuad0Vertex1,
                                                         lQuad1Vertex0, lQuad1Vertex1, lQuad1Vertex2,
                                                         lQuad1Vertex3, lQuad1Vertex2, lQuad1Vertex1,
                                                         lLineStart, lLineEnd,
                                                         lOutT0Result, lOutT1Result, lOutT2Result, lOutT3Result);
    }

    // ARTIST 0x8283B780, DWARF :1450.
    rw::math::vpu::MaskScalar TestLinePolygonSoupDoubleSided(const PolygonSoup& lPolygonSoup, Vector3 lLineStart, Vector3 lLineEnd)
    {
        using rw::math::vpu::Mask4;
        using rw::math::vpu::MaskScalar;
        using rw::math::vpl::VecGetZero;
        using rw::math::vpl::VecNor;

        u16 luTriIndex, luQuad2Index, luTri4Index;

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

        MaskScalar lTrueResult(VecNor(VecGetZero(), VecGetZero()));
        MaskScalar lFalseResult(VecGetZero());

        Vector3 laVectors[256];
        UnpackPolygonSoupVertices(laVectors, lPolygonSoup);

        const PolygonSoupPoly* lpPoly = reinterpret_cast<const PolygonSoupPoly*>(lPolygonSoup.GetPolygon(0));

        for (luQuad2Index = 0; luQuad2Index < luQuad2Count; luQuad2Index++)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ0V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            ++lpPoly;

            Vector3 lQ1V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ1V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ1V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ1V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupQuadDoubleSided2(lQ0V0, lQ0V1, lQ0V2, lQ0V3, lQ1V0, lQ1V1, lQ1V2, lQ1V3,
                                                                lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetY().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetZ().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetW().GetBool())
            {
                return lTrueResult;
            }
        }

        if (luQuadRemaining)
        {
            Vector3 lQ0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lQ0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lQ0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            Vector3 lQ0V3 = laVectors[lpPoly->mau8VertexIndex[3]];
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupQuadDoubleSided2(lQ0V0, lQ0V1, lQ0V2, lQ0V3, lQ0V0, lQ0V1, lQ0V2, lQ0V3,
                                                                lLineStart, lLineEnd, lT0Result, lT1Result, lT1Result, lT1Result);

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetY().GetBool())
            {
                return lTrueResult;
            }
        }

        for (luTri4Index = 0; luTri4Index < luTri4Count; luTri4Index++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Vector3 lT1V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT1V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT1V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Vector3 lT2V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT2V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT2V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Vector3 lT3V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT3V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT3V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupTriangleDoubleSided4(lT0V0, lT0V1, lT0V2, lT1V0, lT1V1, lT1V2, lT2V0, lT2V1, lT2V2, lT3V0, lT3V1, lT3V2,
                                                                    lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetY().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetZ().GetBool())
            {
                return lTrueResult;
            }
            if (lMask.GetW().GetBool())
            {
                return lTrueResult;
            }
        }

        for (luTriIndex = 0; luTriIndex < luTriRemaining; luTriIndex++)
        {
            Vector3 lT0V0 = laVectors[lpPoly->mau8VertexIndex[0]];
            Vector3 lT0V1 = laVectors[lpPoly->mau8VertexIndex[1]];
            Vector3 lT0V2 = laVectors[lpPoly->mau8VertexIndex[2]];
            ++lpPoly;

            Mask4 lMask = IntersectLinePolySoupTriangleDoubleSided4(lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2, lT0V0, lT0V1, lT0V2,
                                                                    lLineStart, lLineEnd, lT0Result, lT1Result, lT2Result, lT3Result);

            if (lMask.GetX().GetBool())
            {
                return lTrueResult;
            }
        }

        return lFalseResult;
    }
}
