#pragma once

// CgsGeometric::Frustum — a 6-plane view frustum stored as 8 swizzled plane lanes for the
// SoA culling tests (the 8th/extra lanes pad the SoA batch). Layout recovered from the DecFIGS
// DWARF (CgsFrustum.h:46/159): a single Vector4[8] maSwizzledPlanes member -> exactly 128 bytes
// (0x80), the size FrustumJobQueryInfo::operator= block-copies per maFrustum[] element.
//
// The data layout and the X360-attested member functions used by the shadow-map debug
// renderers are declared here. Other Frustum members remain separate TUs.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "BrnCommonTypes.h"  // Vector4 (16-byte SIMD lane)
#include "vendor/renderware/collision/Plane.hpp"  // rw::collision::Plane (VectorToPlane return)
#include "vendor/renderware/collision/Frustum.hpp"  // rw::collision::Frustum (SetFromRwFrustum argument)
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"  // CgsGeometric::Sphere (IsSphereInFrustum arg)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"             // GetVector4_Zero (IsSphereInFrustum)
#include "rw/math/vpu/vector4_operation.h"                         // GetVector4_One (IsSphereInFrustum)

// ARTIST's __FILE__ for this header's inline asserts (0x820C1058, through the GameShared include path).
#define CGS_ARTIST_CGSFRUSTUM_FILE "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/CgsFrustum.h"
// GetPlane is expanded with this path in the scene manager and with the absolute one in CgsFrustum.cpp (0x820DF600).
#ifndef CGS_ARTIST_CGSFRUSTUM_GETPLANE_FILE
#define CGS_ARTIST_CGSFRUSTUM_GETPLANE_FILE CGS_ARTIST_CGSFRUSTUM_FILE
#endif

namespace CgsGeometric
{
    struct Frustum
    {
        // CgsFrustum.h:50 (DWARF) — plane index identifiers.
        enum PlaneId
        {
            PlaneLeft   = 0,
            PlaneTop    = 1,
            PlaneRight  = 2,
            PlaneBottom = 3,
            PlaneFar    = 4,
            PlaneNear   = 5,
        };

        // SetFromRwFrustum @ 0x82839FA8 -- build the 6-plane frustum from the
        // RW-side snapshot Camera::GetFrustum(rw::collision::Frustum&) wrote.
        // ⚠ IT PERMUTES: RW (near, far, left, right, top, bottom) lands in stored
        // slots (5, 4, 0, 2, 1, 3) -- i.e. the stored slot IS the PlaneId below --
        // and slots 6/7 duplicate far/near. Proven from the @0x82839FA8 vperm
        // masks; do NOT "simplify" it back to identity. Body in CgsFrustum.cpp.
        void SetFromRwFrustum(const rw::collision::Frustum& lFrustum);

        // CalcVertices @ 0x82840DF8 -- solve the eight frustum corners as
        // plane-triple intersections and write them to lapVerts[0..7].
        // Body in CgsFrustum.cpp (reconstructed 2026-08-12, shadow-cascade wave).
        void CalcVertices(Vector3* lpPointsOut) const;

        // ARTIST DebugRender @ 0x82845EC0 and DebugRenderCustomPlanes @ 0x82845BB8.
        // Both publish the original 3D debug draws through DebugInterface.
        // Bodies are reconstructed in CgsFrustum.cpp from the X360 call/data flow.
        void DebugRender() const;
        void DebugRenderCustomPlanes() const;

        rw::collision::Plane GetPlane(PlaneId lePlaneId) const
        {
            CGS_ASSERT_AT(lePlaneId >= PlaneLeft && lePlaneId <= PlaneNear,
                          "lePlaneId >= PlaneLeft && lePlaneId <= PlaneNear",
                          CGS_ARTIST_CGSFRUSTUM_GETPLANE_FILE, 320);
            return GetPlaneByIndex(static_cast<u32>(lePlaneId));
        }

        // GetPlaneByIndex @ 0x8274EFE8 (CgsFrustum.h:242 assert) -- gather the
        // plane at luPlaneIndex out of the swizzled SoA lanes into an AoS vector
        // and return it (via VectorToPlane). Asserts luPlaneIndex < 8.
        // Header-inline: body below the class.
        rw::collision::Plane GetPlaneByIndex(u32 luPlaneIndex) const;

        // SetPlaneByIndex @ 0x827BAA48 (CgsFrustum.h:296 assert) -- pack lPlane
        // (via PlaneToVector) and scatter its four components into the swizzled
        // SoA lane for luPlaneIndex. Asserts luPlaneIndex < 8. Header-inline: body
        // below the class.
        void SetPlaneByIndex(u32 luPlaneIndex, const rw::collision::Plane& lPlane);

        // DWARF :104 / :108: the plane as xyz + distance, without the asserts (inlined at each use in CalcVertices, ARTIST
        // 0x82840DFC..0x82840FD0: the four swizzled lanes gathered, then the sign flip VectorToPlane also does).
        rw::math::vpu::Vector3Plus GetPlaneVec3Plus(PlaneId lePlaneId) const
        {
            return GetPlaneByIndexVec3Plus(PlaneIdToIndex(lePlaneId));
        }
        rw::math::vpu::Vector3Plus GetPlaneByIndexVec3Plus(u32 luPlaneIndex) const;

        // IsSphereInFrustum @ 0x828AF020 -- true iff lSphere is on the inside
        // half-space of all 8 stored planes (SoA per-plane signed-distance test).
        // Header-inline: DWARF CgsFrustum.h:134 (body :171..:199, below the class).
        bool IsSphereInFrustum(const Sphere& lSphere) const;

        // The point common to three planes (declared
        // `bool IntersectionOf3Planes(Plane, Plane, Plane, Vector3 &) const;`). Each plane is
        // (N.xyz, D) with dot3(N, p) == D. Returns false, leaving lIntersectionPointOut untouched,
        // when |N0 . (N1 x N2)| is below 0.001; otherwise writes the Cramer solution and returns
        // true. Callers: DebugRender / DebugRenderCustomPlanes. Body in CgsFrustum.cpp.
        bool IntersectionOf3Planes(rw::collision::Plane lPlane0,
                                   rw::collision::Plane lPlane1,
                                   rw::collision::Plane lPlane2,
                                   Vector3&             lIntersectionPointOut) const;

        // CgsFrustum.h:159 (DWARF). 8 swizzled plane lanes = 128 bytes.
        Vector4 maSwizzledPlanes[8];

        // Never called. A MEMBER function so the body is a complete-class context
        // with private access (a bare static_assert in the class body is not).
        // Body + evidence in CgsFrustum.cpp.
        static void _AssertLayout();

    private:
        // CgsFrustum.h:145 (DWARF) -- pack a stored swizzled lane back into a
        // Plane. @ 0x82840DB0: negate all four lanes of the packed vector and
        // return it as a plane (the stored lane is the negation of the plane).
        // Body in CgsFrustum.cpp.
        rw::collision::Plane VectorToPlane(const Vector4& lrVector) const;

        // Inverse of VectorToPlane: pack a Plane into its stored (negated) lane
        // form. Declared here (sibling ledger func, its own TU); called by
        // SetPlaneByIndex @ 0x827BAA48.
        Vector4 PlaneToVector(const rw::collision::Plane& lrPlane);

        // DWARF :149.
        u32 PlaneIdToIndex(PlaneId lePlaneId) const { return static_cast<u32>(lePlaneId); }
    };

    // IsSphereInFrustum @ 0x828AF020 is header-inline in the original: DWARF declares it at CgsFrustum.h:134 and lists its
    // locals under header lines (_compile/CgsSceneManagerUnity.cpp:8288: lPosition :173, lRadius :174, lDistance4 :176,
    // lDistanceNearFar4 :177, lPosX / lPosY / lPosZ :179..:181, lRadius4 :193, lResult :195, lvResult :199); ARTIST
    // inlines it in LooseOctree::FrustumTestEntities 0x828B1CA0 and keeps the one out-of-line copy. The two SoA plane
    // batches give eight signed distances (n.x * x + n.y * y + n.z * z - d), a plane rejects when its distance is greater
    // than the radius, and the sphere is inside when no lane rejects: the rejection mask selects 1.0 / 0.0 (vsel,
    // 0x828AF0BC) and the result is all-equal to zero (vcmpeqfp., 0x828AF0C0).
    inline bool Frustum::IsSphereInFrustum(const Sphere& lSphere) const
    {
        Vector3 lPosition = lSphere.GetPosition();
        VecFloat lRadius = lSphere.GetRadius();

        Vector4 lDistance4;
        Vector4 lDistanceNearFar4;

        const VecFloat lPosX = lPosition.GetX();
        const VecFloat lPosY = lPosition.GetY();
        const VecFloat lPosZ = lPosition.GetZ();

        lDistance4 = maSwizzledPlanes[0] * lPosX + maSwizzledPlanes[1] * lPosY + maSwizzledPlanes[2] * lPosZ - maSwizzledPlanes[3];
        lDistanceNearFar4 = maSwizzledPlanes[4] * lPosX + maSwizzledPlanes[5] * lPosY + maSwizzledPlanes[6] * lPosZ -
                            maSwizzledPlanes[7];

        Vector4 lRadius4 = Vector4(lRadius);

        rw::math::vpu::Mask4 lResult = Or(CompGreaterThan(lDistance4, lRadius4), CompGreaterThan(lDistanceNearFar4, lRadius4));

        Vector4 lvResult = Select(lResult, rw::math::vpu::GetVector4_One(), rw::math::vpu::GetVector4_Zero());
        return lvResult == rw::math::vpu::GetVector4_Zero();
    }

    // GetPlaneByIndex @ 0x8274EFE8 is header-inline in the original: its assert bakes the
    // header path (0x820C1058) at line 242 (li r5,0xF2), DWARF lists it (locals lPlaneOut h:243,
    // luComponent h:244) in the BrnTrafficUnity2, BrnWorldUnity, CgsGeometricUnity and
    // CgsSceneManagerUnity CUs, and ARTIST calls VectorToPlane (CgsFrustum.cpp, 0x82840DB0) out
    // of line from it. The four lane reads build
    // the AoS vector through rwmath's Vector4(VecFloatRefIndex x4) (lvsl/vspltw splats, then the
    // 0x82CDA3C0 / 0x82CDA400 permutes and vsldoi 8), one block per batch (cmplwi 4 / bge). Each
    // arm hands the caller's return slot straight to VectorToPlane (mr r3,r30 at 0x8274F034, the
    // same r3 at 0x8274F0A8), so each returns the call; DWARF's lPlaneOut is declared, unused.
    inline rw::collision::Plane Frustum::GetPlaneByIndex(u32 luPlaneIndex) const
    {
        CGS_ASSERT_AT(luPlaneIndex < 8, "luPlaneIndex < 8", CGS_ARTIST_CGSFRUSTUM_FILE, 242);
        rw::collision::Plane lPlaneOut;
        u32 luComponent = luPlaneIndex & 3;
        if (luPlaneIndex < 4)
        {
            return VectorToPlane(Vector4(maSwizzledPlanes[0][luComponent], maSwizzledPlanes[1][luComponent],
                                         maSwizzledPlanes[2][luComponent], maSwizzledPlanes[3][luComponent]));
        }
        else
        {
            return VectorToPlane(Vector4(maSwizzledPlanes[4][luComponent], maSwizzledPlanes[5][luComponent],
                                         maSwizzledPlanes[6][luComponent], maSwizzledPlanes[7][luComponent]));
        }
    }

    // DWARF :108.
    inline rw::math::vpu::Vector3Plus Frustum::GetPlaneByIndexVec3Plus(u32 luPlaneIndex) const
    {
        u32 luComponent = luPlaneIndex & 3;

        if (luPlaneIndex < 4)
        {
            return rw::math::vpu::Vector3Plus((-Vector4(maSwizzledPlanes[0][luComponent], maSwizzledPlanes[1][luComponent],
                                                        maSwizzledPlanes[2][luComponent], maSwizzledPlanes[3][luComponent])).mV);
        }
        else
        {
            return rw::math::vpu::Vector3Plus((-Vector4(maSwizzledPlanes[4][luComponent], maSwizzledPlanes[5][luComponent],
                                                        maSwizzledPlanes[6][luComponent], maSwizzledPlanes[7][luComponent])).mV);
        }
    }

    // SetPlaneByIndex @ 0x827BAA48 is header-inline in the original: its assert bakes the
    // header path (0x820C1058) at line 296 (li r5,0x128), DWARF lists it (locals lPlaneVec h:297,
    // luComponent h:299) in the BrnWorldUnity CU only, and ARTIST's one out-of-line copy sits among that unity's members,
    // calling PlaneToVector (CgsFrustum.cpp, 0x82839550) out of line. Each component goes into
    // lane luComponent of its swizzled lane vector through the VecFloatRefIndex store
    // (gSwizzleStoreConstants[luComponent * 4 + S], 0x8327F140; source lane S = x/y/z/w), one
    // straight-line block per batch (cmplwi 4 / bge at 0x827BAAA0).
    inline void Frustum::SetPlaneByIndex(u32 luPlaneIndex, const rw::collision::Plane& lPlane)
    {
        CGS_ASSERT_AT(luPlaneIndex < 8, "luPlaneIndex < 8", CGS_ARTIST_CGSFRUSTUM_FILE, 296);
        Vector4 lPlaneVec = PlaneToVector(lPlane);

        u32 luComponent = luPlaneIndex & 3;
        if (luPlaneIndex < 4)
        {
            maSwizzledPlanes[0][luComponent] = lPlaneVec.X();
            maSwizzledPlanes[1][luComponent] = lPlaneVec.Y();
            maSwizzledPlanes[2][luComponent] = lPlaneVec.Z();
            maSwizzledPlanes[3][luComponent] = lPlaneVec.W();
        }
        else
        {
            maSwizzledPlanes[4][luComponent] = lPlaneVec.X();
            maSwizzledPlanes[5][luComponent] = lPlaneVec.Y();
            maSwizzledPlanes[6][luComponent] = lPlaneVec.Z();
            maSwizzledPlanes[7][luComponent] = lPlaneVec.W();
        }
    }
}
