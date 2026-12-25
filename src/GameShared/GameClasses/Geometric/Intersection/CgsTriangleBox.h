#ifndef CGS_TRIANGLE_BOX_H
#define CGS_TRIANGLE_BOX_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / VecFloat (rw::math::vpu aliases)

// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsTriangleBox.h
//
// CgsGeometric::BT -- "Box/Triangle" clip-test scratch data used by the
// triangle-vs-AABB clipper (CgsGeometric::ClipTriWithAABB /
// ClipBoxEdgeAgainstTriangle / ClipTriEdgeAgainstBox, all in this same X360
// TU). The bodies are in CgsTriangleBox.cpp.
//
// LAYOUT (DecFIGS DWARF for GameShared/GameClasses/Geometric/Intersection/
// CgsTriangleBox.cpp, confirmed against the Construct asm's stvx128 store
// offsets -- see CgsTriangleBox.cpp for the per-store mapping):
//
//   +0x00  Vector3  mVertex0        triangle vertex 0
//   +0x10  Vector3  mVertex1        triangle vertex 1
//   +0x20  Vector3  mVertex2        triangle vertex 2
//   +0x30  Vector3  mNormal         unit face normal
//   +0x40  Vector3  mEdge01         mVertex1 - mVertex0
//   +0x50  Vector3  mEdge12         mVertex2 - mVertex1
//   +0x60  Vector3  mEdge20         mVertex0 - mVertex2
//   +0x70  Vector3  mOuter01        outward in-plane normal of edge01 (edge01 x mNormal, normalized)
//   +0x80  Vector3  mOuter12        outward in-plane normal of edge12 (edge12 x mNormal, normalized)
//   +0x90  Vector3  mOuter20        outward in-plane normal of edge20 (edge20 x mNormal, normalized)
//   +0xA0  VecFloat mPlaneOffset    dot3(mVertex0, mNormal) -- signed distance of the triangle plane from the origin
//   sizeof == 0xB0 (176)
//
// The mOuterXX vectors are the standard "triangle prism" clip planes used by
// separating-axis box/triangle clipping: each lies in the triangle's plane,
// is perpendicular to its edge, and points away from the triangle interior --
// exactly the data ClipBoxEdgeAgainstTriangle/ClipTriEdgeAgainstBox need to
// clip a box edge against the triangle's three side "walls" plus its face.
// ============================================================================

namespace CgsGeometric
{
    struct AxisAlignedBox;
    struct Box;
    struct Triangle;

    namespace BT
    {
        struct TriangleData
        {
            Vector3  mVertex0;      // +0x00  triangle vertex 0
            Vector3  mVertex1;      // +0x10  triangle vertex 1
            Vector3  mVertex2;      // +0x20  triangle vertex 2
            Vector3  mNormal;       // +0x30  unit face normal
            Vector3  mEdge01;       // +0x40  mVertex1 - mVertex0
            Vector3  mEdge12;       // +0x50  mVertex2 - mVertex1
            Vector3  mEdge20;       // +0x60  mVertex0 - mVertex2
            Vector3  mOuter01;      // +0x70  normalize(Cross(mEdge01, mNormal))
            Vector3  mOuter12;      // +0x80  normalize(Cross(mEdge12, mNormal))
            Vector3  mOuter20;      // +0x90  normalize(Cross(mEdge20, mNormal))
            VecFloat mPlaneOffset;  // +0xA0  Dot(mVertex0, mNormal)

            // Build the clip-test scratch data for triangle (lVert0, lVert1, lVert2):
            // vertices, face normal, three edges, three outward in-plane edge normals,
            // and the plane offset. (Body @ 0x82839D30.)
            void Construct(Vector3 lVert0, Vector3 lVert1, Vector3 lVert2);
        };

        // BT::BoxVertexData -- the sibling clip-scratch struct for a box vertex
        // (per-vertex signed distance to the triangle plane + a caller-plane
        // offset). Declared to match the DWARF class shape for this TU; its
        // Construct body lives in its own TU (CgsTriangleBox.cpp @ ~L84-96).
        struct BoxVertexData
        {
            Vector3  mPosition;                  // +0x00
            VecFloat mPlaneOffset;                // +0x10
            VecFloat mPlaneOffsetFromTriangle;    // +0x20

            // DWARF :96, expanded at each of ClipTriWithAABB's eight corners (ARTIST 0x82840254..0x82840530).
            void Construct(VecFloat lX, VecFloat lY, VecFloat lZ, Vector3 lTriangleNormal, VecFloat lTriangleOffset)
            {
                mPosition.Set(lX, lY, lZ);
                mPlaneOffset = rw::math::vpu::Dot(lTriangleNormal, mPosition);
                mPlaneOffsetFromTriangle = lTriangleOffset - mPlaneOffset;
            }
        };
    }

    // Clip one box edge (lLineStartVertex -> lLineEndVertex) against the triangle prism of
    // lTriangleData. Declared as
    //     extern MaskScalar ClipBoxEdgeAgainstTriangle(const TriangleData &, const BoxVertexData &,
    //                                                  const BoxVertexData &, Vector3 &)
    // Writes the edge's crossing point with the triangle plane to lPoint (always), and returns
    // all-ones when that point lies inside the triangle's three side walls, the edge is not
    // parallel to the plane, and the crossing parameter is in [0,1]. Body in CgsTriangleBox.cpp.
    rw::math::vpu::MaskScalar ClipBoxEdgeAgainstTriangle(const BT::TriangleData&  lTriangleData,
                                                         const BT::BoxVertexData& lLineStartVertex,
                                                         const BT::BoxVertexData& lLineEndVertex,
                                                         Vector3&                 lPoint);

    // Clip the segment lLineStart -> lLineEnd against an axis-aligned box.
    // The two output points and their masks occupy lpaDest[0..1] and
    // lpaDestValid[0..1]. Original X360 body @0x8283FF90.
    void ClipTriEdgeAgainstBox(Vector3* const                    lpaDest,
                               rw::math::vpu::MaskScalar* const   lpaDestValid,
                               const AxisAlignedBox&              lBox,
                               Vector3                            lLineStart,
                               Vector3                            lLineEnd);

    // Clip a triangle against an axis-aligned box into at most 18 points:
    // 12 box-edge/triangle intersections followed by up to six triangle-edge
    // intersections. Original X360 body @0x82840210.
    void ClipTriWithAABB(Vector3* const                    lpaDest,
                         rw::math::vpu::MaskScalar* const   lpaDestValid,
                         const AxisAlignedBox&              lAABox,
                         Vector3                            lTriangleV0,
                         Vector3                            lTriangleV1,
                         Vector3                            lTriangleV2);

    // Triangle/OBB contact generation used by TriangleCollisionDebugComponent.
    // Signature is DWARF-attested; X360 body @0x828406D0.
    const rw::math::vpu::MaskScalar IntersectTriangleBox(
        const Box& lBox, const Triangle& lTriangle, VecFloat lPadding,
        rw::math::vpu::MaskScalar lbClampPenetration,
        Vector3* lpOutTriangleNormals, Vector3* lpOutContactNormals,
        Vector3* lpOutTrianglePoints, Vector3* lpOutContactPoints,
        s32* lpOutNumContacts, s32 liMaxContacts);
}

#endif // CGS_TRIANGLE_BOX_H
