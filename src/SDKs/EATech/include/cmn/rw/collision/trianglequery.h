#pragma once

// =============================================================================
// cmn/rw/collision/trianglequery.h -- EATech RenderWare collision, the triangle / line-segment queries.
//
// DWARF SDKs/EATech/include/cmn/rw/collision/trianglequery.h shows this header's namespace-scope data as two
// constants, in order (each includer holds its own copy: `const` at namespace scope is internal linkage, and a
// VecFloat has a dynamic initializer, so every unit that includes it registers the pair in its CRT table):
//     :80  rw::collision::RTINTSECEPSILON_VecFloat
//     :81  rw::collision::RTINTSECEDGEEPS_VecFloat
// The query functions the same dump lists are header-inline in the original. The structure-of-arrays set below
// (DotSoA :85 / :95, CrossSoA :106 / :126, TriangleLineSegIntersect :838) is what ARTIST expands in
// BrnCrashTriangleCache::CollideWithTriangleCache; the others have no ARTIST copy here and are not declared.
//
// ARTIST: the pair is two 40-byte CRT initializers (`lfs ; stfs ; lvlx ; vspltw ; stvx128`), a splat of
//   flt_8200D5F0 = 0x322BCC77 = 1.0e-8f   (BrnEffectsUnity: 0x82CD033C, thunk 0x82C4AF10, unk_82FACC00;
//                                           BrnPhysicsUnity2 0x82CD15FC; CgsSceneManagerUnity 0x82CD2F90;
//                                           BrnDirectorUnity 0x82CD015C -- first include not named by any DWARF)
//   flt_82004884 = 0x3727C5AC = 1.0e-5f   (0x82CD0340, thunk 0x82C4AF38, unk_82FACBE0; ...)
// =============================================================================

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"   // rw::math::vpu::VecFloat
#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"

namespace rw
{
namespace collision
{
    // trianglequery.h:80 -- the determinant's lower acceptance bound: a lane hits only above it (back faces never hit).
    const rw::math::vpu::VecFloat RTINTSECEPSILON_VecFloat(1.0e-8f);
    // trianglequery.h:81 -- the barycentric / segment slack, scaled by the determinant.
    const rw::math::vpu::VecFloat RTINTSECEDGEEPS_VecFloat(1.0e-5f);

    // trianglequery.h:85: four dot products, one per lane (0x82284B04 / 0x82284B1C / 0x82284B28).
    __forceinline rw::math::vpu::Vector4 DotSoA(rw::math::vpu::Vector4::InParam v1x, rw::math::vpu::Vector4::InParam v1y, rw::math::vpu::Vector4::InParam v1z,
                                                rw::math::vpu::Vector4::InParam v2x, rw::math::vpu::Vector4::InParam v2y, rw::math::vpu::Vector4::InParam v2z)
    {
        rw::math::vpu::Vector4 ret;
        ret = rw::math::vpu::Mult(v1x, v2x);
        ret = rw::math::vpu::MultAdd(v1y, v2y, ret);
        ret = rw::math::vpu::MultAdd(v1z, v2z, ret);
        return ret;
    }

    // trianglequery.h:95: one vector against four (0x82284B48 / 0x82284B54 / 0x82284B68).
    __forceinline rw::math::vpu::Vector4 DotSoA(rw::math::vpu::Vector3::InParam v1,
                                                rw::math::vpu::Vector4::InParam v2x, rw::math::vpu::Vector4::InParam v2y, rw::math::vpu::Vector4::InParam v2z)
    {
        rw::math::vpu::Vector4 ret;
        ret = rw::math::vpu::Mult(v2x, v1.X());
        ret = rw::math::vpu::MultAdd(v2y, rw::math::vpu::Vector4(rw::math::vpu::VecFloat(v1.Y())), ret);
        ret = rw::math::vpu::MultAdd(v2z, rw::math::vpu::Vector4(rw::math::vpu::VecFloat(v1.Z())), ret);
        return ret;
    }

    // trianglequery.h:106: four cross products (0x82284B08..0x82284B3C).
    __forceinline void CrossSoA(rw::math::vpu::Vector4::InParam v1x, rw::math::vpu::Vector4::InParam v1y, rw::math::vpu::Vector4::InParam v1z,
                                rw::math::vpu::Vector4::InParam v2x, rw::math::vpu::Vector4::InParam v2y, rw::math::vpu::Vector4::InParam v2z,
                                rw::math::vpu::Vector4& outx, rw::math::vpu::Vector4& outy, rw::math::vpu::Vector4& outz)
    {
        outx = rw::math::vpu::Subtract(rw::math::vpu::Mult(v1y, v2z), rw::math::vpu::Mult(v1z, v2y));
        outy = rw::math::vpu::Subtract(rw::math::vpu::Mult(v1z, v2x), rw::math::vpu::Mult(v1x, v2z));
        outz = rw::math::vpu::Subtract(rw::math::vpu::Mult(v1x, v2y), rw::math::vpu::Mult(v1y, v2x));
    }

    // trianglequery.h:126: one vector crossed with four (0x82284AC8..0x82284AF0).
    __forceinline void CrossSoA(rw::math::vpu::Vector3::InParam v1,
                                rw::math::vpu::Vector4::InParam v2x, rw::math::vpu::Vector4::InParam v2y, rw::math::vpu::Vector4::InParam v2z,
                                rw::math::vpu::Vector4& outx, rw::math::vpu::Vector4& outy, rw::math::vpu::Vector4& outz)
    {
        outx = rw::math::vpu::Subtract(rw::math::vpu::Mult(v2z, v1.Y()), rw::math::vpu::Mult(v2y, v1.Z()));
        outy = rw::math::vpu::Subtract(rw::math::vpu::Mult(v2x, v1.Z()), rw::math::vpu::Mult(v2z, v1.X()));
        outz = rw::math::vpu::Subtract(rw::math::vpu::Mult(v2y, v1.X()), rw::math::vpu::Mult(v2x, v1.Y()));
    }

    // trianglequery.h:838: one line segment against four triangles; det, W1, W2 and lineParams come back scaled by the
    // determinant. ARTIST expands it in BrnCrashTriangleCache::CollideWithTriangleCache 0x82284AB4..0x82284BB4: a lane
    // is valid when its determinant is above RTINTSECEPSILON_VecFloat and u, v, u + v and t lie within the determinant
    // widened by RTINTSECEDGEEPS_VecFloat.
    __forceinline rw::math::vpu::Mask4 TriangleLineSegIntersect(
        rw::math::vpu::Vector4::InParam v0x, rw::math::vpu::Vector4::InParam v0y, rw::math::vpu::Vector4::InParam v0z,
        rw::math::vpu::Vector4::InParam edge1x, rw::math::vpu::Vector4::InParam edge1y, rw::math::vpu::Vector4::InParam edge1z,
        rw::math::vpu::Vector4::InParam edge2x, rw::math::vpu::Vector4::InParam edge2y, rw::math::vpu::Vector4::InParam edge2z,
        rw::math::vpu::Vector3::InParam lineStart, rw::math::vpu::Vector3::InParam lineDelta,
        rw::math::vpu::Vector4& det, rw::math::vpu::Vector4& W1, rw::math::vpu::Vector4& W2, rw::math::vpu::Vector4& lineParams)
    {
        using rw::math::vpu::Vector4;
        using rw::math::vpu::Mask4;

        rw::math::vpu::Vector3 tVeca, tVecb, tVecc, tVecd, pVeca, pVecb, pVecc, pVecd, qVeca, qVecb, qVecc, qVecd;   // :841, no code uses them
        Vector4 lo, hi, u, v;

        Vector4 pVecX, pVecY, pVecZ;
        CrossSoA(lineDelta, edge2x, edge2y, edge2z, pVecX, pVecY, pVecZ);
        det = DotSoA(edge1x, edge1y, edge1z, pVecX, pVecY, pVecZ);

        const Vector4 rtIntDecEpsilonV4(RTINTSECEPSILON_VecFloat, RTINTSECEPSILON_VecFloat, RTINTSECEPSILON_VecFloat, RTINTSECEPSILON_VecFloat);
        const Mask4 detValid = CompGreaterThan(det, rtIntDecEpsilonV4);

        lo = -det * RTINTSECEDGEEPS_VecFloat;
        hi = det - lo;

        const Vector4 tVecX = lineStart.X() - v0x;
        const Vector4 tVecY = lineStart.Y() - v0y;
        const Vector4 tVecZ = lineStart.Z() - v0z;

        u = DotSoA(tVecX, tVecY, tVecZ, pVecX, pVecY, pVecZ);
        const Mask4 uValid = And(CompGreaterEqual(u, lo), CompLessEqual(u, hi));

        Vector4 qVecX, qVecY, qVecZ;
        CrossSoA(tVecX, tVecY, tVecZ, edge1x, edge1y, edge1z, qVecX, qVecY, qVecZ);

        v = DotSoA(lineDelta, qVecX, qVecY, qVecZ);
        const Mask4 vValid = And(CompGreaterEqual(v, lo), CompLessEqual(u + v, hi));

        const Vector4 t = DotSoA(edge2x, edge2y, edge2z, qVecX, qVecY, qVecZ);
        W1 = u;
        W2 = v;
        lineParams = t;

        const Mask4 tValid = And(CompGreaterEqual(t, lo), CompLessEqual(t, hi));
        const Mask4 resultValid = And(And(uValid, vValid), And(detValid, tValid));
        return resultValid;
    }

    // The single-triangle form and its wrapper, DecFIGS _compile/CgsSceneManagerUnity.cpp:5496 (trianglequery.h:172..:214) and :5476
    // (:255..:264), whose parameters and locals these are. ARTIST holds no copy of either: ClusteredMesh::LineIntersectionQueryThis
    // expands them twice (0x82BB2830..0x82BB2948, 0x82BB2AB4..0x82BB2BD8), hence the forced inlining.
    __forceinline rw::math::vpu::MaskScalar TriangleLineSegIntersect(
        rw::math::vpu::Vector3::InParam v0, rw::math::vpu::Vector3::InParam edge1, rw::math::vpu::Vector3::InParam edge2,
        rw::math::vpu::Vector3::InParam lineStart, rw::math::vpu::Vector3::InParam lineDelta,
        rw::math::vpu::VecFloat& Det, rw::math::vpu::VecFloat& W1, rw::math::vpu::VecFloat& W2, rw::math::vpu::VecFloat& lineParam)
    {
        using namespace rw::math::vpu;
        Vector3 tVec, pVec, qVec;
        VecFloat det, lo, hi, u, v;

        pVec = Cross(lineDelta, edge2);
        det = Dot(edge1, pVec);
        const MaskScalar detValid = CompGreaterThan(det, RTINTSECEPSILON_VecFloat);

        lo = -det * RTINTSECEDGEEPS_VecFloat;
        hi = det - lo;

        tVec = lineStart - v0;
        u = Dot(tVec, pVec);
        const MaskScalar uValid = And(CompGreaterEqual(u, lo), CompLessEqual(u, hi));

        qVec = Cross(tVec, edge1);
        v = Dot(lineDelta, qVec);
        const MaskScalar vValid = And(CompGreaterEqual(v, lo), CompLessEqual(u + v, hi));

        const VecFloat t = Dot(edge2, qVec);
        const MaskScalar tValid = And(CompGreaterEqual(t, lo), CompLessEqual(t, hi));

        Det = det;
        W1 = u;
        W2 = v;
        lineParam = t;
        const MaskScalar resultValid = And(And(uValid, vValid), And(detValid, tValid));
        return resultValid;
    }

    // Forced for the same reason: both calls are expanded in 0x82BB2388 and ARTIST holds no copy.
    __forceinline s32 TriangleLineSegIntersect(
        rw::math::vpu::Vector3::InParam v0, rw::math::vpu::Vector3::InParam v1, rw::math::vpu::Vector3::InParam v2,
        rw::math::vpu::Vector3::InParam lineStart, rw::math::vpu::Vector3::InParam lineDelta,
        rw::math::vpu::Vector3& position, rw::math::vpu::VecFloat& lineParam, rw::math::vpu::Vector3& triParam)
    {
        using namespace rw::math::vpu;
        VecFloat det, u, v, t;
        const Vector3 edge1 = v1 - v0;
        const Vector3 edge2 = v2 - v0;
        const MaskScalar intersects = TriangleLineSegIntersect(v0, edge1, edge2, lineStart, lineDelta, det, u, v, t);
        const VecFloat invDet = Reciprocal(det);
        lineParam = t * invDet;
        position = lineStart + lineDelta * lineParam;
        triParam = Vector3(u * invDet, v * invDet, GetVecFloat_Zero());
        return intersects.GetBool();
    }
}
}
