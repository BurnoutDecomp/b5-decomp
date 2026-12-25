#include "vendor/renderware/collision/GPInstance.hpp"
#include "vendor/renderware/collision/LineSegKernelMath.hpp"

#include <cmath>    // fabs
#include <cstring>  // memcpy (bit-exact subnormal constant)

// ===========================================================================
// rw::collision::GPTriangle -- the triangle primitive's VolumeMethods
// callbacks, reconstructed from BURNOUT_X360_ARTIST.XEX (dedicated VMX pass).
//
//   GPTriangle::GetMaximumFeature  @ 0x82BBA158   (VolumeMethods +0xA4)
//   GPTriangle::GetInterval        @ 0x82BBA6A0   (VolumeMethods +0xA8)
//   GPTriangle::GetIntervals       @ 0x82BBA6E0   (VolumeMethods +0xAC)
//   TriangleNearestPointRegion     @ 0x82BBA748   (waveQ5 C1; see its banner)
//
// Canonical declarations rwccore.h:1229 (non-static const members on PS3);
// reconstructed as static plain-function callbacks matching the committed
// GPInstance::VolumeMethods typedefs per the X360 delta note in GPInstance.hpp.
//
// Instance layout (the same vertex aliases AABBoxBuilder::CreateFromTriangle
// and TriangleVolume use):
//   mPos            (+0x00)  Vertex0
//   mFaceNormals[0] (+0x10)  unit face normal N (mNumFaceNormals == 1)
//   mFaceNormals[1] (+0x20)  Vertex1
//   mFaceNormals[2] (+0x30)  Vertex2
//   mEdgeDirections[0..2] (+0x40/+0x50/+0x60)  the three unit edge directions
//   mDimensions     (+0x70)  the three edge lengths in lanes x/y/z
//
// The triangle's three boundary edges are (base, direction, length):
//   E0 = (Vertex0, edgeDir0, len.x)
//   E1 = (Vertex2, edgeDir1, len.y)
//   E2 = (Vertex1, edgeDir2, len.z)
// -- exactly the ordering the FACE case (block A) memcpys into edges[0..2] and
// the EDGE case selects from; taken as ground truth from the asm.
//
// VMX decode notes (asm authoritative):
//   * vmsum3fp128 = xyz dot fold broadcast to all lanes -> scalar Dot3 + Splat.
//   * the direction rides in VMX v1 (spilled to the stack near the top and
//     handed to Feature::BuildEdgePlanes by reference at the tail).
//   * the lvsl(0, 4*lane) / vspltw / vperm triples are lane broadcasts of
//     mDimensions element 0/1/2 (the per-edge lengths) -- NOT rodata permute
//     tables.
//   * vspltisw(-1) + vslw builds the 0x80000000 lane mask: vandc against it is
//     fabs, vxor against it is per-lane negate.
//   * every branch is a vcmpgtfp. CR6[0] (all-lanes-true) bit test, extracted
//     by mfocrf r11,2 + extrwi. r11,r11,1,24 (mfocrf mask 2 selects CR field 6;
//     bit 24 of the 32-bit CR word is CR6[0], the ALL-four-lanes-greater flag --
//     CR6[2] is the none-true flag). It is NOT a lane-0 result test. All the
//     operands are lane-broadcast anyway (vmsum3fp128 replicates the dot3 into
//     all four words, the epsilons are vspltw-broadcast, and vandc against a
//     broadcast sign mask preserves that), so all-lanes-true and lane-0-true
//     coincide and this lowers exactly to a scalar `>`.
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    inline f32 Dot3(const rw::math::vpu::Vector3& a, const rw::math::vpu::Vector3& b)
    { return __vmsum3fp(a.mV,b.mV).x; }
    inline rw::math::vpu::Vector3 Sub(const rw::math::vpu::Vector3& a, const rw::math::vpu::Vector3& b)
    { return rw::math::vpu::Vector3(__vsubfp(a.mV,b.mV)); }
    inline rw::math::vpu::Vector3 MaddScalar(const rw::math::vpu::Vector3& a, f32 s, const rw::math::vpu::Vector3& b)
    { const __vector4 v = {s,s,s,s}; return rw::math::vpu::Vector3(__vmaddfp(a.mV,v,b.mV)); }
    inline f32 F32FromBits(u32 bits)
    { f32 value; std::memcpy(&value,&bits,sizeof(value)); return value; }

}


// ===========================================================================
// rw::collision::GPTriangle::GetMaximumFeature @ 0x82BBA158
// Reached through mMethods.mGetMaximumFeature by the committed
// PrimitiveIntersect.cpp batch kernels (pass 2) and ComputeContactPoints.
//
// Phase 1 tests the query direction against the face normal: when it is nearly
// parallel (|dot| > 0.95) the whole triangle FACE (all three edges) is the
// feature, wound one way or the other by (sign(faceDot) == abCcw). Otherwise
// the best-projecting VERTEX is found and, if one of its two incident edges is
// nearly perpendicular to the query (and more so than the other), that EDGE is
// promoted to the feature. Every path ends by building the boundary-edge prism
// planes with the query direction as the extrusion axis.
// ===========================================================================
void GPTriangle::GetMaximumFeature(RwBool abCcw, rw::math::vpu::Vector3 arDir, Feature& arFeature) const
{
    using namespace math::vpu;

    const f32 normalDot = Dot(arDir, Normal());
    if (fabs(normalDot) > 1.0f - krGPFeatureSimplificationThreshold)   // ARTIST 0x82004FDC: 0.95
    {
        if ((normalDot < 0.0f) == abCcw)
        {
            arFeature.edges[0] = FeatureEdge(Vertex0(), EdgeDirection(0), EdgeLength(0));
            arFeature.edges[1] = FeatureEdge(Vertex2(), EdgeDirection(1), EdgeLength(1));
            arFeature.edges[2] = FeatureEdge(Vertex1(), EdgeDirection(2), EdgeLength(2));
            arFeature.region = 8;
        }
        else
        {
            arFeature.edges[0] = FeatureEdge(Vertex0(), -EdgeDirection(2), EdgeLength(2));
            arFeature.edges[1] = FeatureEdge(Vertex1(), -EdgeDirection(1), EdgeLength(1));
            arFeature.edges[2] = FeatureEdge(Vertex2(), -EdgeDirection(0), EdgeLength(0));
            arFeature.region = 0;
        }
        arFeature.ownNormal = Normal();
        arFeature.numedges = 3;
    }
    else
    {
        const VecFloat v0Dot = Dot(arDir, Vertex0());
        const VecFloat v1Dot = Dot(arDir, Vertex1());
        const VecFloat v2Dot = Dot(arDir, Vertex2());
        const VecFloat e0Dot = Abs(Dot(arDir, EdgeDirection(0)));
        const VecFloat e1Dot = Abs(Dot(arDir, EdgeDirection(1)));
        const VecFloat e2Dot = Abs(Dot(arDir, EdgeDirection(2)));
        if (v0Dot > v1Dot && v0Dot > v2Dot)
        {
            if (e0Dot < krGPFeatureSimplificationThreshold && e0Dot < e2Dot)
            {
                arFeature.edges[0] = FeatureEdge(Vertex0(), EdgeDirection(0), EdgeLength(0));
                arFeature.numedges = 1;
            }
            else if (e2Dot < krGPFeatureSimplificationThreshold)
            {
                arFeature.edges[0] = FeatureEdge(Vertex1(), EdgeDirection(2), EdgeLength(2));
                arFeature.numedges = 1;
            }
            else
            {
                arFeature.numedges = 0;
                arFeature.pt = Vertex0();
            }
        }
        else if (v1Dot > v2Dot)
        {
            if (e1Dot < krGPFeatureSimplificationThreshold && e1Dot < e2Dot)
            {
                arFeature.edges[0] = FeatureEdge(Vertex2(), EdgeDirection(1), EdgeLength(1));
                arFeature.numedges = 1;
            }
            else if (e2Dot < krGPFeatureSimplificationThreshold)
            {
                arFeature.edges[0] = FeatureEdge(Vertex1(), EdgeDirection(2), EdgeLength(2));
                arFeature.numedges = 1;
            }
            else
            {
                arFeature.numedges = 0;
                arFeature.pt = Vertex1();
            }
        }
        else
        {
            if (e0Dot < krGPFeatureSimplificationThreshold && e0Dot < e1Dot)
            {
                arFeature.edges[0] = FeatureEdge(Vertex0(), EdgeDirection(0), EdgeLength(0));
                arFeature.numedges = 1;
            }
            else if (e1Dot < krGPFeatureSimplificationThreshold)
            {
                arFeature.edges[0] = FeatureEdge(Vertex2(), EdgeDirection(1), EdgeLength(1));
                arFeature.numedges = 1;
            }
            else
            {
                arFeature.numedges = 0;
                arFeature.pt = Vertex2();
            }
        }
    }
    arFeature.BuildEdgePlanes(abCcw, arDir);
}

// ===========================================================================
// rw::collision::GPTriangle::GetInterval @ 0x82BBA6A0
//
// Projection interval of the triangle onto a direction: the min/max of the
// three vertices' dot products with the query. The vertices are loaded from
// this+0x00 / this+0x20 / this+0x30 (Vertex0 / Vertex1 / Vertex2). Both rows
// are lane-broadcast VecFloats (min -> +0x00, max -> +0x10).
// ===========================================================================
void GPTriangle::GetInterval(math::vpu::Vector3 arDir, Interval& arInterval) const
{
    const __vector4 p0 = __vmsum3fp(arDir.mV, mPos.mV);
    const __vector4 p1 = __vmsum3fp(arDir.mV, mFaceNormals[1].mV);
    const __vector4 p2 = __vmsum3fp(arDir.mV, mFaceNormals[2].mV);
    arInterval.min.mV = __vminfp(__vminfp(p0, p1), p2);
    arInterval.max.mV = __vmaxfp(__vmaxfp(p0, p1), p2);
}

// ===========================================================================
// rw::collision::GPTriangle::GetIntervals @ 0x82BBA6E0
// Called by the committed FindBestSeparatingDirection through
// mMethods.mGetIntervals.
//
// Batched form of GetInterval: one projection interval per direction, dirs
// advancing 0x10 and intervals 0x30 (the console Interval array stride).
// ===========================================================================
void GPTriangle::GetIntervals(const math::vpu::Vector3* lapDirs, u32 auNumDirs, Interval* lapIntervals) const
{
    for (u32 i = 0; i < auNumDirs; ++i)
    {
        const __vector4 p0 = __vmsum3fp(lapDirs[i].mV, mPos.mV);
        const __vector4 p1 = __vmsum3fp(lapDirs[i].mV, mFaceNormals[1].mV);
        const __vector4 p2 = __vmsum3fp(lapDirs[i].mV, mFaceNormals[2].mV);
        lapIntervals[i].min.mV = __vminfp(__vminfp(p0, p1), p2);
        lapIntervals[i].max.mV = __vmaxfp(__vmaxfp(p0, p1), p2);
    }
}

// ===========================================================================
// rw::collision::TriangleNearestPointRegion @ 0x82BBA748   (waveQ5 C1)
//
// SEPARATE-ENTRY vs PART-OF-GetIntervals -- decided from the asm, not the
// ledger. IDA reports 0x82BBA748 INSIDE the function chunk
// 0x82BBA6E0..0x82BBAA00 (`rw::collision::GPTriangle::GetIntervals`), which is
// why the earlier notes called it "a mid-function bl target / shared tail".
// It is neither: GetIntervals' own loop ENDS with `blr` at 0x82BBA744, so
// there is no fall-through, and 0x82BBA748 opens a fresh body with its own
// argument contract. IDA simply merged two adjacent functions into one chunk
// (AGENTS gotcha 6: a truncated/merged IDA symbol is not evidence about the
// code). The single call site is `bl loc_82BBA748` @ 0x82BBB10C inside
// rw::collision::FatTriangleLineSegIntersect -- i.e. the console's TU is one
// run holding both the GP triangle callbacks and the triangle line tests, and
// this file owns the first half of that run. So: a standalone function, homed
// here beside GetIntervals exactly where the binary places it.
//
// It is a LEAF: no prologue, no stwu -- it scratches the linkage area at
// r1+0x00..0x0F and the red zone below r1 for its dot-product spills.
//
// X360 register map (__fastcall + VMX128 vector args, all confirmed at the
// 0x82BBB0F4..0x82BBB108 call site):
//   r3 = out nearest point   r4 = out s   r5 = out t
//   v1 = query point   v2 = V0   v3 = V1   v4 = V2
//   return (r3) = the feature region code.
//
// ** THERE IS NO FOURTH OUT-PARAMETER. ** The committed
// LineSegIntersect.hpp:180 declares an extra `f32* lpfPlaneDistance` on the
// claim that the callee returns a signed point-to-plane distance in f3 as a
// "same-TU register side channel". This body writes f0/f4..f13 and never
// touches f3 -- so it cannot. What the caller reads at 0x82BBB1D4
// (`fcmpu cr6, f3, f31`) is its OWN f3, set way back at 0x82BBAE30/0x82BBAE44
// to |det| and kept live across the call (an LTCG same-TU register-allocation
// artefact). Since |det| >= 0, that caller-side branch never fires -- which is
// exactly what the reconstruction does today, because it leaves its
// `lfPlaneDist` at its 0.0f seed. Behaviour therefore matches; the DECLARATION
// is what is wrong. Reported to the conductor with the exact edit (that file
// is outside this cluster's ownership).
//
// Algorithm: the standard barycentric point-vs-triangle nearest-feature query
// (Ericson's ClosestPtPointTriangle in its s/t determinant form), with
//   ab = V1-V0, ac = V2-V0, ap = V0-P   (note the sign: A minus P)
//   a = ab.ab   b = ab.ac   c = ac.ac   d = ab.ap   e = ac.ap
//   det = c*a - b*b     sNum = e*b - d*c     tNum = d*b - e*a
// Stage 1 picks one of four groups (three edge fans + the interior), stage 2
// resolves that group to a vertex / edge parameter / interior barycentric.
// The nearest point is rebuilt as V0 + ab*s + ac*t and s/t are published.
//
// VMX/FPU lowering notes (asm authoritative):
//   * vmsum3fp128 = xyz dot fold broadcast to all lanes -> scalar Dot3; every
//     dot is spilled to the stack and re-read with `lfs`, i.e. consumed as a
//     scalar -- so the whole classifier is scalar FP, not lane-wise.
//   * vrefp + two vnmsubfp/vmaddfp Newton-Raphson steps -> exact 1/det.
//   * BRANCH POLARITY (AGENTS gotcha 4): `bge X` after `fcmpu a,b` is
//     `if (!(a < b)) goto X` (NaN takes it), `ble X` is `if (!(a > b))`,
//     `blt`/`bgt` are the plain `<` / `>`. Every test below is written in the
//     form that reproduces the console's NaN behaviour exactly.
//   * `fneg` then `> 0` is kept as written rather than folded to `< 0`.
//
// Region codes (the values FatTriangleLineSegIntersect switches on):
//   0 = vertex V0   1 = vertex V1   2 = vertex V2
//   3 = edge V0V1   4 = edge V0V2   5 = edge V1V2
//   6 = face interior
// ===========================================================================

// flt_82180A24: raw 0x00200000 == 2^-128 (subnormal) -- the degenerate-area
// threshold on the barycentric determinant. The same .rdata word the committed
// LineSegIntersect.cpp names KF_PARALLEL_EPSILON_BITS.
static const f32 KF_DEGENERATE_AREA_EPSILON = F32FromBits(0x00200000u);

s32 TriangleNearestPointRegion(rw::math::vpu::Vector3* lpNearest, f32* lpfParamS, f32* lpfParamT,
                               rw::math::vpu::Vector3 aPoint, rw::math::vpu::Vector3 aV0, rw::math::vpu::Vector3 aV1, rw::math::vpu::Vector3 aV2)
{
    using namespace math::vpu;
    const Vector3 lvAB = aV1 - aV0;
    const Vector3 lvAC = aV2 - aV0;
    const Vector3 lvAP = aV0 - aPoint;

    const f32 lfA = Dot(lvAB, lvAB);
    const f32 lfB = Dot(lvAB, lvAC);
    const f32 lfC = Dot(lvAC, lvAC);
    const f32 lfD = Dot(lvAB, lvAP);
    const f32 lfE = Dot(lvAC, lvAP);

    const f32 lfDet  = lfA * lfC - lfB * lfB;
    const f32 lfSNum = lfB * lfE - lfC * lfD;
    const f32 lfTNum = lfB * lfD - lfA * lfE;

    // 0: the V0V1 edge fan, 1: the V0V2 edge fan, 2: the V1V2 edge fan, 3: the triangle interior.
    s32 liGroup;
    if (lfDet < KF_DEGENERATE_AREA_EPSILON)
    {
        // A triangle without area is resolved against its longest edge.
        const f32 lfEdge12LenSq = lfA - 2.0f * lfB + lfC;
        if (lfA > lfC)
        {
            liGroup = (lfA > lfEdge12LenSq) ? 0 : 2;
        }
        else
        {
            liGroup = (lfC > lfEdge12LenSq) ? 1 : 2;
        }
    }
    else if (lfSNum + lfTNum > lfDet)
    {
        if (lfSNum < 0.0f)
        {
            liGroup = (lfC + lfE < lfB + lfD) ? 1 : 2;
        }
        else if (lfTNum < 0.0f)
        {
            liGroup = (lfA + lfD < lfB + lfE) ? 0 : 2;
        }
        else
        {
            liGroup = 2;
        }
    }
    else if (lfSNum < 0.0f)
    {
        liGroup = (-lfE > 0.0f) ? 1 : 0;
    }
    else if (lfTNum < 0.0f)
    {
        liGroup = (-lfD > 0.0f) ? 0 : 1;
    }
    else
    {
        liGroup = 3;
    }

    f32 lfS;
    f32 lfT;
    s32 liRegion;
    switch (liGroup)
    {
    case 0:
        if (lfD >= 0.0f)
        {
            lfS = 0.0f;
            lfT = 0.0f;
            liRegion = 0;           // vertex V0
        }
        else if (-lfD >= lfA)
        {
            lfS = 1.0f;
            lfT = 0.0f;
            liRegion = 1;           // vertex V1
        }
        else
        {
            lfS = -(lfD / lfA);
            lfT = 0.0f;
            liRegion = 3;           // edge V0V1
        }
        break;

    case 1:
        lfS = 0.0f;
        if (lfE >= 0.0f)
        {
            lfT = 0.0f;
            liRegion = 0;           // vertex V0
        }
        else if (-lfE >= lfC)
        {
            lfT = 1.0f;
            liRegion = 2;           // vertex V2
        }
        else
        {
            lfT = -(lfE / lfC);
            liRegion = 4;           // edge V0V2
        }
        break;

    case 2:
    {
        const f32 lfNum = lfC + lfE - lfB - lfD;
        if (lfNum <= 0.0f)
        {
            lfS = 0.0f;
            lfT = 1.0f;
            liRegion = 2;           // vertex V2
        }
        else
        {
            const f32 lfEdge12LenSq = lfA - 2.0f * lfB + lfC;
            if (lfNum >= lfEdge12LenSq)
            {
                lfS = 1.0f;
                lfT = 0.0f;
                liRegion = 1;       // vertex V1
            }
            else
            {
                lfS = lfNum / lfEdge12LenSq;
                lfT = 1.0f - lfS;
                liRegion = 5;       // edge V1V2
            }
        }
        break;
    }

    default:
    {
        const f32 lfInvDet = Reciprocal(VecFloat(lfDet));
        lfS = lfInvDet * lfSNum;
        lfT = lfInvDet * lfTNum;
        liRegion = 6;               // face interior
        break;
    }
    }

    *lpfParamS = lfS;
    *lpfParamT = lfT;
    *lpNearest = aV0 + lvAB * VecFloat(lfS) + lvAC * VecFloat(lfT);
    return liRegion;
}

void GPTriangle::GetBBox(AABBox&) const {} // ARTIST ICF 0x82AD5078

} // namespace collision
} // namespace rw
