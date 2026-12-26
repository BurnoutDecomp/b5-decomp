#include "vendor/renderware/collision/GPInstance.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73BF0 (slot 0x82CD3C40)

#include "vendor/renderware/collision/CollisionVolume.hpp"   // Volume (128-byte image)

#include <exception>   // std::bad_alloc's "bad allocation" message pointer (<exception>, XDK) is the .data word at 0x82F917F0 that
                          // precedes rwc_TriangleFaceNormalTolerance (0x82F917F4) in ARTIST's object: with it present before the
                          // two tolerances the XDK anchors them on the higher one (0x82BAA628 addi r6,r10,0x17f8, lfs -4(r6)).
#include <cstring>   // memcpy

// ===========================================================================
// rw::collision narrow-phase batch kernels -- reconstructed from
// BURNOUT_X360_ARTIST.XEX (dedicated VMX pass; every body uses
// the rw::math::vpu vector types).
//
//   rw::collision::PrimitiveBatchIntersect       @ 0x82BABC78
//   rw::collision::GPInstanceBatchIntersect1xN   @ 0x82BAB4A8
//   rw::collision::GPInstanceBatchIntersectNx1   @ 0x82BAACD8
//   rw::collision::ComputeContactPoints          @ 0x82BABDA8
//
// Shared vocabulary (GPInstance / Interval / PrimitivePairIntersectResult /
// rwc_FeatureIntersectionPrism / VolRef1xN) lives in GPInstance.hpp.
// ===========================================================================

namespace rw
{
namespace collision
{

// X360 flt_8218025C -- the degenerate single-contact gap guard (value attested
// by the export's literal 0.00000011920929 == FLT_EPSILON). Shared by both
// batch kernels and ComputeContactPoints.
static const f32 KF_DEGENERATE_GAP_EPSILON = 1.1920929e-7f;

// ===========================================================================
// rw::collision::FixUpTriangleResult @ 0x82BAA600 (1,748 B) and its three static helpers
//
// The contact-normal gate every contact-emitting path of this file ends with: for a TRIANGLE operand it is called
// with +normal on the first side and -normal on the second, and a zero return discards the contact.
//
// Source of the shape: the PS3 export names it _ZN2rw9collision19FixUpTriangleResultERKNS0_10GPTriangleENS_4math3vpu7Vector3E
// (0xDCE7D4; the PS3 build inlines its helpers, so only the signature and the two tolerance globals
// rwc_TriangleFaceNormalTolerance / rwc_TriangleEdgeCullingTolerance come from it); the bodies are the rwmath
// vpu forms the ARTIST asm shows (Dot / Cross / Normalize / VecFloat compares). The three helpers
// (0x82BAA2A8, 0x82BAA378, 0x82BAA4A8) are unnamed in ARTIST and in the PS3 export: their names below are provisional.
//
// Region numbering (ClassifyTriangleRegion): a three-bit edge mask, 1 / 2 / 4 = the sector of edge 0 / 1 / 2 and
// 3 / 5 / 6 = the vertex between edges (0, 1) / (0, 2) / (1, 2); 0 = the normal lies on the face.
//
// Evidence for the shapes that are not obvious:
//   * The result of the one-sided edge-fan helper is ONE full expression (`VecFloat(0.0f) > ... || (... >= ...)`):
//     only then does the 0.0f temporary outlive the first compare's condition-register word, which puts them in
//     separate stack slots (0x82BAA2D0 -0x10, 0x82BAA2DC -0xc).
//   * The helpers return a narrow bool (`clrlwi r3,r10,24` at 0x82BAA370); the callers narrow it again (0x82BAA794).
//   * One-sided arms are `flag && compare` / `!disable && fan && fan` expressions (their zero exit is the shared
//     `mr r3,r31` at 0x82BAA924); the two-sided arms are `if` / `return` chains (0x82BAAA0C `li r3,0`).
//   * The edge cosines are a Vector3 built from the three floats (0x82BAA6DC..0x82BAA700, fourth lane the integer
//     `stw 0`), read per lane through the VecFloatRefIndex form (`lvsl`, `vspltw`, `vperm`).
//   * The two tolerances (0x82F917F4 / 0x82F917F8, both 0x3F7FF62B) are non-const .data globals; the XDK anchors
//     both on the higher one in ARTIST's object (0x82BAA628 `addi r6,r10,0x17f8`, the lower read as -4(r6)) because
//     the word before them (0x82F917F0) is std::bad_alloc's message pointer: see the <exception> include.
//   * 0x821802C4 (.rdata) is the in-plane sector epsilon 0.05f, read straight from its object (`lvlx`).
// ===========================================================================

// 0x821802C4 (.rdata, 0x3D4CCCCD = 0.05f): the in-plane sector epsilon of ClassifyTriangleRegion (read at 0x82BAA4D0).
static const f32 KF_INPLANE_SECTOR_EPSILON = 0.05f;

// 0x82F917F4 (.data, 0x3F7FF62B = 0.99985f): the PS3 export names it rw::collision::rwc_TriangleFaceNormalTolerance;
// FixUpTriangleResult reads it at 0x82BAA64C.
static f32 rwc_TriangleFaceNormalTolerance = 0.99985f;
// 0x82F917F8 (.data, 0x3F7FF62B = 0.99985f): rwc_TriangleEdgeCullingTolerance, read at 0x82BAABB0 and 0x82BAAC28.
static f32 rwc_TriangleEdgeCullingTolerance = 0.99985f;

namespace
{
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82BAA2A8 (208 B, static, called only by 0x82BAA600).
    // One-sided edge-fan acceptance: r3 = edge axis, r4 = face normal, r5 = contact normal, r6 = edge cosine
    // (a VecFloat in memory), r7 = the edge's convex flag.
    bool AcceptEdgeFanOneSided(const rw::math::vpu::Vector3& arEdgeAxis, const rw::math::vpu::Vector3& arFaceNormal,
                               const rw::math::vpu::Vector3& arNormal, const rw::math::vpu::VecFloat& arEdgeCos,
                               u32 auEdgeConvex)
    {
        using namespace rw::math::vpu;
        // One full expression: its 0.0f temporary lives across both compares' condition-register words, which is what
        // puts the first compare's float temporary and its CR word in separate stack slots (0x82BAA2D0 -0x10, 0x82BAA2DC -0xc).
        return VecFloat(0.0f) > Dot(arNormal, Cross(arEdgeAxis, arFaceNormal))
            || (auEdgeConvex != 0 && Dot(Normalize(arNormal - arEdgeAxis * Dot(arNormal, arEdgeAxis)), arFaceNormal) >= arEdgeCos);
    }

    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82BAA378 (304 B, static, called only by 0x82BAA600).
    // Two-sided form: a non-convex edge measures against the back face instead of rejecting.
    bool AcceptEdgeFanTwoSided(const rw::math::vpu::Vector3& arEdgeAxis, const rw::math::vpu::Vector3& arFaceNormal,
                               const rw::math::vpu::Vector3& arNormal, const rw::math::vpu::VecFloat& arEdgeCos,
                               u32 auEdgeConvex)
    {
        using namespace rw::math::vpu;
        if (VecFloat(0.0f) > Dot(arNormal, Cross(arEdgeAxis, arFaceNormal)))
        {
            return true;
        }
        if (auEdgeConvex != 0)
        {
            return Dot(Normalize(arNormal - arEdgeAxis * Dot(arNormal, arEdgeAxis)), arFaceNormal) >= arEdgeCos;
        }
        return Dot(Normalize(arNormal - arEdgeAxis * Dot(arNormal, arEdgeAxis)), -arFaceNormal) >= arEdgeCos;
    }

    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82BAA4A8 (344 B, static, called only by 0x82BAA600).
    // Classifies an in-plane direction against the triangle's three edge directions into a three-bit edge mask:
    // 1 / 2 / 4 = the sector of edge 0 / 1 / 2 and 3 / 5 / 6 = the vertex between edges (0, 1) / (0, 2) / (1, 2).
    u32 ClassifyTriangleRegion(const GPTriangle& arTriangle, rw::math::vpu::Vector3 arDirection)
    {
        using namespace rw::math::vpu;
        const VecFloat lD0 = Dot(arDirection, arTriangle.mEdgeDirections[0]);   // lvx128 +0x40
        const VecFloat lD1 = Dot(arDirection, arTriangle.mEdgeDirections[1]);   // lvx128 +0x50
        const VecFloat lD2 = Dot(arDirection, arTriangle.mEdgeDirections[2]);   // lvx128 +0x60
        const VecFloat lEpsilon(KF_INPLANE_SECTOR_EPSILON);                     // 0x821802C4
        const VecFloat lNegEpsilon = -lEpsilon;

        if (lD0 > lEpsilon && lNegEpsilon > lD1)
        {
            return 6;
        }
        if (lD1 > lEpsilon && lNegEpsilon > lD2)
        {
            return 3;
        }
        if (lD2 > lEpsilon && lNegEpsilon > lD0)
        {
            return 5;
        }
        if (lD0 > -lD2 && -lD1 >= lD0)
        {
            return 4;
        }
        if (lD1 > -lD0 && -lD2 >= lD1)
        {
            return 2;
        }
        return 1;
    }
}

// DecFIGS _ZN2rw9collision19FixUpTriangleResultERKNS0_10GPTriangleENS_4math3vpu7Vector3E (0xDCE7D4); ARTIST 0x82BAA600.
// Accepts or discards a contact normal on a triangle: the vertex and edge sectors of ClassifyTriangleRegion are
// tested against the triangle's convexity / vertex-disable flags and, with FLAG_TRIANGLEUSEEDGECOS, its edge cosines.
RwBool FixUpTriangleResult(const GPTriangle& arTriangle, rw::math::vpu::Vector3 arNormal)
{
    using namespace rw::math::vpu;
    const u32 luFlags = arTriangle.mFlags;
    const Vector3 lFaceNormal = arTriangle.mFaceNormals[0];
    const VecFloat lFaceDot = Dot(arNormal, lFaceNormal);

    u32 luRegion = 0;
    if (rwc_TriangleFaceNormalTolerance > Abs(lFaceDot))
    {
        luRegion = ClassifyTriangleRegion(arTriangle, Normalize(arNormal - lFaceNormal * lFaceDot));
    }

    if ((luFlags & GPInstance::FLAG_TRIANGLEUSEEDGECOS) != 0)
    {
        const Vector3 lEdgeCos(arTriangle.mEdgeData[0], arTriangle.mEdgeData[1], arTriangle.mEdgeData[2]);

        if ((luFlags & GPInstance::FLAG_TRIANGLEONESIDED) != 0)
        {
            switch (luRegion)
            {
            case 0:
                return lFaceDot > 0.0f;
            case 1:
                return (luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX) && lFaceDot >= lEdgeCos[0];
            case 2:
                return (luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX) && lFaceDot >= lEdgeCos[1];
            case 4:
                return (luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX) && lFaceDot >= lEdgeCos[2];
            case 5:
                return (luFlags & GPInstance::FLAG_TRIANGLEVERT0DISABLE) == 0
                    && AcceptEdgeFanOneSided(-arTriangle.mEdgeDirections[0], lFaceNormal, arNormal, lEdgeCos[2],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX)
                    && AcceptEdgeFanOneSided(-arTriangle.mEdgeDirections[2], lFaceNormal, arNormal, lEdgeCos[0],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX);
            case 3:
                return (luFlags & GPInstance::FLAG_TRIANGLEVERT1DISABLE) == 0
                    && AcceptEdgeFanOneSided(-arTriangle.mEdgeDirections[2], lFaceNormal, arNormal, lEdgeCos[0],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX)
                    && AcceptEdgeFanOneSided(-arTriangle.mEdgeDirections[1], lFaceNormal, arNormal, lEdgeCos[1],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX);
            case 6:
                return (luFlags & GPInstance::FLAG_TRIANGLEVERT2DISABLE) == 0
                    && AcceptEdgeFanOneSided(-arTriangle.mEdgeDirections[1], lFaceNormal, arNormal, lEdgeCos[1],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX)
                    && AcceptEdgeFanOneSided(-arTriangle.mEdgeDirections[0], lFaceNormal, arNormal, lEdgeCos[2],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX);
            }
        }
        else
        {
            switch (luRegion)
            {
            case 0:
                return 1;
            case 1:
                if ((luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX) != 0)
                {
                    return lFaceDot >= lEdgeCos[0];
                }
                return -lFaceDot >= lEdgeCos[0];
            case 2:
                if ((luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX) != 0)
                {
                    return lFaceDot >= lEdgeCos[1];
                }
                return -lFaceDot >= lEdgeCos[1];
            case 4:
                if ((luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX) != 0)
                {
                    return lFaceDot >= lEdgeCos[2];
                }
                return -lFaceDot >= lEdgeCos[2];
            case 5:
                if ((luFlags & GPInstance::FLAG_TRIANGLEVERT0DISABLE) != 0)
                {
                    return 0;
                }
                return AcceptEdgeFanTwoSided(-arTriangle.mEdgeDirections[0], lFaceNormal, arNormal, lEdgeCos[2],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX)
                    && AcceptEdgeFanTwoSided(-arTriangle.mEdgeDirections[2], lFaceNormal, arNormal, lEdgeCos[0],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX);
            case 3:
                if ((luFlags & GPInstance::FLAG_TRIANGLEVERT1DISABLE) != 0)
                {
                    return 0;
                }
                return AcceptEdgeFanTwoSided(-arTriangle.mEdgeDirections[2], lFaceNormal, arNormal, lEdgeCos[0],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX)
                    && AcceptEdgeFanTwoSided(-arTriangle.mEdgeDirections[1], lFaceNormal, arNormal, lEdgeCos[1],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX);
            case 6:
                if ((luFlags & GPInstance::FLAG_TRIANGLEVERT2DISABLE) != 0)
                {
                    return 0;
                }
                return AcceptEdgeFanTwoSided(-arTriangle.mEdgeDirections[1], lFaceNormal, arNormal, lEdgeCos[1],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX)
                    && AcceptEdgeFanTwoSided(-arTriangle.mEdgeDirections[0], lFaceNormal, arNormal, lEdgeCos[2],
                                             luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX);
            }
        }
        return 1;
    }

    if ((luFlags & GPInstance::FLAG_TRIANGLEONESIDED) != 0)
    {
        if (luRegion == 0)
        {
            return lFaceDot > 0.0f;
        }
        if (lFaceDot > rwc_TriangleEdgeCullingTolerance)
        {
            return 1;
        }
        if (0.0f > lFaceDot)
        {
            return 0;
        }
    }
    else
    {
        if (luRegion == 0)
        {
            return 1;
        }
        if (Abs(lFaceDot) > rwc_TriangleEdgeCullingTolerance)
        {
            return 1;
        }
    }

    switch (luRegion)
    {
    case 1:
        return luFlags & GPInstance::FLAG_TRIANGLEEDGE0CONVEX;
    case 2:
        return luFlags & GPInstance::FLAG_TRIANGLEEDGE1CONVEX;
    case 4:
        return luFlags & GPInstance::FLAG_TRIANGLEEDGE2CONVEX;
    case 3:
        return (luFlags & GPInstance::FLAG_TRIANGLEVERT1DISABLE) == 0;
    case 5:
        return (luFlags & GPInstance::FLAG_TRIANGLEVERT0DISABLE) == 0;
    case 6:
        return (luFlags & GPInstance::FLAG_TRIANGLEVERT2DISABLE) == 0;
    default:
        return 1;
    }
}

// Tests both instances along the candidate normal: the pair's own direction takes its place when it separates them less than the distance, and
// it turns round when it runs from the second to the first. ARTIST expands it at all five places (0x82BAAF58..0x82BAB01C, 0x82BAB210..0x82BAB2E8,
// their twins in 0x82BAB4A8, 0x82BAC3A0..0x82BAC500) and keeps no copy, hence the forced inlining: only a function of its own gives the copy
// of the normal in v0 and v1 (0x82BAAF5C). No build at hand has its name.
static __forceinline void CheckNormal(const GPInstance& arInst1, const GPInstance& arInst2, const f32& arDistance, const rw::math::vpu::Vector3& arDirection, rw::math::vpu::Vector3& arNormal)
{
    using namespace rw::math::vpu;
    Interval lInterval1;
    Interval lInterval2;
    (arInst1.*(arInst1.mMethods.mGetInterval))(arNormal, lInterval1);
    (arInst2.*(arInst2.mMethods.mGetInterval))(arNormal, lInterval2);

    const VecFloat lSeparation1 = lInterval1.min - lInterval2.max;
    const VecFloat lSeparation2 = lInterval2.min - lInterval1.max;
    const MaskScalar lReversed = CompGreaterThan(lSeparation1, lSeparation2);
    if (arDistance > Select(lReversed, lSeparation1, lSeparation2))
    {
        arNormal = arDirection;
    }
    else if (lReversed.GetBool())
    {
        arNormal = -arNormal;
    }
}

// ===========================================================================
// rw::collision::GPInstanceBatchIntersectNx1, ARTIST 0x82BAACD8: many instances against one. The result buffer holds the pairs still in work
// and, from its start, the accepted ones. The volume tags of the instances land in the two volume words.
// ===========================================================================
s32 GPInstanceBatchIntersectNx1(PrimitivePairIntersectResult* lapResults, s32 aiResBufMaxSize,
                                const GPInstance* lapInsts1, s32 aiNum, const GPInstance& arInst2, f32 afPadding)
{
    using namespace rw::math::vpu;

    s32 liNumIntersections = 0;
    if (aiNum > aiResBufMaxSize)
    {
        aiNum = aiResBufMaxSize;
    }

    for (s32 liPair = 0; liPair < aiNum; ++liPair)
    {
        lapResults[liPair].distance = gapFindBestSeparatingDirection[lapInsts1[liPair].Type()][arInst2.Type()](
            lapResults[liPair].sepDir, lapInsts1[liPair], arInst2).GetFloat();
    }

    // The pairs further apart than their fatness and the padding drop out; the others get the features that face each other.
    for (s32 liPair = 0; liPair < aiNum; ++liPair)
    {
        const f32 lfMaximumDistance = (lapInsts1[liPair].Fatness() + afPadding) + arInst2.Fatness();
        if (lapResults[liPair].distance <= lfMaximumDistance)
        {
            lapResults[liPair].vNindex = liPair;
            (lapInsts1[liPair].*(lapInsts1[liPair].mMethods.mGetMaximumFeature))(1, lapResults[liPair].sepDir, lapResults[liPair].f1);
            (arInst2.*(arInst2.mMethods.mGetMaximumFeature))(0, -lapResults[liPair].sepDir, lapResults[liPair].f2);
        }
        else
        {
            lapResults[liPair].numPoints = 0;
            lapResults[liPair].vNindex = -1;
        }
    }

    // The accepted pairs move to the front of the buffer.
    for (s32 liPair = 0; liPair < aiNum; ++liPair)
    {

        rwc_FeatureIntersectionPrism lIntersection;
        lIntersection.normalOverride = 0;
        if (lapResults[liPair].vNindex >= 0 && FindFeatureIntersectionPrism(lIntersection, lapResults[liPair].f1, lapResults[liPair].f2, lapResults[liPair].sepDir) &&
            liNumIntersections < aiResBufMaxSize)
        {
            PrimitivePairIntersectResult& lrOut = lapResults[liNumIntersections];

            lrOut.numPoints = lIntersection.m_numpts;
            for (s32 liPoint = 0; liPoint < lIntersection.m_numpts; ++liPoint)
            {
                lrOut.pointsOn1[liPoint] = lIntersection.m_ptsOn1[liPoint];
                lrOut.pointsOn2[liPoint] = lIntersection.m_ptsOn2[liPoint];
            }

            if (lrOut.numPoints == 1)
            {
                // One point pair: the normal runs from point to point.
                lrOut.normal = lrOut.pointsOn2[0] - lrOut.pointsOn1[0];
                if (MagnitudeSquared(lrOut.normal).GetFloat() > KF_DEGENERATE_GAP_EPSILON)
                {
                    lrOut.normal = Normalize(lrOut.normal);

                    CheckNormal(lapInsts1[liPair], arInst2, lapResults[liPair].distance, lapResults[liPair].sepDir, lrOut.normal);
                }
                else
                {
                    lrOut.normal = lapResults[liPair].sepDir;
                }

                // Each point moves out along the normal by its side's fatness.
                lrOut.pointOn1 = lrOut.pointsOn1[0] + lrOut.normal * lapInsts1[liPair].FatnessVec();
                lrOut.pointOn2 = lrOut.pointsOn2[0] - lrOut.normal * arInst2.FatnessVec();
                for (u32 luPoint = 0; luPoint < lrOut.numPoints; ++luPoint)
                {
                    lrOut.pointsOn1[luPoint] += lrOut.normal * lapInsts1[liPair].FatnessVec();
                    lrOut.pointsOn2[luPoint] -= lrOut.normal * arInst2.FatnessVec();
                    lrOut.distances[luPoint] = Dot(lrOut.pointsOn2[luPoint] - lrOut.pointsOn1[luPoint], lrOut.normal).GetFloat();
                }
                lrOut.distance = Dot(lrOut.pointOn2 - lrOut.pointOn1, lrOut.normal).GetFloat();
            }
            else
            {
                // The reference points are the mean of the points of each side.
                lrOut.pointOn1 = Vector3(0.0f, 0.0f, 0.0f);
                lrOut.pointOn2 = Vector3(0.0f, 0.0f, 0.0f);
                for (u32 luPoint = 0; luPoint < lrOut.numPoints; ++luPoint)
                {
                    lrOut.pointOn1 += lrOut.pointsOn1[luPoint];
                    lrOut.pointOn2 += lrOut.pointsOn2[luPoint];
                }
                lrOut.pointOn1 *= VecFloat(1.0f / lrOut.numPoints);
                lrOut.pointOn2 *= VecFloat(1.0f / lrOut.numPoints);

                if (lIntersection.normalOverride)
                {
                    lrOut.normal = lIntersection.normal;

                    CheckNormal(lapInsts1[liPair], arInst2, lapResults[liPair].distance, lapResults[liPair].sepDir, lrOut.normal);
                }
                else
                {
                    lrOut.normal = lapResults[liPair].sepDir;
                }

                lrOut.pointOn1 += lrOut.normal * lapInsts1[liPair].FatnessVec();
                lrOut.pointOn2 -= lrOut.normal * arInst2.FatnessVec();
                for (u32 luPoint = 0; luPoint < lrOut.numPoints; ++luPoint)
                {
                    lrOut.pointsOn1[luPoint] += lrOut.normal * lapInsts1[liPair].FatnessVec();
                    lrOut.pointsOn2[luPoint] -= lrOut.normal * arInst2.FatnessVec();
                    lrOut.distances[luPoint] = Dot(lrOut.pointsOn2[luPoint] - lrOut.pointsOn1[luPoint], lrOut.normal).GetFloat();
                }
                lrOut.distance = Dot(lrOut.pointOn2 - lrOut.pointOn1, lrOut.normal).GetFloat();
            }

            if (lapInsts1[liPair].Type() == GPInstance::TRIANGLE)
            {
                if (!FixUpTriangleResult(static_cast<const GPTriangle&>(lapInsts1[liPair]), lrOut.normal))
                {
                    lrOut.numPoints = 0;
                }
            }
            if (arInst2.Type() == GPInstance::TRIANGLE)
            {
                if (!FixUpTriangleResult(static_cast<const GPTriangle&>(arInst2), -lrOut.normal))
                {
                    lrOut.numPoints = 0;
                }
            }

            if (lrOut.numPoints)
            {
                lrOut.v1 = reinterpret_cast<const Volume*>(lapInsts1[liPair].mVolumeTag);
                lrOut.tag1 = lapInsts1[liPair].mUserTag;
                lrOut.v2 = reinterpret_cast<const Volume*>(arInst2.mVolumeTag);
                lrOut.tag2 = arInst2.mUserTag;
                lrOut.sepDir = lapResults[liPair].sepDir;
                std::memcpy(&lrOut.f1, &lapResults[liPair].f1, sizeof(Feature));
                std::memcpy(&lrOut.f2, &lapResults[liPair].f2, sizeof(Feature));
                ++liNumIntersections;
            }
        }
    }

    return liNumIntersections;
}

// ===========================================================================
// rw::collision::GPInstanceBatchIntersect1xN, ARTIST 0x82BAB4A8: one instance against many, as the form above.
// ===========================================================================
s32 GPInstanceBatchIntersect1xN(PrimitivePairIntersectResult* lapResults, s32 aiResBufMaxSize,
                                const GPInstance& arInst1, const GPInstance* lapInsts2, s32 aiNum, f32 afPadding)
{
    using namespace rw::math::vpu;

    s32 liNumIntersections = 0;
    if (aiNum > aiResBufMaxSize)
    {
        aiNum = aiResBufMaxSize;
    }

    for (s32 liPair = 0; liPair < aiNum; ++liPair)
    {
        lapResults[liPair].distance = gapFindBestSeparatingDirection[arInst1.Type()][lapInsts2[liPair].Type()](
            lapResults[liPair].sepDir, arInst1, lapInsts2[liPair]).GetFloat();
    }

    // The pairs further apart than their fatness and the padding drop out; the others get the features that face each other.
    for (s32 liPair = 0; liPair < aiNum; ++liPair)
    {
        if (lapResults[liPair].distance <= (lapInsts2[liPair].Fatness() + afPadding) + arInst1.Fatness())
        {
            lapResults[liPair].vNindex = liPair;
            (arInst1.*(arInst1.mMethods.mGetMaximumFeature))(1, lapResults[liPair].sepDir, lapResults[liPair].f1);
            (lapInsts2[liPair].*(lapInsts2[liPair].mMethods.mGetMaximumFeature))(0, -lapResults[liPair].sepDir, lapResults[liPair].f2);
        }
        else
        {
            lapResults[liPair].numPoints = 0;
            lapResults[liPair].vNindex = -1;
        }
    }

    // The accepted pairs move to the front of the buffer.
    for (s32 liPair = 0; liPair < aiNum; ++liPair)
    {

        rwc_FeatureIntersectionPrism lIntersection;
        lIntersection.normalOverride = 0;
        if (lapResults[liPair].vNindex >= 0 && FindFeatureIntersectionPrism(lIntersection, lapResults[liPair].f1, lapResults[liPair].f2, lapResults[liPair].sepDir) &&
            liNumIntersections < aiResBufMaxSize)
        {
            PrimitivePairIntersectResult& lrOut = lapResults[liNumIntersections];

            lrOut.numPoints = lIntersection.m_numpts;
            for (s32 liPoint = 0; liPoint < lIntersection.m_numpts; ++liPoint)
            {
                lrOut.pointsOn1[liPoint] = lIntersection.m_ptsOn1[liPoint];
                lrOut.pointsOn2[liPoint] = lIntersection.m_ptsOn2[liPoint];
            }

            if (lrOut.numPoints == 1)
            {
                // One point pair: the normal runs from point to point.
                lrOut.normal = lrOut.pointsOn2[0] - lrOut.pointsOn1[0];
                if (MagnitudeSquared(lrOut.normal).GetFloat() > KF_DEGENERATE_GAP_EPSILON)
                {
                    lrOut.normal = Normalize(lrOut.normal);

                    CheckNormal(arInst1, lapInsts2[liPair], lapResults[liPair].distance, lapResults[liPair].sepDir, lrOut.normal);
                }
                else
                {
                    lrOut.normal = lapResults[liPair].sepDir;
                }

                // Each point moves out along the normal by its side's fatness.
                lrOut.pointOn1 = lrOut.pointsOn1[0] + lrOut.normal * arInst1.FatnessVec();
                lrOut.pointOn2 = lrOut.pointsOn2[0] - lrOut.normal * lapInsts2[liPair].FatnessVec();
                for (u32 luPoint = 0; luPoint < lrOut.numPoints; ++luPoint)
                {
                    lrOut.pointsOn1[luPoint] += lrOut.normal * arInst1.FatnessVec();
                    lrOut.pointsOn2[luPoint] -= lrOut.normal * lapInsts2[liPair].FatnessVec();
                    lrOut.distances[luPoint] = Dot(lrOut.pointsOn2[luPoint] - lrOut.pointsOn1[luPoint], lrOut.normal).GetFloat();
                }
                lrOut.distance = Dot(lrOut.pointOn2 - lrOut.pointOn1, lrOut.normal).GetFloat();
            }
            else
            {
                // The reference points are the mean of the points of each side.
                lrOut.pointOn1 = Vector3(0.0f, 0.0f, 0.0f);
                lrOut.pointOn2 = Vector3(0.0f, 0.0f, 0.0f);
                for (u32 luPoint = 0; luPoint < lrOut.numPoints; ++luPoint)
                {
                    lrOut.pointOn1 += lrOut.pointsOn1[luPoint];
                    lrOut.pointOn2 += lrOut.pointsOn2[luPoint];
                }
                lrOut.pointOn1 *= VecFloat(1.0f / lrOut.numPoints);
                lrOut.pointOn2 *= VecFloat(1.0f / lrOut.numPoints);

                if (lIntersection.normalOverride)
                {
                    lrOut.normal = lIntersection.normal;

                    CheckNormal(arInst1, lapInsts2[liPair], lapResults[liPair].distance, lapResults[liPair].sepDir, lrOut.normal);
                }
                else
                {
                    lrOut.normal = lapResults[liPair].sepDir;
                }

                lrOut.pointOn1 += lrOut.normal * arInst1.FatnessVec();
                lrOut.pointOn2 -= lrOut.normal * lapInsts2[liPair].FatnessVec();
                for (u32 luPoint = 0; luPoint < lrOut.numPoints; ++luPoint)
                {
                    lrOut.pointsOn1[luPoint] += lrOut.normal * arInst1.FatnessVec();
                    lrOut.pointsOn2[luPoint] -= lrOut.normal * lapInsts2[liPair].FatnessVec();
                    lrOut.distances[luPoint] = Dot(lrOut.pointsOn2[luPoint] - lrOut.pointsOn1[luPoint], lrOut.normal).GetFloat();
                }
                lrOut.distance = Dot(lrOut.pointOn2 - lrOut.pointOn1, lrOut.normal).GetFloat();
            }

            if (arInst1.Type() == GPInstance::TRIANGLE)
            {
                if (!FixUpTriangleResult(static_cast<const GPTriangle&>(arInst1), lrOut.normal))
                {
                    lrOut.numPoints = 0;
                }
            }
            if (lapInsts2[liPair].Type() == GPInstance::TRIANGLE)
            {
                if (!FixUpTriangleResult(static_cast<const GPTriangle&>(lapInsts2[liPair]), -lrOut.normal))
                {
                    lrOut.numPoints = 0;
                }
            }

            if (lrOut.numPoints)
            {
                lrOut.v1 = reinterpret_cast<const Volume*>(arInst1.mVolumeTag);
                lrOut.tag1 = arInst1.mUserTag;
                lrOut.v2 = reinterpret_cast<const Volume*>(lapInsts2[liPair].mVolumeTag);
                lrOut.tag2 = lapInsts2[liPair].mUserTag;
                lrOut.sepDir = lapResults[liPair].sepDir;
                std::memcpy(&lrOut.f1, &lapResults[liPair].f1, sizeof(Feature));
                std::memcpy(&lrOut.f2, &lapResults[liPair].f2, sizeof(Feature));
                ++liNumIntersections;
            }
        }
    }

    return liNumIntersections;
}

// ===========================================================================
// rw::collision::PrimitiveBatchIntersect, ARTIST 0x82BABC78; called by VolumeVolumeQuery::GetPrimitiveIntersections. Each group of the overlap
// buffer is one volume against several: all become instances, and the kernel of the group's order tests them.
// ===========================================================================
s32 PrimitiveBatchIntersect(PrimitivePairIntersectResult* lapResults,
                            s32 aiResBufMaxSize,
                            GPInstance* lapInstancingBuffer,
                            VolRef1xN* lapPairs, s32 aiNumPairs,
                            f32 afPadding)
{
    s32 liNumIntersections = 0;

    for (s32 liGroup = 0; liGroup < aiNumPairs; ++liGroup)
    {
        if (liNumIntersections < aiResBufMaxSize)
        {
            lapPairs->vRef1->volume->CreateGPInstance(lapInstancingBuffer[0], lapPairs->vRef1->tm);
            lapInstancingBuffer[0].mUserTag = lapPairs->vRef1->tag;

            for (u32 luRef = 0; luRef < lapPairs->vRefsNCount; ++luRef)
            {
                lapPairs->vRefsN[luRef]->volume->CreateGPInstance(lapInstancingBuffer[luRef + 1], lapPairs->vRefsN[luRef]->tm);
                lapInstancingBuffer[luRef + 1].mUserTag = lapPairs->vRefsN[luRef]->tag;
            }

            if (lapPairs->volumesSwapped)
            {
                liNumIntersections += GPInstanceBatchIntersectNx1(lapResults + liNumIntersections, aiResBufMaxSize - liNumIntersections,
                                                                  lapInstancingBuffer + 1, lapPairs->vRefsNCount, lapInstancingBuffer[0], afPadding);
            }
            else
            {
                liNumIntersections += GPInstanceBatchIntersect1xN(lapResults + liNumIntersections, aiResBufMaxSize - liNumIntersections,
                                                                  lapInstancingBuffer[0], lapInstancingBuffer + 1, lapPairs->vRefsNCount, afPadding);
            }
        }
        lapPairs = lapPairs->NextGroup();
    }

    return liNumIntersections;
}

// ===========================================================================
// rw::collision::ComputeContactPoints, ARTIST 0x82BABDA8; called by ContactGeneratorJob::CollideGPInstances. The contact points of one pair:
// the best separating direction, the two features that face it and the prism between them. A single point pair gives its own normal, and a
// normal of the prism's own is used when it separates the pair as far as the direction does. Returns the number of point pairs, 0 on a miss.
// ===========================================================================
u32 ComputeContactPoints(const GPInstance& arGP1, const GPInstance& arGP2,
                         const f32& arPadding, GPInstance::ContactPoints& arResult)
{
    using namespace rw::math::vpu;

    Vector3 lDirection;
    const f32 lfDistance = gapFindBestSeparatingDirection[arGP1.Type()][arGP2.Type()](lDirection, arGP1, arGP2).GetFloat();

    if (lfDistance <= arGP2.Fatness() + arPadding + arGP1.Fatness())
    {
        Feature lFeature1;
        Feature lFeature2;
        (arGP1.*(arGP1.mMethods.mGetMaximumFeature))(1, lDirection, lFeature1);
        (arGP2.*(arGP2.mMethods.mGetMaximumFeature))(0, -lDirection, lFeature2);

        rwc_FeatureIntersectionPrism lIntersection;
        lIntersection.normalOverride = 0;
        if (FindFeatureIntersectionPrism(lIntersection, lFeature1, lFeature2, lDirection))
        {
            Vector3 lNormal = lDirection;

            // One point pair: the normal runs from point to point (0x82BABEC0..0x82BABF48).
            if (lIntersection.m_numpts == 1)
            {
                Vector3 lPointNormal;
                const f32 lfLength = NormalizeReturnMagnitude(lIntersection.m_ptsOn2[0] - lIntersection.m_ptsOn1[0], lPointNormal).GetFloat();
                if (lfLength > KF_DEGENERATE_GAP_EPSILON)
                {
                    lIntersection.normalOverride = 1;
                    lIntersection.normal = lPointNormal;
                }
            }

            // The separation along the prism's normal, and the side it points to (0x82BABF58..0x82BAC024).
            if (lIntersection.normalOverride)
            {
                Interval lInterval1;
                Interval lInterval2;
                (arGP1.*(arGP1.mMethods.mGetInterval))(lIntersection.normal, lInterval1);
                (arGP2.*(arGP2.mMethods.mGetInterval))(lIntersection.normal, lInterval2);

                const VecFloat lSeparation1 = lInterval1.min - lInterval2.max;
                const VecFloat lSeparation2 = lInterval2.min - lInterval1.max;
                const MaskScalar lReversed = CompGreaterThan(lSeparation1, lSeparation2);
                if (Select(lReversed, lSeparation1, lSeparation2) >= lfDistance)
                {
                    if (lReversed.GetBool())
                    {
                        lNormal = -lIntersection.normal;
                    }
                    else
                    {
                        lNormal = lIntersection.normal;
                    }
                }
            }

            if (arGP1.Type() == GPInstance::TRIANGLE)
            {
                if (!FixUpTriangleResult(static_cast<const GPTriangle&>(arGP1), lNormal))
                {
                    return 0;
                }
            }
            if (arGP2.Type() == GPInstance::TRIANGLE)
            {
                if (!FixUpTriangleResult(static_cast<const GPTriangle&>(arGP2), -lNormal))
                {
                    return 0;
                }
            }

            arResult.volumeTag1 = arGP1.mVolumeTag;
            arResult.volumeTag2 = arGP2.mVolumeTag;
            arResult.userTag1 = arGP1.mUserTag;
            arResult.userTag2 = arGP2.mUserTag;
            arResult.normal = -lNormal;
            arResult.numPoints = lIntersection.m_numpts;

            // The points move out along the normal by each side's fatness (0x82BAC0AC..0x82BAC104).
            const Vector3 lOffset1 = lNormal * arGP1.FatnessVec();
            const Vector3 lOffset2 = lNormal * arGP2.FatnessVec();
            for (u32 luPoint = 0; luPoint < arResult.numPoints; ++luPoint)
            {
                arResult.pointPairs[luPoint].p1 = lIntersection.m_ptsOn1[luPoint] + lOffset1;
                arResult.pointPairs[luPoint].p2 = lIntersection.m_ptsOn2[luPoint] - lOffset2;
            }

            return arResult.numPoints;
        }
    }

    return 0;
}

// ===========================================================================
// rw::collision::PrimitivePairIntersect, ARTIST 0x82BAC130: one volume against another, for VehicleManager::PredictCarCarIntersection and
// the overlap culling. The caller may pass the separating direction (its distance in w); without it the pair's own test finds one. The result
// holds the features and the direction even when the features do not meet, and is complete when a one-sided triangle turns the contact down.
// ===========================================================================
RwBool PrimitivePairIntersect(PrimitivePairIntersectResult& arResult,
                              const Volume* apVolume1,
                              const rw::math::vpu::Matrix44Affine* apMtx1,
                              const Volume* apVolume2,
                              const rw::math::vpu::Matrix44Affine* apMtx2,
                              f32 afPadding,
                              const rw::math::vpu::Vector4* apSepDir)
{
    using namespace rw::math::vpu;

    if (!(apVolume1->muFlags & 1) || !(apVolume2->muFlags & 1))
    {
        return 0;
    }

    GPInstance lInst1;
    GPInstance lInst2;
    apVolume1->CreateGPInstance(lInst1, apMtx1);
    apVolume2->CreateGPInstance(lInst2, apMtx2);

    Vector3 lDirection;
    f32 lfDistance;
    if (apSepDir != 0)
    {
        lDirection = Vector3(apSepDir->X(), apSepDir->Y(), apSepDir->Z());
        lfDistance = apSepDir->W();
    }
    else
    {
        lfDistance = gapFindBestSeparatingDirection[lInst1.Type()][lInst2.Type()](lDirection, lInst1, lInst2).GetFloat();
    }

    if (lfDistance > apVolume2->mfRadius + apVolume1->mfRadius + afPadding)
    {
        return 0;
    }

    arResult.sepDist = lfDistance;
    arResult.sepDir = lDirection;

    Feature lFeature1;
    Feature lFeature2;
    (lInst1.*(lInst1.mMethods.mGetMaximumFeature))(1, lDirection, lFeature1);
    (lInst2.*(lInst2.mMethods.mGetMaximumFeature))(0, -lDirection, lFeature2);

    rwc_FeatureIntersectionPrism lIntersection;
    lIntersection.normalOverride = 0;
    if (!FindFeatureIntersectionPrism(lIntersection, lFeature1, lFeature2, lDirection))
    {
        std::memcpy(&arResult.f1, &lFeature1, sizeof(Feature));
        std::memcpy(&arResult.f2, &lFeature2, sizeof(Feature));
        return 0;
    }
    std::memcpy(&arResult.f1, &lFeature1, sizeof(Feature));
    std::memcpy(&arResult.f2, &lFeature2, sizeof(Feature));

    if (lIntersection.m_numpts == 1)
    {
        // One point pair: the normal runs from point to point (0x82BAC31C..0x82BAC454).
        arResult.normal = lIntersection.m_ptsOn2[0] - lIntersection.m_ptsOn1[0];
        if (MagnitudeSquared(arResult.normal).GetFloat() > KF_DEGENERATE_GAP_EPSILON)
        {
            arResult.normal = Normalize(arResult.normal);

            CheckNormal(lInst1, lInst2, lfDistance, lDirection, arResult.normal);
        }
        else
        {
            arResult.normal = lDirection;
        }
    }
    else if (lIntersection.normalOverride)
    {
        // The prism's own normal, where it separates the pair as far as the direction does (0x82BAC464..0x82BAC4F4).
        arResult.normal = lIntersection.normal;

        CheckNormal(lInst1, lInst2, lfDistance, lDirection, arResult.normal);
    }
    else
    {
        arResult.normal = lDirection;
    }

    arResult.v1 = apVolume1;
    arResult.tag1 = 0;
    arResult.v2 = apVolume2;
    arResult.tag2 = 0;
    arResult.numPoints = lIntersection.m_numpts;
    for (u32 luPoint = 0; luPoint < arResult.numPoints; ++luPoint)
    {
        arResult.pointsOn1[luPoint] = lIntersection.m_ptsOn1[luPoint];
        arResult.pointsOn2[luPoint] = lIntersection.m_ptsOn2[luPoint];
    }

    // The reference points are the mean of the points of each side.
    if (arResult.numPoints == 1)
    {
        arResult.pointOn1 = arResult.pointsOn1[0];
        arResult.pointOn2 = arResult.pointsOn2[0];
    }
    else
    {
        arResult.pointOn1 = Vector3(0.0f, 0.0f, 0.0f);
        arResult.pointOn2 = Vector3(0.0f, 0.0f, 0.0f);
        for (u32 luPoint = 0; luPoint < arResult.numPoints; ++luPoint)
        {
            arResult.pointOn1 += arResult.pointsOn1[luPoint];
            arResult.pointOn2 += arResult.pointsOn2[luPoint];
        }
        arResult.pointOn1 *= VecFloat(1.0f / arResult.numPoints);
        arResult.pointOn2 *= VecFloat(1.0f / arResult.numPoints);
    }

    // Each point moves out along the normal by its side's fatness (0x82BAC68C..0x82BAC740).
    arResult.pointOn1 += arResult.normal * VecFloat(apVolume1->mfRadius);
    arResult.pointOn2 -= arResult.normal * VecFloat(apVolume2->mfRadius);
    for (u32 luPoint = 0; luPoint < arResult.numPoints; ++luPoint)
    {
        arResult.pointsOn1[luPoint] += arResult.normal * VecFloat(apVolume1->mfRadius);
        arResult.pointsOn2[luPoint] -= arResult.normal * VecFloat(apVolume2->mfRadius);
        arResult.distances[luPoint] = Dot(arResult.pointsOn2[luPoint] - arResult.pointsOn1[luPoint], arResult.normal).GetFloat();
    }
    arResult.distance = Dot(arResult.pointOn2 - arResult.pointOn1, arResult.normal).GetFloat();

    if (lInst1.Type() == GPInstance::TRIANGLE)
    {
        if (!FixUpTriangleResult(static_cast<const GPTriangle&>(lInst1), arResult.normal))
        {
            return 0;
        }
    }
    if (lInst2.Type() == GPInstance::TRIANGLE)
    {
        if (!FixUpTriangleResult(static_cast<const GPTriangle&>(lInst2), -arResult.normal))
        {
            return 0;
        }
    }

    return 1;
}

} // namespace collision
} // namespace rw
