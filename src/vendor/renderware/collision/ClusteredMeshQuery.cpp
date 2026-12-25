#include "vendor/renderware/collision/ClusteredMeshQuery.hpp"
#include "vendor/renderware/collision/VolumeQuery.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"

#include "rw/rwcore_structs.h"
#include "rw/core/arena/arena.h"
#include "rw/core/base/rwptr/ptrnative.h"
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"
#include "vendor/renderware/collision/KdTreeLineQuery.hpp"
#include "vendor/renderware/collision/VolumeBBoxQuery.hpp"
#include <new>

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
    // The two-step reciprocal root of rwmath's Normalize (vector3_operation_inline.h) on a scalar. ARTIST 0x82BB14BC..0x82BB1540 expands
    // it twice; the DWARF of this library's sources is missing, so its name is not known.
    inline math::vpu::VecFloat ReciprocalSqrt(math::vpu::VecFloat::InParam a)
    {
        using math::vpu::VectorIntrinsic;
        VectorIntrinsic result;
        {
            VectorIntrinsic secondEstimate;
            VectorIntrinsic vOne, vHalf;
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vOne, vHalf;
                estimate = __vrsqrtefp(a.mV);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(a.mV, __vmulfp(estimate, estimate), vOne), estimate);
            }
            vOne = __vcfsx(__vspltisw(1), 0);
            vHalf = __vcfsx(__vspltisw(1), 1);
            result = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(a.mV, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
        }
        return math::vpu::VecFloat(result);
    }
}

f32 ComputeEdgeCos(u8& lruConvexFlag,
                   const math::vpu::Vector3& lrApexA,
                   const math::vpu::Vector3& lrEdgeStart,
                   const math::vpu::Vector3& lrEdgeEnd,
                   const math::vpu::Vector3& lrApexB)
{
    using namespace math::vpu;
    const Vector3 lvNormalA = Cross(lrEdgeStart - lrApexA, lrEdgeEnd - lrApexA);
    const Vector3 lvNormalB = Cross(lrEdgeEnd - lrApexB, lrEdgeStart - lrApexB);
    f32 lfEdgeCos = 1.0f;
    lruConvexFlag = Dot(lrEdgeEnd - lrEdgeStart, Cross(lvNormalA, lvNormalB)) > 0.0f ? KU_EDGE_CONVEX_FLAG : 0;

    const f32 lfLengthSquaredA = MagnitudeSquared(lvNormalA);
    const f32 lfLengthSquaredB = MagnitudeSquared(lvNormalB);
    if (lfLengthSquaredA > KF_MIN_NORMAL_LENSQ && lfLengthSquaredB > KF_MIN_NORMAL_LENSQ)
    {
        const f32 lfDot = Dot(lvNormalA, lvNormalB);
        lfEdgeCos = ReciprocalSqrt(lfLengthSquaredA) * lfDot * ReciprocalSqrt(lfLengthSquaredB);
    }
    return lfEdgeCos;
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



u32 AddQueryResult(VolumeLineQuery* lpQuery,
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

// Inline as the library's clusteredmeshbase_methods.h has the other accessors: ARTIST keeps a copy (0x82BB16D0) whose register use
// its caller 0x82BB2388 does not know.
inline math::vpu::Vector3 ClusteredMesh::GetVertex(u32 index, u8 vertid) const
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

namespace
{
    // An edge byte holds the angle exponent (five bits), the convex bit and the vertex-disable bit. ARTIST 0x82BB1E30..0x82BB1EA8 expands
    // 1 - pi^2 / (8 << n) for each edge; no build names the two helpers below.
    inline f32 EdgeCosFromEdgeByte(u8 luEdge)
    {
        return 1.0f - 9.86960506f / static_cast<f32>(8 << (luEdge & 0x1F));   // pi squared, 0x820DF65C
    }

    // ARTIST 0x82BB1EAC..0x82BB1F14: enabled, normal not yet computed, edge cosines in use, the cluster's one-sided bit (0x10) and the
    // three convex (0x20) and vertex-disable (0x40) bits.
    inline u32 FlagsFromEdgeBytes(u32 luClusterFlags, u8 luEdge0, u8 luEdge1, u8 luEdge2)
    {
        return ((((((luEdge2 & 0x40u) << 3) | ((luEdge1 & 0x40u) << 2) | ((luEdge0 & 0x40u) << 1) | (luEdge2 & 0x20u)) << 1)
                 | (luEdge1 & 0x20u)) << 1)
             | (luEdge0 & 0x20u) | (luClusterFlags & 0x10u) | 0x103u;
    }
}

// ARTIST 0x82BB1B48. Fills one or two instanced triangle volumes for the unit and returns the unit's size in bytes.
u32 ClusteredMesh::GetUnitVolumes(u32 index, u32 offset, Volume* lpVolumes, u32& lruTriCount) const
{
    using namespace math::vpu;
    const u8* lpUnit = GetCluster(index).UnitData() + offset;
    const u8* lpVertexIndices = lpUnit + 1;
    const u32 luUnitType = lpUnit[0] & UNITTYPE_MASK;
    lruTriCount = 1;
    if (luUnitType == UNITTYPE_QUAD)
    {
        lruTriCount = 2;
    }
    else if (luUnitType == UNITTYPE_TRILIST)
    {
        lruTriCount = *lpVertexIndices++;
    }
    const u8* lpEdges = lpVertexIndices + lruTriCount + 2;
    const u8* lpMisc = lpEdges + ((lpUnit[0] & UNITFLAG_EDGEANGLE) ? lruTriCount + 2 : 0);

    u32 luGroupID = 0;
    u32 luSurfaceID = 0;
    if (lpUnit[0] & UNITFLAG_GROUPID)
    {
        const u32 luLow = *lpMisc++;
        const u32 luHigh = mClusterParams.mGroupIdSize == 2 ? *lpMisc++ << 8 : 0;
        luGroupID = luHigh + luLow;
    }
    if (lpUnit[0] & UNITFLAG_SURFACEID)
    {
        const u32 luLow = *lpMisc++;
        const u32 luHigh = mClusterParams.mSurfaceIdSize == 2 ? *lpMisc++ << 8 : 0;
        luSurfaceID = luHigh + luLow;
    }
    const u32 luUnitSize = lpMisc - lpUnit;

    if (lruTriCount == 1)
    {
        Vector3 lavVerts[3];
        GetCluster(index).Get3Vertices(lavVerts, lpVertexIndices[0], lpVertexIndices[1], lpVertexIndices[2],
                                       mClusterParams.mVertexCompressionGranularity);
        TriangleVolume* lpTriangle = TriangleVolume::Initialize(Resource(lpVolumes), lavVerts[0], lavVerts[1], lavVerts[2]);
        lpTriangle->muGroupID = luGroupID;
        lpTriangle->muSurfaceID = luSurfaceID;
        if (luUnitType == 0)
        {
            lpTriangle->muFlags = (lpTriangle->muFlags & ~0x1F0u) | (lpUnit[0] & 0xF0u);
        }
        else if (lpUnit[0] & UNITFLAG_EDGEANGLE)
        {
            lpTriangle->SetEdgeCos(EdgeCosFromEdgeByte(lpEdges[0]), EdgeCosFromEdgeByte(lpEdges[1]), EdgeCosFromEdgeByte(lpEdges[2]));
            lpTriangle->muFlags = FlagsFromEdgeBytes(mClusterParams.mFlags, lpEdges[0], lpEdges[1], lpEdges[2]);
        }
    }
    else if (lruTriCount == 2)
    {
        Vector3 lavVerts[4];
        GetCluster(index).Get4Vertices(lavVerts, lpVertexIndices[0], lpVertexIndices[1], lpVertexIndices[2], lpVertexIndices[3],
                                       mClusterParams.mVertexCompressionGranularity);
        TriangleVolume* lpFirst = TriangleVolume::Initialize(Resource(lpVolumes), lavVerts[0], lavVerts[1], lavVerts[2]);
        lpFirst->muGroupID = luGroupID;
        lpFirst->muSurfaceID = luSurfaceID;
        TriangleVolume* lpSecond = TriangleVolume::Initialize(Resource(lpVolumes + 1), lavVerts[3], lavVerts[2], lavVerts[1]);
        lpSecond->muGroupID = luGroupID;
        lpSecond->muSurfaceID = luSurfaceID;
        if (lpUnit[0] & UNITFLAG_EDGEANGLE)
        {
            u8 luConvexFlag;
            const f32 lfSharedEdgeCos = ComputeEdgeCos(luConvexFlag, lavVerts[0], lavVerts[1], lavVerts[2], lavVerts[3]);
            lpFirst->SetEdgeCos(EdgeCosFromEdgeByte(lpEdges[0]), lfSharedEdgeCos, EdgeCosFromEdgeByte(lpEdges[2]));
            lpFirst->muFlags = FlagsFromEdgeBytes(mClusterParams.mFlags, lpEdges[0],
                                                  static_cast<u8>((lpEdges[1] & 0x40) | luConvexFlag), lpEdges[2]);
            lpSecond->SetEdgeCos(EdgeCosFromEdgeByte(lpEdges[3]), lfSharedEdgeCos, EdgeCosFromEdgeByte(lpEdges[1]));
            lpSecond->muFlags = FlagsFromEdgeBytes(mClusterParams.mFlags, lpEdges[3],
                                                   static_cast<u8>((lpEdges[2] & 0x40) | luConvexFlag), lpEdges[1]);
        }
    }
    return luUnitSize;
}

// ARTIST 0x82BB2388. Returns 1 when the walk is finished (or when no result fitted), 0 when a result buffer is full.
u32 ClusteredMesh::LineIntersectionQueryThis(VolumeLineQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform)
{
    using namespace math::vpu;

    Matrix44Affine lInverse = *lpTransform;
    lInverse = InverseOfMatrixWithOrthonormal3x3(lInverse);
    const Vector3 lvStart = TransformPoint(lpQuery->m_pt1, lInverse);
    const Vector3 lvEnd = TransformPoint(lpQuery->m_pt2, lInverse);
    const Vector3 lvDelta = lvEnd - lvStart;

    KdTreeLineQuery* lpKdQuery = static_cast<KdTreeLineQuery*>(lpQuery->m_curSpatialMapQuery);
    if (lpKdQuery == 0)
    {
        lpKdQuery = new (lpQuery->m_spatialMapQueryMem) KdTreeLineQuery(
            mpKDTree, lvStart, lvEnd, lpQuery->m_fatness + mClusterParams.mVertexCompressionGranularity);
        lpQuery->m_curSpatialMapQuery = lpKdQuery;
    }

    if (lpQuery->m_resultsSet != VolumeLineQuery::ALLLINEINTERSECTIONS)
    {
        lpKdQuery->ClipEnd(lpQuery->m_endClipVal);
    }

    const u8 luNumTagBits = static_cast<u8>(lpQuery->m_numTagBits + m_numTagBits);
    u32 luBits = 0;
    for (u32 luClusters = mMaxClusters; luClusters != 0; luClusters >>= 1)
    {
        ++luBits;
    }
    const u32 luNumClusterTagBits = luBits;
    const u32 luUnitOffsetBits = 16 + (mClusterParams.mFlags & 4);
    const u32 luUnitOffsetMask = (1 << luUnitOffsetBits) - 1;

    for (;;)
    {
        const u32 luHasRoom = lpQuery->m_resCount < lpQuery->m_resMax && lpQuery->m_instVolCount < lpQuery->m_instVolMax;
        if (!luHasRoom)
        {
            break;
        }
        u32 luEntry;
        u32 luCount;
        if (!lpKdQuery->GetNext(luEntry, luCount))
        {
            return 1;
        }

        u32 luUnitOffset = luEntry & luUnitOffsetMask;
        u32 luCluster = luEntry >> luUnitOffsetBits;
        for (u32 luUnit = 0; luUnit < luCount; ++luUnit)
        {
            VolumeLineSegIntersectResult* lpResult = &lpQuery->m_resBuffer[lpQuery->m_resCount];
            const u8* lpUnit = GetCluster(luCluster).UnitData() + luUnitOffset;
            Vector3 lvV0, lvV1, lvV2;
            lvV0 = GetVertex(luCluster, lpUnit[1]);
            lvV1 = GetVertex(luCluster, lpUnit[2]);
            lvV2 = GetVertex(luCluster, lpUnit[3]);
            Volume* lpVolume = &lpQuery->m_instVolPool[lpQuery->m_instVolCount];
            u32 luNumVolumes;
            luUnitOffset += GetUnitVolumes(luCluster, luUnitOffset, lpVolume, luNumVolumes);

            Vector3 lvPosition;
            VecFloat lvLineParam;
            Vector3 lvVolParam;
            if (TriangleLineSegIntersect(lvV0, lvV1, lvV2, lvStart, lvDelta, lvPosition, lvLineParam, lvVolParam))
            {
                ++lpQuery->m_resCount;
                ++lpQuery->m_instVolCount;
                if (lpQuery->m_resultsSet != VolumeLineQuery::ALLLINEINTERSECTIONS && lvLineParam < lpQuery->m_endClipVal)
                {
                    const f32 lfEndClipVal = lvLineParam;
                    lpQuery->m_endClipVal = lfEndClipVal;
                    lpKdQuery->ClipEnd(lfEndClipVal);
                }
                if (!AddQueryResult(lpQuery, lpResult, static_cast<const TriangleVolume*>(lpVolume), lpTransform, lvPosition, lvLineParam,
                                    lvVolParam, Normalize(Cross(lvV0 - lvV1, lvV0 - lvV2)), &luCluster, &luUnitOffset, &luNumTagBits,
                                    &m_numTagBits, &luNumClusterTagBits))
                {
                    break;
                }
                ++lpResult;
                ++lpVolume;
            }
            else if (luNumVolumes > 1)
            {
                // The second triangle takes the first one's place in the pool.
                lpVolume[0] = lpVolume[1];
            }

            if (luNumVolumes > 1)
            {
                const Vector3 lvQ0 = lpVolume->mTransform.xAxis;
                const Vector3 lvQ1 = lpVolume->mTransform.yAxis;
                const Vector3 lvQ2 = lpVolume->mTransform.zAxis;
                if (TriangleLineSegIntersect(lvQ0, lvQ1, lvQ2, lvStart, lvDelta, lvPosition, lvLineParam, lvVolParam))
                {
                    ++lpQuery->m_resCount;
                    ++lpQuery->m_instVolCount;
                    if (lpQuery->m_resultsSet != VolumeLineQuery::ALLLINEINTERSECTIONS && lvLineParam < lpQuery->m_endClipVal)
                    {
                        const f32 lfEndClipVal = lvLineParam;
                        lpQuery->m_endClipVal = lfEndClipVal;
                        lpKdQuery->ClipEnd(lfEndClipVal);
                    }
                    if (!AddQueryResult(lpQuery, lpResult, static_cast<const TriangleVolume*>(lpVolume), lpTransform, lvPosition,
                                        lvLineParam, lvVolParam, Normalize(Cross(lvQ0 - lvQ1, lvQ0 - lvQ2)), &luCluster, &luUnitOffset,
                                        &luNumTagBits, &m_numTagBits, &luNumClusterTagBits))
                    {
                        break;
                    }
                }
            }

            if (luUnitOffset >= GetCluster(luCluster).muUnitDataSize)
            {
                ++luCluster;
                luUnitOffset = 0;
            }
        }
    }
    u32 luFinished = 0;
    if (lpQuery->m_resCount == 0)
    {
        luFinished = 1;
    }
    return luFinished;
}

// ARTIST 0x82BB2D08. The same contract as the line query.
u32 ClusteredMesh::BBoxOverlapQueryThis(VolumeBBoxQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform)
{
    using namespace math::vpu;

    KdTreeBBoxQuery* lpKdQuery = static_cast<KdTreeBBoxQuery*>(lpQuery->m_curSpatialMapQuery);
    if (lpKdQuery == 0)
    {
        const AABBox* lpBox;
        AABBox lLocalBox;
        if (lpTransform)
        {
            Matrix44Affine lInverse = *lpTransform;
            lInverse = InverseOfMatrixWithOrthonormal3x3(lInverse);
            lLocalBox = lpQuery->m_aabb.Transform(&lInverse);
            lpBox = &lLocalBox;
        }
        else
        {
            lpBox = &lpQuery->m_aabb;
        }
        AABBox lPaddedBox = *lpBox;
        const VecFloat lvPadding(mClusterParams.mVertexCompressionGranularity);
        lPaddedBox.mMin = lPaddedBox.mMin - Vector3(lvPadding.mV);
        lPaddedBox.mMax = lPaddedBox.mMax + Vector3(lvPadding.mV);
        lpKdQuery = new (lpQuery->m_spatialMapQueryMem) KdTreeBBoxQuery(mpKDTree, lPaddedBox);
        lpQuery->m_curSpatialMapQuery = lpKdQuery;
    }

    const u8 luNumTagBits = static_cast<u8>(lpQuery->m_numTagBits + m_numTagBits);
    u32 luNumClusterTagBits = 0;
    for (u32 luClusters = mMaxClusters; luClusters != 0; luClusters >>= 1)
    {
        ++luNumClusterTagBits;
    }
    const u32 luUnitOffsetBits = 16 + (mClusterParams.mFlags & 4);
    const u32 luUnitOffsetMask = (1 << luUnitOffsetBits) - 1;

    for (;;)
    {
        const u32 luHasRoom = lpQuery->m_instVolCount + 16 <= lpQuery->m_instVolMax && lpQuery->m_primNext + 16 <= lpQuery->m_primBufferSize;
        if (!luHasRoom)
        {
            break;
        }
        u32 luEntry;
        u32 luCount;
        if (!lpKdQuery->GetNext(luEntry, luCount))
        {
            return 1;
        }

        u32 luUnitOffset = luEntry & luUnitOffsetMask;
        u32 luCluster = luEntry >> luUnitOffsetBits;
        for (u32 luUnit = 0; luUnit < luCount; ++luUnit)
        {
            const u32 luNumVolumes = NumVolumesInUnit(luCluster, luUnitOffset);
            if (lpQuery->m_primNext + luNumVolumes > lpQuery->m_primBufferSize
                || lpQuery->m_instVolCount + luNumVolumes > lpQuery->m_instVolMax)
            {
                break;
            }

            if (lpKdQuery->m_bbox.Overlaps(GetUnitBBox(luCluster, luUnitOffset)))
            {
                Volume* lpVolume = &lpQuery->m_instVolPool[lpQuery->m_instVolCount];
                lpQuery->m_instVolCount += luNumVolumes;
                u32 luTriCount;
                luUnitOffset += GetUnitVolumes(luCluster, luUnitOffset, lpVolume, luTriCount);
                const u32 luTag = lpQuery->m_tag
                    | (((luCluster << (m_numTagBits - luNumClusterTagBits)) + (luUnitOffset >> 2)) << lpQuery->m_numTagBits);
                for (u32 luVolume = 0; luVolume < luNumVolumes; ++luVolume)
                {
                    AABBox lBox;
                    lpVolume[luVolume].GetBBox(lpTransform, 1, lBox);
                    lpQuery->AddPrimitiveRef(&lpVolume[luVolume], lpTransform, lBox, luTag, luNumTagBits);
                }
            }
            else
            {
                luUnitOffset += GetUnitSize(luCluster, luUnitOffset);
            }

            if (luUnitOffset >= GetCluster(luCluster).muUnitDataSize)
            {
                ++luCluster;
                luUnitOffset = 0;
            }
        }
    }
    u32 luFinished = 0;
    if (lpQuery->m_primNext == 0)
    {
        luFinished = 1;
    }
    return luFinished;
}

// ARTIST 0x82BB31B8 (DWARF clusteredmeshbase.h:209): the base's fix-up, the two member pointers moved from the arena's old address
// (the iterator's offset, +0x90) to this one, the tree's own fix-up (0x82BBBBE0), and the vtable word sm_vTable (0x82F91974).
u32 ClusteredMesh::Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator)
{
    ClusteredMesh* lpMesh = static_cast<ClusteredMesh*>(lpPtr);

    if (!Aggregate::Fixup(lpPtr, lpIterator))
    {
        return 0;
    }

    const s32 liDelta = reinterpret_cast<u8*>(lpMesh) - reinterpret_cast<u8*>(lpIterator->offset);
    lpMesh->mpKDTree = reinterpret_cast<KDTree*>(reinterpret_cast<u8*>(lpMesh->mpKDTree) + liDelta);
    lpMesh->mpCluster = reinterpret_cast<u32*>(reinterpret_cast<u8*>(lpMesh->mpCluster) + liDelta);
    KDTree::Fixup(lpMesh->mpKDTree, lpIterator);
    lpMesh->m_vTable = &sm_vTable;
    return 1;
}

// ARTIST 0x82BB1558, reached through the table below.
void ClusteredMesh::UpdateThis()
{
    m_AABB = mpKDTree->mBBox;
}

// ARTIST 0x82F91974.
Aggregate::VTable ClusteredMesh::sm_vTable =
{
    RWCOBJECTTYPE_CLUSTEREDMESH,
    reinterpret_cast<Aggregate::GetSizeFn>(&ClusteredMesh::GetSizeThis),
    16,
    1,
    reinterpret_cast<Aggregate::UpdateFn>(&ClusteredMesh::UpdateThis),
    reinterpret_cast<Aggregate::LineIntersectionQueryFn>(&ClusteredMesh::LineIntersectionQueryThis),
    reinterpret_cast<Aggregate::BBoxOverlapQueryFn>(&ClusteredMesh::BBoxOverlapQueryThis)
};

} // namespace collision
} // namespace rw
