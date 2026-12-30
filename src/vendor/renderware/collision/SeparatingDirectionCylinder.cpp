// The separating-axis tests against a cylinder. A file of its own in ARTIST and in the PS3 build: its four constants run after
// SeparatingDirection.cpp's one (CRT slots 0x82CD3C6C..0x82CD3C78; PS3 start-up function 0xDE88F8, keyed to RimToEdge).
// The rim tests have their names and signatures from the PS3 build: AddLineToEdgeCandidate
// 0xDE8988, RimToRim 0xDE8E60, AddRimToRimCandidates 0xDE9BE4, ChooseBestCandidate 0xDEA02C,
// RimToEdge 0xDEA248 and FindBestSepDirWithCylinder 0xDEA5EC. The file name is ours.

#include "vendor/renderware/collision/GPInstance.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73D60
#include "rw/math/fpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector3_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector4_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/constants_operation_inline.h"

namespace rw
{
namespace collision
{

using rw::math::vpu::Vector3;
using rw::math::vpu::VecFloat;

// The PS3 build names the three (0xDE88F8). Only VEC_MIN_FLOAT has readers.
static const VecFloat VEC_SMALL_FLOAT(2.0e-7f);   // 0x8327EFA0, filled by 0x82C73D80 from 0x82180930

// 0x8327EFB0 (.bss, filled by 0x82C73DA8 from 0x82180894 = FLT_MIN): the square of a length that counts as none; the rim tests read it at
// 0x82BB5424, 0x82BB5864 and 0x82BB5B88. The PS3 RimToEdge (0xDEA248) names it.
static const VecFloat VEC_MIN_FLOAT(rw::math::fpu::MIN_FLOAT);

static const VecFloat VEC_BIG_FLOAT(1.0e10f);     // 0x8327EF90, filled by 0x82C73DC8 from 0x82011E3C

static const u32 KU_CYLINDER_SAT_MAX_CANDIDATES = 16u;

// The two-step form. ARTIST copies the square for each step at 0x82BB6248 / 0x82BB6250, 0x82BB5960 / 0x82BB5964 and 0x82BB59C0 / 0x82BB59C4,
// which the SDK's Normalize does not: the square comes in as a parameter. Our name: no build has one, and ARTIST keeps no copy.
static __forceinline VecFloat ReciprocalLength(VecFloat::InParam aSquare)
{
    using rw::math::vpu::VectorIntrinsic;
    // Each step has its own one and half, as DWARF lists them for the SDK's Normalize (vector3_operation_inline.h: vOne and vHalf in the
    // block of either estimate); one pair for both steps gives AddRimToRimCandidates 0x82BB61C0 other registers from 0x82BB6248 on.
    VectorIntrinsic lReciprocal;
    {
        VectorIntrinsic lSecondEstimate;
        {
            const VectorIntrinsic lOne = __vcfsx(__vspltisw(1), 0);
            const VectorIntrinsic lHalf = __vcfsx(__vspltisw(1), 1);
            const VectorIntrinsic lEstimate = __vrsqrtefp(aSquare.mV);
            lSecondEstimate = __vmaddfp(__vmulfp(lEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lEstimate, lEstimate), lOne), lEstimate);
        }
        const VectorIntrinsic lOne = __vcfsx(__vspltisw(1), 0);
        const VectorIntrinsic lHalf = __vcfsx(__vspltisw(1), 1);
        lReciprocal = __vmaddfp(__vmulfp(lSecondEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lSecondEstimate, lSecondEstimate), lOne), lSecondEstimate);
    }
    return VecFloat(lReciprocal);
}

// ===========================================================================
// rw::collision::AddLineToEdgeCandidate, ARTIST 0x82BB50E8 (no name there; the PS3 build has the name and the signature at 0xDE8988): the
// direction between a line and an edge, or between the line and the end of the edge the nearest point lies beyond.
// ===========================================================================
void AddLineToEdgeCandidate(const Vector3& arLinePoint, const Vector3& arLineDirection,
                            const Vector3& arEdgePoint, const Vector3& arEdgeDirection,
                            f32 afEdgeOffset, f32 afEdgeHalfLength,
                            Vector3* lapCandidateDirs, u32& aruNumCandidateDirs)
{
    using namespace rw::math::vpu;

    Vector3& lrCandidate = lapCandidateDirs[aruNumCandidateDirs++];
    lrCandidate = Cross(arLineDirection, arEdgeDirection);
    const VecFloat lSquare = MagnitudeSquared(lrCandidate);
    if (lSquare < rw::math::fpu::MIN_FLOAT)
    {
        // Parallel: straight from the edge to the line.
        lrCandidate = Cross(Cross(arLineDirection, arLinePoint - arEdgePoint), arLineDirection);
        const VecFloat lOffsetSquare = MagnitudeSquared(lrCandidate);
        if (lOffsetSquare < rw::math::fpu::MIN_FLOAT)
        {
            lrCandidate = arLineDirection;
        }
        else
        {
            lrCandidate *= ReciprocalLength(lOffsetSquare);
        }
    }
    else
    {
        // The nearest point on the edge's line, measured from the middle of the edge.
        const Vector3 lNormal = Cross(arLineDirection, lrCandidate);
        const VecFloat lDistance = Dot(lNormal, arLinePoint - arEdgePoint) / Dot(lNormal, arEdgeDirection) - afEdgeOffset;
        if (lDistance > afEdgeHalfLength)
        {
            const Vector3 lEnd = arEdgePoint + arEdgeDirection * (afEdgeOffset + afEdgeHalfLength);
            lrCandidate = Cross(arLineDirection, Cross(lEnd, arLineDirection));
            lrCandidate *= ReciprocalLength(MagnitudeSquared(lrCandidate));
        }
        else if (lDistance < -afEdgeHalfLength)
        {
            const Vector3 lEnd = arEdgePoint + arEdgeDirection * (afEdgeOffset - afEdgeHalfLength);
            lrCandidate = Cross(arLineDirection, Cross(lEnd, arLineDirection));
            lrCandidate *= ReciprocalLength(MagnitudeSquared(lrCandidate));
        }
        else
        {
            lrCandidate *= ReciprocalLength(lSquare);
        }
    }
}

// The point of the rim nearest to a point: the point's offset in the plane of the rim, scaled to the radius. ARTIST expands it three times in
// RimToEdge (0x82BB5428..0x82BB5480, 0x82BB542C..0x82BB54DC, 0x82BB5580..0x82BB55D8) and keeps no copy, hence the forced inlining. The offset is
// multiplied by the reciprocal length twice unless its square is below VEC_MIN_FLOAT. No build at hand has the names of this helper and the next.
static __forceinline VecFloat ReciprocalLengthFast(VecFloat::InParam aSquare)
{
    using rw::math::vpu::VectorIntrinsic;
    const VectorIntrinsic lEstimate = __vrsqrtefp(aSquare.mV);
    const VectorIntrinsic lOne = __vcfsx(__vspltisw(1), 0);
    const VectorIntrinsic lHalf = __vcfsx(__vspltisw(1), 1);
    return VecFloat(__vmaddfp(__vmulfp(lEstimate, lHalf), __vnmsubfp(aSquare.mV, __vmulfp(lEstimate, lEstimate), lOne), lEstimate));
}

// Expanded at 0x82BB5428, 0x82BB542C and 0x82BB5580 (see above).
static __forceinline Vector3 NearestRimPoint(Vector3::InParam aRimCentre, Vector3::InParam aRimAxis, VecFloat::InParam aRimRadius, Vector3::InParam aOffset)
{
    using namespace rw::math::vpu;
    const Vector3 lOffset = aOffset - aRimAxis * Dot(aOffset, aRimAxis);
    const VecFloat lSquare = MagnitudeSquared(lOffset);
    const Vector3 lDirection = lOffset * ReciprocalLengthFast(lSquare);
    return aRimCentre + Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lDirection, lDirection * ReciprocalLengthFast(lSquare)) * aRimRadius;
}

// ARTIST 0x82BB53F8.
Vector3 RimToEdge(Vector3 aRimCentre, Vector3 aRimAxis, VecFloat aRimRadius,
                  Vector3 aEdgeP1, Vector3 aEdgeP2)
{
    using namespace rw::math::vpu;

    const Vector3 lEdge = aEdgeP2 - aEdgeP1;
    Vector3 lEdgePoint1 = aEdgeP1;
    Vector3 lEdgePoint2 = aEdgeP2;
    Vector3 lRimPoint1 = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, aEdgeP1 - aRimCentre);
    Vector3 lRimPoint2 = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, aEdgeP2 - aRimCentre);
    VecFloat lDistance1 = Dot(lRimPoint1 - aEdgeP1, lEdge);
    VecFloat lDistance2 = Dot(lRimPoint2 - aEdgeP2, lEdge);

    // End 1 is the one with the larger distance along the edge.
    if (lDistance2 > lDistance1)
    {
        const Vector3 lRimPoint = lRimPoint1;
        const VecFloat lDistance = lDistance1;
        lRimPoint1 = lRimPoint2;
        lDistance1 = lDistance2;
        lEdgePoint1 = aEdgeP2;
        lEdgePoint2 = aEdgeP1;
        lRimPoint2 = lRimPoint;
        lDistance2 = lDistance;
    }

    // Ten steps between bisection and false position; the share of the bisection halves each time.
    VecFloat lWeight = GetVecFloat_One();
    for (s32 liStep = 0; liStep < 10; ++liStep)
    {
        const VecFloat lTotal = lWeight + GetVecFloat_One();
        const VecFloat lHalf = lWeight * GetVecFloat_Half();
        const VecFloat lTime = (lDistance1 / (lDistance1 - lDistance2) + lHalf) / lTotal;
        const Vector3 lEdgePoint = lEdgePoint2 * lTime + lEdgePoint1 * (GetVecFloat_One() - lTime);
        const Vector3 lRimPoint = NearestRimPoint(aRimCentre, aRimAxis, aRimRadius, lEdgePoint - aRimCentre);
        const VecFloat lDistance = Dot(lRimPoint - lEdgePoint, lEdge);
        const MaskScalar lBelow = CompLessThan(lDistance, GetVecFloat_Zero());
        lEdgePoint2 = Select(lBelow, lEdgePoint, lEdgePoint2);
        lRimPoint2 = Select(lBelow, lRimPoint, lRimPoint2);
        lDistance2 = Select(lBelow, lDistance, lDistance2);
        lEdgePoint1 = Select(lBelow, lEdgePoint1, lEdgePoint);
        lRimPoint1 = Select(lBelow, lRimPoint1, lRimPoint);
        lDistance1 = Select(lBelow, lDistance1, lDistance);
        lWeight *= GetVecFloat_Half();
    }

    if (lDistance1 > -lDistance2)
    {
        const Vector3 lDirection = lEdgePoint2 - lRimPoint2;
        const VecFloat lSquare = MagnitudeSquared(lDirection);
        const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
        const Vector3 lTangent = Cross(lRimPoint2 - aRimCentre, aRimAxis);
        const Vector3 lNormal = NormalizeFast(Cross(lTangent, lEdge));
        return Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lNormal, lUnit);
    }
    else
    {
        const Vector3 lDirection = lEdgePoint1 - lRimPoint1;
        const VecFloat lSquare = MagnitudeSquared(lDirection);
        const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
        const Vector3 lTangent = Cross(lRimPoint1 - aRimCentre, aRimAxis);
        const Vector3 lNormal = NormalizeFast(Cross(lTangent, lEdge));
        return Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lNormal, lUnit);
    }
}

// How far a point lies along the second rim's tangent at a point of that rim. ARTIST expands it four times in RimToRim (its dot products are at
// 0x82BB5CD8, 0x82BB5CF4, 0x82BB5DB0 and 0x82BB6014) and keeps no copy. Our name: no build has one.
static inline VecFloat DistanceAlongRimTangent(Vector3::InParam aRimCentre, Vector3::InParam aRimAxis, Vector3::InParam aRimPoint, Vector3::InParam aPoint)
{
    using namespace rw::math::vpu;
    return Dot(aRimPoint - aRimCentre, Cross(aRimAxis, aPoint - aRimCentre));
}

// ARTIST 0x82BB56C8: the separating direction between two rims that face each other across aSepDir. Returns false when they do not touch rim to rim.
// No build at hand has the locals; their names are ours. The order of the two starting pairs is the PS3 build's (0xDE93B4..0xDE94D4).
bool RimToRim(const Vector3& aRimCentre1, const Vector3& aRimAxis1, const VecFloat& aRimRadius1,
                const Vector3& aRimCentre2, const Vector3& aRimAxis2, const VecFloat& aRimRadius2,
                const Vector3& aSepDir, Vector3& arCandidate)
{
    using namespace rw::math::vpu;

    // Discs without a radius have no rim.
    const VecFloat lTolerance = Min(aRimRadius1, aRimRadius2) * 1.0e-7f;   // 0x820F5E68
    if (lTolerance < rw::math::fpu::MIN_FLOAT)   // 0x82180894
    {
        return false;
    }

    // The points where the separating plane meets the rims. One that lies over the other disc: no rim contact.
    const Vector3 lStart1 = aRimCentre1 - Cross(aSepDir, aRimAxis1) * aRimRadius1;
    Vector3 lLow2 = aRimCentre2 + Cross(aSepDir, aRimAxis2) * aRimRadius2;
    if (MagnitudeSquared(Cross(aRimAxis2, Cross(lStart1 - aRimCentre2, aRimAxis2))) < aRimRadius2 * aRimRadius2)
    {
        return false;
    }
    const Vector3 lLowOffset = lLow2 - aRimCentre1;
    if (MagnitudeSquared(Cross(aRimAxis1, Cross(lLowOffset, aRimAxis1))) < aRimRadius1 * aRimRadius1)
    {
        return false;
    }

    const Vector3 lCentres = aRimCentre1 - aRimCentre2;
    if (Abs(Dot(lCentres, aSepDir)) < lTolerance)
    {
        // The centres lie in the separating plane: the nearest points follow at once.
        const Vector3 lRimPoint1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lLowOffset);
        const Vector3 lRimPoint2 = NearestRimPoint(aRimCentre2, aRimAxis2, aRimRadius2, lRimPoint1 - aRimCentre2);
        const Vector3 lDirection = lRimPoint2 - lRimPoint1;
        arCandidate = lDirection;
        const VecFloat lSquare = MagnitudeSquared(lDirection);
        if (lSquare > rw::math::fpu::MIN_FLOAT)
        {
            arCandidate = lDirection * ReciprocalLength(lSquare);
        }
        else
        {
            const Vector3 lNormal = Cross(aRimAxis1 + aRimAxis2, aSepDir);
            arCandidate = lNormal * ReciprocalLength(MagnitudeSquared(lNormal));
        }
        return true;
    }

    // Overlapping circles: start at the height of the triangle between the centres and the crossing.
    const VecFloat lRadii = aRimRadius1 + aRimRadius2;
    const VecFloat lCentresSquare = MagnitudeSquared(lCentres);
    Vector3 lStart = aRimCentre1;
    if (lCentresSquare < lRadii * lRadii && lCentresSquare > rw::math::fpu::MIN_FLOAT)
    {
        const VecFloat lDistance = Sqrt(lCentresSquare);
        const VecFloat lHalfSum = (lDistance + lRadii) * 0.5f;
        const VecFloat lArea = Sqrt(lHalfSum * (lHalfSum - lDistance) * (lHalfSum - aRimRadius1) * (lHalfSum - aRimRadius2));
        lStart += (lStart1 - aRimCentre1) * (lArea * 2.0f / lDistance / aRimRadius1);
    }

    // Two pairs of points, one on either side of the zero of the distance along the second rim's tangent.
    Vector3 lHigh2 = NearestRimPoint(aRimCentre2, aRimAxis2, aRimRadius2, lStart - aRimCentre2);
    Vector3 lLow1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lLow2 - aRimCentre1);
    Vector3 lHigh1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lHigh2 - aRimCentre1);
    VecFloat lLow = DistanceAlongRimTangent(aRimCentre2, aRimAxis2, lLow2, lLow1);
    VecFloat lHigh = DistanceAlongRimTangent(aRimCentre2, aRimAxis2, lHigh2, lHigh1);
    if (lLow * lHigh > 0.0f)
    {
        // Both on one side: take the opposite point of the second rim.
        lLow2 = aRimCentre2 + aRimCentre2 - lLow2;
        lLow1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lLow2 - aRimCentre1);
        lLow = DistanceAlongRimTangent(aRimCentre2, aRimAxis2, lLow2, lLow1);
        if (lLow * lHigh > 0.0f)
        {
            return false;
        }
    }
    if (lLow > lHigh)
    {
        const Vector3 lPoint1 = lHigh1;
        const Vector3 lPoint2 = lHigh2;
        const VecFloat lValue = lHigh;
        lHigh1 = lLow1;
        lHigh2 = lLow2;
        lHigh = lLow;
        lLow1 = lPoint1;
        lLow2 = lPoint2;
        lLow = lValue;
    }

    // Up to ten steps between bisection and false position; the share of the bisection halves each time.
    VecFloat lWeight(1.0f);
    for (u32 luStep = 0; ; ++luStep)
    {
        if (lHigh > -lLow)
        {
            if (lLow > -lTolerance || luStep == 10)
            {
                const Vector3 lDirection = lLow2 - lLow1;
                const VecFloat lSquare = MagnitudeSquared(lDirection);
                const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
                const Vector3 lTangent1 = Cross(lLow1 - aRimCentre1, aRimAxis1);
                const Vector3 lTangent2 = Cross(lLow2 - aRimCentre2, aRimAxis2);
                const Vector3 lNormal = NormalizeFast(Cross(lTangent1, lTangent2));
                arCandidate = Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lNormal, lUnit);
                break;
            }
        }
        else if (lHigh < lTolerance || luStep == 10)
        {
            const Vector3 lDirection = lHigh2 - lHigh1;
            const VecFloat lSquare = MagnitudeSquared(lDirection);
            const Vector3 lUnit = lDirection * ReciprocalLengthFast(lSquare);
            const Vector3 lTangent1 = Cross(lHigh1 - aRimCentre1, aRimAxis1);
            const Vector3 lTangent2 = Cross(lHigh2 - aRimCentre2, aRimAxis2);
            const Vector3 lNormal = NormalizeFast(Cross(lTangent1, lTangent2));
            arCandidate = Select(CompLessThan(lSquare, VEC_MIN_FLOAT), lNormal, lUnit);
            break;
        }

        const VecFloat lTime = (lHigh / (lHigh - lLow) + lWeight * 0.5f) / (lWeight + 1.0f);
        const Vector3 lPoint = lLow2 * lTime + lHigh2 * VecFloat(1.0f - lTime);
        const Vector3 lPoint2 = aRimCentre2 + Normalize(lPoint - aRimCentre2) * aRimRadius2;
        const Vector3 lPoint1 = NearestRimPoint(aRimCentre1, aRimAxis1, aRimRadius1, lPoint2 - aRimCentre1);
        const VecFloat lValue = DistanceAlongRimTangent(aRimCentre2, aRimAxis2, lPoint2, lPoint1);
        if (lValue < 0.0f)
        {
            lLow2 = lPoint2;
            lLow1 = lPoint1;
            lLow = lValue;
        }
        else
        {
            lHigh2 = lPoint2;
            lHigh1 = lPoint1;
            lHigh = lValue;
        }
        lWeight *= 0.5f;
    }
    return true;
}

// ARTIST 0x82BB6118. An inline function that ARTIST emits: its callers keep nothing in volatile registers over the call (0x82BB675C, 0x82BB6B38),
// as they do over RimToEdge (0x82BB728C) and AddLineToEdgeCandidate (0x82BB7074).
inline void AddRimToEdgeCandidate(const Vector3& arRimCentre, const Vector3& arRimAxis,
                                  const VecFloat& arRimRadius, const Vector3& arEdgePoint,
                                  const Vector3& arEdgeDirection,
                                  f32 afEdgeOffset, f32 afEdgeHalfLength,
                                  Vector3* lapCandidateDirs, u32& aruNumCandidateDirs)
{
    const Vector3 lEdgeP1 = arEdgePoint + arEdgeDirection * (afEdgeOffset + afEdgeHalfLength);
    const Vector3 lEdgeP2 = arEdgePoint + arEdgeDirection * (afEdgeOffset - afEdgeHalfLength);
    lapCandidateDirs[aruNumCandidateDirs++] = RimToEdge(arRimCentre, arRimAxis, arRimRadius, lEdgeP1, lEdgeP2);
}

// ARTIST 0x82BB61C0. Still different: which of the first call's two rim centres is made first (0x82BB62A4..0x82BB6314).
void AddRimToRimCandidates(const GPCylinder& arGP1, const GPCylinder& arGP2,
                           Vector3* lapCandidateDirs, u32& aruNumCandidateDirs)
{

    const Vector3 lvCrossDir = Cross(arGP1.mEdgeDirections[0], arGP2.mEdgeDirections[0]);

    const VecFloat lvSquare = MagnitudeSquared(lvCrossDir);
    if (lvSquare > rw::math::fpu::MIN_FLOAT)
    {
        const Vector3 lvSepDir = lvCrossDir * ReciprocalLength(lvSquare);
        const Vector3 lvAxis1 = arGP1.mEdgeDirections[0];
        const Vector3 lvAxis2 = arGP2.mEdgeDirections[0];
        const VecFloat lvRadius1 = arGP1.mDimensions.GetY();
        const VecFloat lvRadius2 = arGP2.mDimensions.GetY();
        const VecFloat lvLength1 = arGP1.mDimensions.GetX();
        const VecFloat lvLength2 = arGP2.mDimensions.GetX();

        if (RimToRim(arGP1.mPos + lvAxis1 * lvLength1, lvAxis1, lvRadius1,
                     arGP2.mPos + lvAxis2 * lvLength2, lvAxis2, lvRadius2,
                     lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }

        if (RimToRim(arGP1.mPos - lvAxis1 * lvLength1, -lvAxis1, lvRadius1,
                     arGP2.mPos + lvAxis2 * lvLength2, lvAxis2, lvRadius2,
                     -lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }

        if (RimToRim(arGP1.mPos + lvAxis1 * lvLength1, lvAxis1, lvRadius1,
                     arGP2.mPos - lvAxis2 * lvLength2, -lvAxis2, lvRadius2,
                     -lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }

        if (RimToRim(arGP1.mPos - lvAxis1 * lvLength1, -lvAxis1, lvRadius1,
                     arGP2.mPos - lvAxis2 * lvLength2, -lvAxis2, lvRadius2,
                     lvSepDir, lapCandidateDirs[aruNumCandidateDirs]))
        {
            ++aruNumCandidateDirs;
        }
    }
}

// ===========================================================================
// rw::collision::FindBestSepDirWithCylinder_FindCandidates, ARTIST 0x82BB64C0 (no name there, and the PS3 build has it inside
// FindBestSepDirWithCylinder 0xDEA5EC; the name is ours): the directions along which a cylinder and another volume may lie apart.
// ===========================================================================
u32 FindBestSepDirWithCylinder_FindCandidates(Vector3* lapCandidates, const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{
    using namespace rw::math::vpu;

    // One set for the whole function: the rim of either cylinder shares the slots 0xC0, 0x90 and 0xD0 (0x82BB672C..0x82BB6738 and
    // 0x82BB67F0..0x82BB6820), and the three corners of a box share 0xA0 (0x82BB6AE8, 0x82BB6D78, 0x82BB7090).
    Vector3 lRimCentre;
    VecFloat lRadius;
    Vector3 lAxis;
    Vector3 lCorner;
    u32 luNumCandidates = 0;
    lapCandidates[luNumCandidates++] = arGPCylinder.EdgeDirection(0);
    for (s32 liNormal = 0; liNormal < arGPOther.mNumFaceNormals; ++liNormal)
    {
        lapCandidates[luNumCandidates++] = arGPOther.FaceNormal(liNormal);
    }

    if (arGPOther.mVolumeType == GPInstance::SPHERE)
    {
        // From the axis straight to the centre of the sphere, or any direction square to the axis when the centre lies on it.
        Vector3 lNormal = Cross(arGPCylinder.EdgeDirection(0), arGPOther.Pos() - arGPCylinder.Pos());
        VecFloat lSquare = MagnitudeSquared(lNormal);
        if (lSquare < rw::math::fpu::MIN_FLOAT)
        {
            const s32 liAxis = arGPCylinder.EdgeDirection(0).GetX() > 0.5f;
            const Vector3 laAxes[3] = {GetVector3_XAxis(), GetVector3_YAxis(), GetVector3_ZAxis()};   // 0x82181500, 0x82181510, 0x82181520
            lNormal = Cross(arGPCylinder.EdgeDirection(0), laAxes[liAxis]);
            lSquare = MagnitudeSquared(lNormal);
        }
        lapCandidates[luNumCandidates++] = Cross(arGPCylinder.EdgeDirection(0), lNormal * ReciprocalLength(lSquare));
    }

    if (arGPOther.mVolumeType == GPInstance::CYLINDER)
    {
        lAxis = arGPOther.EdgeDirection(0);
        lRadius = arGPOther.mDimensions.GetY();
        lRimCentre = arGPOther.Pos() + lAxis * arGPOther.mDimensions.GetX();
        AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius,
                              arGPCylinder.Pos(), arGPCylinder.EdgeDirection(0), 0.0f, VecFloat(arGPCylinder.mDimensions.GetX()), lapCandidates, luNumCandidates);
        lRimCentre = arGPOther.Pos() - lAxis * arGPOther.mDimensions.GetX();
        AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius,
                              arGPCylinder.Pos(), arGPCylinder.EdgeDirection(0), 0.0f, VecFloat(arGPCylinder.mDimensions.GetX()), lapCandidates, luNumCandidates);
        AddRimToRimCandidates(arGPCylinder, static_cast<const GPCylinder&>(arGPOther), lapCandidates, luNumCandidates);
    }

    lAxis = arGPCylinder.EdgeDirection(0);
    lRadius = arGPCylinder.mDimensions.GetY();
    lRimCentre = arGPCylinder.Pos() + lAxis * arGPCylinder.mDimensions.GetX();
    if (arGPOther.mNumEdgeDirections == 1)
    {
        const f32 lfHalfLength = VecFloat(arGPOther.mDimensions[0]);
        AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, arGPOther.Pos(), arGPOther.EdgeDirection(0), 0.0f, lfHalfLength,
                              lapCandidates, luNumCandidates);
        lRimCentre = arGPCylinder.Pos() - lAxis * arGPCylinder.mDimensions.GetX();
        AddRimToEdgeCandidate(lRimCentre, -lAxis, lRadius, arGPOther.Pos(), arGPOther.EdgeDirection(0), 0.0f, lfHalfLength,
                              lapCandidates, luNumCandidates);
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.Pos(), arGPOther.EdgeDirection(0), 0.0f, lfHalfLength,
                               lapCandidates, luNumCandidates);
    }
    else if (arGPOther.mVolumeType == GPInstance::BOX)
    {
        // Each rim against the three edges that meet in the corner nearest to it.
        {
            const Vector3 lOffset = lRimCentre - arGPOther.Pos();
            const VecFloat lHalf0 = Dot(lOffset, arGPOther.EdgeDirection(0)) < 0.0f ? -arGPOther.mDimensions[0] : arGPOther.mDimensions[0];
            const VecFloat lHalf1 = Dot(lOffset, arGPOther.EdgeDirection(1)) < 0.0f ? -arGPOther.mDimensions[1] : arGPOther.mDimensions[1];
            const VecFloat lHalf2 = Dot(lOffset, arGPOther.EdgeDirection(2)) < 0.0f ? -arGPOther.mDimensions[2] : arGPOther.mDimensions[2];
            lCorner = arGPOther.EdgeDirection(0) * lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                  lapCandidates, luNumCandidates);
        }
        lRimCentre = arGPCylinder.Pos() - lAxis * arGPCylinder.mDimensions.GetX();
        {
            const Vector3 lOffset = lRimCentre - arGPOther.Pos();
            const VecFloat lHalf0 = Dot(lOffset, arGPOther.EdgeDirection(0)) < 0.0f ? -arGPOther.mDimensions[0] : arGPOther.mDimensions[0];
            const VecFloat lHalf1 = Dot(lOffset, arGPOther.EdgeDirection(1)) < 0.0f ? -arGPOther.mDimensions[1] : arGPOther.mDimensions[1];
            const VecFloat lHalf2 = Dot(lOffset, arGPOther.EdgeDirection(2)) < 0.0f ? -arGPOther.mDimensions[2] : arGPOther.mDimensions[2];
            lCorner = arGPOther.EdgeDirection(0) * lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                  lapCandidates, luNumCandidates);
            AddRimToEdgeCandidate(lRimCentre, lAxis, lRadius, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                  lapCandidates, luNumCandidates);
        }

        // The axis against the six edges it may pass on the outside.
        {
            const VecFloat lHalf0 = Dot(lAxis, arGPOther.EdgeDirection(0)) < 0.0f ? -arGPOther.mDimensions[0] : arGPOther.mDimensions[0];
            const VecFloat lHalf1 = Dot(lAxis, arGPOther.EdgeDirection(1)) < 0.0f ? -arGPOther.mDimensions[1] : arGPOther.mDimensions[1];
            const VecFloat lHalf2 = Dot(lAxis, arGPOther.EdgeDirection(2)) < 0.0f ? -arGPOther.mDimensions[2] : arGPOther.mDimensions[2];
            lCorner = arGPOther.EdgeDirection(0) * -lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                   lapCandidates, luNumCandidates);
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(2), -lHalf2, arGPOther.mDimensions[2],
                                   lapCandidates, luNumCandidates);
            lCorner = arGPOther.EdgeDirection(0) * lHalf0 - arGPOther.EdgeDirection(1) * lHalf1 + arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(2), (-lHalf2).GetFloat(), arGPOther.mDimensions[2],
                                   lapCandidates, luNumCandidates);
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                   lapCandidates, luNumCandidates);
            lCorner = arGPOther.EdgeDirection(0) * lHalf0 + arGPOther.EdgeDirection(1) * lHalf1 - arGPOther.EdgeDirection(2) * lHalf2 + arGPOther.Pos();
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(0), -lHalf0, arGPOther.mDimensions[0],
                                   lapCandidates, luNumCandidates);
            AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, lCorner, arGPOther.EdgeDirection(1), -lHalf1, arGPOther.mDimensions[1],
                                   lapCandidates, luNumCandidates);
        }
    }
    else if (arGPOther.mVolumeType == GPInstance::TRIANGLE)
    {
        // A triangle keeps its second and third vertex in the places of the other face normals.
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.Pos(), arGPOther.FaceNormal(1));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(1), arGPOther.FaceNormal(2));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(2), arGPOther.Pos());
        lRimCentre = arGPCylinder.Pos() - lAxis * arGPCylinder.mDimensions.GetX();
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.Pos(), arGPOther.FaceNormal(1));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(1), arGPOther.FaceNormal(2));
        lapCandidates[luNumCandidates++] = RimToEdge(lRimCentre, lAxis, lRadius, arGPOther.FaceNormal(2), arGPOther.Pos());
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.Pos(), arGPOther.EdgeDirection(0), arGPOther.mDimensions[0] * 0.5f, arGPOther.mDimensions[0] * 0.5f,
                               lapCandidates, luNumCandidates);
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.FaceNormal(1), arGPOther.EdgeDirection(1), arGPOther.mDimensions[1] * 0.5f, arGPOther.mDimensions[1] * 0.5f,
                               lapCandidates, luNumCandidates);
        AddLineToEdgeCandidate(arGPCylinder.Pos(), lAxis, arGPOther.FaceNormal(2), arGPOther.EdgeDirection(2), (arGPOther.mDimensions[2] * 0.5f).GetFloat(), (arGPOther.mDimensions[2] * 0.5f).GetFloat(),
                               lapCandidates, luNumCandidates);
    }
    return luNumCandidates;
}

// ===========================================================================
// rw::collision::ChooseBestCandidate, ARTIST 0x82BB75B0 (no name there; the PS3 build has the name and the signature at 0xDEA02C): the
// candidate along which the two volumes lie furthest apart, and that distance.
// ===========================================================================
VecFloat ChooseBestCandidate(Vector3& arBestSepDir, Vector3* lapCandidates, u32 auNumCandidates,
                             const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{
    Interval laCylinderIntervals[KU_CYLINDER_SAT_MAX_CANDIDATES];
    Interval laOtherIntervals[KU_CYLINDER_SAT_MAX_CANDIDATES];
    VecFloat lBestDistance(0.0f);
    const Vector3* lpBest = 0;
    RwBool lbBestFlip = 0;

    arGPCylinder.GetIntervals(lapCandidates, auNumCandidates, laCylinderIntervals);
    (arGPOther.*(arGPOther.mMethods.mGetIntervals))(lapCandidates, auNumCandidates, laOtherIntervals);
    for (u32 luCandidate = 0; luCandidate < auNumCandidates; ++luCandidate)
    {
        RwBool lbFlip = 0;
        VecFloat lDistance = laOtherIntervals[luCandidate].min - laCylinderIntervals[luCandidate].max;
        const VecFloat lReverse = laCylinderIntervals[luCandidate].min - laOtherIntervals[luCandidate].max;
        if (lReverse > lDistance)
        {
            lDistance = lReverse;
            lbFlip = 1;
        }
        if (!lpBest || lDistance > lBestDistance)
        {
            lpBest = &lapCandidates[luCandidate];
            lBestDistance = lDistance;
            lbBestFlip = lbFlip;
        }
    }
    if (lbBestFlip)
    {
        arBestSepDir = -*lpBest;
    }
    else
    {
        arBestSepDir = *lpBest;
    }
    return lBestDistance;
}

// ARTIST 0x82BB76E8
VecFloat FindBestSepDirWithCylinder(Vector3& arBestSepDir,
                               const GPCylinder& arGPCylinder, const GPInstance& arGPOther)
{

    // ARTIST 0x82BB76F0..0x82BB76F8 reserves sixteen vectors before the saved GPRs.
    Vector3 laCandidates[KU_CYLINDER_SAT_MAX_CANDIDATES];

    const u32 liCandidateResult =
        FindBestSepDirWithCylinder_FindCandidates(laCandidates, arGPCylinder, arGPOther);

    return ChooseBestCandidate(arBestSepDir, laCandidates,
                                               liCandidateResult, arGPCylinder, arGPOther);
}

}
}
