#include "vendor/renderware/collision/GPInstance.hpp"
#include "vendor/renderware/collision/LineSegIntersect.hpp"
#include "vendor/renderware/collision/TriangleVolume.hpp"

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
            liRegion = 0;           // vertex V0
        }
        else if (-lfD >= lfA)
        {
            lfS = 1.0f;
            liRegion = 1;           // vertex V1
        }
        else
        {
            lfS = -(lfD / lfA);
            liRegion = 3;           // edge V0V1
        }
        lfT = 0.0f;   // once for the three (0x82BBA9C4)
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
        const f32 lfInvDet = Reciprocal(lfDet);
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

// ===========================================================================
// rw::collision::ThinTriangleLineSegIntersect @ 0x82BB9EB8
//
// rodata (all values attested by the extract's literals):
//   flt_8200D5F0 = 0.0000000099999999  == 1.0e-8f   (backface/degeneracy gate)
//   flt_82180AA4 = -0.0000099999997    == -1.0e-5f  (relative tolerance factor)
//   flt_82001CC0 = 0.0f                             (volParam z lane)
//
// VMX lowering notes: both cross products are the committed two-permute
// idiom; vmsum3fp128 == Dot3; 1/det is vrefp + TWO vnmsubfp/vmaddfp Newton-
// Raphson steps (@ 0x82BB9FCC..0x82BB9FE8), rendered exact per the wave-1
// precedent. The final position is vmaddfp v0, v2, v1, v0 == delta * splat(t)
// + start, where the t splat is lvlx'd back from the just-stored lineParam
// field (identical value).
//
// Caller-visible store contract (preserved exactly): lineParam (+0x40)
// receives the RAW t*det dot BEFORE the t interval test -- a miss on that
// final test still leaves t*det in the caller's lineParam field. On a hit it
// is overwritten with t, then volParam (+0x30) = (u, v, 0, 0) and position
// (+0x10) are stored. normal (+0x20) is never touched here.
// ===========================================================================

// flt_8200D5F0: the one-sided determinant gate. det <= 1e-8 rejects backfacing
// AND near-parallel segments in one compare (no fabs -- the test is one-sided).
static const f32 KF_THIN_DET_EPSILON = 1.0e-8f;

// flt_82180AA4: the relative interval tolerance factor. Multiplied by the
// (positive) determinant it widens every barycentric interval test by
// det*1e-5 on both sides: low bound = det * -1e-5, high bound = det - low.
static const f32 KF_THIN_TOLERANCE = -1.0e-5f;

u32 ThinTriangleLineSegIntersect(VolumeLineSegIntersectResult* lpResult,
                                 rw::math::vpu::Vector3 aLineStart,
                                 rw::math::vpu::Vector3 aLineDelta,
                                 rw::math::vpu::Vector3 aV0,
                                 rw::math::vpu::Vector3 aV1,
                                 rw::math::vpu::Vector3 aV2)
{
    using namespace rw::math::vpu;
    // No DecFIGS body. ARTIST 0x82BB9EB8-0x82BB9EDC supplies the two edges,
    // first Cross and determinant Dot, and 0x82BB9EFC-0x82BB9F6C supplies
    // the start offset and the remaining cross/dot products.
    const Vector3 e2 = Subtract(aV2, aV0);
    const Vector3 e1 = Subtract(aV1, aV0);
    const Vector3 q = Cross(aLineDelta, e2);
    const f32 det = Dot(e1, q).GetFloat();
    if (!(det > 1.0e-8f)) return 0; // ARTIST 0x8200D5F0
    const Vector3 tvec = Subtract(aLineStart, aV0);
    const f32 lower = det * -1.0e-5f; // ARTIST 0x82180AA4
    const f32 upper = det - lower;
    const f32 u = Dot(tvec, q).GetFloat();
    if (u < lower || u > upper) return 0;
    const Vector3 q2 = Cross(tvec, e1);
    const f32 v = Dot(aLineDelta, q2).GetFloat();
    if (v < lower || v + u > upper) return 0;
    lpResult->lineParam = Dot(e2, q2).GetFloat();
    if (lpResult->lineParam < lower || lpResult->lineParam > upper) return 0;
    // ARTIST 0x82BB9FD4-0x82BB9FE4 expands Reciprocal's two Newton steps.
    const f32 inv = Reciprocal(VecFloat(det)).GetFloat();
    lpResult->lineParam *= inv;
    // Load the normalised parameter at 0x82BB9FF8 and hold the position
    // computed at 0x82BBA018 across the volume-parameter store.
    // Statement order: the position is written before the volume parameter. ARTIST's two index registers for the final
    // stvx128 pair (li r7,0x30 at 0x82BB9FB4, li r8,0x10 at 0x82BB9FC4) come out in this order only when the position
    // store is the first of the two (the other order swaps the two li); the stores themselves are unchanged.
    const VecFloat time(lpResult->lineParam);
    lpResult->position = MultAdd(aLineDelta, Vector3(time.mV), aLineStart);
    lpResult->volParam = Vector3(inv * u, inv * v, 0.0f); // ARTIST 0x82001CC0
    return 1;
}

// ===========================================================================
// rw::collision::FatTriangleLineSegIntersect @ 0x82BBAD98
// Called by TriangleLineSegIntersect. A triangle grown by a fatness: two offset planes, three cylinders round the edges, three spheres round the
// vertices. The line is cut at the offset plane first, then walked from region to region, at most five times.
//
// It shares its unit with TriangleNearestPointRegion: ARTIST keeps |det| in f3, a register a call may change, across that call (0x82BBB1D4).
// result.normal holds the triangle's unit normal on entry. The console tests |det| against zero there, so the turn of the normal never happens.
// The names of the locals are ours. Which values share one is the PS3's (0xDDD7B8): the start point is the point that walks (0xF0 of its frame), one
// temporary holds the margin of U and the place along the edge (0xA8), one the plane distance, the margin of V and the squared axis (0xAC).
// Both functions hand Reciprocal the float itself. The conversion in the call makes its temporary before the other operands (0x82BBAFC0), and the
// compiler then no longer knows what TriangleNearestPointRegion writes: lSegment, lPoint and the normal are loaded again behind its call
// (0x82BBB118, 0x82BBB3F0). An explicit VecFloat(x) does neither.
// ===========================================================================

// 0x82180A24 (.rdata, 0x00200000, a quarter of FLT_MIN): no line parameter is taken from a smaller denominator. Our name: no build has one.
static const f32 KF_MINIMUM_LINE_DENOMINATOR = F32FromBits(0x00200000u);

u32 FatTriangleLineSegIntersect(VolumeLineSegIntersectResult* lpResult,
                                rw::math::vpu::Vector3 aLineStart,
                                rw::math::vpu::Vector3 aLineDelta,
                                rw::math::vpu::Vector3 aV0,
                                rw::math::vpu::Vector3 aV1,
                                rw::math::vpu::Vector3 aV2,
                                f32 afFatness)
{
    using namespace rw::math::vpu;

    // One of each for the whole function: 0x98, 0xA0 and 0x80 of the frame hold them in every arm (0x82BBB52C, 0x82BBB2D8, 0x82BBB108).
    f32 lfTime;
    f32 lfTemp1;   // the margin of U, later the place along the edge
    f32 lfTemp2;   // the plane distance, the margin of V, later the squared axis
    Fraction lPlane;
    u32 luSteps = 5;   // set in front of everything else, 0x82BBADD0

    lpResult->lineParam = 0.0f;

    const Vector3 lEdge1 = aV1 - aV0;
    const Vector3 lEdge2 = aV2 - aV0;
    Vector3 lPoint = aLineStart - aV0;
    Vector3 lSegment = aLineDelta;

    // The determinant and its sign; the tests below run against its magnitude.
    const Vector3 lP = Cross(aLineDelta, lEdge2);
    f32 lfDeterminant = Dot(lEdge1, lP);
    f32 lfSign = 1.0f;
    if (lfDeterminant < 0.0f)
    {
        lfDeterminant = -lfDeterminant;
        lfSign = -1.0f;   // 0x820037C8
    }

    // Behind the far offset plane: no hit.
    lfTemp2 = Dot(lpResult->normal, lPoint);
    lfTemp2 *= lfSign;
    if (lfTemp2 < -afFatness)
    {
        return 0;
    }

    // Outside the three edge planes, moved out by the fatness: no hit.
    f32 lfU = Dot(lPoint, lP);
    lfU *= lfSign;
    const Vector3 lAbsP = Abs(lP);
    lfTemp1 = (lAbsP.GetX().GetFloat() + lAbsP.GetY().GetFloat() + lAbsP.GetZ().GetFloat()) * afFatness;
    if (lfU < -lfTemp1 || lfU > lfTemp1 + lfDeterminant)
    {
        return 0;
    }
    const Vector3 lQ = Cross(lEdge1, aLineDelta);
    f32 lfV = Dot(lPoint, lQ);
    lfV *= lfSign;
    const Vector3 lAbsQ = Abs(lQ);
    lfTemp2 = (lAbsQ.GetX().GetFloat() + lAbsQ.GetY().GetFloat() + lAbsQ.GetZ().GetFloat()) * afFatness;
    if (lfV < -lfTemp2 || lfV > lfTemp2 + lfDeterminant)
    {
        return 0;
    }
    if (lfV + lfU > lfTemp1 + lfTemp2 + lfDeterminant)
    {
        return 0;
    }

    Vector3 lNearest;
    if (lfDeterminant > KF_MINIMUM_LINE_DENOMINATOR)
    {
        // The near offset plane.
        const Vector3 lNormal = Cross(lEdge2, lEdge1);
        lNearest = lPoint - lpResult->normal * VecFloat(lfSign * afFatness);
        lfTime = Dot(lNearest, lNormal);
        lfTime = -(lfTime * lfSign);
        if (lfTime > lfDeterminant)
        {
            return 0;
        }
        if (lfTime >= 0.0f)
        {
            const f32 lfReciprocal = Reciprocal(lfDeterminant);
            lfU = Dot(lNearest, lP);
            lfU *= lfSign;
            lpResult->lineParam = lfReciprocal * lfTime;
            if (lfU >= 0.0f && lfU <= lfDeterminant)
            {
                lfV = Dot(lNearest, lQ);
                lfV *= lfSign;
                if (lfV >= 0.0f && lfV + lfU <= lfDeterminant)
                {
                    lpResult->position = aLineStart + aLineDelta * VecFloat(lpResult->lineParam);
                    lpResult->normal *= VecFloat(lfSign);
                    lpResult->volParam = Vector3(lfReciprocal * lfU, lfReciprocal * lfV, 0.0f);
                    return 1;
                }
            }
            lPoint += aLineDelta * VecFloat(lpResult->lineParam);
            lSegment = aLineDelta * VecFloat(1.0f - lpResult->lineParam);
        }
    }

    lPoint += aV0;
    s32 liRegion = TriangleNearestPointRegion(&lNearest, &lfU, &lfV, lPoint, aV0, aV1, aV2);
    const Vector3 lOffset = lPoint - lNearest;
    const f32 lfDistanceSquare = MagnitudeSquared(lOffset);
    const f32 lfDepth = afFatness * afFatness - lfDistanceSquare;
    if (lfDepth > 0.0f)
    {
        lpResult->position = lPoint;
        lpResult->volParam = Vector3(lfU, lfV, lfDepth);
        lpResult->normal = Normalize(lPoint - lNearest);   // squared again, 0x82BBB144
        return 1;
    }
    if (liRegion == 6)
    {
        lpResult->position = lPoint;
        if (lfDeterminant < 0.0f)
        {
            lpResult->normal *= VecFloat(-1.0f);   // 0x820037C8
        }
        lpResult->volParam = Vector3(lfU, lfV, 0.0f);
        return 1;
    }

    // Regions 0 to 2 are the vertices, 3 to 5 the edges.
    Fraction lDistance;
    while (luSteps--)   // counted at the top, tested behind the body (0x82BBB234, 0x82BBB578)
    {
        if (liRegion <= 2)
        {
            s32 liHit = rwcSphereLineSegIntersect(&lDistance, &lPoint, &lSegment, &lNearest, afFatness);
            if (liHit < 0)
            {
                return 0;
            }

            // The planes between the vertex and its two edges.
            Vector3 lDirection1;
            Vector3 lDirection2;
            switch (liRegion)
            {
            case 0:
                lDirection1 = lEdge1;
                lDirection2 = lEdge2;
                break;
            case 1:
                lDirection1 = aV0 - aV1;
                lDirection2 = aV2 - aV1;
                break;
            default:
                lDirection1 = aV0 - aV2;
                lDirection2 = aV1 - aV2;
                break;
            }
            lPlane.den = Dot(lSegment, lDirection1);
            if (lPlane.den > KF_MINIMUM_LINE_DENOMINATOR)
            {
                lPlane.num = Dot(lNearest - lPoint, lDirection1);
                if (lPlane.num > 0.0f && (liHit == 0 || lPlane.den * lDistance.num >= lPlane.num * lDistance.den))
                {
                    lDistance = lPlane;
                    liHit = (liRegion + 6) / 2;
                }
            }
            lPlane.den = Dot(lSegment, lDirection2);
            if (lPlane.den > KF_MINIMUM_LINE_DENOMINATOR)
            {
                lPlane.num = Dot(lNearest - lPoint, lDirection2);
                if (lPlane.num > 0.0f && (liHit == 0 || lPlane.den * lDistance.num >= lPlane.num * lDistance.den))
                {
                    lDistance = lPlane;
                    liHit = (liRegion + 9) / 2;
                }
            }
            if (liHit == 0)
            {
                return 0;
            }
            if (liHit <= 2)
            {
                lfTime = lDistance.num / lDistance.den;
                lpResult->lineParam += lfTime;
                lpResult->position = lPoint + lSegment * VecFloat(lfTime);
                lpResult->normal = lpResult->position - lNearest;
                lpResult->normal *= Reciprocal(VecFloat(afFatness));
                lpResult->volParam = Vector3(static_cast<f32>(liRegion == 1), static_cast<f32>(liRegion == 2), 0.0f);
                break;
            }
            liRegion = liHit;
        }
        else
        {
            Vector3 lAxis;
            switch (liRegion)
            {
            case 3:
                lAxis = lEdge1;
                lNearest = aV0;
                break;
            case 4:
                lAxis = lEdge2;
                lNearest = aV0;
                break;
            default:
                lAxis = aV2 - aV1;
                lNearest = aV1;
                break;
            }
            const f32 lfAxisSquare = MagnitudeSquared(lAxis);
            s32 liHit = rwcCylinderLineSegIntersect(&lDistance, lfAxisSquare, afFatness, 0, 0, lPoint, lSegment, lNearest, lAxis);
            if (liHit < 0)
            {
                return 0;
            }

            // The planes between the edge and its two vertices.
            RwBool lbFarVertex = 0;
            lPlane.den = Dot(lSegment, lAxis);
            if (lPlane.den > KF_MINIMUM_LINE_DENOMINATOR)
            {
                lPlane.num = Dot(lNearest + lAxis - lPoint, lAxis);
                if (lPlane.num > 0.0f && (liHit == 0 || lPlane.den * lDistance.num >= lPlane.num * lDistance.den))
                {
                    lNearest += lAxis;
                    lDistance = lPlane;
                    liRegion = liRegion / 2;
                    lbFarVertex = 1;
                }
            }
            if (!lbFarVertex)
            {
                lPlane.den *= -1.0f;   // 0x820037C8
                if (lPlane.den > KF_MINIMUM_LINE_DENOMINATOR)
                {
                    lPlane.num = Dot(lPoint - lNearest, lAxis);
                    if (lPlane.num > 0.0f && (liHit == 0 || lDistance.num * lPlane.den >= lPlane.num * lDistance.den))
                    {
                        lDistance = lPlane;
                        liHit = 1;
                        liRegion = (liRegion - 3) / 2;
                    }
                }
                if (liHit == 0)
                {
                    return 0;
                }
            }
            if (liRegion > 2)
            {
                lfTime = lDistance.num / lDistance.den;
                lpResult->lineParam += lfTime;
                lPoint += lSegment * VecFloat(lfTime);
                lfTemp2 = MagnitudeSquared(lAxis);
                lfTemp1 = Dot(lPoint - lNearest, lAxis) * Reciprocal(VecFloat(lfTemp2));
                lpResult->normal = lPoint - (lNearest + lAxis * VecFloat(lfTemp1));
                lpResult->normal *= Reciprocal(VecFloat(afFatness));
                lpResult->position = lPoint;
                if (liRegion == 3)
                {
                    lpResult->volParam = Vector3(lfTemp1, 0.0f, 0.0f);
                }
                else if (liRegion == 4)
                {
                    lpResult->volParam = Vector3(0.0f, lfTemp1, 0.0f);
                }
                else
                {
                    lpResult->volParam = Vector3(1.0f - lfTemp1, lfTemp1, 0.0f);
                }
                break;
            }
        }

        // On to the next region.
        lfTime = lDistance.num / lDistance.den;
        lPoint += lSegment * VecFloat(lfTime);
        lpResult->lineParam += (1.0f - lpResult->lineParam) * lfTime;
        lSegment = lSegment * VecFloat(1.0f - lfTime);
        if (lfTime > 1.0f)
        {
            return 0;
        }
    }
    return 1;
}

void GPTriangle::GetBBox(AABBox&) const {} // ARTIST ICF 0x82AD5078

} // namespace collision
} // namespace rw
