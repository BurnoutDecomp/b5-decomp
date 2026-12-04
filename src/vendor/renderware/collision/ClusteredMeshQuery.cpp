// XDK size optimization: ARTIST compiled RenderWare's rwcollision for size (record-form cr0
// tests, as in the rwcore filesys sources).
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "vendor/renderware/collision/ClusteredMeshQuery.hpp"
#include "vendor/renderware/collision/VolumeQuery.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"

#include <cmath>     // sqrt
#include <cstddef>   // offsetof

// ARTIST clustered-mesh vertex decode, unit bounds and line-query support.

namespace rw
{
namespace collision
{

// ===========================================================================
// rw::collision::ComputeEdgeCos @ 0x82BB13A0
//
// Given two triangles sharing the edge (EdgeStart, EdgeEnd):
//     triangle A = (ApexA, EdgeStart, EdgeEnd)     normal nA
//     triangle B = (ApexB, EdgeEnd,   EdgeStart)   normal nB (opposed winding)
// returns cos(angle between nA and nB) and stores a one-byte convexity flag
// through the first argument:
//     0x20  when dot(EdgeEnd - EdgeStart, cross(nA, nB)) > 0  (convex edge)
//     0x00  otherwise
// The flag byte is written unconditionally BEFORE the degeneracy early-outs.
// When either triangle normal is degenerate (squared length <= FLT_MIN) the
// function returns 1.0f (a flat edge) without normalising.
//
// .rdata constants (all valued): flt_82001CC0 = 0.0f (convexity compare),
// flt_82001C98 = 1.0f (default return), flt_821805BC = 1.1754944e-38
// (FLT_MIN degeneracy threshold; value folded by the decompiler).
//
// Asm shape (in order): lvx128 x4; vsubfp x5 edge-vector fan-out; two
// vpermwi128-YZXW cross blocks (triangle normals); cross(nA, nB);
// vmsum3fp128 + vcmpgtfp. + mfocrf + rlwinm + stb convexity byte;
// vmsum3fp128 x2 + fcmpu/blelr x2 degeneracy early-outs (ret 1.0);
// vmsum3fp128 dot(nA, nB); vrsqrtefp + 2x NR refine x2 (1/|nA|, 1/|nB|);
// vmulfp128 x2 + lfs f1 final combine.
// ===========================================================================

// Degenerate-normal threshold (X360 flt_821805BC): the smallest positive
// normalised float. A squared normal length must EXCEED it to be normalised.
static const f32 KF_MIN_NORMAL_LENSQ = 1.1754944e-38f;

namespace
{
    // vsubfp: per-lane subtract (w carried, unused downstream).
    inline Vec4 SubRow(const Vec4& lA, const Vec4& lB)
    {
        Vec4 lResult;
        lResult.x = lA.x - lB.x;
        lResult.y = lA.y - lB.y;
        lResult.z = lA.z - lB.z;
        lResult.w = lA.w - lB.w;
        return lResult;
    }

    // dot3 of the xyz lanes (the asm's vmsum3fp128).
    inline f32 Dot3(const Vec4& lA, const Vec4& lB)
    {
        return lA.x * lB.x + lA.y * lB.y + lA.z * lB.z;
    }

    // 3D cross product (the vpermwi128 0x63 / vmulfp128 / vnmsubfp idiom).
    // The w lane of the VMX result is garbage and never read (the dot3 folds
    // ignore it); it is zeroed here.
    inline Vec4 CrossRow(const Vec4& lA, const Vec4& lB)
    {
        Vec4 lResult;
        lResult.x = lA.y * lB.z - lA.z * lB.y;
        lResult.y = lA.z * lB.x - lA.x * lB.z;
        lResult.z = lA.x * lB.y - lA.y * lB.x;
        lResult.w = 0.0f;
        return lResult;
    }
}

f32 ComputeEdgeCos(u8* lpConvexFlag,
                   const Vec4* lpApexA,
                   const Vec4* lpEdgeStart,
                   const Vec4* lpEdgeEnd,
                   const Vec4* lpApexB)
{
    // vsubfp fan-out (v10/v12/v9/v11/v7 in the asm).
    const Vec4 lvStartFromB = SubRow(*lpEdgeStart, *lpApexB);     // v10
    const Vec4 lvEndFromB   = SubRow(*lpEdgeEnd,   *lpApexB);     // v12
    const Vec4 lvEndFromA   = SubRow(*lpEdgeEnd,   *lpApexA);     // v9
    const Vec4 lvStartFromA = SubRow(*lpEdgeStart, *lpApexA);     // v11
    const Vec4 lvEdgeDir    = SubRow(*lpEdgeEnd,   *lpEdgeStart); // v7

    // Triangle normals (the two vpermwi128-YZXW cross blocks):
    //   nA = (start - apexA) x (end - apexA)     triangle (apexA, start, end)
    //   nB = (end - apexB) x (start - apexB)     triangle (apexB, end, start)
    const Vec4 lvNormalA = CrossRow(lvStartFromA, lvEndFromA);    // v13
    const Vec4 lvNormalB = CrossRow(lvEndFromB,   lvStartFromB);  // v0

    // Convexity flag -- written unconditionally, BEFORE the early-outs.
    // vmsum3fp128(edgeDir, cross(nA, nB)) ; vcmpgtfp. against 0.0f
    // (flt_82001CC0) ; mfocrf/rlwinm distil CR6 "all lanes true" into 0x20.
    // The dot is lane-broadcast so all-true == the scalar compare (a NaN dot
    // compares false in both renderings).
    const Vec4 lvNormalCross = CrossRow(lvNormalA, lvNormalB);    // v12
    *lpConvexFlag = (Dot3(lvEdgeDir, lvNormalCross) > 0.0f) ? KU_EDGE_CONVEX_FLAG
                                                            : 0;

    // Squared normal lengths (vmsum3fp128 v12,v13,v13 / v11,v0,v0), spilled
    // and re-read as scalars for the fcmpu/blelr early-outs. blelr returns
    // the preloaded f1 = 1.0f (flt_82001C98); an unordered (NaN) compare
    // falls through in both renderings. A is tested first, then B.
    const f32 lfLenSqA = Dot3(lvNormalA, lvNormalA);
    const f32 lfLenSqB = Dot3(lvNormalB, lvNormalB);
    if (lfLenSqA <= KF_MIN_NORMAL_LENSQ)
    {
        return 1.0f;
    }
    if (lfLenSqB <= KF_MIN_NORMAL_LENSQ)
    {
        return 1.0f;
    }

    // dot(nA, nB) (vmsum3fp128 v10,v13,v0), computed before the reciprocal
    // square roots.
    const f32 lfDot = Dot3(lvNormalA, lvNormalB);

    // Reciprocal lengths: vrsqrtefp estimate refined by TWO Newton-Raphson
    // iterations, each  est' = est + (0.5*est) * (1.0 - lenSq*est*est).
    // Two refinements reach full f32 precision, so this is rendered as the
    // equivalent 1/sqrt.
    const f32 lfInvLenB = 1.0f / std::sqrt(lfLenSqB);             // v0
    const f32 lfInvLenA = 1.0f / std::sqrt(lfLenSqA);             // v13

    // Final combine preserves the asm's multiply order:
    //   vmulfp128 v13, v13, v10   (1/|nA|) * dot
    //   vmulfp128 v0,  v13, v0    ... * (1/|nB|)
    return (lfInvLenA * lfDot) * lfInvLenB;
}

// ===========================================================================
// rw::collision::AddQueryResult @ 0x82BB1588
//
// Appends one triangle hit to a VolumeLineQuery's result list:
//   * fills a 208-byte VolumeLineSegIntersectResult record (the exact stride
//     the committed VolumeLineQuery::Initialize @ 0x82BB3888 lays the result
//     list out with), whose +0x50 sub-block is the committed 0x80-stride
//     VolRef record;
//   * transforms the local-space hit position into world space with a
//     vspltw + vmaddfp VMX chain over the instance transform rows;
//   * recomputes the world normal via TriangleVolume::GetNormal;
//   * composes the clustered-mesh unit tag with the query's parent aggregate
//     tag;
//   * returns 1 only while the query still has room for MORE results, 0 once
//     either the result buffer or the instanced-volume pool is full.
// ===========================================================================



int AddQueryResult(VolumeLineQuery* lpQuery,
                   VolumeLineSegIntersectResult* lpResult,
                   const TriangleVolume* lpVolume,
                   const math::vpu::Matrix44Affine* lpTransform,
                   math::vpu::Vector3 localPosition,
                   math::vpu::VecFloat lineParam,
                   math::vpu::Vector3 volParam,
                   math::vpu::Vector3 normal,
                   const u32* lpClusterId,
                   const u32* lpUnitOffset,
                   const u8* lpNumTagBits,
                   const u32* lpNumMeshTagBits,
                   const u32* lpNumClusterTagBits)
{
    // ARTIST 0x82BB15E8 reads the current input before either volume store.
    const Volume* lpInputVolume = lpQuery->m_inputVols[lpQuery->m_currInput - 1];
    lpResult->v = lpInputVolume;
    lpResult->vRef.volume = lpVolume;
    lpResult->vRef.tmContents = *lpTransform;
    lpResult->vRef.tm = &lpResult->vRef.tmContents;
    lpResult->normal = normal;
    lpResult->volParam = volParam;
    lpResult->lineParam = lineParam.GetFloat();
    lpResult->position = math::vpu::TransformPoint(localPosition, *lpTransform);
    lpVolume->GetNormal(lpResult->normal, lpTransform);
    const u32 clusterShift = *lpNumMeshTagBits - *lpNumClusterTagBits;
    u32 tag = (*lpClusterId << clusterShift) + (*lpUnitOffset >> 2);
    tag = (tag << lpQuery->m_numTagBits) | lpQuery->m_tag;
    lpResult->vRef.tag = tag;
    lpResult->vRef.numTagBits = *lpNumTagBits;
    return lpQuery->m_resCount != lpQuery->m_resMax
        && lpQuery->m_instVolCount != lpQuery->m_instVolMax;
}

// LegacySrc rwccore.h:4194 supplies the SIMD decode inlined at ARTIST 0x82BB16D0; the SDK
// declares it `inline`.
// Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST holds no out-of-line
// copy of ClusteredMeshCluster::GetVertex and inlines it into ClusteredMesh::GetVertex (0x82BB16D0,
// 184 B); the XDK calls it under plain inline. Satisfies ClusteredMesh::GetVertex.
__forceinline math::vpu::Vector3 ClusteredMeshCluster::GetVertex(u8 vertid, const f32& vertexGranularity)
{
    using namespace math::vpu;
    // The variable-length vertices follow the 16-byte cluster header.
    if (muCompressionMode == VERTICES_16BIT_COMPRESSED)
    {
        const Vertex16* vertData = reinterpret_cast<const Vertex16*>(
            reinterpret_cast<const u8*>(this) + sizeof(*this) + 2 * sizeof(Vertex16));
        const VectorIntrinsic zero = __vspltisb(0);
        const VectorIntrinsic vertOffset = __lvx(this, sizeof(*this));
        const VectorIntrinsic vertL = __lvlx(&vertData[vertid].x, 0);
        const VectorIntrinsic vertR = __lvrx(&vertData[vertid].x, 16);
        VectorIntrinsic vertI = __vor(vertL, vertR);
        vertI = __vmrghh(zero, vertI);
        vertI = __vaddsws(vertI, vertOffset);
        const VectorIntrinsic floatVert = __vcfsx(vertI, 0);
        const VecFloat vertGran(vertexGranularity);
        return Vector3(__vmulfp(floatVert, vertGran.mV));
    }
    else if (muCompressionMode == VERTICES_32BIT_COMPRESSED)
    {
        const Vertex32* vertData = reinterpret_cast<const Vertex32*>(this + 1);
        const VectorIntrinsic vertL = __lvlx(&vertData[vertid].x, 0);
        const VectorIntrinsic vertR = __lvrx(&vertData[vertid].x, 16);
        const VectorIntrinsic vertI = __vor(vertL, vertR);
        const VectorIntrinsic floatVert = __vcfsx(vertI, 0);
        const VecFloat vertGran(vertexGranularity);
        return Vector3(__vmulfp(floatVert, vertGran.mV));
    }
    else
    {
        return reinterpret_cast<Vector3*>(this)[static_cast<u32>(vertid) + 1];
    }
}

math::vpu::Vector3 ClusteredMesh::GetVertex(u32 index, u8 vertid) const
{
    return GetCluster(index).GetVertex(vertid, mClusterParams.mVertexCompressionGranularity);
}

u32 ClusteredMesh::NumVolumesInUnit(u32 index, u32 offset) const
{
    const u8* unit = GetCluster(index).UnitData() + offset;
    switch (unit[0] & UNITTYPE_MASK)
    {
    case UNITTYPE_QUAD:
        return 2;
    case UNITTYPE_TRILIST:
        return unit[1];
    default:
        return 1;
    }
}

// Bulk decode follows LegacySrc rwccore.h:4267 and :4392, with ARTIST's
// signed saturating bias addition and the native VMX multiply.
// Inlining directives on Get3Vertices and Get4Vertices, verified baseline (D19 amendment
// 2026-12-04): ARTIST holds no out-of-line copy of either and inlines both into
// ClusteredMesh::GetUnitBBox (0x82BB17E0, 872 B); the XDK calls them under plain inline.
// Both are needed together to satisfy ClusteredMesh::GetUnitBBox.
__forceinline void ClusteredMeshCluster::Get3Vertices(math::vpu::Vector3* out, u8 v0, u8 v1, u8 v2, const f32& g)
{
    using namespace math::vpu;
    if (muCompressionMode == VERTICES_16BIT_COMPRESSED)
    {
        const Vertex16* vert = reinterpret_cast<const Vertex16*>(
            reinterpret_cast<const u8*>(this) + sizeof(*this) + 2 * sizeof(Vertex16));
        const VectorIntrinsic zero = __vspltisb(0);
        const VectorIntrinsic offset = __lvx(this, 16);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        vInt0 = __vmrghh(zero, vInt0);
        vInt1 = __vmrghh(zero, vInt1);
        vInt2 = __vmrghh(zero, vInt2);
        vInt0 = __vaddsws(vInt0, offset);
        vInt1 = __vaddsws(vInt1, offset);
        vInt2 = __vaddsws(vInt2, offset);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
    }
    else if (muCompressionMode == VERTICES_32BIT_COMPRESSED)
    {
        const Vertex32* vert = reinterpret_cast<const Vertex32*>(this + 1);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
    }
    else
    {
        out[0] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v0) + 1];
        out[1] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v1) + 1];
        out[2] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v2) + 1];
    }
}

__forceinline void ClusteredMeshCluster::Get4Vertices(math::vpu::Vector3* out, u8 v0, u8 v1, u8 v2, u8 v3, const f32& g)
{
    using namespace math::vpu;
    if (muCompressionMode == VERTICES_16BIT_COMPRESSED)
    {
        const Vertex16* vert = reinterpret_cast<const Vertex16*>(
            reinterpret_cast<const u8*>(this) + sizeof(*this) + 2 * sizeof(Vertex16));
        const VectorIntrinsic zero = __vspltisb(0);
        const VectorIntrinsic offset = __lvx(this, 16);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic l3 = __lvlx(&vert[v3].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        const VectorIntrinsic r3 = __lvrx(&vert[v3].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        VectorIntrinsic vInt3 = __vor(l3, r3);
        vInt0 = __vmrghh(zero, vInt0);
        vInt1 = __vmrghh(zero, vInt1);
        vInt2 = __vmrghh(zero, vInt2);
        vInt3 = __vmrghh(zero, vInt3);
        vInt0 = __vaddsws(vInt0, offset);
        vInt1 = __vaddsws(vInt1, offset);
        vInt2 = __vaddsws(vInt2, offset);
        vInt3 = __vaddsws(vInt3, offset);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        const VectorIntrinsic floatVertex3 = __vcfsx(vInt3, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
        out[3] = Vector3(__vmulfp(floatVertex3, scale.mV));
    }
    else if (muCompressionMode == VERTICES_32BIT_COMPRESSED)
    {
        const Vertex32* vert = reinterpret_cast<const Vertex32*>(this + 1);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic l3 = __lvlx(&vert[v3].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        const VectorIntrinsic r3 = __lvrx(&vert[v3].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        VectorIntrinsic vInt3 = __vor(l3, r3);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        const VectorIntrinsic floatVertex3 = __vcfsx(vInt3, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
        out[3] = Vector3(__vmulfp(floatVertex3, scale.mV));
    }
    else
    {
        out[0] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v0) + 1];
        out[1] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v1) + 1];
        out[2] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v2) + 1];
        out[3] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v3) + 1];
    }
}

// ARTIST 0x82BB17E0. DecFIGS clusteredmeshbase.h:233 names the SDK member.
AABBox ClusteredMesh::GetUnitBBox(u32 index, u32 offset) const
{
    using namespace math::vpu;
    ClusteredMeshCluster& cluster = GetCluster(index);
    const u8* unit = cluster.UnitData() + offset;
    AABBox box;
    if ((unit[0] & UNITTYPE_MASK) == UNITTYPE_QUAD)
    {
        Vector3 v[4];
        cluster.Get4Vertices(v, unit[1], unit[2], unit[3], unit[4], mClusterParams.mVertexCompressionGranularity);
        box.mMin = Min(Min(v[0], v[1]), Min(v[2], v[3]));
        box.mMax = Max(Max(v[0], v[1]), Max(v[2], v[3]));
    }
    else
    {
        Vector3 v[3];
        cluster.Get3Vertices(v, unit[1], unit[2], unit[3], mClusterParams.mVertexCompressionGranularity);
        box.mMin = Min(Min(v[0], v[1]), v[2]);
        box.mMax = Max(Max(v[0], v[1]), v[2]);
    }
    return box;
}

} // namespace collision
} // namespace rw
