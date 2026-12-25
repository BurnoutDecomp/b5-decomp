#pragma once

#include <cstddef>   // offsetof (layout pins)

#include "types.hpp"
#include <new>
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/rwcore_structs.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "vendor/renderware/collision/Feature.hpp"           // Vec4 / RwBool / FeatureEdge / Feature
#include "vendor/renderware/collision/AABBox.hpp"             // AABBox (GetBBox out)
#include "vendor/renderware/collision/LineSegIntersect.hpp"   // VolumeLineSegIntersectResult

// ===========================================================================
// rw::collision::TriangleVolume -- the RenderWare collision "triangle volume":
// three vertices plus a lazily-recomputed unit face normal and the per-triangle
// GP-instance parameters (per-edge cosine, surface fatness, feature/behaviour
// flags). Clustered-mesh line/bbox queries build one of these per unit
// (rw::collision::ClusteredMesh::GetUnitVolumes) and drive the narrow phase
// through it.
//
// OWNING HOME for the TriangleVolume functions the X360 binary defines:
//     rw::collision::TriangleVolume::Initialize        @ 0x82BB0680
//     rw::collision::TriangleVolume::GetNormal         @ 0x82BB0580
//     rw::collision::TriangleVolume::GetPoints         @ 0x82BB11F8
//     rw::collision::TriangleVolume::GetBBox           @ 0x82BBA038
//     rw::collision::TriangleVolume::GetBBoxDiag       @ 0x82BBA110  (landed
//        2026-08-19, wave Q6 cluster C4 -- this address was an EXPORT HOLE: no
//        progress/identity.json row and no per-address JSON, so wave Q5 had to
//        leave the descriptor's getBBoxDiag slot NULL. Closed by a targeted
//        headless idat run on a PRIVATE .i64 copy; raw asm + bounds in
//        scratchpad/waveQ6/ida_vt2/out.json.)
//     rw::collision::TriangleVolume::GetMaximumFeature @ 0x82BBACD0
//     rw::collision::TriangleVolume::LineSegIntersect  @ 0x82BBB970
//     rw::collision::TriangleVolume::CreateGPInstance  @ 0x82BBAA00  (declared
//        below; body pending -- the former rodata blocker is CRACKED: the
//        unk_82CDA350 vperm control is dumped and off_82F91920 is row [3] of
//        the recovered VolumeMethods table unk_82F918F0. See
//        scratchpad/waveN/TriangleVolume.spec.md for the recovered tables.)
//
// NO DWARF / LegacySrc source exists for this TU. The LAYOUT below is entirely
// X360-asm-attested (member OFFSETS are ground truth, pinned by the
// static_asserts; the member NAMES are inferred and documented). All accesses
// are by named member per this directory's precedent (FeatureEdge / Feature /
// GPInstance). The 16-byte vector rows are carried as the shared scalar
// rw::collision::Vec4 (rw::math::Vector3 / VecFloat in the vendor source), the
// same vocabulary FeatureEdge / TriangleLineSegIntersect trade in.
// ===========================================================================

namespace rw { struct Resource; }

namespace rw
{
namespace collision
{

struct GPInstance;   // vendor/renderware/collision/GPInstance.hpp (reference-only
                     // here; same forward-decl precedent as CapsuleVolume.hpp)

class TriangleVolume : public Volume
{
protected:
    // DecFIGS triangle.h:56. ARTIST 0x82BB0680 inlines this constructor.
    TriangleVolume(Vector3 arP0, Vector3 arP1, Vector3 arP2);

public:
    // Canonical default ctor (members left uninitialised until Initialize).
    TriangleVolume() {}

    RwBool GetInterval(Vector3 arDir, Interval& arInterval) const;
    void Release();

    // @ 0x82BB0680 -- stamp the triangle (arP0/arP1/arP2 ride in VMX v1/v2/v3)
    // into the volume referenced by *appVolume and return that volume (NULL when
    // the slot is empty). X360 __fastcall: r3 = the slot holding the volume
    // pointer (`lwz r11, 0(r3)`), v1/v2/v3 = the three vertices by value.
    // (The slot is a Volume**/VolRef-style handle; its +0x00 word is the
    // volume pointer, attested by the single dereference.)
    // DWARF triangle.h `void SetEdgeCos(float32_t, float32_t, float32_t)`.
    void SetEdgeCos(f32 afEdgeCos0, f32 afEdgeCos1, f32 afEdgeCos2)
    {
        mTriangleData.mfEdgeCos0 = afEdgeCos0;
        mTriangleData.mfEdgeCos1 = afEdgeCos1;
        mTriangleData.mfEdgeCos2 = afEdgeCos2;
    }

    static TriangleVolume* Initialize(const ::rw::Resource& arResource,
                                      Vector3 arP0, Vector3 arP1, Vector3 arP2);

    // @ 0x82BB0580 -- write the triangle's world-space unit normal to arNormal.
    // Recomputes and caches the local normal on demand (the mFlags 0x2
    // "dirty" bit), then rotates it by the optional 3x3 of lpTransform (NULL =
    // identity). const: the recompute writes only the mutable cache.
    void GetNormal(Vector3& arNormal, const Matrix44Affine* lpTransform) const;

    // @ 0x82BB11F8 -- write the three (optionally transformed) triangle
    // vertices to arP0/arP1/arP2. lpTransform NULL copies the local vertices;
    // otherwise each is affine-transformed by lpTransform's four rows.
    void GetPoints(Vector3& arP0, Vector3& arP1, Vector3& arP2, const Matrix44Affine* lpTransform) const;

    // @ 0x82BBA038 -- write the (optionally transformed) fattened AABB of the
    // triangle to arResult and return 1. abTight is accepted but unused by the
    // triangle (r5 is dead in the asm). lpTransform NULL uses local space.
    RwBool GetBBox(const Matrix44Affine* lpTransform, RwBool abTight, AABBox& arResult) const;

    // @ 0x82BBA110 -- return the LOCAL axis-aligned bounding-box diagonal: the
    // per-lane extent of the three vertices, fattened by mfFatness on both
    // sides, i.e. (max(v0,v1,v2) + fatness) - (min(v0,v1,v2) - fatness). There
    // is no transform parameter -- the console body reads nothing but this
    // (DWARF triangle.h:119 `Vector3 GetBBoxDiag() const`). X360 struct-return
    // convention: r3 = the hidden 16-byte return slot, r4 = this (const).
    math::vpu::Vector3 GetBBoxDiag() const;

    // @ 0x82BBACD0 -- build the triangle's maximum contact feature (its three
    // boundary edges) into arResult. arDir is accepted but unused (a triangle's
    // whole face is always its maximum feature; r4 is dead in the asm).
    RwBool GetMaximumFeature(RwBool abCcw, Vector3 arDir, Feature& arResult) const;

    // @ 0x82BBB970 -- intersect the segment [aLineStart, aLineEnd] (rides in
    // VMX v1/v2) against the (optionally transformed) fat triangle, filling
    // lpResult. Returns TriangleLineSegIntersect's hit code. X360 __fastcall:
    // r4 = lpTransform, r5 = lpResult, f1 = afFatness.
    RwBool LineSegIntersect(Vector3 aLineStart, Vector3 aLineEnd, const Matrix44Affine* lpTransform,
                            VolumeLineSegIntersectResult& lrResult, f32 afFatness) const;

    // @ 0x82BBAA00 -- fill arInst with the triangle's GP narrow-phase image:
    // mPos = (optionally transformed) vert 0, mFaceNormals[0] = the GetNormal
    // face normal, mFaceNormals[1]/[2] = verts 1/2 (the GPTriangle aliasing),
    // mEdgeDirections[0..2] = the unit edges (P2-P0, P1-P2, P0-P1),
    // mDimensions = the three edge lengths (w lane = |P2-P0|, per the dumped
    // unk_82CDA350 vperm control), mEdgeData[0..2] = mafEdgeCos, plus the
    // fatness/tag/count/type/flag words and the TRIANGLE VolumeMethods row.
    // Returns 1. X360 __fastcall: r3 = this, r4 = &arInst, r5 = lpTransform
    // (NULL = the local frame; rows are w-masked to (0,0,0 | 1) when present).
    // Body pending: see scratchpad/waveN/TriangleVolume.spec.md.
    RwBool CreateGPInstance(GPInstance& arInst, const Matrix44Affine* lpTransform) const;

    // Degenerate-area epsilon the GetNormal vcmpgtfp guards the normalise with
    // (keep the raw cross product when |n|^2 does not exceed it).
    // MEASURED: X360 unk_8327EF10 is splatted at static-init (thunk 0x82C73C70)
    // from .rdata 0x82180554 = 0x34000000 = 2^-23 = FLT_EPSILON.
    static const f32 KF_DEGENERATE_EPSILON;   // X360 unk_8327EF10 = 2^-23


};

CGS_STATIC_ASSERT((sizeof(TriangleVolume) == 0x60), "Native TriangleVolume size");

inline TriangleVolume::TriangleVolume(Vector3 arP0, Vector3 arP1, Vector3 arP2)
    : Volume(VOLUMETYPETRIANGLE)
{
    // The edge-cosine seed at 0x820037C8 is loaded at 0x82BB06C4.
    mTriangleData.mfEdgeCos0 = -1.0f;
    // ARTIST 0x82BB06D4 reads the same 0x820037C8 seed.
    mTriangleData.mfEdgeCos1 = -1.0f;
    // ARTIST 0x82BB06D8 reads the same 0x820037C8 seed.
    mTriangleData.mfEdgeCos2 = -1.0f;
    mTransform.xAxis = arP0;
    mTransform.yAxis = arP1;
    mTransform.zAxis = arP2;
    // ARTIST resets the triangle flags at 0x82BB06C8 and 0x82BB06E4.
    muFlags = 0x1e3;
}

// Header-inline in the library: ARTIST emits the three with the first unit that uses them (TriangleKDTreeProcedural's,
// 0x82BB0580 / 0x82BB0680 / 0x82BB11F8, outside TriangleVolume's own 0x82BBA038..0x82BBBA10).
inline void TriangleVolume::GetNormal(Vector3& arNormal, const Matrix44Affine* lpTransform) const
{
    __vector4 normal = mTransform.wAxis.mV;
    if (muFlags & 2u)
    {
        const __vector4 p0 = mTransform.xAxis.mV;
        const __vector4 e2 = __vsubfp(mTransform.zAxis.mV, p0);
        const __vector4 e1 = __vsubfp(mTransform.yAxis.mV, p0);
        // ARTIST 0x82BB05C8 loads the threshold before clearing the cached-normal flag.
        const __vector4 minimumSquared = VEC_EPSILON.mV;
        muFlags &= ~2u;
        const __vector4 perm2 = __vpermwi(e2, 0x63);
        const __vector4 perm1 = __vpermwi(e1, 0x63);
        const __vector4 product = __vmulfp(e1, perm2);
        const __vector4 cross = __vpermwi(__vnmsubfp(perm1, e2, product), 0x63);
        const __vector4 square = __vmsum3fp(cross, cross);
        const __vector4 valid = __vcmpgtfp(square, minimumSquared);
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        const __vector4 estimate = __vrsqrtefp(square);
        const __vector4 correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
        const __vector4 inverse = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
        normal = __vsel(cross, __vmulfp(cross, inverse), valid);
        mTransform.wAxis.mV = normal;
    }
    if (lpTransform)
    {
        __vector4 rotated = __vmulfp(lpTransform->xAxis.mV, __vspltw(normal, 0));
        rotated = __vmaddfp(lpTransform->yAxis.mV, __vspltw(normal, 1), rotated);
        normal = __vmaddfp(lpTransform->zAxis.mV, __vspltw(normal, 2), rotated);
    }
    arNormal.mV = normal;
}

inline TriangleVolume* TriangleVolume::Initialize(const ::rw::Resource& arResource,
                                           Vector3 arP0, Vector3 arP1, Vector3 arP2)
{
    // The resource lane is the placement address in ARTIST 0x82BB0680-0x82BB0688.
    return new (arResource.GetMemoryResource()) TriangleVolume(arP0, arP1, arP2);
}

inline void TriangleVolume::GetPoints(Vector3& arP0, Vector3& arP1, Vector3& arP2, const Matrix44Affine* lpTransform) const
{
    if (lpTransform)
    {
        arP0 = math::vpu::TransformPoint(mTransform.xAxis, *lpTransform);
        arP1 = math::vpu::TransformPoint(mTransform.yAxis, *lpTransform);
        arP2 = math::vpu::TransformPoint(mTransform.zAxis, *lpTransform);
    }
    else
    {
        arP0 = mTransform.xAxis;
        arP1 = mTransform.yAxis;
        arP2 = mTransform.zAxis;
    }
}

} // namespace collision
} // namespace rw
