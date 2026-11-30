// XDK size optimization: ARTIST compiled RenderWare's rwcollision for size (record-form cr0
// tests, as in the rwcore filesys sources).
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "vendor/renderware/collision/Frustum.hpp"

// ===========================================================================
// rw::collision::Frustum -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   Frustum::IsBoxInFrustum  @ 0x82BA7FA0
//
// The native member tests the six owned planes against eight corner rows using
// the SDK vector dot product. See Frustum.hpp for the plane and corner types.
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    // dot3 of the xyz lanes (the asm's vmsum3fp128, lanes 0..2).
    inline f32 Dot3(const Frustum::Vec4& a, const Frustum::Vec4& b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }
}

void Frustum::SetPlane(u32 luIndex, const Plane& lrPlane)
{
    m_planes[luIndex] = lrPlane;
}

const Plane& Frustum::GetPlane(u32 luIndex) const
{
    return m_planes[luIndex];
}

Plane Frustum::GetPlane(u32 luIndex)
{
    return m_planes[luIndex];
}

int Frustum::IsBoxInFrustum(const Vector3* lapCorners)
{
    const Plane* plane = m_planes;
    for (u32 i = 0; i < sizeof(m_planes) / sizeof(m_planes[0]); ++i, ++plane)
    {
        const Vector3 normal = plane->GetNormal();
        const f32 distance = plane->GetDistance();
        u32 allCulled = 1;
        const Vector3* corner = lapCorners;
        for (u32 count = 8; count != 0; --count, ++corner)
        {
            const f32 projection = math::vpu::Dot(normal, *corner).GetFloat();
            // ARTIST 0x82BA7FD4 treats unordered comparisons as culled.
            const int inside = distance < projection;
            allCulled &= (inside == 0);
        }
        if (allCulled)
            return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------
// Frustum::IsBoxInFrustum @ 0x82BA7FA0
//
// Outer loop over the 6 planes (v4 = 0..5, r9 += 0x10 each step). For each
// plane, the inner loop tests the 8 box corners (v7 = 8 down to 0, r10 += 0x10):
//     dot      = dot3(plane, corner)                 (vmsum3fp128 -> back_chain)
//     liInside = (plane.w >= dot) & liInside         (lfs 0xC(r9); fcmpu; and)
// The asm computes the predicate as: r7 = (plane.w < dot) ? 0 : 1 via
// (blt -> li 1 else li 0; cntlzw; extrwi 1,26) i.e. r7 = (plane.w >= dot).
// If after all 8 corners liInside is still 1, that plane separates the box and
// the function returns 0. Otherwise advance to the next plane; after 6 planes
// with no separator, return 1.
// ---------------------------------------------------------------------------
int Frustum::IsBoxInFrustum(const Vec4* lpPlanes, const Vec4* lpCorners)
{
    unsigned int luPlane = 0;
    while (true)
    {
        const Vec4& lPlane = lpPlanes[luPlane];

        int liInside = 1;
        for (int liCorner = 0; liCorner < 8; ++liCorner)
        {
            const f32 lfDot = Dot3(lPlane, lpCorners[liCorner]);
            const int liGe = (lPlane.w >= lfDot) ? 1 : 0;
            liInside = liGe & liInside;
        }

        if (liInside)
        {
            // Plane fully separates the box: it is outside the frustum.
            return 0;
        }

        ++luPlane;
        if (luPlane >= 6)
        {
            // No plane separated the box across all six: inside / overlapping.
            return 1;
        }
    }
}

} // namespace collision
} // namespace rw
