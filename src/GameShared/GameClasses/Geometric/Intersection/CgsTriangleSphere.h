#pragma once

// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsTriangleSphere.h
//
// Declaration home for the sphere-vs-Triangle4 CONTACT kernels of
// CgsTriangleSphere.cpp (DecFIGS DWARF homes this source file and both
// signatures verbatim -- dwarfdump CgsTriangleSphere.cpp:490/:715).
//
// Reconstructed this pass (walls leg 2, 2026-08-14):
//   CgsGeometric::IntersectTriangle4Sphere_HackyBurnoutVersion @0x8283D2E0 (497)
//
// Sibling NOT reconstructed (no X360 caller on the vehicle path; the PS3 ELF
// carries it @0xB59F6C):
//   CgsGeometric::IntersectTriangle4Sphere                     (DWARF :490)
//
// The 19-parameter shape is the DWARF's own: sphere, triangle batch, a
// broadcast padding lane, then FOUR GROUPS of output references -- one group
// per SoA lane -- each {ContactNormal, TriangleNormal, SphereContactPoint,
// TriangleContactPoint}. The PS3 mangle spells the group order:
//   _ZN12CgsGeometric44IntersectTriangle4Sphere_HackyBurnoutVersionE
//   RKNS_6SphereERKNS_9Triangle4EN2rw4math3vpu8VecFloatE
//   RNS8_7Vector3ESB_RNS8_11Vector3PlusESD_  (x4)
// and the X360 call site (ExecuteSphereListWithTriangleList @0x829226A8)
// passes exactly these, six in r5..r10 and ten on the stack.
// ============================================================================

#include "BrnCommonTypes.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"   // Vector3 / Vector3Plus / VecFloat (rw::math::vpu aliases)
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"

namespace CgsGeometric
{
    struct Sphere;

    // The minimum signed plane distance of the sphere centre above a triangle's
    // face plane for a contact to be considered at all. ⚠️ DYNAMIC-INIT on the
    // console: ZERO in the image (unk_83039220), written at static-init time by
    // sub_82C6DCF0 = CgsNumeric::CreateFloatVector(0.001f); the PS3 initializer
    // (__static_initialization_and_destruction_0 @0xB58360) builds the same
    // 0.001f splat into CgsGeometric::KF_MIN_PLANE_DIST. Both consoles agree.
    extern rw::math::vpu::VectorIntrinsic KF_MIN_PLANE_DIST;

    // IntersectTriangle4Sphere_HackyBurnoutVersion @0x8283D2E0 (497)
    //
    // Sphere vs four SoA triangles. Per lane: closest point on the triangle to
    // the sphere centre (face plane projection, else the LAST violated edge's
    // clamped segment point in edge order P0->P1, P1->P2, P2->P0), then
    //   TriangleContactPoint = that closest point
    //   ContactNormal == TriangleNormal = normalize(centre - closest)
    //     (the face normal for a face contact; the true direction on edges --
    //      the console stores the SAME register to both outputs)
    //   SphereContactPoint   = centre - normal * radius
    // and the hit mask lane is
    //   valid-lane & planeDist >= KF_MIN_PLANE_DIST & dist <= radius + padding
    //   & (face contact | dot(normal, faceNormal) >= 0)
    //   & per violated edge i: dot(normal, faceNormal) >= mEdge<i>Cosigns lane
    // The edge-cosine rows (+0xB0/+0xC0/+0xD0, LoadEdgeCosines' product) are the
    // "Hacky" part: internal-edge filtering so a wall's tessellation seams do
    // not emit ghost-edge contacts.
    //
    // The ARTIST VMX sequence determines the four-lane outputs and mask.
    const Triangle4::Mask4 IntersectTriangle4Sphere_HackyBurnoutVersion(
        const Sphere&    lSphere,
        const Triangle4& lTriangles,
        VecFloat         lInPadding,
        Vector3& lContactNormal0, Vector3& lTriangleNormal0,
        Vector3Plus& lSphereContactPoint0, Vector3Plus& lTriangleContactPoint0,
        Vector3& lContactNormal1, Vector3& lTriangleNormal1,
        Vector3Plus& lSphereContactPoint1, Vector3Plus& lTriangleContactPoint1,
        Vector3& lContactNormal2, Vector3& lTriangleNormal2,
        Vector3Plus& lSphereContactPoint2, Vector3Plus& lTriangleContactPoint2,
        Vector3& lContactNormal3, Vector3& lTriangleNormal3,
        Vector3Plus& lSphereContactPoint3, Vector3Plus& lTriangleContactPoint3);

    // =========================================================================
    // ⭐⭐⭐ IntersectTriangle4SweptSphere @0x8283EF50 (896) — THE CONTINUOUS
    // (swept) contact kernel, reconstructed 2026-08-16 (swept leg).
    //
    // This is the kernel the console selects ABOVE ~6 m/s
    // (DeformableObject::IsUsingSweptSpheres), precisely so a car doing 30 m/s
    // cannot tunnel through a wall between two frames. It is NOT a variant of
    // the in-place kernel above and must never be substituted by it.
    //
    // ⚠️ SIGNATURE: eighteen parameters, and there is NO padding VecFloat — the
    // in-place kernel's third argument does not exist here. Both the DWARF
    // (CgsTriangleSphere.cpp:2128, spelled verbatim) and the X360 call site in
    // ExecuteSweptSphereListWithTriangleList @0x82923A70..0x82923AEC agree: six
    // output refs in r5..r10 and ten on the stack, with the stack run starting
    // two doublewords LOWER than the sphere kernel's — exactly the 16 bytes its
    // by-value VecFloat occupies in the parameter save area.
    //
    // SHAPE (see the .cpp banner for the derivation and the fuzz numbers):
    // build an orthonormal frame (U along P1-P0, N the face normal, V = U x N),
    // clip the sweep against the plane slab of half-thickness r, run a 2D
    // circle-vs-triangle test in that frame at the entry time, and independently
    // sweep the circle against each vertex and each edge; take the earliest
    // contact. The reported contact time rides in the w lane of BOTH contact
    // points.
    // =========================================================================
    struct SweptSphere;

    const Triangle4::Mask4 IntersectTriangle4SweptSphere(
        const SweptSphere& lSweptSphere,
        const Triangle4&   lTriangles,
        Vector3& lContactNormal0, Vector3& lTriangleNormal0,
        Vector3Plus& lSphereContactPoint0, Vector3Plus& lTriangleContactPoint0,
        Vector3& lContactNormal1, Vector3& lTriangleNormal1,
        Vector3Plus& lSphereContactPoint1, Vector3Plus& lTriangleContactPoint1,
        Vector3& lContactNormal2, Vector3& lTriangleNormal2,
        Vector3Plus& lSphereContactPoint2, Vector3Plus& lTriangleContactPoint2,
        Vector3& lContactNormal3, Vector3& lTriangleNormal3,
        Vector3Plus& lSphereContactPoint3, Vector3Plus& lTriangleContactPoint3);

    // =========================================================================
    // Original 2D SoA helper used by the Triangle4 swept kernel.
    const rw::math::vpu::VectorIntrinsic Intersect2DCircleWithTriangleSOA(
        rw::math::vpu::VectorIntrinsic lCentre_X, rw::math::vpu::VectorIntrinsic lCentre_Y, rw::math::vpu::VectorIntrinsic lfRadiusSquared,
        rw::math::vpu::VectorIntrinsic lVert0_X, rw::math::vpu::VectorIntrinsic lVert0_Y, rw::math::vpu::VectorIntrinsic lVert1_X, rw::math::vpu::VectorIntrinsic lVert1_Y, rw::math::vpu::VectorIntrinsic lVert2_X, rw::math::vpu::VectorIntrinsic lVert2_Y,
        rw::math::vpu::VectorIntrinsic lEdge01Dir_X, rw::math::vpu::VectorIntrinsic lEdge01Dir_Y, rw::math::vpu::VectorIntrinsic lEdge12Dir_X, rw::math::vpu::VectorIntrinsic lEdge12Dir_Y, rw::math::vpu::VectorIntrinsic lEdge20Dir_X, rw::math::vpu::VectorIntrinsic lEdge20Dir_Y,
        rw::math::vpu::VectorIntrinsic lfEdge01Magnitude, rw::math::vpu::VectorIntrinsic lfEdge12Magnitude, rw::math::vpu::VectorIntrinsic lfEdge20Magnitude,
        rw::math::vpu::VectorIntrinsic& lOutIntersectionPoint_X, rw::math::vpu::VectorIntrinsic& lOutIntersectionPoint_Y);

    // The SINGLE-triangle swept kernel and its 2D circle test (bodies in
    // CgsTriangleSphere.cpp, beside the four-wide kernel above). Signatures are the
    // declaration's, with the 16-byte vectors by const reference.
    // =========================================================================
    struct Triangle;

    // Circle/triangle test; the original passes the first eleven VPU values
    // in vector registers and writes the full intersection point.
    const rw::math::vpu::MaskScalar Intersect2DCircleWithTriangle(Vector2  lCentre,
                                                            VecFloat lRadiusSquared,
                                                            Vector2  lVert0,
                                                            Vector2  lVert1,
                                                            Vector2  lVert2,
                                                            Vector2  lEdge01Dir,
                                                            Vector2  lEdge12Dir,
                                                            Vector2  lEdge20Dir,
                                                            VecFloat lfEdge01Magnitude,
                                                            VecFloat lfEdge12Magnitude,
                                                            VecFloat lfEdge20Magnitude,
                                                            Vector2&        lIntersectPoint);

    // Swept sphere against one triangle: the face test at the entry time of the sweep into
    // the plane slab, else the earliest vertex/edge sweep. Writes all four outputs on every
    // call: the triangle's unit normal, the contact point on the triangle and the matching
    // sphere point (the contact time in both w lanes), and the contact normal from the sphere
    // centre. Returns all-ones when the sweep is not rejected by the slab clip and something
    // was hit. No facing test.
    const rw::math::vpu::MaskScalar IntersectTriangleSweptSphere(const SweptSphere& lSphere,
                                                                 const Triangle&    lTriangle,
                                                                 Vector3&           lOutContactNormal,
                                                                 Vector3&           lOutTriangleNormal,
                                                                 Vector3Plus&       lOutSphereContactPoint,
                                                                 Vector3Plus&       lOutTriangleContactPoint);

    // DWARF CgsTriangleSphere.cpp:2631 (ARTIST 0x8283FD50).
    rw::math::vpu::VectorIntrinsic TestSphereTriangle4SOA(
        const Sphere& lSphere,
        rw::math::vpu::VectorIntrinsicInParam lVertex0X, rw::math::vpu::VectorIntrinsicInParam lVertex0Y, rw::math::vpu::VectorIntrinsicInParam lVertex0Z,
        rw::math::vpu::VectorIntrinsicInParam lVertex1X, rw::math::vpu::VectorIntrinsicInParam lVertex1Y, rw::math::vpu::VectorIntrinsicInParam lVertex1Z,
        rw::math::vpu::VectorIntrinsicInParam lVertex2X, rw::math::vpu::VectorIntrinsicInParam lVertex2Y, rw::math::vpu::VectorIntrinsicInParam lVertex2Z);

    // DWARF CgsTriangleSphere.cpp:2966: the same with whole vertices, inlined by the soup tests (ARTIST 0x82844DF0..0x82844E3C).
    inline rw::math::vpu::VectorIntrinsic TestSphereTriangle4(
        const Sphere& lSphere,
        rw::math::vpu::VectorIntrinsicInParam lTri0Vertex0, rw::math::vpu::VectorIntrinsicInParam lTri0Vertex1, rw::math::vpu::VectorIntrinsicInParam lTri0Vertex2,
        rw::math::vpu::VectorIntrinsicInParam lTri1Vertex0, rw::math::vpu::VectorIntrinsicInParam lTri1Vertex1, rw::math::vpu::VectorIntrinsicInParam lTri1Vertex2,
        rw::math::vpu::VectorIntrinsicInParam lTri2Vertex0, rw::math::vpu::VectorIntrinsicInParam lTri2Vertex1, rw::math::vpu::VectorIntrinsicInParam lTri2Vertex2,
        rw::math::vpu::VectorIntrinsicInParam lTri3Vertex0, rw::math::vpu::VectorIntrinsicInParam lTri3Vertex1, rw::math::vpu::VectorIntrinsicInParam lTri3Vertex2)
    {
        using namespace rw::math::vpl;

        VectorIntrinsic lVertex0X, lVertex0Y, lVertex0Z, lVertex0W;
        VectorIntrinsic lVertex1X, lVertex1Y, lVertex1Z, lVertex1W;
        VectorIntrinsic lVertex2X, lVertex2Y, lVertex2Z, lVertex2W;

        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lTri0Vertex0, lTri2Vertex0);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lTri1Vertex0, lTri3Vertex0);
            VectorIntrinsic temp2 = VecMergeLow_Word(lTri0Vertex0, lTri2Vertex0);
            VectorIntrinsic temp3 = VecMergeLow_Word(lTri1Vertex0, lTri3Vertex0);
            lVertex0X = VecMergeHigh_Word(temp0, temp1);
            lVertex0Y = VecMergeLow_Word(temp0, temp1);
            lVertex0Z = VecMergeHigh_Word(temp2, temp3);
            lVertex0W = VecMergeLow_Word(temp2, temp3);
        }
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lTri0Vertex1, lTri2Vertex1);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lTri1Vertex1, lTri3Vertex1);
            VectorIntrinsic temp2 = VecMergeLow_Word(lTri0Vertex1, lTri2Vertex1);
            VectorIntrinsic temp3 = VecMergeLow_Word(lTri1Vertex1, lTri3Vertex1);
            lVertex1X = VecMergeHigh_Word(temp0, temp1);
            lVertex1Y = VecMergeLow_Word(temp0, temp1);
            lVertex1Z = VecMergeHigh_Word(temp2, temp3);
            lVertex1W = VecMergeLow_Word(temp2, temp3);
        }
        {
            VectorIntrinsic temp0 = VecMergeHigh_Word(lTri0Vertex2, lTri2Vertex2);
            VectorIntrinsic temp1 = VecMergeHigh_Word(lTri1Vertex2, lTri3Vertex2);
            VectorIntrinsic temp2 = VecMergeLow_Word(lTri0Vertex2, lTri2Vertex2);
            VectorIntrinsic temp3 = VecMergeLow_Word(lTri1Vertex2, lTri3Vertex2);
            lVertex2X = VecMergeHigh_Word(temp0, temp1);
            lVertex2Y = VecMergeLow_Word(temp0, temp1);
            lVertex2Z = VecMergeHigh_Word(temp2, temp3);
            lVertex2W = VecMergeLow_Word(temp2, temp3);
        }

        return TestSphereTriangle4SOA(lSphere, lVertex0X, lVertex0Y, lVertex0Z, lVertex1X, lVertex1Y, lVertex1Z, lVertex2X, lVertex2Y, lVertex2Z);
    }
}
