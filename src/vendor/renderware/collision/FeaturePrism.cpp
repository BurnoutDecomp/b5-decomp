#include "rw/math/fpu/constants.h"
#include "rw/core/resource/resourcetarget.h"   // the unit holds the lane names (0x8218096C), but not the rest of rwcore
#include "vendor/renderware/collision/GPInstance.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73DF0 (slot 0x82CD3C7C)

#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector4_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"   // Transpose(Matrix44)

#include <cmath>   // fabsf

// ===========================================================================
// rw::collision: the contact points of two features (vertices, edges, faces), written from ARTIST in the vector types.
//
//   rw::collision::FindIntervalOverlap           @ 0x82BB7828
//   rw::collision::FindEdgeEdgePrism             @ 0x82BB78A8
//   rw::collision::FindEdgePointPrism            @ 0x82BB77C0
//   rw::collision::FindFacePointPrism            @ 0x82BB7F18
//   rw::collision::FaceConstrainPoint            @ 0x82BB8050
//   rw::collision::FindFaceEdgePrismInterval     @ 0x82BB81D0  (TU-local)
//   rw::collision::FindFaceEdgePrism             @ 0x82BB83A8
//   rw::collision::FindFaceFacePrism             @ 0x82BB8798
//   rw::collision::FindFaceFacePrism4x3          @ 0x82BB8CA0
//   rw::collision::FindFaceFacePrism4x4          @ 0x82BB9400
//   rw::collision::FindFeatureIntersectionPrism  @ 0x82BB9BD8
//
// FaceConstrainPoint has its name from the PS3 build; FindFaceEdgePrismInterval has none in any build, and is named by us.
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    // The point where a ray meets a plane (PS3 0xDE00DC, which has the name and the signature). ARTIST expands it at 0x82BB7C68..0x82BB7CE8,
    // 0x82BB7CEC..0x82BB7D28, 0x82BB7D2C..0x82BB7D64 and 0x82BB7D68..0x82BB7DA0.
    inline rw::math::vpu::Vector3 IntersectRayWithPlane(const rw::math::vpu::Vector3& arBase, const rw::math::vpu::Vector3& arDir,
                                                        const rw::math::vpu::Vector3& arPlanePoint, const rw::math::vpu::Vector3& arPlaneNormal)
    {
        return arBase + arDir * (rw::math::vpu::Dot(arPlanePoint - arBase, arPlaneNormal) / rw::math::vpu::Dot(arDir, arPlaneNormal));
    }

    // Moves a point onto the line of a ray (PS3 0xDE0154). ARTIST expands it four times at 0x82BB7DA4..0x82BB7E14.
    inline void ConstrainPointToRay(rw::math::vpu::Vector3& arPoint, const rw::math::vpu::Vector3& arBase, const rw::math::vpu::Vector3& arDir)
    {
        arPoint = arBase + arDir * rw::math::vpu::Dot(arPoint - arBase, arDir);
    }

    // The interval between two projections in either order (0x82BB7B64..0x82BB7BAC, twice). Our name: no build has one.
    inline Interval OrderedInterval(rw::math::vpu::VecFloat::InParam a, rw::math::vpu::VecFloat::InParam b)
    {
        using namespace rw::math::vpu;
        Interval lResult;
        lResult.min = Select(CompLessThan(a, b), a, b);
        lResult.max = Select(CompLessThan(a, b), b, a);
        return lResult;
    }
}

// ===========================================================================
// rw::collision::FindIntervalOverlap @ 0x82BB7828
// Called by (1): rw::collision::FindEdgeEdgePrism.
//
// The body is three lvx128/vcmpgtfp./mfocrf(CR6) blocks. Every vector select
// is a WHOLE-REGISTER select driven by the CR6[0] "all four lanes true"
// record bit (not a per-lane vsel), so it lowers exactly to a branch on an
// all-lanes strict greater-than. The typed VecFloat comparisons emit the
// CR6 spills shown at 0x82BB7838, 0x82BB7860 and 0x82BB788C.
//
// result.min = the higher of the two lower-bound rows: interval1's row is
// kept only when interval1.min > interval2.min in ALL lanes (bne on CR6[0]);
// any tie or mixed lane falls through to interval2's row (mr r10, r5).
// result.max = the lower of the two upper-bound rows: note the REVERSED
// compare operands -- interval1's row is kept only when interval2.max >
// interval1.max in all lanes, so a tie selects interval2's row.
// Returns 1 when result.max > result.min in all four lanes (the third
// vcmpgtfp., issued against the chosen max register and the min row re-loaded
// from *lpResult), else 0.
// ===========================================================================
u32 FindIntervalOverlap(Interval* lpResult,
                        const Interval* lpInterval1, const Interval* lpInterval2)
{
    lpResult->min = lpInterval1->min > lpInterval2->min
                        ? lpInterval1->min : lpInterval2->min;
    lpResult->max = lpInterval2->max > lpInterval1->max
                        ? lpInterval1->max : lpInterval2->max;
    return lpResult->max > lpResult->min;
}

// ===========================================================================
// rw::collision::FindEdgeEdgePrism, ARTIST 0x82BB78A8. Skew edges meet at their nearest points (0x82BB7910); parallel ones at the two ends
// of the stretch they share along one axis (0x82BB7BBC), or at the two ends that face each other (0x82BB7E20). Always returns 1.
// ===========================================================================
RwBool FindEdgeEdgePrism(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2,
                         Feature& arEdgeFeature1, Feature& arEdgeFeature2, const rw::math::vpu::Vector3& arSepDir)
{
    using namespace rw::math::vpu;

    const Vector3 lDir1 = arEdgeFeature1.edges[0].dir;
    const Vector3 lDir2 = arEdgeFeature2.edges[0].dir;
    const Vector3 lCross = Cross(lDir1, lDir2);
    const f32 lfCrossSquare = MagnitudeSquared(lCross);
    if (lfCrossSquare > rw::math::fpu::EPSILON)
    {
        // Skew edges: the point of edge 1 nearest to the line of edge 2.
        const Vector3 lPerpendicular = Cross(Normalize(lCross), arEdgeFeature2.edges[0].dir);
        const Vector3 lBase1 = arEdgeFeature1.edges[0].base;
        const f32 lfNumerator = Dot(arEdgeFeature2.edges[0].base - lBase1, lPerpendicular);
        const f32 lfDenominator = Dot(lDir1, lPerpendicular);
        f32 lfTime = lfNumerator / lfDenominator;
        if (lfTime < 0.0f)
        {
            lfTime = 0.0f;
        }
        if (lfTime > arEdgeFeature1.edges[0].length)
        {
            lfTime = arEdgeFeature1.edges[0].length.GetFloat();
        }

        arRes.m_numpts = 1;
        lapPtsOn2[0] = lBase1 + lDir1 * VecFloat(lfTime);
        arEdgeFeature2.region = arEdgeFeature2.region - arEdgeFeature2.edges[0].constrain_point(lapPtsOn2[0]) + 2;
        lapPtsOn1[0] = lapPtsOn2[0];
        arEdgeFeature1.region = arEdgeFeature1.region - arEdgeFeature1.edges[0].constrain_point(lapPtsOn1[0]) + 2;
    }
    else
    {
        // Parallel edges: both are measured along the direction that lies further from the separating direction.
        Vector3 lAxis = arEdgeFeature1.edges[0].dir;
        const f32 lfAlong1 = Dot(arSepDir, arEdgeFeature1.edges[0].dir);
        const f32 lfAlong2 = Dot(arSepDir, arEdgeFeature2.edges[0].dir);
        if (fabsf(lfAlong1) >= fabsf(lfAlong2))
        {
            lAxis = arEdgeFeature2.edges[0].dir;
        }

        const f32 lfStart1 = Dot(lAxis, arEdgeFeature1.edges[0].base);
        const f32 lfStart2 = Dot(lAxis, arEdgeFeature2.edges[0].base);
        const f32 lfEnd1 = Dot(lAxis, arEdgeFeature1.edges[0].endpoint());
        const f32 lfEnd2 = Dot(lAxis, arEdgeFeature2.edges[0].endpoint());
        const Interval lInterval1 = OrderedInterval(VecFloat(lfStart1), VecFloat(lfEnd1));
        const Interval lInterval2 = OrderedInterval(VecFloat(lfStart2), VecFloat(lfEnd2));
        Interval lOverlap;
        if (FindIntervalOverlap(&lOverlap, &lInterval1, &lInterval2))
        {
            // They overlap: the two ends of the common stretch, moved along the separating direction onto each edge.
            Vector3 lNormal1 = Cross(arSepDir, arEdgeFeature1.edges[0].dir);
            lNormal1 = Normalize(Cross(lNormal1, arEdgeFeature1.edges[0].dir));
            Vector3 lNormal2 = Cross(arSepDir, arEdgeFeature2.edges[0].dir);
            lNormal2 = Normalize(Cross(lNormal2, arEdgeFeature2.edges[0].dir));
            lapPtsOn1[0] = IntersectRayWithPlane(lAxis * lOverlap.min, arSepDir, arEdgeFeature1.edges[0].base, lNormal1);
            lapPtsOn1[1] = IntersectRayWithPlane(lAxis * lOverlap.max, arSepDir, arEdgeFeature1.edges[0].base, lNormal1);
            lapPtsOn2[0] = IntersectRayWithPlane(lAxis * lOverlap.min, arSepDir, arEdgeFeature2.edges[0].base, lNormal2);
            lapPtsOn2[1] = IntersectRayWithPlane(lAxis * lOverlap.max, arSepDir, arEdgeFeature2.edges[0].base, lNormal2);
            ConstrainPointToRay(lapPtsOn1[0], arEdgeFeature1.edges[0].base, arEdgeFeature1.edges[0].dir);
            ConstrainPointToRay(lapPtsOn1[1], arEdgeFeature1.edges[0].base, arEdgeFeature1.edges[0].dir);
            ConstrainPointToRay(lapPtsOn2[0], arEdgeFeature2.edges[0].base, arEdgeFeature2.edges[0].dir);
            ConstrainPointToRay(lapPtsOn2[1], arEdgeFeature2.edges[0].base, arEdgeFeature2.edges[0].dir);
            arRes.m_numpts = 2;
        }
        else
        {
            // One lies before the other: the two ends that face each other.
            arRes.m_numpts = 1;
            if (lInterval2.min > lInterval1.min)
            {
                if (lfStart1 > lfEnd1)
                {
                    lapPtsOn1[0] = arEdgeFeature1.edges[0].base;
                    arEdgeFeature1.region -= 1;
                }
                else
                {
                    lapPtsOn1[0] = arEdgeFeature1.edges[0].endpoint();
                    arEdgeFeature1.region += 1;
                }
                if (lfStart2 < lfEnd2)
                {
                    lapPtsOn2[0] = arEdgeFeature2.edges[0].base;
                    arEdgeFeature2.region -= 1;
                }
                else
                {
                    lapPtsOn2[0] = arEdgeFeature2.edges[0].endpoint();
                    arEdgeFeature2.region += 1;
                }
            }
            else
            {
                if (lfStart1 < lfEnd1)
                {
                    lapPtsOn1[0] = arEdgeFeature1.edges[0].base;
                    arEdgeFeature1.region -= 1;
                }
                else
                {
                    lapPtsOn1[0] = arEdgeFeature1.edges[0].endpoint();
                    arEdgeFeature1.region += 1;
                }
                if (lfStart2 > lfEnd2)
                {
                    lapPtsOn2[0] = arEdgeFeature2.edges[0].base;
                    arEdgeFeature2.region -= 1;
                }
                else
                {
                    lapPtsOn2[0] = arEdgeFeature2.edges[0].endpoint();
                    arEdgeFeature2.region += 1;
                }
            }
        }
    }
    return 1;
}

// ===========================================================================
// rw::collision::FindEdgePointPrism @ 0x82BB77C0
//
// Edge-vs-point case. Emits exactly one contact point: the point feature's
// position, written to both out rows, with the copy in ptsOn1[0] then
// constrained onto the edge in place. The edge feature's region/id word is
// refined by the constrain region code (2 = on segment leaves it unchanged,
// 1 = before base -> +1, 3 = past the length -> -1). Always returns 1.
//
// Asm walk (authoritative):
//   stw   r9, 0x210(r3)       r9 = 1        -> result point count = 1
//   lvx128 v0, r0, r7+0x220 ; stvx128 -> r4 -> ptsOn1[0] = pf.pt
//   lvx128 v0, r0, r7+0x220 ; stvx128 -> r5 -> ptsOn2[0] = pf.pt
//   bl    FeatureEdge::constrain_point       this = r6+0x10 (ef.edges[0])
//   lwz r11,0(r6); subf; addi 2; stw 0(r6)  -> ef.region -= region, += 2
//   li r3,1 ; blr
// The 6th (sepDir) argument is forwarded by the dispatcher but never read.
// ===========================================================================
RwBool FindEdgePointPrism(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2,
                          Feature& arEdgeFeature, Feature& arPointFeature, const rw::math::vpu::Vector3&)
{
    arRes.m_numpts = 1;
    *lapPtsOn1 = arPointFeature.pt;
    *lapPtsOn2 = arPointFeature.pt;
    arEdgeFeature.region -= arEdgeFeature.edges[0].constrain_point(*lapPtsOn1);
    arEdgeFeature.region += 2;
    return 1;
}

// ===========================================================================
// rw::collision::FindFacePointPrism, ARTIST 0x82BB7F18: the point moved into the plane of the face, then back inside the edge plane it lies
// furthest outside of. Always returns 1.
// ===========================================================================
RwBool FindFacePointPrism(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOnF, rw::math::vpu::Vector3* lapPtsOnP,
                          Feature& arFaceFeature, Feature& arPointFeature, const rw::math::vpu::Vector3& arSepDir)
{
    using namespace rw::math::vpu;

    arRes.m_numpts = 1;
    Vector3 lPoint = arPointFeature.pt + arSepDir * Dot(arSepDir, arFaceFeature.edges[0].base - arPointFeature.pt);

    // The edge plane the point lies furthest outside of.
    f32 lfBestDistance = 0.0f;
    s32 liBest = -1;
    for (s32 liEdge = 0; liEdge < arFaceFeature.numedges; ++liEdge)
    {
        const f32 lfDistance = Dot(arFaceFeature.edges[liEdge].pn, lPoint - arFaceFeature.edges[liEdge].base);
        if (liBest < 0 || lfDistance > lfBestDistance)
        {
            lfBestDistance = lfDistance;
            liBest = liEdge;
        }
    }
    if (lfBestDistance > 0.0f)
    {
        lPoint -= arFaceFeature.edges[liBest].pn * VecFloat(lfBestDistance);
        arFaceFeature.region += arFaceFeature.edges[liBest].constrain_point(lPoint) + 2 * liBest;
    }
    lapPtsOnF[0] = lPoint;
    lapPtsOnP[0] = arPointFeature.pt;
    return 1;
}

namespace
{
    // The face and edge pair's constants, in ARTIST's order. Our names: no build has them.
}

// ===========================================================================
// rw::collision::FaceConstrainPoint, ARTIST 0x82BB8050 (unnamed there; the PS3 build has the name and signature at 0xDE4FD4). Moves the point back inside the worst wall of the prism over
// the face and returns what the face's region gains, 0 when it is inside. The walls' normals point inwards. A wall whose edge runs along the
// separating direction keeps its short normal (0x82BB80DC).
// ===========================================================================
u32 FaceConstrainPoint(const Feature& arFaceFeature, const rw::math::vpu::Vector3& arSepDir,
                       rw::math::vpu::Vector3& arPoint)
{
    using namespace rw::math::vpu;

    u32 luRegion = 0;
    s32 liBest = -1;
    VecFloat lBestDistance(0.0f);
    Vector3 lBestNormal;
    for (s32 liEdge = 0; liEdge < arFaceFeature.numedges; ++liEdge)
    {
        Vector3 lNormal = Cross(arSepDir, arFaceFeature.edges[liEdge].dir);
        const f32 lfSquare = MagnitudeSquared(lNormal);
        if (lfSquare > rw::math::fpu::EPSILON)
        {
            lNormal = Normalize(lNormal);
        }
        const VecFloat lDistance = Dot(lNormal, arPoint - arFaceFeature.edges[liEdge].base);
        if (liBest < 0 || lDistance < lBestDistance)
        {
            lBestDistance = lDistance;
            liBest = liEdge;
            lBestNormal = lNormal;
        }
    }
    if (lBestDistance < VecFloat(0.0f))
    {
        arPoint -= lBestNormal * lBestDistance;
        luRegion = arFaceFeature.edges[liBest].constrain_point(arPoint) + 2 * liBest;
    }
    return luRegion;
}

// ===========================================================================
// rw::collision::FindFaceEdgePrismInterval, ARTIST 0x82BB81D0 (no name there; ours). Clips the edge against the walls of the prism over the face,
// in units of length along the edge. Returns 0 when a wall runs along the edge with the edge outside, or when nothing is left; the wall's
// point and normal are then the caller's to use.
// ===========================================================================
RwBool FindFaceEdgePrismInterval(Feature& arFaceFeature, Feature& arEdgeFeature,
                                 const rw::math::vpu::Vector3& arSepDir,
                                 f32* lpfT0, f32* lpfT1,
                                 rw::math::vpu::Vector3* lpCrossPoint, rw::math::vpu::Vector3* lpCrossDir)
{
    using namespace rw::math::vpu;

    RwBool lbUnresolved = 0;
    *lpfT0 = 0.0f;
    *lpfT1 = arEdgeFeature.edges[0].length.GetFloat();
    for (s32 liEdge = 0; liEdge < arFaceFeature.numedges; ++liEdge)
    {
        Vector3 lNormal = Cross(arSepDir, arFaceFeature.edges[liEdge].dir);
        const f32 lfLength = Magnitude(lNormal);
        if (lfLength < krGPMinimumAllowedClippingAngle)
        {
            continue;
        }
        lNormal = Normalize(lNormal);
        const f32 lfDenominator = Dot(arEdgeFeature.edges[0].dir, lNormal);
        const f32 lfNumerator = Dot(arFaceFeature.edges[liEdge].base - arEdgeFeature.edges[0].base, lNormal);
        if (fabsf(lfDenominator) < krGPFeatureSimplificationThreshold)
        {
            if (lfNumerator > 0.0f)
            {
                *lpCrossDir = lNormal;
                *lpCrossPoint = arFaceFeature.edges[liEdge].base;
                lbUnresolved = 1;
            }
            continue;
        }
        const f32 lfTime = lfNumerator / lfDenominator;
        if (lfDenominator > 0.0f)
        {
            if (lfTime > *lpfT0)
            {
                *lpfT0 = lfTime;
            }
            if (*lpfT0 > *lpfT1)
            {
                *lpfT0 = *lpfT1;
                lbUnresolved = 1;
                break;
            }
        }
        else
        {
            if (lfTime < *lpfT1)
            {
                *lpfT1 = lfTime;
            }
            if (*lpfT1 < *lpfT0)
            {
                *lpfT1 = *lpfT0;
                lbUnresolved = 1;
                break;
            }
        }
    }
    return lbUnresolved == 0;
}

// ===========================================================================
// rw::collision::FindFaceEdgePrism @ 0x82BB83A8   (canonical rwccore.h:1822)
//
// Builds the contact-point "prism" between a face feature ff and an edge
// feature ef, separated along the unit direction sepDir. Three paths:
//   (1) the edge segment PIERCES the prism cross-section (helper true):
//       two contacts at the interval ends, each ray-cast along sepDir onto
//       the face plane;
//   (2) the clipped interval is a POINT (width <= 0.001): one contact,
//       orthogonally offset along sepDir, then clamped into the face region
//       and back onto the edge (region codes accumulate into ff/ef);
//   (3) the interval OVERLAPS (parallel-ish case): two contacts swept along
//       the edge from an anchor dropped into the prism cross-section,
//       clamped both ways; when the clamp separated the point pairs, the
//       contact normal is overridden with dir x (sep x dir).
// Always returns TRUE (r3 = 1 on every exit path).
//
// .rdata constants (both VALUES present in the export's literals):
//   flt_821809D4 = 0.001f          (point-contact interval tolerance)
//   flt_82180934 = 1.1754944e-38f  (FLT_MIN, separation-length gate)
//
// Both helpers it calls are defined ABOVE (they are TU-local statics in the
// X360 image, at lower addresses in the same run).
// ===========================================================================

// ===========================================================================
// rw::collision::FindFaceEdgePrism, ARTIST 0x82BB83A8. Always returns 1.
// Still different: which register keeps the second point's address (0x82BB854C).
// ===========================================================================
RwBool FindFaceEdgePrism(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOnF, rw::math::vpu::Vector3* lapPtsOnE,
                         Feature& arFaceFeature, Feature& arEdgeFeature, const rw::math::vpu::Vector3& arSepDir)
{
    using namespace rw::math::vpu;

    f32 lfT0;
    f32 lfT1;
    Vector3 lCrossDir;
    Vector3 lCrossPoint;
    if (FindFaceEdgePrismInterval(arFaceFeature, arEdgeFeature, arSepDir, &lfT0, &lfT1, &lCrossPoint, &lCrossDir))
    {
        // The edge crosses the prism: both ends of the stretch inside, moved along the separating direction onto the face.
        arRes.m_numpts = 2;
        lapPtsOnE[0] = arEdgeFeature.edges[0].base + arEdgeFeature.edges[0].dir * VecFloat(lfT0);
        lapPtsOnE[1] = arEdgeFeature.edges[0].base + arEdgeFeature.edges[0].dir * VecFloat(lfT1);
        f32 lfNumerator = Dot(arFaceFeature.edges[0].base - lapPtsOnE[0], arFaceFeature.ownNormal);
        f32 lfDenominator = Dot(arSepDir, arFaceFeature.ownNormal);
        f32 lfTime = lfNumerator / lfDenominator;
        lapPtsOnF[0] = lapPtsOnE[0] + arSepDir * VecFloat(lfTime);
        lfNumerator = Dot(arFaceFeature.edges[0].base - lapPtsOnE[1], arFaceFeature.ownNormal);
        lfDenominator = Dot(arSepDir, arFaceFeature.ownNormal);
        lfTime = lfNumerator / lfDenominator;
        lapPtsOnF[1] = lapPtsOnE[1] + arSepDir * VecFloat(lfTime);
        return 1;
    }

    if (lfT1 - lfT0 > krGPMinimumAllowedClippingAngle)
    {
        // The edge runs along a wall: that stretch, moved onto the wall and into the prism.
        arRes.m_numpts = 2;
        Vector3 lPoint = arEdgeFeature.edges[0].base + arSepDir * Dot(arSepDir, arFaceFeature.edges[0].base - arEdgeFeature.edges[0].base);
        lPoint += lCrossDir * Dot(lCrossDir, lCrossPoint - lPoint);
        // The stretch is an edge of its own: its length is converted in the constructor's call, before everything else (0x82BB8530).
        FeatureEdge lEdge(lPoint + arEdgeFeature.edges[0].dir * VecFloat(lfT0), arEdgeFeature.edges[0].dir, lfT1 - lfT0);
        lapPtsOnF[0] = lEdge.base;
        lapPtsOnF[1] = lEdge.endpoint();
        u32 luRegion0 = FaceConstrainPoint(arFaceFeature, arSepDir, lapPtsOnF[0]);
        u32 luRegion1 = FaceConstrainPoint(arFaceFeature, arSepDir, lapPtsOnF[1]);
        arFaceFeature.region += (luRegion0 > luRegion1 ? luRegion0 : luRegion1) & ~1u;
        lapPtsOnE[0] = lapPtsOnF[0];
        lapPtsOnE[1] = lapPtsOnF[1];
        arEdgeFeature.edges[0].constrain_point(lapPtsOnE[0]);
        arEdgeFeature.edges[0].constrain_point(lapPtsOnE[1]);
        if (Magnitude(lapPtsOnF[0] - lapPtsOnE[0]) > rw::math::fpu::MIN_FLOAT)
        {
            arRes.normalOverride = 1;
            arRes.normal = Normalize(Cross(arEdgeFeature.edges[0].dir, Cross(lapPtsOnF[0] - lapPtsOnE[0], arEdgeFeature.edges[0].dir)));
        }
        return 1;
    }

    arRes.m_numpts = 1;
    lapPtsOnE[0] = arEdgeFeature.edges[0].base + arEdgeFeature.edges[0].dir * VecFloat(lfT0);
    lapPtsOnF[0] = lapPtsOnE[0] + arSepDir * Dot(arSepDir, arFaceFeature.edges[0].base - lapPtsOnE[0]);
    arFaceFeature.region += FaceConstrainPoint(arFaceFeature, arSepDir, lapPtsOnF[0]);
    lapPtsOnE[0] = lapPtsOnF[0];
    arEdgeFeature.region -= arEdgeFeature.edges[0].constrain_point(lapPtsOnE[0]);
    arEdgeFeature.region += 2;
    return 1;
}

namespace
{
    // Whether a point lies on the inner side of an edge's plane (PS3 0xDE0084, which has the name and the signature; the last argument is not
    // read). ARTIST expands it at 0x82BB8834..0x82BB885C, 0x82BB8860..0x82BB8888, 0x82BB8AE8..0x82BB8B08 and 0x82BB8B9C..0x82BB8BBC.
    inline RwBool PointIsLeftOfEdge(rw::math::vpu::Vector3 aPoint, const FeatureEdge& arEdge, rw::math::vpu::Vector3)
    {
        const f32 lfDistance = rw::math::vpu::Dot(arEdge.pn, aPoint - arEdge.base);
        return lfDistance < 0.0f;
    }

    // The outline's next corner, walking backwards (PS3 0xDDFFB4). ARTIST expands it at 0x82BB8A1C..0x82BB8A4C and 0x82BB8A5C..0x82BB8A8C.
    inline s32 AdvancePoint(s32 aiPoint, s32 aiNumPoints, s32& ariSteps)
    {
        ++ariSteps;
        return (aiPoint + aiNumPoints - 1) % aiNumPoints;
    }

    // Both faces cap the walk at 8 accumulated points (cmpwi r19, 8).
    const s32 KI_MAX_PRISM_POINTS = 8;
}

// ===========================================================================
// rw::collision::FindFaceFacePrism, ARTIST 0x82BB8798: walks both outlines at once, collects the points where edges cross and the corners that lie
// inside, at most eight. Returns 0 when the faces do not meet. The separating direction is not read.
// ===========================================================================
RwBool FindFaceFacePrism(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2,
                         Feature& arFaceFeature1, Feature& arFaceFeature2, const rw::math::vpu::Vector3& arSepDir)
{
    using namespace rw::math::vpu;

    s32 liState = 0;      // 0: no crossing yet, 1: face 1 runs inside face 2, 2: face 2 runs inside face 1
    RwBool lbAdd1 = 0;
    RwBool lbAdd2 = 0;
    s32 liSteps1 = 0;
    s32 liSteps2 = 0;
    s32 liPoints = 0;
    s32 liEdge2 = 0;
    s32 liEdge1 = 0;
    Vector3 laPoints[KI_MAX_PRISM_POINTS];

    arRes.m_numpts = 0;
    do
    {
        const f32 lfFacing = Dot(arFaceFeature1.edges[liEdge1].dir, arFaceFeature2.edges[liEdge2].pn);
        const RwBool lbFacing = lfFacing < 0.0f;
        const Vector3 lBase1 = arFaceFeature1.edges[liEdge1].base;
        const Vector3 lBase2 = arFaceFeature2.edges[liEdge2].base;
        const RwBool lbInside1 = PointIsLeftOfEdge(lBase1, arFaceFeature2.edges[liEdge2], arSepDir);
        const RwBool lbInside2 = PointIsLeftOfEdge(lBase2, arFaceFeature1.edges[liEdge1], arSepDir);
        const FeatureEdge& lrEdge1 = arFaceFeature1.edges[liEdge1];
        const FeatureEdge& lrEdge2 = arFaceFeature2.edges[liEdge2];

        // Where the two edges cross.
        const f32 lfNumerator = Dot(lrEdge1.base - lrEdge2.base, lrEdge1.pn);
        const f32 lfDenominator = Dot(lrEdge2.dir, lrEdge1.pn);
        if (!(fabsf(lfDenominator) < rw::math::fpu::EPSILON))
        {
            const f32 lfTime = lfNumerator / lfDenominator;
            if (!(lfNumerator * lfDenominator < 0.0f) && !(fabsf(lfNumerator) > Abs(lrEdge2.length * lfDenominator)))
            {
                const Vector3 lPoint = lrEdge2.base + lrEdge2.dir * VecFloat(lfTime);
                const f32 lfAlong = Dot(lPoint - lrEdge1.base, lrEdge1.dir);
                if (!(lfAlong < 0.0f) && !(lfAlong > lrEdge1.length))
                {
                    if (liState == 0)
                    {
                        liSteps2 = 0;
                        liSteps1 = 0;
                    }
                    laPoints[liPoints++] = lPoint;
                    if (liPoints >= KI_MAX_PRISM_POINTS)
                    {
                        break;
                    }
                    if (lbInside1)
                    {
                        liState = 1;
                        lbAdd1 = 1;
                        lbAdd2 = 0;
                    }
                    else
                    {
                        liState = 2;
                        lbAdd1 = 0;
                        lbAdd2 = 1;
                    }
                }
            }
        }

        if (lbFacing ? lbInside2 : !lbInside1)
        {
            liEdge1 = AdvancePoint(liEdge1, arFaceFeature1.numedges, liSteps1);
            if (lbAdd1)
            {
                laPoints[liPoints++] = lBase1;
            }
        }
        else
        {
            liEdge2 = AdvancePoint(liEdge2, arFaceFeature2.numedges, liSteps2);
            if (lbAdd2)
            {
                laPoints[liPoints++] = lBase2;
            }
        }
    } while (liPoints < KI_MAX_PRISM_POINTS && liSteps2 + liSteps1 < arFaceFeature1.numedges + arFaceFeature2.numedges);

    if (liPoints == 0)
    {
        // No crossing: one face lies inside the other, or they do not meet.
        RwBool lbInside = 1;
        for (s32 liEdge = 0; liEdge < arFaceFeature2.numedges; ++liEdge)
        {
            if (!PointIsLeftOfEdge(arFaceFeature1.edges[0].base, arFaceFeature2.edges[liEdge], arSepDir))
            {
                lbInside = 0;
                break;
            }
        }
        if (lbInside)
        {
            for (s32 liPoint = 0; liPoint < arFaceFeature1.numedges; ++liPoint)
            {
                lapPtsOn1[liPoint] = arFaceFeature1.edges[liPoint].base;
                lapPtsOn2[liPoint] = arFaceFeature1.edges[liPoint].base
                    + arFaceFeature2.ownNormal * Dot(arFaceFeature2.ownNormal, arFaceFeature2.edges[0].base - arFaceFeature1.edges[liPoint].base);
            }
            arRes.m_numpts = arFaceFeature1.numedges;
        }
        else
        {
            for (s32 liEdge = 0; liEdge < arFaceFeature1.numedges; ++liEdge)
            {
                if (!PointIsLeftOfEdge(arFaceFeature2.edges[0].base, arFaceFeature1.edges[liEdge], arSepDir))
                {
                    return 0;
                }
            }
            for (s32 liPoint = 0; liPoint < arFaceFeature2.numedges; ++liPoint)
            {
                lapPtsOn1[liPoint] = arFaceFeature2.edges[liPoint].base
                    + arFaceFeature1.ownNormal * Dot(arFaceFeature1.ownNormal, arFaceFeature1.edges[0].base - arFaceFeature2.edges[liPoint].base);
                lapPtsOn2[liPoint] = arFaceFeature2.edges[liPoint].base;
            }
            arRes.m_numpts = arFaceFeature2.numedges;
        }
    }
    else
    {
        for (s32 liPoint = 0; liPoint < liPoints; ++liPoint)
        {
            lapPtsOn1[liPoint] = laPoints[liPoint] + arFaceFeature1.ownNormal * Dot(arFaceFeature1.ownNormal, arFaceFeature1.edges[0].base - laPoints[liPoint]);
            lapPtsOn2[liPoint] = laPoints[liPoint] + arFaceFeature2.ownNormal * Dot(arFaceFeature2.ownNormal, arFaceFeature2.edges[0].base - laPoints[liPoint]);
        }
        arRes.m_numpts = liPoints;
    }
    return 1;
}

// ===========================================================================
// The parts of FindFaceFacePrism4x3 (ARTIST 0x82BB8CA0) and FindFaceFacePrism4x4 (0x82BB9400). ARTIST expands each of them in both functions and
// keeps no copy, hence the forced inlining; no build at hand has their names.
// ===========================================================================
namespace
{
    __forceinline rw::math::vpu::Vector3 ProjectToPlane(rw::math::vpu::Vector3::InParam aPoint, rw::math::vpu::Vector3::InParam aPlanePoint,
                                                        rw::math::vpu::Vector3::InParam aNormal)
    {
        return aPoint + aNormal * Dot(aNormal, aPlanePoint - aPoint);
    }

    // Every edge of the second face against the plane of every edge of the first (0x82BB9444..0x82BB9510). A crossing counts when the two are
    // not parallel and it lies within both edges.
    template<int NUMEDGES1, int NUMEDGES2>
    __forceinline void CrossEdges(const Feature& arFace1, const Feature& arFace2, rw::math::vpu::Vector3* lapPoints, rw::math::vpu::MaskScalar* lapInside)
    {
        using namespace rw::math::vpu;

        {
            s32 liPoint = 0;
            for (s32 liEdge1 = 0; liEdge1 < NUMEDGES1; ++liEdge1)
            {
                const Vector3 lNormal1 = arFace1.edges[liEdge1].pn;
                const Vector3 lDirection1 = arFace1.edges[liEdge1].dir;
                const Vector3 lBase1 = arFace1.edges[liEdge1].base;
                const VecFloat lLength1 = arFace1.edges[liEdge1].length;
                for (s32 liEdge2 = 0; liEdge2 < NUMEDGES2; ++liEdge2)
                {
                    const Vector3 lBase2 = arFace2.edges[liEdge2].base;
                    const Vector3 lDirection2 = arFace2.edges[liEdge2].dir;
                    const VecFloat lLength2 = arFace2.edges[liEdge2].length;

                    const VecFloat lDenominator = Dot(lDirection2, lNormal1);
                    const MaskScalar lNotParallel = CompGreaterThan(Abs(lDenominator), VEC_EPSILON);
                    const VecFloat lNumerator = Dot(lBase1 - lBase2, lNormal1);
                    const MaskScalar lOutside2 = Or(CompLessThan(lNumerator * lDenominator, GetVecFloat_Zero()),
                                                    CompGreaterThan(Abs(lNumerator), Abs(lLength2 * lDenominator)));

                    const Vector3 lPoint = lDirection2 * (lNumerator / lDenominator) + lBase2;

                    const VecFloat lDistance1 = Dot(lPoint - lBase1, lDirection1);
                    const MaskScalar lOutside1 = Or(CompLessThan(lDistance1, GetVecFloat_Zero()), CompGreaterThan(lDistance1, lLength1));

                    lapInside[liPoint] = And(And(lNotParallel, Not(lOutside2)), Not(lOutside1));
                    lapPoints[liPoint] = lPoint;
                    ++liPoint;
                }
            }
        }
    }

    // Both faces get the projections of the crossings that count (0x82BB9520..0x82BB9610).
    template<int NUMEDGES1, int NUMEDGES2>
    __forceinline void AddCrossings(const Feature& arFace1, const Feature& arFace2, const rw::math::vpu::Vector3* lapPoints,
                                    const rw::math::vpu::MaskScalar* lapInside, u32& arNumPoints, rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2)
    {
        using namespace rw::math::vpu;

        MaskScalar laValid[NUMEDGES1 * NUMEDGES2];
        Vector3 laPoints1[NUMEDGES1 * NUMEDGES2];
        Vector3 laPoints2[NUMEDGES1 * NUMEDGES2];
        const Vector3 lPlanePoint1 = arFace1.edges[0].base;
        const Vector3 lPlaneNormal1 = arFace1.ownNormal;
        const Vector3 lPlanePoint2 = arFace2.edges[0].base;
        const Vector3 lPlaneNormal2 = arFace2.ownNormal;
        for (s32 liEdge1 = 0; liEdge1 < NUMEDGES1; ++liEdge1)
        {
            for (s32 liEdge2 = 0; liEdge2 < NUMEDGES2; ++liEdge2)
            {
                laPoints1[liEdge1 * NUMEDGES2 + liEdge2] = ProjectToPlane(lapPoints[liEdge1 * NUMEDGES2 + liEdge2], lPlanePoint1, lPlaneNormal1);
                laPoints2[liEdge1 * NUMEDGES2 + liEdge2] = ProjectToPlane(lapPoints[liEdge1 * NUMEDGES2 + liEdge2], lPlanePoint2, lPlaneNormal2);
                laValid[liEdge1 * NUMEDGES2 + liEdge2] = lapInside[liEdge1 * NUMEDGES2 + liEdge2];
            }
        }

        for (s32 liEdge1 = 0; liEdge1 < NUMEDGES1; ++liEdge1)
        {
            for (s32 liEdge2 = 0; liEdge2 < NUMEDGES2; ++liEdge2)
            {
                if (reinterpret_cast<const s32&>(laValid[liEdge1 * NUMEDGES2 + liEdge2]))
                {
                    lapPtsOn1[arNumPoints] = laPoints1[liEdge1 * NUMEDGES2 + liEdge2];
                    lapPtsOn2[arNumPoints] = laPoints2[liEdge1 * NUMEDGES2 + liEdge2];
                    ++arNumPoints;
                }
            }
        }
    }

    // Whether four points lie inside one edge plane (0x82BB9720..0x82BB97D8 tests the four planes at once).
    template<int EDGE>
    __forceinline rw::math::vpu::Mask4 InsideEdge(const rw::math::vpu::Matrix44& arPoints, const rw::math::vpu::Matrix44& arBases,
                                                  const rw::math::vpu::Matrix44& arNormals)
    {
        using namespace rw::math::vpu;
        const Vector4 lDistance = (arPoints.xAxis - Vector4(__vspltw(arBases.xAxis.mV, EDGE))) * Vector4(__vspltw(arNormals.xAxis.mV, EDGE)) +
                                  (arPoints.yAxis - Vector4(__vspltw(arBases.yAxis.mV, EDGE))) * Vector4(__vspltw(arNormals.yAxis.mV, EDGE)) +
                                  (arPoints.zAxis - Vector4(__vspltw(arBases.zAxis.mV, EDGE))) * Vector4(__vspltw(arNormals.zAxis.mV, EDGE));
        return CompLessThan(lDistance, GetVector4_Zero());
    }

    // The corners of one face, moved along the direction into the plane of the other and kept inside its edges (0x82BB9614..0x82BB98F8). All four
    // go at once, one component to a register.
    template<int NUMCORNERS, int NUMPLANES>
    __forceinline void SweepCorners(const Feature& arCorners, const Feature& arPlanes, const Feature& arFace1, const Feature& arFace2,
                                   const rw::math::vpu::Vector3& arSepDir, u32& arNumPoints,
                                   rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2)
    {
        using namespace rw::math::vpu;

        const Matrix44 lCornersAOS(Vector4(arCorners.edges[0].base.mV), Vector4(arCorners.edges[1].base.mV),
                                   Vector4(arCorners.edges[2].base.mV), NUMCORNERS == 4 ? Vector4(arCorners.edges[3].base.mV) : GetVector4_Zero());
        const Matrix44 lBasesAOS(Vector4(arPlanes.edges[0].base.mV), Vector4(arPlanes.edges[1].base.mV),
                                 Vector4(arPlanes.edges[2].base.mV), NUMPLANES == 4 ? Vector4(arPlanes.edges[3].base.mV) : GetVector4_Zero());
        const Matrix44 lNormalsAOS(Vector4(arPlanes.edges[0].pn.mV), Vector4(arPlanes.edges[1].pn.mV),
                                   Vector4(arPlanes.edges[2].pn.mV), NUMPLANES == 4 ? Vector4(arPlanes.edges[3].pn.mV) : GetVector4_Zero());
        const Matrix44 lCorners = Transpose(lCornersAOS);
        const Matrix44 lBases = Transpose(lBasesAOS);
        const Matrix44 lNormals = Transpose(lNormalsAOS);

        const Vector4 lDistance = (Vector4(__vspltw(lBases.xAxis.mV, 0)) - lCorners.xAxis) * Vector4(__vspltw(arSepDir.mV, 0)) +
                                  (Vector4(__vspltw(lBases.yAxis.mV, 0)) - lCorners.yAxis) * Vector4(__vspltw(arSepDir.mV, 1)) +
                                  (Vector4(__vspltw(lBases.zAxis.mV, 0)) - lCorners.zAxis) * Vector4(__vspltw(arSepDir.mV, 2));
        Matrix44 lPoints;
        lPoints.xAxis = lDistance * Vector4(__vspltw(arSepDir.mV, 0)) + lCorners.xAxis;
        lPoints.yAxis = lDistance * Vector4(__vspltw(arSepDir.mV, 1)) + lCorners.yAxis;
        lPoints.zAxis = lDistance * Vector4(__vspltw(arSepDir.mV, 2)) + lCorners.zAxis;
        const Mask4 lInside0 = InsideEdge<0>(lPoints, lBases, lNormals);
        const Mask4 lInside1 = InsideEdge<1>(lPoints, lBases, lNormals);
        const Mask4 lInside2 = InsideEdge<2>(lPoints, lBases, lNormals);
        lPoints.wAxis = GetVector4_One();
        Mask4 lInside = And(And(lInside0, lInside1), lInside2);
        if (NUMPLANES == 4)
        {
            lInside = And(lInside, InsideEdge<3>(lPoints, lBases, lNormals));
        }
        lPoints = Transpose(lPoints);
        const Vector3 lPlanePoint1 = arFace1.edges[0].base;
        const Vector3 lPlaneNormal1 = arFace1.ownNormal;
        const Vector3 lPlanePoint2 = arFace2.edges[0].base;
        const Vector3 lPlaneNormal2 = arFace2.ownNormal;
        Vector3 laPoints1[NUMCORNERS];
        Vector3 laPoints2[NUMCORNERS];
        laPoints1[0] = ProjectToPlane(Vector3(lPoints.xAxis.mV), lPlanePoint1, lPlaneNormal1);
        laPoints2[0] = ProjectToPlane(Vector3(lPoints.xAxis.mV), lPlanePoint2, lPlaneNormal2);
        laPoints1[1] = ProjectToPlane(Vector3(lPoints.yAxis.mV), lPlanePoint1, lPlaneNormal1);
        laPoints2[1] = ProjectToPlane(Vector3(lPoints.yAxis.mV), lPlanePoint2, lPlaneNormal2);
        laPoints1[2] = ProjectToPlane(Vector3(lPoints.zAxis.mV), lPlanePoint1, lPlaneNormal1);
        laPoints2[2] = ProjectToPlane(Vector3(lPoints.zAxis.mV), lPlanePoint2, lPlaneNormal2);
        if (NUMCORNERS == 4)
        {
            laPoints1[NUMCORNERS - 1] = ProjectToPlane(Vector3(lPoints.wAxis.mV), lPlanePoint1, lPlaneNormal1);
            laPoints2[NUMCORNERS - 1] = ProjectToPlane(Vector3(lPoints.wAxis.mV), lPlanePoint2, lPlaneNormal2);
        }

        for (s32 liCorner = 0; liCorner < NUMCORNERS; ++liCorner)
        {
            if (reinterpret_cast<const s32*>(&lInside)[liCorner])
            {
                lapPtsOn1[arNumPoints] = laPoints1[liCorner];
                lapPtsOn2[arNumPoints] = laPoints2[liCorner];
                ++arNumPoints;
            }
        }
    }
}

// ===========================================================================
// rw::collision::FindFaceFacePrism4x3, ARTIST 0x82BB8CA0: the points where the edges cross, then the corners of each face inside the other.
// ===========================================================================
RwBool FindFaceFacePrism4x3(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2,
                            Feature& arFaceFeature1, Feature& arFaceFeature2, const rw::math::vpu::Vector3& arSepDir)
{
    u32 luNumPoints = 0;   // cleared before the first loop here (0x82BB8CB8), after it in the 4x4 form (0x82BB9530)
    rw::math::vpu::Vector3 laPoints[4 * 3];
    rw::math::vpu::MaskScalar laInside[4 * 3];
    CrossEdges<4, 3>(arFaceFeature1, arFaceFeature2, laPoints, laInside);
    AddCrossings<4, 3>(arFaceFeature1, arFaceFeature2, laPoints, laInside, luNumPoints, lapPtsOn1, lapPtsOn2);
    SweepCorners<4, 3>(arFaceFeature1, arFaceFeature2, arFaceFeature1, arFaceFeature2, arSepDir, luNumPoints, lapPtsOn1, lapPtsOn2);
    SweepCorners<3, 4>(arFaceFeature2, arFaceFeature1, arFaceFeature1, arFaceFeature2, arSepDir, luNumPoints, lapPtsOn1, lapPtsOn2);

    arRes.m_numpts = luNumPoints;
    return luNumPoints > 0;
}

// ===========================================================================
// rw::collision::FindFaceFacePrism4x4, ARTIST 0x82BB9400: the points where the edges cross, then the corners of each face inside the other.
// ===========================================================================
RwBool FindFaceFacePrism4x4(rwc_FeatureIntersectionPrism& arRes, rw::math::vpu::Vector3* lapPtsOn1, rw::math::vpu::Vector3* lapPtsOn2,
                            Feature& arFaceFeature1, Feature& arFaceFeature2, const rw::math::vpu::Vector3& arSepDir)
{
    rw::math::vpu::Vector3 laPoints[4 * 4];
    rw::math::vpu::MaskScalar laInside[4 * 4];
    CrossEdges<4, 4>(arFaceFeature1, arFaceFeature2, laPoints, laInside);
    u32 luNumPoints = 0;
    AddCrossings<4, 4>(arFaceFeature1, arFaceFeature2, laPoints, laInside, luNumPoints, lapPtsOn1, lapPtsOn2);
    SweepCorners<4, 4>(arFaceFeature1, arFaceFeature2, arFaceFeature1, arFaceFeature2, arSepDir, luNumPoints, lapPtsOn1, lapPtsOn2);
    SweepCorners<4, 4>(arFaceFeature2, arFaceFeature1, arFaceFeature1, arFaceFeature2, arSepDir, luNumPoints, lapPtsOn1, lapPtsOn2);

    arRes.m_numpts = luNumPoints;
    return luNumPoints > 0;
}

// ===========================================================================
// rw::collision::FindFeatureIntersectionPrism @ 0x82BB9BD8
// (canonical rwccore.h:1834)
//
// Dispatch on the two features' edge counts (0 = point, 1 = edge, >1 = face
// with that many edges) to the specialised prism worker, resolving the
// point/point case inline. The only VMX in the body is two raw 16-byte row
// copies in the point-point case (whole-register moves, no lane arithmetic).
// Every worker call is a tail call (b), so each return below forwards the
// worker's return value unchanged. The point arrays handed to each worker
// keep each array with its own source feature: m_ptsOn1 always receives
// f1's points, m_ptsOn2 f2's, whichever argument slot the (possibly swapped)
// feature lands in. sepDir (r6, parked in r8) is passed through untouched.
// ===========================================================================
RwBool FindFeatureIntersectionPrism(rwc_FeatureIntersectionPrism& arRes,
                                    Feature& arFeature1, Feature& arFeature2,
                                    const rw::math::vpu::Vector3& arSepDir)
{
    // The edge counts are read from the features at each test: ARTIST repeats a compare it already knows the answer of
    // (0x82BB9C94, 0x82BB9CFC, 0x82BB9D24), which it does not do for counts held in locals.
    if (arFeature2.numedges + arFeature1.numedges == 0)
    {
        arRes.m_numpts = 1;
        arRes.m_ptsOn1[0] = arFeature1.pt;
        arRes.m_ptsOn2[0] = arFeature2.pt;
        return 1;
    }

    if (arFeature1.numedges * arFeature2.numedges == 0)
    {
        if (arFeature1.numedges == 0)
        {
            if (arFeature2.numedges == 1)
            {
                return FindEdgePointPrism(arRes, arRes.m_ptsOn2, arRes.m_ptsOn1, arFeature2, arFeature1, arSepDir);
            }
            return FindFacePointPrism(arRes, arRes.m_ptsOn2, arRes.m_ptsOn1, arFeature2, arFeature1, arSepDir);
        }
        if (arFeature1.numedges == 1)
        {
            return FindEdgePointPrism(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
        }
        return FindFacePointPrism(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
    }

    if (arFeature1.numedges == 1 && arFeature2.numedges == 1)
    {
        return FindEdgeEdgePrism(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
    }
    if (arFeature1.numedges == 1)
    {
        return FindFaceEdgePrism(arRes, arRes.m_ptsOn2, arRes.m_ptsOn1, arFeature2, arFeature1, arSepDir);
    }
    if (arFeature2.numedges == 1)
    {
        return FindFaceEdgePrism(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
    }
    if (arFeature1.numedges == 4 && arFeature2.numedges == 3)
    {
        return FindFaceFacePrism4x3(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
    }
    if (arFeature1.numedges == 3 && arFeature2.numedges == 4)
    {
        return FindFaceFacePrism4x3(arRes, arRes.m_ptsOn2, arRes.m_ptsOn1, arFeature2, arFeature1, arSepDir);
    }
    if (arFeature1.numedges == 4 && arFeature2.numedges == 4)
    {
        return FindFaceFacePrism4x4(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
    }
    return FindFaceFacePrism(arRes, arRes.m_ptsOn1, arRes.m_ptsOn2, arFeature1, arFeature2, arSepDir);
}

} // namespace collision
} // namespace rw
