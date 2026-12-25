#pragma once

#include "types.hpp"
#include "vendor/renderware/collision/AABBox.hpp"
#include "vendor/renderware/collision/FeatureEdge.hpp"        // Vec4
#include "vendor/renderware/collision/LineSegIntersect.hpp"   // VolumeLineSegIntersectResult
#include "vendor/renderware/collision/TriangleVolume.hpp"     // rw::collision::TriangleVolume (real home)
#include "vendor/renderware/collision/ClusteredMesh.hpp"      // rw::collision::ClusteredMesh

// ===========================================================================
// Clustered-mesh query helpers in the ARTIST collision translation unit.
//
//   ClusteredMesh::GetUnitBBox: 0x82BB17E0
//   ComputeEdgeCos: 0x82BB13A0, called by ClusteredMesh::GetUnitVolumes
//   AddQueryResult: 0x82BB1588, called by ClusteredMesh::LineIntersectionQueryThis

namespace rw
{
namespace collision
{

// The convex-edge bit ComputeEdgeCos distils from the vcmpgtfp. CR6 "all
// lanes true" flag (mfocrf r10,2 ; rlwinm -> 0x20 or 0).
const u8 KU_EDGE_CONVEX_FLAG = 0x20;

// @ 0x82BB13A0 -- edge cosine of the shared edge (arEdgeStart, arEdgeEnd)
// between triangles (apexA, start, end) and (apexB, end, start); stores the
// one-byte convexity flag through lpConvexFlag (unconditionally, BEFORE the
// degeneracy early-outs) and returns cos(angle between the triangle normals)
// -- 1.0f when either normal is degenerate.
// (X360 __fastcall: r3=lpConvexFlag, r4..r7 the four vertex-row pointers;
// returns f1.)
f32 ComputeEdgeCos(u8& lruConvexFlag,
                   const math::vpu::Vector3& lrApexA,
                   const math::vpu::Vector3& lrEdgeStart,
                   const math::vpu::Vector3& lrEdgeEnd,
                   const math::vpu::Vector3& lrApexB);

// rw::collision::TriangleVolume is homed by
// vendor/renderware/collision/TriangleVolume.hpp (included above); AddQueryResult
// calls its GetNormal @ 0x82BB0580 (bl rw__collision__TriangleVolume__GetNormal
// with r3 = the volume, r4 = the normal out-slot, r5 = the transform rows).

// The query object; defined (TU-locally) by the committed
// src/SDKs/EATech/rwcollision/volumelinequery.cpp. Opaque here -- the fields
// AddQueryResult touches are reached through a TU-local layout view (see the
// .cpp), so no second class definition is introduced.
class VolumeLineQuery;

// @ 0x82BB1588 -- append one triangle hit to lpQuery's result list. X360
// __fastcall: r3=lpQuery, r4=lpResult, r5=lpVolume, r6=lpTransform (4 rows),
// then the vector arguments in VMX registers (v1=rLocalPosition,
// v2=rLineParam, v3=rVolParam, v4=rNormal), r7..r10 the four tag-composition
// pointers and the ninth integer argument (lpNumClusterTagBits) on the stack.
// Returns 1 while the query can accept more results, else 0 (the caller's
// keep-going condition).
// ARTIST passes v1â€“v4 by value. Vector3/VecFloat spellings follow the
// corresponding triangle-query outputs; same-register alternatives remain possible.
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
                   const u32* lpNumClusterTagBits);// stack

} // namespace collision
} // namespace rw
