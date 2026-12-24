#pragma once

// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h
//
// The CgsGeometric polygon-soup intersection free functions that have callers
// outside their own TU. Declarations only; the bodies live in
// CgsPolygonSoupTests.cpp and are cited there by X360 address.
// ============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/constants_operation_inline.h"   // GetVecFloat_One / GetVecFloat_Two

namespace CgsGeometric
{
    struct PolygonSoup;
    struct Sphere;
    struct Triangle4;

    // ExtractTriangle4ListIntersectingSphere @0x82844C80 (602)
    //
    // Walk every polygon of one soup, keep the triangles whose surface actually
    // intersects lSphere, and pack them four-at-a-time into lpTriangle4Buffer.
    // Returns the number of Triangle4 BATCHES written (0..liBufferSize) and, if
    // lpiOutOverun is non-null, stores there the number of times the buffer ran
    // out of room and the last slot had to be overwritten.
    //
    // Signature and parameter names from the PS3 DWARF (twin @0xB66A5C,
    //  _ZN12CgsGeometric38ExtractTriangle4ListIntersectingSphereERKNS_11PolygonSoupE
    //  RKNS_6SphereEPNS_9Triangle4EiPi).
    // ⚠️ The DWARF types the return `void`; the X360 caller FillTriangleCache
    // @0x829162C0 does `lwz r11,var_60 / add r11,r11,r3 / stw r11,var_60`, so the
    // return IS the batch count. The asm wins.
    s32 ExtractTriangle4ListIntersectingSphere(const PolygonSoup& lPolygonSoup,
                                               const Sphere&      lSphere,
                                               Triangle4*         lpTriangle4Buffer,
                                               s32                liBufferSize,
                                               s32*               lpiOutOverun);

    // TestSpherePolygonSoup @0x828455E8 (~350; an export hole) -- ADDED 2026-09-25 (crash parity
    // FX-FOLLOWUPS item 2), the kernel under BaseCollisionGenerator::TestSphereAgainstPolySoupList.
    //
    // Does lSphere touch ANY triangle of one soup? The extractor's walk (quad pairs, the odd quad,
    // triangle quartets, the odd triangles; TestSphereTriangle4SOA per 4-wide batch) with an early
    // out on the first hit lane. Returns every lane all-ones on a hit, every lane zero otherwise
    // (the console's v126 / v127). DWARF CgsPolygonSoupTests.cpp:629:
    //     extern MaskScalar TestSpherePolygonSoup(PolygonSoupArg, SphereArg)
    rw::math::vpu::MaskScalar TestSpherePolygonSoup(const PolygonSoup& lPolygonSoup,
                                                    const Sphere&      lSphere);

    // UnpackPolygonSoupVertices @0x8283B480 (40)
    //
    // Expand the soup's packed 6-byte vertices into 16-byte Vector3s:
    //   world.xyz = ((s32)soup.miPos.xyz + (u32)u16be(vertex.xyz)) * soup.mfScale
    // lpOutVertexPositions must have room for soup.GetNumVertices() entries.
    void UnpackPolygonSoupVertices(Vector3*           lpOutVertexPositions,
                                   const PolygonSoup& lPolygonSoup);

    // ------------------------------------------------------------------------------------------
    // ADDED 2026-09-02 (scene-query wave 1b): the NEAREST single-sided line-vs-soup family, the
    // synchronous kernel under BaseCollisionGenerator::CollideLineAgainstPolySoupListNearest
    // @0x828131C0 (every race car's above-ground ray). Bodies in CgsPolygonSoupTests_LineNearest.cpp.
    // ------------------------------------------------------------------------------------------

    // IntersectLinePolygonSoupResult, DWARF CgsPolygonSoupTests.h:40: the 112-byte, 16-aligned record the nearest-hit kernel fills
    // through its r4 (`stvx128` +0x00 / +0x10 / +0x20 / +0x30 / +0x40 / +0x50 and `stvlx128` +0x60, ARTIST 0x8283C4E0..0x8283C598),
    // and what the scene manager's world handlers read back (+0x40 position, +0x30 normal, +0x50 line parameter, +0x60 tag).
    // DWARF's CollisionResultList::GetLineTestResult returns it through the typedef `LineTestResult` (CgsCollisionResult.h:35).
    // SetNoIntersection (:54) seeds the parameter with the splat {2,2,2,2} (ARTIST's `vspltisw 2 ; vcfsx 0 ; stvx128 +0x50` in
    // BaseCollisionGenerator::CollideLineAgainstPolySoupListNearest 0x82813268..0x82813290); DidIntersect (:50) is the `1.0 >= t`
    // test (`vcfsx 1 ; vcmpgefp.` at 0x82813930).
    struct CGS_ALIGN(16) IntersectLinePolygonSoupResult
    {
        Vector3  mTriangleVertices[3];  // :42  +0x00  winning triangle, in the kernel's (V0,V1,V2) order
        Vector3  mTriangleNormal;       // :43  +0x30  normalize((V1-V0) x (V2-V1)) -- faces the line's start
        Vector3  mPosition;             // :44  +0x40  start + (end - start) * t
        VecFloat mParam;                // :45  +0x50  t, splatted to all four lanes (2.0 == no hit)
        u32      muSurfaceTag;          // :46  +0x60  the poly's surface tag (material hi16 / group lo16)
        u32      mu16BytePadding[3];    // :47  +0x64  the tag's splat words

        bool DidIntersect() const                                                 // :50
        {
            return rw::math::vpu::GetVecFloat_One() >= mParam;
        }

        void SetNoIntersection()                                                  // :54
        {
            mParam = rw::math::vpu::GetVecFloat_Two();
        }
    };
    CGS_STATIC_ASSERT((sizeof(IntersectLinePolygonSoupResult) == 112),
                  "IntersectLinePolygonSoupResult is the 112-byte nearest-hit record (14 qwords copied)");

    // IntersectLinePolySoupTriangleSingleSided4 @0x8283B520 (152)
    //
    // Four triangles at once (lane k = triangle k of the three arrays), one segment. Plane-crossing
    // parameter t = ((V0-S).n) / ((E-S).n) with n = (V1-V0) x (V2-V1), then three edge functions
    // (P-Vi).(ei x n) that must share a sign, single-sided ((E-S).n <= 0), t in [0,1]. Writes lane
    // k's t to lafOutT[k] (the console writes it splatted to the k'th out slot) and returns the hit
    // mask, bit k == lane k (the console returns it as a 4-lane all-ones/zeros vector in v1).
    u32 IntersectLinePolySoupTriangleSingleSided4(const Vector3  laV0[4],
                                                  const Vector3  laV1[4],
                                                  const Vector3  laV2[4],
                                                  const Vector3& lStart,
                                                  const Vector3& lEnd,
                                                  f32            lafOutT[4]);

    // IntersectLinePolygonSoupNearestSingleSided @0x8283BC98 (575)
    //
    // Nearest single-sided hit of one segment against one soup: unpack the vertices, run the 4-wide
    // kernel over quad pairs / the odd quad / triangle quartets / the odd triangles, keep the lowest
    // t (seeded 2.0; ties go to the LATER triangle -- `vcmpgefp best, t`), then fill lpOutResult.
    // Returns true iff 1.0 >= best t (the console returns that compare splatted in v1). The line
    // arrives in v1 (start) / v2 (end) on the console.
    // Returns MaskScalar (DWARF CgsPolygonSoupTests.cpp:1691); the callers GetBool it (0x82916818, 0x828138A0).
    rw::math::vpu::MaskScalar IntersectLinePolygonSoupNearestSingleSided(const PolygonSoup&                lPolygonSoup,
                                                    Vector3                           lStart,
                                                    Vector3                           lEnd,
                                                    IntersectLinePolygonSoupResult*   lpOutResult);

    // IntersectLinePolygonSoupSingleSided @0x8283C598 (849) -- ADDED 2026-09-24 (crash parity
    // FX-GEOMETRIC); no body before, BaseCollisionGenerator::CollideLineAgainstPolySoupList trapped
    // at both of its call sites (0x82812CE8 / 0x8281317C).
    //
    // EVERY single-sided hit of one segment against one soup, in the soup's own order (quad pairs,
    // the odd quad, triangle quartets, the odd triangles; per 4-wide batch lane 0..3), one 112-byte
    // record each: the triangle's three vertices, normalize((V1-V0) x (V2-V1)), start + (end-start)*t,
    // t splatted, the polygon's surface tag splatted. Returns the number of records written. A record
    // is written BEFORE `found >= liMaxResults` is tested, so the call returns as soon as it has
    // written liMaxResults records -- and writes one record even when liMaxResults <= 0 (the
    // console's order, reproduced). The line arrives in v1 (start) / v2 (end) on the console.
    // Signature and names from the PS3 DWARF (CgsPolygonSoupTests.cpp:2238, mangle @0xB6C1AC):
    //   int32_t IntersectLinePolygonSoupSingleSided(PolygonSoupArg lPolygonSoup, Vector3 lLineStart,
    //           Vector3 lLineEnd, IntersectLinePolygonSoupResult* lpResultBuffer, int32_t liMaxResults)
    s32 IntersectLinePolygonSoupSingleSided(const PolygonSoup&              lPolygonSoup,
                                            const Vector3&                  lLineStart,
                                            const Vector3&                  lLineEnd,
                                            IntersectLinePolygonSoupResult* lpResultBuffer,
                                            s32                             liMaxResults);

    // ------------------------------------------------------------------------------------------
    // The DOUBLE-SIDED yes/no line-vs-soup family under BaseCollisionGenerator::
    // TestLineAgainstPolySoupListDoubleSided. Bodies in CgsPolygonSoupTests.cpp.
    // ------------------------------------------------------------------------------------------

    // One triangle, one segment, either face. Declared as
    //     extern MaskScalar IntersectLinePolySoupTriangleDoubleSided(Vector3, Vector3, Vector3,
    //                                                                Vector3, Vector3, VecFloat &)
    // Plane-crossing parameter t = ((V0-S).N) / ((E-S).N) with N the UNIT normal of
    // (V1-V0) x (V2-V1); the hit point must lie on the same side of all three unit edge planes
    // (eXY x N) or on the outside of all three; t in [0,1]; (E-S).N != 0. No facing test. t is
    // written splatted to lrParam whether or not the triangle is hit.
    rw::math::vpu::MaskScalar IntersectLinePolySoupTriangleDoubleSided(const Vector3& lVertex0,
                                                                       const Vector3& lVertex1,
                                                                       const Vector3& lVertex2,
                                                                       const Vector3& lLineStart,
                                                                       const Vector3& lLineEnd,
                                                                       VecFloat&      lrParam);

    // Four triangles (lane k = triangle k of the three arrays), one segment: the single-triangle
    // kernel above called once per lane, in lane order, each lane's mask gathered into the result.
    // Lowered like IntersectLinePolySoupTriangleSingleSided4: bit k of the return is lane k, and
    // lane k's t goes to lafOutT[k] (the console writes it splatted to the k'th out slot).
    u32 IntersectLinePolySoupTriangleDoubleSided4(const Vector3  laV0[4],
                                                  const Vector3  laV1[4],
                                                  const Vector3  laV2[4],
                                                  const Vector3& lLineStart,
                                                  const Vector3& lLineEnd,
                                                  f32            lafOutT[4]);

    // Does the segment cross ANY triangle of one soup, from either side? Declared as
    //     extern MaskScalar TestLinePolygonSoupDoubleSided(PolygonSoupArg, Vector3, Vector3)
    // The soup walk of the single-sided family (quad pairs, the odd quad, triangle quartets, the
    // odd triangles) over the double-sided 4-wide kernel, returning at the first hit lane. Returns
    // every lane all-ones on a hit and every lane zero otherwise.
    rw::math::vpu::MaskScalar TestLinePolygonSoupDoubleSided(const PolygonSoup& lPolygonSoup,
                                                             const Vector3&     lLineStart,
                                                             const Vector3&     lLineEnd);
}
